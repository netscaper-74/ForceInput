// ForceInput - the menu's own thread: hotkey, pages, naming, notifications.
#include "overlay.h"
#include "presets.h"
#include "ui.h"
#include <cstdarg>
#include <cwchar>
#include <objidl.h>
#include <gdiplus.h>

namespace fi {

static Overlay g_menu, g_toast;

int language() {
    static const int automatic = languageOf(GetUserDefaultUILanguage());
    return g_settings.language > 0 ? g_settings.language - 1 : automatic;
}
static const wchar_t* tr(int id) { return text(language(), id); }
static std::wstring format(int id, ...) {
    wchar_t b[300];
    va_list a;
    va_start(a, id);
    if (vswprintf(b, 300, tr(id), a) < 0) b[299] = 0;
    va_end(a);
    return b;
}

static DWORD g_toastEnd;
static void toast(const std::wstring& title, const std::wstring& sub) {
    RECT r;
    float scale;
    if (!g_settings.notifications || g_menuOpen || !gameArea(r, scale)) return;
    SIZE s;
    HBITMAP b = drawToast(title.c_str(), sub.c_str(), scale, s);
    const LONG margin = (LONG)(36 * scale);
    const LONG x = g_settings.notifyPlace == 1 ? r.left + margin : g_settings.notifyPlace == 2 ? r.right - s.cx - margin : r.left + (r.right - r.left - s.cx) / 2;
    g_toast.show(b, s, {x, r.top + margin});
    g_toastEnd = (GetTickCount() + 2600) | 1;
}

// ---------------------------------------------------------------- controller

static bool freshPad() { const DWORD t = g_padSeen; return t && GetTickCount() - t < 1500; }

// Not read for a moment is not unplugged: the game may be loading. Then Windows has the last word.
static bool padConnected() {
    if (!g_padSeen) return false;
    if (freshPad()) return true;
    static DWORD asked = 0;
    static bool answer = true;
    if (GetTickCount() - asked > 1000) { asked = GetTickCount(); answer = padSeenByWindows() != nullptr; }
    return answer;
}
static uint32_t padButtons() {
    if (!freshPad()) return 0;
    uint32_t b = g_padHid | g_padSdl;
    for (auto& x : g_padXInput) b |= x;
    return b;
}

// ---------------------------------------------------------------- pages

enum Page { P_MAIN, P_PRESETS, P_PRESET, P_IMPORT, P_PAD, P_OPTIONS, P_NAME, P_LANGUAGE, P_COUNT };
enum Id { I_NONE, I_MODE, I_PAGE, I_RESET, I_CLOSE, I_NEW, I_PRESET, I_LOAD, I_REPLACE, I_RENAME, I_COPY, I_EXPORT, I_DELETE, I_PASTE, I_FILE, I_REDETECT, I_VALUE, I_KEY, I_LANGUAGE };

struct Item {
    MenuRow row;
    int id = I_NONE, index = 0, help = 0;
    std::atomic<int>* value = nullptr;
    int min = 0, max = 0, step = 1;
};

static int g_page, g_rows[P_COUNT];
static std::vector<Item> g_items;
static std::vector<PresetFile> g_list;  // of the page being shown
static std::wstring g_preset;           // the one opened
static std::wstring g_note;             // result of the last action, shown until the next one
static int g_confirm;                   // Id waiting for a second Enter
static bool g_capturing;
static DWORD g_lastAction, g_searchEnd;

static std::wstring g_name;             // being typed
static bool g_renaming, g_fresh;        // g_fresh: the first letter replaces the proposed name
static wchar_t g_dead;                  // dead key waiting for its letter

static Item& add(int id, const std::wstring& label, int help) {
    Item i;
    i.id = id; i.row.label = label; i.help = help;
    if (g_confirm && g_confirm == id) i.row.value = tr(T_CONFIRM);
    g_items.push_back(i);
    return g_items.back();
}
static void addPage(int page, int label, int help, const std::wstring& value = L"") {
    Item& i = add(I_PAGE, tr(label), help);
    i.index = page; i.row.sub = true; i.row.value = value;
}
static void addChoice(int label, int help, std::atomic<int>& v, std::initializer_list<const wchar_t*> names) {
    Item& i = add(I_VALUE, tr(label), help);
    i.value = &v; i.max = (int)names.size() - 1;
    i.row.value = names.begin()[std::clamp((int)v, 0, i.max)];
}
static void addSwitch(int label, int help, std::atomic<int>& v) { addChoice(label, help, v, {tr(T_NO), tr(T_YES)}); }
static void addPercent(int label, int help, std::atomic<int>& v) {
    Item& i = add(I_VALUE, tr(label), help);
    i.value = &v; i.max = 30; i.step = 2;
    i.row.value = format(T_PERCENT, (int)v);
}

static void build() {
    g_items.clear();
    switch (g_page) {
        case P_MAIN: {
            for (int m = 0; m < 3; m++) {
                Item& i = add(I_MODE, tr(T_AUTO + m), T_AUTO_H + m);
                i.index = m; i.row.radio = true; i.row.active = g_mode == m;
            }
            addPage(P_PRESETS, T_PRESETS, T_PRESETS_H, currentPreset() + (currentPresetChanged() ? L" *" : L""));
            g_items.back().row.gap = true;
            addPage(P_PAD, T_CONTROLLER, T_CONTROLLER_H);
            addPage(P_OPTIONS, T_OPTIONS, T_OPTIONS_H);
            add(I_RESET, tr(T_RESET), T_RESET_H);
            add(I_CLOSE, tr(T_CLOSE), T_CLOSE_H);
            break;
        }
        case P_PRESETS:
            add(I_NEW, tr(T_NEW), T_NEW_H);
            addPage(P_IMPORT, T_IMPORT, T_IMPORT_H);
            for (size_t k = 0; k < g_list.size(); k++) {
                Item& i = add(I_PRESET, g_list[k].name, T_OPEN_H);
                i.index = (int)k; i.row.gap = k == 0; i.row.sub = true;
                if (g_list[k].name == currentPreset()) i.row.value = tr(currentPresetChanged() ? T_CHANGED : T_IN_USE);
            }
            break;
        case P_PRESET:
            add(I_LOAD, tr(T_LOAD), T_LOAD_H);
            add(I_REPLACE, tr(T_REPLACE), T_REPLACE_H);
            add(I_RENAME, tr(T_RENAME), T_RENAME_H);
            add(I_COPY, tr(T_COPY), T_COPY_H).row.gap = true;
            add(I_EXPORT, tr(T_EXPORT), T_EXPORT_H);
            add(I_DELETE, tr(T_DELETE), T_DELETE_H).row.gap = true;
            break;
        case P_IMPORT:
            add(I_PASTE, tr(T_PASTE), g_list.empty() ? T_NO_FILES : T_PASTE_H);
            for (size_t k = 0; k < g_list.size(); k++) {
                Item& i = add(I_FILE, g_list[k].name, T_FILES_H);
                i.index = (int)k; i.row.gap = k == 0; i.row.value = tr(g_list[k].place ? T_DESKTOP : T_DOWNLOADS);
            }
            break;
        case P_PAD:
            add(I_REDETECT, tr(T_REDETECT), T_REDETECT_H);
            addChoice(T_LOST, T_LOST_H, g_settings.padLost, {tr(T_LOST_WAIT), tr(T_LOST_KEYS)});
            g_items.back().row.gap = true;
            addPercent(T_DEAD_L, T_DEAD_H, g_settings.deadLeft);
            addPercent(T_DEAD_R, T_DEAD_H, g_settings.deadRight);
            addSwitch(T_PAD_KEYS, T_PAD_KEYS_H, g_settings.padShortcut);
            break;
        case P_OPTIONS:
            addSwitch(T_CURSOR, T_CURSOR_H, g_settings.hideCursor);
            addSwitch(T_FKEYS, T_FKEYS_H, g_settings.functionKeys);
            addSwitch(T_GUARD, T_GUARD_H, g_settings.mouseGuard);
            addSwitch(T_REMEMBER, T_REMEMBER_H, g_settings.rememberMode);
            addSwitch(T_NOTIFY, T_NOTIFY_H, g_settings.notifications);
            addChoice(T_PLACE, T_PLACE_H, g_settings.notifyPlace, {tr(T_PLACE_C), tr(T_PLACE_L), tr(T_PLACE_R)});
            add(I_KEY, tr(T_KEY), T_KEY_H).row.value = g_capturing ? std::wstring(tr(T_PRESS_KEY)) : keyName(g_settings.menuKey);
            addChoice(T_SIZE, T_SIZE_H, g_settings.menuSize, {tr(T_SIZE_S), tr(T_SIZE_M), tr(T_SIZE_B)});
            addPage(P_LANGUAGE, T_LANG, T_LANG_H, g_settings.language ? kLanguages[g_settings.language - 1].name : tr(T_AUTO));
            break;
        case P_LANGUAGE:  // each in its own words, to be found again whatever the menu speaks
            for (int k = 0; k <= kLanguageCount; k++) {
                Item& i = add(I_LANGUAGE, k ? kLanguages[k - 1].name : tr(T_AUTO), T_LANG_H);
                i.index = k; i.row.radio = true; i.row.active = g_settings.language == k;
            }
            break;
    }
    if (g_page != P_NAME) g_rows[g_page] = std::clamp(g_rows[g_page], 0, max(0, (int)g_items.size() - 1));
}

static MenuView currentView() {
    build();
    MenuView v;
    static const int titles[P_COUNT] = {0, T_PRESETS, 0, T_IMPORT, T_CONTROLLER, T_OPTIONS, T_NAME, T_LANG};
    v.title = g_page == P_MAIN ? L"ForceInput" : g_page == P_PRESET ? g_preset : tr(titles[g_page]);
    if (g_page == P_IMPORT) while (!v.title.empty() && v.title.back() == L'.') v.title.pop_back();
    const wchar_t* pad = g_padName;
    v.right = padConnected() && pad ? pad : tr(T_NO_PAD);
    v.row = g_rows[g_page];
    for (auto& i : g_items) v.rows.push_back(i.row);
    if (g_page == P_NAME) {
        v.typing = true; v.input = g_name;
        v.help = tr(T_NAME_KEYS); v.hint = tr(T_NAME_PAD);
    } else {
        const int help = g_items[(size_t)v.row].help;
        v.help = !g_note.empty() ? g_note : help == T_DEAD_H ? format(help, (int)g_stickLeft, (int)g_stickRight) : std::wstring(tr(help));
        v.hint = g_page == P_MAIN ? format(T_HINT, keyName(g_settings.menuKey).c_str()) : std::wstring(tr(T_HINT_SUB));
    }
    return v;
}

static void drawNow() {
    RECT r;
    float scale;
    if (!gameArea(r, scale)) return;
    const MenuView v = currentView();
    static const float sizes[] = {0.8f, 1.f, 1.3f};
    scale *= sizes[std::clamp((int)g_settings.menuSize, 0, 2)];
    scale = min(scale, min((r.right - r.left) / 600.f, (r.bottom - r.top) / 490.f));  // always fits
    SIZE s;
    HBITMAP b = drawMenu(v, scale, s);
    g_menu.show(b, s, {r.left + (r.right - r.left - s.cx) / 2, r.top + (r.bottom - r.top - s.cy) / 2});
}

// For docs/ and tests/preview.cpp: any page, without a game.
HBITMAP previewPage(int page, int row, const wchar_t* preset, float scale, SIZE& size, const wchar_t* note, bool confirm) {
    g_note = note;
    g_preset = preset;
    g_name = preset;
    if (page == P_PRESETS) g_list = listPresets();
    if (page == P_IMPORT) g_list.clear();
    g_page = page;
    g_rows[page] = row;
    g_confirm = 0;
    if (confirm) { build(); g_confirm = g_items[(size_t)g_rows[page]].id; }
    return drawMenu(currentView(), scale, size);
}

// ---------------------------------------------------------------- keys

static bool g_was[256];
static bool pressed(int vk) {  // since the last look
    const bool down = realKeyState(vk) & 0x8000, edge = down && !g_was[vk];
    g_was[vk] = down;
    return edge;
}
static void syncKeys() { for (int vk = 1; vk < 256; vk++) g_was[vk] = realKeyState(vk) & 0x8000; }

static bool isMenuKeyCandidate(int vk) {
    if (vk < 8 || vk == VK_ESCAPE || vk == VK_RETURN || (vk >= VK_LEFT && vk <= VK_DOWN)) return false;
    return !(vk >= VK_SHIFT && vk <= VK_MENU) && !(vk >= VK_LSHIFT && vk <= VK_RMENU) && vk != VK_LWIN && vk != VK_RWIN && vk != VK_PACKET;
}

// ---------------------------------------------------------------- actions

static void openMenu() {
    g_page = P_MAIN;
    g_rows[P_MAIN] = g_mode;
    g_capturing = false; g_confirm = 0; g_searchEnd = 0;
    g_note.clear();
    g_lastAction = GetTickCount();
    g_menuOpen = true;
    applyBlockChange();
    g_toast.hide();
    syncKeys();
    drawNow();
}
static void closeMenu() {
    g_capturing = false;
    g_drainUntil = (GetTickCount() + 250) | 1;  // the press that closed it is not for the game
    g_menuOpen = false;
    g_menu.hide();
    saveSettings();
}
static void goTo(int page, bool keepRow = false) {
    g_page = page;
    if (!keepRow) g_rows[page] = 0;
    if (page == P_PRESETS) g_list = listPresets();
    if (page == P_IMPORT) g_list = listImports();
    if (page == P_LANGUAGE) g_rows[page] = g_settings.language;
}
static void goToPreset(const std::wstring& name) {
    goTo(P_PRESETS);
    for (size_t k = 0; k < g_list.size(); k++) if (g_list[k].name == name) g_rows[P_PRESETS] = (int)k + 2;
    g_preset = name;
    goTo(P_PRESET);
}
static void goBack() {
    switch (g_page) {
        case P_MAIN: closeMenu(); break;
        case P_PRESET: case P_IMPORT: goTo(P_PRESETS, true); break;
        case P_NAME: goTo(g_renaming ? P_PRESET : P_PRESETS, true); break;
        case P_LANGUAGE: goTo(P_OPTIONS, true); break;
        default: goTo(P_MAIN, true);
    }
}
static void askName(const std::wstring& proposed, bool renaming) {
    g_name = proposed; g_renaming = renaming; g_fresh = !renaming; g_dead = 0;
    g_page = P_NAME;
    syncKeys();
}
static void confirmName() {
    std::wstring name = cleanName(g_name);
    const bool same = g_renaming && !_wcsicmp(name.c_str(), g_preset.c_str());
    if (!same) name = freeName(name);
    const bool ok = g_renaming ? renamePreset(g_preset, name) : savePreset(name);
    if (ok) { goToPreset(name); g_note = tr(g_renaming ? T_RENAMED : T_SAVED); }
    else { goBack(); g_note = tr(T_FAILED); }
}

static void announceMode() { toast(tr(T_AUTO + g_mode), format(T_CHANGE_WITH, keyName(g_settings.menuKey).c_str())); }

static void change(Item& i, int dir, bool wrap) {
    int v = *i.value + dir * i.step;
    if (v > i.max) v = wrap ? i.min : i.max;
    if (v < i.min) v = wrap ? i.max : i.min;
    *i.value = v;
    applyBlockChange();
    saveSettings();
}

static void activate(Item& i) {
    // twice for what cannot be undone
    if (i.id == I_RESET || i.id == I_DELETE || i.id == I_REPLACE) {
        if (g_confirm != i.id) { g_confirm = i.id; return; }
    }
    g_confirm = 0;
    std::wstring name;
    switch (i.id) {
        case I_MODE: setMode(i.index, "menu"); closeMenu(); announceMode(); return;
        case I_PAGE: goTo(i.index); break;
        case I_RESET: resetSettings(); g_note = tr(T_RESET_DONE); break;
        case I_CLOSE: closeMenu(); return;
        case I_VALUE: change(i, 1, true); break;
        case I_KEY: g_capturing = true; syncKeys(); break;
        case I_LANGUAGE: g_settings.language = i.index; saveSettings(); break;
        case I_NEW: askName(freeName(L"Preset"), false); break;
        case I_PRESET: g_preset = g_list[(size_t)i.index].name; goTo(P_PRESET); break;
        case I_LOAD:
            if (loadPreset(g_preset)) { closeMenu(); toast(g_preset, std::wstring(tr(T_LOADED)) + L" - " + tr(T_AUTO + g_mode)); return; }
            g_note = tr(T_BAD_PRESET);
            break;
        case I_REPLACE: g_note = tr(savePreset(g_preset) ? T_SAVED : T_FAILED); break;
        case I_RENAME: askName(g_preset, true); break;
        case I_COPY: g_note = tr(copyPreset(g_preset, g_menu.handle()) ? T_COPIED : T_FAILED); break;
        case I_EXPORT: g_note = exportPreset(g_preset, name) ? format(T_EXPORTED, name.c_str()) : std::wstring(tr(T_FAILED)); break;
        case I_DELETE:
            if (deletePreset(g_preset)) { goTo(P_PRESETS, true); g_note = tr(T_DELETED); } else g_note = tr(T_FAILED);
            break;
        case I_PASTE:
        case I_FILE: {
            const bool ok = i.id == I_PASTE ? pastePreset(g_menu.handle(), name) : importPreset(g_list[(size_t)i.index].path, name);
            if (ok) { goToPreset(name); g_note = tr(T_IMPORTED); } else g_note = tr(T_BAD_PRESET);
            break;
        }
        case I_REDETECT: redetectPads(); g_searchEnd = (GetTickCount() + 1500) | 1; g_note = tr(T_SEARCHING); break;
    }
}

static void act(uint32_t a) {
    if (!a) return;
    g_lastAction = GetTickCount();
    if (!g_searchEnd) g_note.clear();
    int& row = g_rows[g_page];
    const int count = (int)g_items.size();
    if (!(a & A_OK)) g_confirm = 0;
    if (a & A_BACK) goBack();
    else if (a & A_UP) row = (row + count - 1) % count;
    else if (a & A_DOWN) row = (row + 1) % count;
    else {
        Item item = g_items[(size_t)row];
        if (a & A_OK) activate(item);
        else if (item.id == I_VALUE) change(item, a & A_RIGHT ? 1 : -1, item.max <= 3);
    }
    if (g_menuOpen) drawNow();
}

// For tests/: what a key does on the page last shown, without a window. Returns the page it leads to.
int previewAct(int action) {
    build();
    act((uint32_t)action);
    return g_page;
}

// Keyboard: whatever the player's own layout types. Accents too.
static bool typeName() {
    if (pressed(VK_ESCAPE)) { goBack(); return true; }
    if (pressed(VK_RETURN)) { confirmName(); return true; }
    bool changed = false;
    if (pressed(VK_BACK)) {
        if (g_fresh) g_name.clear(); else if (!g_name.empty()) g_name.pop_back();
        g_fresh = false; changed = true;
    }
    BYTE state[256];
    for (int vk = 0; vk < 256; vk++) state[vk] = vk && (realKeyState(vk) & 0x8000) ? 0x80 : 0;
    state[VK_CAPITAL] |= GetKeyState(VK_CAPITAL) & 1;
    const HKL layout = GetKeyboardLayout(GetWindowThreadProcessId(g_gameWindow, nullptr));
    for (int vk = VK_SPACE; vk < 255; vk++) {
        if ((vk >= VK_LSHIFT && vk <= VK_RMENU) || vk == VK_LWIN || vk == VK_RWIN || !pressed(vk)) continue;
        wchar_t c[8] = {};
        const int n = ToUnicodeEx((UINT)vk, MapVirtualKeyExW((UINT)vk, MAPVK_VK_TO_VSC, layout), state, c, 8, 4 /* leaves the system's dead key state alone */, layout);
        if (n < 0) { g_dead = c[0]; continue; }
        if (n < 1 || c[0] < 32) continue;
        if (g_dead) {
            const wchar_t mark = g_dead == L'^' ? 0x302 : g_dead == 0xA8 ? 0x308 : g_dead == L'`' ? 0x300 : g_dead == 0xB4 ? 0x301 : g_dead == L'~' ? 0x303 : 0;
            const wchar_t pair[2] = {c[0], mark};
            wchar_t one[4];
            if (mark && FoldStringW(MAP_PRECOMPOSED, pair, 2, one, 4) == 1) c[0] = one[0];
            g_dead = 0;
        }
        if (g_fresh) { g_name.clear(); g_fresh = false; }
        if (g_name.size() < kNameMax && !wcschr(L"<>:\"/\\|?*", c[0])) g_name += c[0];
        changed = true;
    }
    return changed;
}
// Controller: like entering initials on an arcade cabinet.
static bool spellName(uint32_t b) {
    static const wchar_t letters[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_+";
    const int n = ARRAYSIZE(letters) - 1;
    if (b & PB_BACK) { goBack(); return true; }
    if (b & PB_ACCEPT) { confirmName(); return true; }
    if (b & PB_LEFT) { if (!g_name.empty()) g_name.pop_back(); g_fresh = false; return true; }
    if (b & PB_RIGHT) { if (g_name.size() < kNameMax) g_name += L'A'; g_fresh = false; return true; }
    if (b & (PB_UP | PB_DOWN)) {
        if (g_name.empty()) g_name = L"A";
        const wchar_t* p = wcschr(letters, g_name.back());
        const int at = p && *p ? (int)(p - letters) : 0;
        g_name.back() = letters[(at + (b & PB_UP ? 1 : n - 1)) % n];
        g_fresh = false;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- loop

DWORD WINAPI menuThread(void*) {
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token;
    if (Gdiplus::GdiplusStartup(&token, &in, nullptr) != Gdiplus::Ok) { logLine("GDI+ could not start: no menu"); return 0; }
    g_menu.create(L"ForceInput");
    g_toast.create(L"ForceInput notification");
    restoreCurrentPreset();

    uint32_t padWas = 0, dirsWas = 0;
    DWORD chordSince = 0, late = 0, repeatAt = 0, liveAt = 0;
    bool wasFront = false, wasPad = false, everPad = false, greeted = false, chordDone = false;
    const DWORD self = GetCurrentProcessId();

    for (;;) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        Sleep(g_menu.visible() || g_toast.visible() ? 8 : 15);
        const DWORD now = GetTickCount();
        if (now - late > 1000) { late = now; installLateFilters(); }

        const bool isPad = padConnected();
        if (g_padMissing.exchange(!isPad) == isPad) applyBlockChange();

        // Only listen while the game is the window in front.
        const HWND front = GetForegroundWindow();
        DWORD pid = 0;
        if (front) GetWindowThreadProcessId(front, &pid);
        const bool isFront = pid == self && front != g_menu.handle() && front != g_toast.handle();
        if (isFront && g_gameWindow != front) {
            RECT r;
            if (GetClientRect(front, &r) && r.right >= 640 && r.bottom >= 360) g_gameWindow = front;
        }
        if (g_drainUntil && !g_menuOpen && (LONG)(now - g_drainUntil) >= 0) { g_drainUntil = 0; applyBlockChange(); }
        if (!isFront) {
            if (g_menuOpen) closeMenu();
            if (wasFront) g_toast.hide();
            wasFront = false;
            g_menu.animate(); g_toast.animate();
            continue;
        }
        if (!wasFront) {  // back in the game: what is held now is not a new press
            wasFront = true;
            syncKeys();
            padWas = ~0u;
        }
        if (!greeted && g_gameWindow) { greeted = true; if (g_mode != MODE_AUTO) announceMode(); }

        const uint32_t pad = padButtons(), padNew = pad & ~padWas;
        padWas = pad;

        // unplugged / plugged back in: nothing to restart, the mode simply goes on
        if (isPad != wasPad) {
            wasPad = isPad;
            const std::wstring kept = format(T_MODE_KEPT, tr(T_AUTO + g_mode));
            if (!isPad) toast(tr(T_PAD_GONE), kept);
            else if (everPad) { toast(tr(T_PAD_BACK), kept); logLine("controller: back, mode kept"); }
            everPad |= isPad;
            if (g_menuOpen) drawNow();
        }

        const bool naming = g_menuOpen && g_page == P_NAME;
        // held arrow, stick or D-pad repeats
        uint32_t repeated = 0, dirs = pad & (PB_UP | PB_DOWN | PB_LEFT | PB_RIGHT);
        if (g_menuOpen && !naming) {
            static const struct { int vk; uint32_t b; } arrows[] = {{VK_UP, PB_UP}, {VK_DOWN, PB_DOWN}, {VK_LEFT, PB_LEFT}, {VK_RIGHT, PB_RIGHT}};
            for (auto& k : arrows) if (realKeyState(k.vk) & 0x8000) dirs |= k.b;
        }
        if (dirs != dirsWas) repeatAt = now + 420;
        else if (dirs && (LONG)(now - repeatAt) >= 0) {
            repeatAt = now + (naming ? 90 : 130);
            const bool number = !naming && g_menuOpen && g_items[(size_t)g_rows[g_page]].max > 3;  // a switch flips once
            repeated = number ? dirs : dirs & (PB_UP | PB_DOWN);
        }
        dirsWas = dirs;

        // open / next mode
        bool open = false;
        if (g_settings.padShortcut && !naming) {
            open |= (padNew & PB_MENU) != 0;
            if ((pad & (PB_L3 | PB_R3)) == (PB_L3 | PB_R3)) {
                if (!chordSince) chordSince = now;
                if (!chordDone && now - chordSince > 800) { open = true; chordDone = true; }
            } else { chordSince = 0; chordDone = false; }
        }

        if (naming) {
            if (typeName() || spellName(padNew | repeated)) { g_lastAction = now; drawNow(); }
        } else if (g_menuOpen && g_capturing) {
            if (pressed(VK_ESCAPE) || (padNew & PB_BACK)) { g_capturing = false; g_lastAction = now; drawNow(); }
            for (int vk = 8; vk < 255 && g_capturing; vk++)
                if (isMenuKeyCandidate(vk) && pressed(vk)) {
                    g_settings.menuKey = vk;
                    g_capturing = false;
                    g_lastAction = now;
                    saveSettings();
                    drawNow();
                }
        } else {
            if (pressed(g_settings.menuKey)) open = true;
            if (open) {
                if (!g_menuOpen) openMenu();
                else {  // again: next mode, applied at once
                    setMode((g_mode + 1) % 3, "menu key");
                    if (g_page == P_MAIN) g_rows[P_MAIN] = g_mode;
                    g_note = g_page == P_MAIN ? L"" : tr(T_AUTO + g_mode);
                    g_lastAction = now;
                    drawNow();
                }
            } else {
                uint32_t a = 0;
                static const struct { int vk; uint32_t a; } keys[] = {
                    {VK_UP, A_UP}, {VK_DOWN, A_DOWN}, {VK_LEFT, A_LEFT}, {VK_RIGHT, A_RIGHT},
                    {VK_RETURN, A_OK}, {VK_SPACE, A_OK}, {VK_ESCAPE, A_BACK}};
                for (auto& k : keys) if (pressed(k.vk)) a |= k.a;
                static const struct { uint32_t b, a; } buttons[] = {
                    {PB_UP, A_UP}, {PB_DOWN, A_DOWN}, {PB_LEFT, A_LEFT}, {PB_RIGHT, A_RIGHT}, {PB_ACCEPT, A_OK}, {PB_BACK, A_BACK}};
                for (auto& k : buttons) if ((padNew | repeated) & k.b) a |= k.a;
                if (g_menuOpen) act(a);
            }
        }

        if (g_menuOpen) {
            if (g_searchEnd && (LONG)(now - g_searchEnd) >= 0) {
                g_searchEnd = 0;
                const wchar_t* seen = padSeenByWindows();
                const wchar_t* name = g_padName;
                g_note = freshPad() && name ? format(T_FOUND, name) : seen ? format(T_WINDOWS_ONLY, seen) : std::wstring(tr(T_NOT_FOUND));
                drawNow();
            }
            // stick positions, live, while setting a dead zone
            if (g_page == P_PAD && now - liveAt > 90 && !g_searchEnd && g_note.empty()) {
                liveAt = now;
                static int shown = -1;
                const int v = g_stickLeft * 1000 + g_stickRight;
                if (v != shown) { shown = v; drawNow(); }
            }
            if (now - g_lastAction > (g_page == P_NAME || g_capturing ? 120000u : 30000u)) closeMenu();
        }

        if (g_toastEnd && (LONG)(now - g_toastEnd) >= 0) { g_toastEnd = 0; g_toast.hide(); }
        g_menu.animate();
        g_toast.animate();
    }
}

}  // namespace fi
