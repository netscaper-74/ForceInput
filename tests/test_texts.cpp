// Languages: same blanks to fill as in English, every page, note and notification fits in the menu, and the
// language page does what it says.
//   test_texts.exe <empty folder>
#include "../src/ui.h"
#include <cstdio>
#include <cwchar>
#include <objidl.h>
#include <algorithm>
using std::max;
using std::min;
#include <gdiplus.h>

using namespace fi;
static int g_fail = 0, g_pass = 0;
static void check(bool ok, const char* what, const std::wstring& where = L"") {
    if (ok) { g_pass++; return; }
    g_fail++;
    printf("  [FAIL] %s", what);
    for (wchar_t c : where) c < 128 ? printf("%c", (char)c) : printf("\\u%04X", (unsigned)c);
    printf("\n");
}
// "%ls and %d %%" -> "%ls%d"
static std::wstring blanks(const wchar_t* s) {
    std::wstring r;
    for (; *s; s++) {
        if (*s != L'%') continue;
        if (s[1] == L'%') { s++; continue; }
        r += L'%';
        while (*++s && !wcschr(L"dsu", *s)) r += *s;
        r += *s;
        if (!*s) break;
    }
    return r;
}
static bool cut(HBITMAP b, int before) { DeleteObject(b); return g_textsCut != before; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    swprintf(g_ini, MAX_PATH, L"%ls\\texts.ini", argv[1]);
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    static const struct { WORD windows; const wchar_t* font; } fonts[] = {
        {LANG_CHINESE, L"Microsoft YaHei UI"}, {LANG_JAPANESE, L"Yu Gothic UI"}, {LANG_KOREAN, L"Malgun Gothic"},
        {LANG_CHINESE_TRADITIONAL, L"Microsoft JhengHei UI"}, {LANG_THAI, L"Leelawadee UI"}, {LANG_HINDI, L"Nirmala UI"}, {0, L"Segoe UI"}};
    static const int notes[] = {T_RESET_DONE, T_SAVED, T_RENAMED, T_DELETED, T_COPIED, T_EXPORTED, T_IMPORTED, T_BAD_PRESET, T_FAILED, T_SEARCHING,
        T_FOUND, T_WINDOWS_ONLY, T_NOT_FOUND, T_NO_FILES, T_PASTE_H, T_FILES_H};
    static const int pages[][2] = {{0, 8}, {1, 2}, {2, 6}, {3, 1}, {4, 5}, {5, 9}, {6, 1}, {7, kLanguageCount + 1}};  // page, rows

    for (int i = 0; i < kFieldCount; i++) g_settings.*kFields[i].value = kFields[i].fallback;
    SetEnvironmentVariableW(L"FORCEINPUT_PRESETS", L"Z:\\none");
    g_padName = L"DualSense";
    g_stickLeft = g_stickRight = 100;
    for (int l = 0; l < kLanguageCount; l++) {
        const std::wstring name = kLanguages[l].name;
        for (int t = 0; t < T_COUNT; t++) {
            const wchar_t* s = text(l, t);
            check(*s != 0, "empty text in ", name);
            check(blanks(s) == blanks(text(0, t)), "not the same blanks to fill as in English: ", name + L" / " + s);
        }
        int f = 0;
        while (fonts[f].windows && fonts[f].windows != kLanguages[l].windows) f++;
        Gdiplus::FontFamily font(fonts[f].font);
        if (!font.IsAvailable()) { printf("  [--] no %ls here: widths not tested\n", fonts[f].font); continue; }

        g_settings.language = l + 1;
        SIZE s;
        // the widest value of each choice too
        for (int v = 0; v < 3; v++) {
            for (int i = 0; i < kFieldCount; i++)
                if (kFields[i].value != &Settings::language && kFields[i].value != &Settings::menuKey) g_settings.*kFields[i].value = min(v, kFields[i].max);
            for (auto& p : pages) for (int row = 0; row < p[1]; row++) for (int confirm = 0; confirm < 2; confirm++) {
                if (confirm && !((p[0] == 0 && row == 6) || (p[0] == 2 && (row == 1 || row == 5)))) continue;
                g_padSeen = GetTickCount();
                const int before = g_textsCut;
                wchar_t where[64];
                swprintf(where, 64, L" page %d, row %d%ls", p[0], row, confirm ? L", to confirm" : L"");
                check(!cut(previewPage(p[0], row, L"Preset", 1.3333f, s, L"", confirm), before), "too long: ", name + where);
            }
        }
        for (int t : notes) {
            wchar_t b[300];
            swprintf(b, 300, text(l, t), L"DualShock 4");
            const int before = g_textsCut;
            check(!cut(previewPage(0, 0, L"Preset", 1.3333f, s, b), before), "too long: ", name + L" / " + b);
        }
        for (int t : {T_AUTO, T_PAD, T_KBM, T_PAD_BACK, T_PAD_GONE}) for (int m : {T_AUTO, T_PAD, T_KBM}) {
            wchar_t b[300];
            swprintf(b, 300, text(l, T_MODE_KEPT), text(l, m));
            int before = g_textsCut;
            check(!cut(drawToast(text(l, t), b, 1.3333f, s), before), "notification too long: ", name + L" / " + text(l, t) + L" / " + b);
            before = g_textsCut;
            check(!cut(drawToast(L"Preset", (std::wstring(text(l, T_LOADED)) + L" - " + text(l, m)).c_str(), 1.3333f, s), before), "notification too long: ", name + L" / " + text(l, T_LOADED));
        }
    }
    // Options > Language, down to each one, Enter
    g_settings.language = 0;
    SIZE s;
    DeleteObject(previewPage(5, 8, L"", 1.f, s));
    check(previewAct(A_OK) == 7, "Options > Language does not open the list");
    for (int k = 1; k <= kLanguageCount; k++) {
        previewAct(A_DOWN);
        check(previewAct(A_OK) == 7 && g_settings.language == k && language() == k - 1, "not chosen: ", kLanguages[k - 1].name);
        g_settings.language = 0;
        loadSettings();
        check(g_settings.language == k, "not remembered: ", kLanguages[k - 1].name);
    }
    check(previewAct(A_BACK) == 5 && previewAct(A_OK) == 7, "back does not return to the Language row");
    previewAct(A_DOWN);  // from the last one, round to Automatic
    previewAct(A_OK);
    check(g_settings.language == 0, "Automatic is not chosen");
    check(language() == languageOf(GetUserDefaultUILanguage()), "Automatic does not follow Windows");
    static const struct { WORD windows; const wchar_t* name; } windows[] = {
        {0x0409, L"English"}, {0x0809, L"English"}, {0x040C, L"Français"}, {0x0C0C, L"Français"}, {0x080A, L"Español"}, {0x0C07, L"Deutsch"},
        {0x0410, L"Italiano"}, {0x0416, L"Português"}, {0x0816, L"Português"}, {0x0813, L"Nederlands"}, {0x0415, L"Polski"}, {0x0419, L"Русский"},
        {0x0422, L"Українська"}, {0x041F, L"Türkçe"}, {0x0401, L"العربية"}, {0x0C01, L"العربية"}, {0x0439, L"हिन्दी"}, {0x041E, L"ไทย"},
        {0x042A, L"Tiếng Việt"}, {0x0421, L"Bahasa Indonesia"}, {0x0804, L"简体中文"}, {0x1004, L"简体中文"}, {0x0404, L"繁體中文"},
        {0x0C04, L"繁體中文"}, {0x0411, L"日本語"}, {0x0412, L"한국어"}, {0x040B, L"English"}};
    for (auto& w : windows) check(!wcscmp(kLanguages[languageOf(w.windows)].name, w.name), "Windows' own language not recognised: ", w.name);

    printf("Languages: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
