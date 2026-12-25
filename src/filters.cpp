// ForceInput - the input filters.
//
// Every program reads the keyboard, the mouse and the controller through a handful of Windows
// functions. ForceInput sits inside those functions, in the game's process only, and hands out
// "nothing happened" for the device that is switched off. The game, the launcher's own input code
// and every other mod read through the same functions, so none of them needs to be changed.
#include "state.h"
#include "pads.h"
#include "MinHook.h"
#include <hidsdi.h>
#include <xinput.h>

namespace fi {

// ---------------------------------------------------------------- originals

static decltype(&GetRawInputData) oGetRawInputData;
static decltype(&GetRawInputBuffer) oGetRawInputBuffer;
static decltype(&GetAsyncKeyState) oGetAsyncKeyState;
static decltype(&GetKeyState) oGetKeyState;
static decltype(&GetKeyboardState) oGetKeyboardState;
static decltype(&PeekMessageW) oPeekMessageW;
static decltype(&PeekMessageA) oPeekMessageA;
static decltype(&GetMessageW) oGetMessageW;
static decltype(&GetMessageA) oGetMessageA;
static decltype(&GetCursorPos) oGetCursorPos;
static decltype(&SetCursorPos) oSetCursorPos;
static decltype(&ShowCursor) oShowCursor;
static decltype(&GetCursorInfo) oGetCursorInfo;
static decltype(&ReadFile) oReadFile;
static decltype(&GetOverlappedResult) oGetOverlappedResult;
static decltype(&GetOverlappedResultEx) oGetOverlappedResultEx;

typedef DWORD(WINAPI* XInputGetState_t)(DWORD, XINPUT_STATE*);
typedef DWORD(WINAPI* XInputGetKeystroke_t)(DWORD, DWORD, PXINPUT_KEYSTROKE);

SHORT realKeyState(int vk) { return oGetAsyncKeyState ? oGetAsyncKeyState(vk) : GetAsyncKeyState(vk); }

// ---------------------------------------------------------------- keyboard and mouse: rules

// Keys held at the moment the keyboard is cut: their release still goes through once, so nothing
// stays pressed in the game. 0: not held, 1: held, otherwise the time its release was let through.
static std::atomic<DWORD> g_held[256];
static std::atomic<LONG> g_frozenX{0}, g_frozenY{0};
static std::atomic<bool> g_wasBlocked{false};

void applyBlockChange() {
    const bool now = blockKeyboardMouse();
    if (now == g_wasBlocked.exchange(now) || !now) return;
    for (int vk = 1; vk < 255; vk++) g_held[vk] = (realKeyState(vk) & 0x8000) ? 1 : 0;
    POINT p{};
    if (oGetCursorPos && oGetCursorPos(&p)) { g_frozenX = p.x; g_frozenY = p.y; }
}

static bool releaseGoesThrough(int vk) {
    if (vk <= 0 || vk > 255) return false;
    DWORD s = g_held[vk];
    if (s == 0) return false;
    const DWORD now = GetTickCount() | 2;  // never 0 or 1
    if (s == 1) { g_held[vk] = now; return true; }
    if ((LONG)(now - s) < 150) return true;  // the other readers of the same release
    g_held[vk] = 0;
    return false;
}

// Automatic mode, option: a mouse that merely moves does not take the game away from the controller.
static bool mouseGuarded() {
    return g_settings.mouseGuard && g_mode == MODE_AUTO && g_padUsed && (LONG)(GetTickCount() - g_padUsed) < 1500;  // signed: it may be 1 ms ahead
}

static bool isFunctionKey(int vk) { return vk >= VK_F1 && vk <= VK_F24; }

static bool keyIsCut(int vk) {
    if (vk == g_settings.menuKey) return true;  // ForceInput's own key
    if (!blockKeyboardMouse()) return false;
    if (isFunctionKey(vk) && g_settings.functionKeys && !g_menuOpen) return false;
    return true;
}

// ---------------------------------------------------------------- raw input

static void blank(RAWINPUT* r) {
    // Not a keyboard or mouse event any more; and for a reader that doesn't look at the type,
    // no movement, no button and no key either.
    const DWORD room = r->header.dwSize > sizeof(RAWINPUTHEADER) ? r->header.dwSize - (DWORD)sizeof(RAWINPUTHEADER) : 0;
    memset(&r->data, 0, room < sizeof(r->data) ? room : sizeof(r->data));
    r->header.dwType = RIM_TYPEHID;
}

static void filterRaw(RAWINPUT* r) {
    if (r->header.dwType == RIM_TYPEKEYBOARD) {
        const int vk = r->data.keyboard.VKey;
        if (!keyIsCut(vk)) return;
        if ((r->data.keyboard.Flags & RI_KEY_BREAK) && releaseGoesThrough(vk)) return;
        blank(r);
    } else if (r->header.dwType == RIM_TYPEMOUSE) {
        if (!blockKeyboardMouse()) {
            if (mouseGuarded() && !r->data.mouse.usButtonFlags) blank(r);
            return;
        }
        static const struct { USHORT flag; int vk; } ups[] = {
            {RI_MOUSE_LEFT_BUTTON_UP, VK_LBUTTON}, {RI_MOUSE_RIGHT_BUTTON_UP, VK_RBUTTON},
            {RI_MOUSE_MIDDLE_BUTTON_UP, VK_MBUTTON}, {RI_MOUSE_BUTTON_4_UP, VK_XBUTTON1},
            {RI_MOUSE_BUTTON_5_UP, VK_XBUTTON2}};
        USHORT keep = 0;
        for (auto& u : ups)
            if ((r->data.mouse.usButtonFlags & u.flag) && releaseGoesThrough(u.vk)) keep |= u.flag;
        if (!keep) { blank(r); return; }
        memset(&r->data.mouse, 0, sizeof(r->data.mouse));
        r->data.mouse.usButtonFlags = keep;
    }
}

static UINT WINAPI hGetRawInputData(HRAWINPUT h, UINT cmd, LPVOID data, PUINT size, UINT header) {
    const UINT n = oGetRawInputData(h, cmd, data, size, header);
    if (data && cmd == RID_INPUT && n != (UINT)-1 && n > sizeof(RAWINPUTHEADER)) filterRaw((RAWINPUT*)data);
    return n;
}

static UINT WINAPI hGetRawInputBuffer(PRAWINPUT data, PUINT size, UINT header) {
    const UINT n = oGetRawInputBuffer(data, size, header);
    if (data && n != (UINT)-1) {
        RAWINPUT* r = data;
        for (UINT i = 0; i < n; i++) {
            RAWINPUT* next = (RAWINPUT*)(((ULONG_PTR)r + r->header.dwSize + 7) & ~(ULONG_PTR)7);
            filterRaw(r);
            r = next;
        }
    }
    return n;
}

// ---------------------------------------------------------------- key state

static SHORT WINAPI hGetAsyncKeyState(int vk) { return keyIsCut(vk) ? 0 : oGetAsyncKeyState(vk); }
static SHORT WINAPI hGetKeyState(int vk) {
    const SHORT s = oGetKeyState(vk);
    return keyIsCut(vk) ? (SHORT)(s & 1) : s;  // keep the Caps Lock style toggle bit
}
static BOOL WINAPI hGetKeyboardState(PBYTE keys) {
    const BOOL ok = oGetKeyboardState(keys);
    if (ok && keys)
        for (int vk = 0; vk < 256; vk++)
            if (keyIsCut(vk)) keys[vk] &= 1;
    return ok;
}

// ---------------------------------------------------------------- cursor

static std::atomic<DWORD> g_cursorThread{0};
static std::atomic<bool> g_cursorHidden{false};
static std::atomic<int> g_cursorCount{0};  // what the game believes the show count is

// Runs on the game window's thread: Windows keeps the cursor's show count per thread.
static void pumpCursor() {
    const bool want = g_mode == MODE_PAD && g_settings.hideCursor && !padStandsIn();
    if (want == g_cursorHidden) return;
    const DWORD me = GetCurrentThreadId();
    if (want) {
        const HWND w = g_gameWindow;
        if (!w || GetWindowThreadProcessId(w, nullptr) != me) return;
        int n = oShowCursor(FALSE), calls = 1;
        while (n >= 0 && calls < 64) { n = oShowCursor(FALSE); calls++; }
        g_cursorCount = n + calls;
        g_cursorThread = me;
        g_cursorHidden = true;
    } else {
        if (me != g_cursorThread) return;
        g_cursorHidden = false;
        const int goal = g_cursorCount;
        int n = oShowCursor(TRUE);
        for (int i = 0; n != goal && i < 128; i++) n = oShowCursor(n < goal);
    }
}

static int WINAPI hShowCursor(BOOL show) {
    if (g_cursorHidden && GetCurrentThreadId() == g_cursorThread) return g_cursorCount += show ? 1 : -1;
    return oShowCursor(show);
}
static BOOL WINAPI hGetCursorInfo(PCURSORINFO info) {
    const BOOL ok = oGetCursorInfo(info);
    if (ok && info) {
        if (g_cursorHidden) info->flags = g_cursorCount >= 0 ? CURSOR_SHOWING : 0;
        if (blockKeyboardMouse()) info->ptScreenPos = {g_frozenX, g_frozenY};
    }
    return ok;
}
static BOOL WINAPI hGetCursorPos(LPPOINT p) {
    if (!p || !blockKeyboardMouse()) return oGetCursorPos(p);
    *p = {g_frozenX, g_frozenY};
    return TRUE;
}
static BOOL WINAPI hSetCursorPos(int x, int y) {
    // A host that recentres the cursor must read back the position it just set.
    if (blockKeyboardMouse()) { g_frozenX = x; g_frozenY = y; }
    return oSetCursorPos(x, y);
}

// ---------------------------------------------------------------- window messages

static void filterMessage(MSG* m) {
    const UINT id = m->message;
    bool cut = false;
    if (id >= WM_KEYFIRST && id <= WM_KEYLAST) {
        const int vk = (int)m->wParam;
        switch (id) {
            case WM_SYSKEYDOWN: case WM_SYSKEYUP:
                // Alt+F4, Alt+Enter, Alt+Tab always work.
                if (vk == VK_F4 || vk == VK_RETURN || vk == VK_TAB) return;
                [[fallthrough]];
            case WM_KEYDOWN: case WM_KEYUP:
                cut = keyIsCut(vk) && !((id == WM_KEYUP || id == WM_SYSKEYUP) && releaseGoesThrough(vk));
                break;
            default: cut = blockKeyboardMouse();  // characters
        }
    } else if (id >= WM_MOUSEFIRST && id <= WM_MOUSELAST && blockKeyboardMouse()) {
        int vk = 0;
        if (id == WM_LBUTTONUP) vk = VK_LBUTTON;
        else if (id == WM_RBUTTONUP) vk = VK_RBUTTON;
        else if (id == WM_MBUTTONUP) vk = VK_MBUTTON;
        else if (id == WM_XBUTTONUP) vk = HIWORD(m->wParam) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
        cut = !(vk && releaseGoesThrough(vk));
    }
    if (id == WM_MOUSEMOVE && mouseGuarded()) cut = true;
    if (cut) { m->message = WM_NULL; m->wParam = 0; m->lParam = 0; }
}

static BOOL WINAPI hPeekMessageW(LPMSG m, HWND w, UINT a, UINT b, UINT f) {
    pumpCursor();
    const BOOL r = oPeekMessageW(m, w, a, b, f);
    if (r && m) filterMessage(m);
    return r;
}
static BOOL WINAPI hPeekMessageA(LPMSG m, HWND w, UINT a, UINT b, UINT f) {
    pumpCursor();
    const BOOL r = oPeekMessageA(m, w, a, b, f);
    if (r && m) filterMessage(m);
    return r;
}
static BOOL WINAPI hGetMessageW(LPMSG m, HWND w, UINT a, UINT b) {
    pumpCursor();
    const BOOL r = oGetMessageW(m, w, a, b);
    if (r > 0 && m) filterMessage(m);
    return r;
}
static BOOL WINAPI hGetMessageA(LPMSG m, HWND w, UINT a, UINT b) {
    pumpCursor();
    const BOOL r = oGetMessageA(m, w, a, b);
    if (r > 0 && m) filterMessage(m);
    return r;
}

// ---------------------------------------------------------------- PlayStation pads (HID reports)

struct KnownHandle { HANDLE h; PadKind kind; DWORD tick; };
struct PendingRead { OVERLAPPED* ov; uint8_t* buffer; PadKind kind; };
static SRWLOCK g_hidLock = SRWLOCK_INIT;
static KnownHandle g_handles[32];
static PendingRead g_reads[32];
static unsigned g_nextHandle, g_nextRead;

// Which controller, if any, a handle is. Unplugging closes the handle and Windows hands the same
// value out again, so the answer is asked again regularly: soon when it was "not a controller".
static PadKind kindOfHandle(HANDLE h) {
    const DWORD now = GetTickCount();
    AcquireSRWLockShared(&g_hidLock);
    for (auto& k : g_handles)
        if (k.h == h && now - k.tick < (k.kind == PAD_NONE ? 250u : 3000u)) {
            const PadKind r = k.kind;
            ReleaseSRWLockShared(&g_hidLock);
            return r;
        }
    ReleaseSRWLockShared(&g_hidLock);

    PadKind kind = PAD_NONE;
    const DWORD type = GetFileType(h);
    if (type != FILE_TYPE_DISK && type != FILE_TYPE_PIPE) {
        HIDD_ATTRIBUTES a{};
        a.Size = sizeof(a);
        if (HidD_GetAttributes(h, &a)) kind = padKindFromIds(a.VendorID, a.ProductID);
    }
    AcquireSRWLockExclusive(&g_hidLock);
    KnownHandle* slot = nullptr;
    for (auto& k : g_handles)
        if (k.h == h) slot = &k;
    if (!slot) slot = &g_handles[g_nextHandle++ % ARRAYSIZE(g_handles)];
    const bool isNew = slot->h != h || slot->kind != kind;
    *slot = {h, kind, now};
    ReleaseSRWLockExclusive(&g_hidLock);
    if (isNew && kind != PAD_NONE) logLine("controller: %s", kind == PAD_DUALSENSE ? "DualSense" : "DualShock 4");
    return kind;
}

// Unplugged: forget the handle and let go of whatever was pressed. The host finds the controller
// again by itself; its new handle is recognised on the first read and the mode still applies.
static void controllerGone(HANDLE h) {
    bool known = false;
    AcquireSRWLockExclusive(&g_hidLock);
    for (auto& k : g_handles)
        if (k.h == h && k.kind != PAD_NONE) { k = {}; known = true; }
    ReleaseSRWLockExclusive(&g_hidLock);
    if (!known) return;
    g_padHid = 0;
    g_padHidSeen = 0;
    g_padSeen = 0;
    logLine("controller: disconnected");
}
static bool isGone(DWORD err) {
    return err == ERROR_DEVICE_NOT_CONNECTED || err == ERROR_GEN_FAILURE || err == ERROR_INVALID_HANDLE ||
           err == ERROR_DEVICE_REMOVED || err == ERROR_FILE_NOT_FOUND || err == ERROR_BAD_COMMAND;
}

static void rememberRead(OVERLAPPED* ov, void* buffer, PadKind kind) {
    AcquireSRWLockExclusive(&g_hidLock);
    PendingRead* slot = nullptr;
    for (auto& r : g_reads)
        if (r.ov == ov) { slot = &r; break; }
    if (!slot)
        for (auto& r : g_reads)
            if (!r.ov) { slot = &r; break; }
    if (!slot) slot = &g_reads[g_nextRead++ % ARRAYSIZE(g_reads)];
    *slot = {ov, (uint8_t*)buffer, kind};
    ReleaseSRWLockExclusive(&g_hidLock);
}

static bool takeRead(OVERLAPPED* ov, PendingRead& out) {
    bool found = false;
    AcquireSRWLockExclusive(&g_hidLock);
    for (auto& r : g_reads)
        if (r.ov == ov) { out = r; r = {}; found = true; break; }
    ReleaseSRWLockExclusive(&g_hidLock);
    return found;
}

static void noteActivity(const PadActivity& a) {
    g_stickLeft = a.left;
    g_stickRight = a.right;
    if (a.used) g_padUsed = GetTickCount() | 1;  // 0 means never
}

static void filterReport(PadKind kind, uint8_t* report, DWORD len) {
    if (!report || len < 10) return;
    g_padHid = readButtons(kind, report, len);
    g_padHidSeen = g_padSeen = GetTickCount();
    g_padName = kind == PAD_DUALSENSE ? L"DualSense" : L"DualShock 4";
    noteActivity(activityOf(kind, report, len));
    if (blockPad()) putAtRest(kind, report, len);
    else applyDeadZones(kind, report, len, g_settings.deadLeft, g_settings.deadRight);
}

static BOOL WINAPI hReadFile(HANDLE h, LPVOID buffer, DWORD want, LPDWORD got, LPOVERLAPPED ov) {
    // Controller reports are small, overlapped reads: everything else goes straight on.
    if (!ov || want < 10 || want > 1024 || !buffer) return oReadFile(h, buffer, want, got, ov);
    const PadKind kind = kindOfHandle(h);
    if (kind == PAD_NONE) return oReadFile(h, buffer, want, got, ov);
    rememberRead(ov, buffer, kind);
    const BOOL ok = oReadFile(h, buffer, want, got, ov);
    const DWORD err = GetLastError();
    PendingRead r;
    if (ok) {
        if (takeRead(ov, r)) filterReport(kind, r.buffer, got && *got ? *got : (DWORD)ov->InternalHigh);
    } else if (err != ERROR_IO_PENDING) {
        takeRead(ov, r);
        if (isGone(err)) controllerGone(h);
    }
    SetLastError(err);
    return ok;
}

static void finishRead(HANDLE h, BOOL ok, LPOVERLAPPED ov, LPDWORD got) {
    if (!ov) return;
    const DWORD err = GetLastError();
    if (!ok) {
        if (isGone(err)) controllerGone(h);
        SetLastError(err);
        return;
    }
    PendingRead r;
    if (takeRead(ov, r)) filterReport(r.kind, r.buffer, got ? *got : (DWORD)ov->InternalHigh);
    SetLastError(err);
}

static BOOL WINAPI hGetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD got, BOOL wait) {
    const BOOL ok = oGetOverlappedResult(h, ov, got, wait);
    finishRead(h, ok, ov, got);
    return ok;
}
static BOOL WINAPI hGetOverlappedResultEx(HANDLE h, LPOVERLAPPED ov, LPDWORD got, DWORD ms, BOOL alert) {
    const BOOL ok = oGetOverlappedResultEx(h, ov, got, ms, alert);
    finishRead(h, ok, ov, got);
    return ok;
}

// ---------------------------------------------------------------- Xbox pads (XInput)

static std::atomic<DWORD> g_packet[4];
static std::atomic<bool> g_xConnected[4];

static void filterXInput(DWORD user, XINPUT_STATE* s) {
    if (user < 4) {
        g_padXInput[user] = readButtons(s->Gamepad);
        if (!g_xConnected[user].exchange(true)) logLine("controller: XInput %lu", user + 1);
        // A pad that also reports over HID (or a DS4Windows copy of it) keeps its own name.
        if (g_padHidSeen == 0 || GetTickCount() - g_padHidSeen > 1500) g_padName = L"Xbox";
        g_padSeen = GetTickCount();
        noteActivity(activityOf(s->Gamepad));
    }
    if (blockPad()) {
        memset(&s->Gamepad, 0, sizeof(s->Gamepad));
        if (user < 4) s->dwPacketNumber = g_packet[user];  // nothing new
    } else if (user < 4) {
        g_packet[user] = s->dwPacketNumber;
        deadZone16(s->Gamepad.sThumbLX, s->Gamepad.sThumbLY, g_settings.deadLeft);
        deadZone16(s->Gamepad.sThumbRX, s->Gamepad.sThumbRY, g_settings.deadRight);
    }
}
static void xinputGone(DWORD user) {
    if (user >= 4 || !g_xConnected[user].exchange(false)) return;
    g_padXInput[user] = 0;
    logLine("controller: XInput %lu disconnected", user + 1);
    for (auto& c : g_xConnected) if (c) return;
    if (g_padHidSeen == 0 || GetTickCount() - g_padHidSeen > 1500) g_padSeen = 0;
}

template <int N>
struct XInputHook {
    static XInputGetState_t original;
    static DWORD WINAPI hook(DWORD user, XINPUT_STATE* s) {
        const DWORD r = original(user, s);
        if (r == ERROR_SUCCESS && s) filterXInput(user, s);
        else if (r == ERROR_DEVICE_NOT_CONNECTED) xinputGone(user);
        return r;
    }
};
template <int N> XInputGetState_t XInputHook<N>::original;

static XInputGetKeystroke_t oXInputGetKeystroke;
static DWORD WINAPI hXInputGetKeystroke(DWORD user, DWORD reserved, PXINPUT_KEYSTROKE k) {
    const DWORD r = oXInputGetKeystroke(user, reserved, k);
    if (r == ERROR_SUCCESS && blockPad()) { if (k) memset(k, 0, sizeof(*k)); return ERROR_EMPTY; }
    return r;
}

// ---------------------------------------------------------------- SDL3 (optional runtime)

typedef SHORT(__cdecl* SdlAxis_t)(void*, int);
typedef bool(__cdecl* SdlButton_t)(void*, int);
typedef bool(__cdecl* SdlConnected_t)(void*);
typedef const char*(__cdecl* SdlName_t)(void*);
static SdlAxis_t oSdlGamepadAxis, oSdlJoystickAxis;
static SdlButton_t oSdlGamepadButton, oSdlJoystickButton;
static SdlConnected_t oSdlConnected;
static SdlName_t pSdlName;
static std::atomic<void*> g_sdlPad{nullptr};

static void sdlSeen(void* pad) {
    if (!pad) return;
    if (g_padHidSeen == 0 || GetTickCount() - g_padHidSeen > 1500) {
        static wchar_t name[48] = L"SDL";
        if (g_sdlPad.exchange(pad) != pad) {
            const char* n = pSdlName ? pSdlName(pad) : nullptr;
            if (!n || !MultiByteToWideChar(CP_UTF8, 0, n, -1, name, 48)) lstrcpynW(name, L"SDL", 48);
            logLine("controller: %s (SDL)", n ? n : "unknown");
        }
        g_padName = name;
    }
    g_padSeen = GetTickCount();
}
static void sdlBit(uint32_t bit, bool on) { on ? g_padSdl.fetch_or(bit) : g_padSdl.fetch_and(~bit); }

static SHORT __cdecl hSdlGamepadAxis(void* p, int i) {
    SHORT v = oSdlGamepadAxis(p, i);
    if (!p) return v;
    sdlSeen(p);
    if (i >= 0 && i < 4) {
        SHORT x = i & 1 ? oSdlGamepadAxis(p, i - 1) : v, y = i & 1 ? v : oSdlGamepadAxis(p, i + 1);
        const int pushed = stickPercent(x / 32767.0, y / 32767.0);
        (i < 2 ? g_stickLeft : g_stickRight) = pushed;
        if (pushed > 25) g_padUsed = GetTickCount() | 1;
        if (!blockPad()) {
            deadZone16(x, y, i < 2 ? g_settings.deadLeft : g_settings.deadRight);
            v = i & 1 ? y : x;
        }
    } else if (v > 4000) g_padUsed = GetTickCount() | 1;
    return blockPad() ? 0 : v;
}
static bool __cdecl hSdlGamepadButton(void* p, int i) {
    const bool v = oSdlGamepadButton(p, i);
    if (!p) return v;
    sdlSeen(p);
    if (v) g_padUsed = GetTickCount() | 1;
    switch (i) {  // SDL_GamepadButton
        case 0: sdlBit(PB_ACCEPT, v); break;
        case 1: sdlBit(PB_BACK, v); break;
        case 7: sdlBit(PB_L3, v); break;
        case 8: sdlBit(PB_R3, v); break;
        case 11: sdlBit(PB_UP, v); break;
        case 12: sdlBit(PB_DOWN, v); break;
        case 13: sdlBit(PB_LEFT, v); break;
        case 14: sdlBit(PB_RIGHT, v); break;
    }
    return !blockPad() && v;
}
static bool __cdecl hSdlConnected(void* p) {
    const bool v = oSdlConnected(p);
    if (!v && p && g_sdlPad == p) {
        g_sdlPad = nullptr;
        g_padSdl = 0;
        g_padSeen = 0;  // another controller, if any, sets it again within milliseconds
        logLine("controller: disconnected (SDL)");
    }
    return v;
}
static SHORT __cdecl hSdlJoystickAxis(void* p, int i) { const SHORT v = oSdlJoystickAxis(p, i); return blockPad() ? 0 : v; }
static bool __cdecl hSdlJoystickButton(void* p, int i) { const bool v = oSdlJoystickButton(p, i); return !blockPad() && v; }

// ---------------------------------------------------------------- detection

const wchar_t* padSeenByWindows() {
    RAWINPUTDEVICELIST list[256];
    UINT n = ARRAYSIZE(list);
    n = GetRawInputDeviceList(list, &n, sizeof(list[0]));
    if (n == (UINT)-1) return nullptr;
    for (UINT i = 0; i < n; i++) {
        if (list[i].dwType != RIM_TYPEHID) continue;
        RID_DEVICE_INFO d{};
        d.cbSize = sizeof(d);
        UINT size = sizeof(d);
        if ((int)GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICEINFO, &d, &size) <= 0) continue;
        if (d.hid.usUsagePage != 1 || (d.hid.usUsage != 4 && d.hid.usUsage != 5)) continue;  // joystick, gamepad
        switch (padKindFromIds((uint16_t)d.hid.dwVendorId, (uint16_t)d.hid.dwProductId)) {
            case PAD_DUALSENSE: return L"DualSense";
            case PAD_DUALSHOCK4: return L"DualShock 4";
            default: return d.hid.dwVendorId == 0x045E ? L"Xbox" : L"USB / Bluetooth";
        }
    }
    return nullptr;
}

static BOOL CALLBACK announceDevices(HWND w, LPARAM) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == GetCurrentProcessId()) PostMessageW(w, WM_DEVICECHANGE, 0x0007 /* DBT_DEVNODES_CHANGED */, 0);
    return TRUE;
}

// Start over: forget every controller, free one that hangs, and tell the game that devices changed.
void redetectPads() {
    HANDLE stuck[ARRAYSIZE(g_handles)];
    int n = 0;
    const bool silent = !g_padHidSeen || GetTickCount() - g_padHidSeen > 1000;
    AcquireSRWLockExclusive(&g_hidLock);
    for (auto& k : g_handles) {
        if (k.kind != PAD_NONE && silent) stuck[n++] = k.h;
        k = {};
    }
    ReleaseSRWLockExclusive(&g_hidLock);
    for (int i = 0; i < n; i++) {
        // The handle may have become something else since: only a controller gets its read cancelled.
        HIDD_ATTRIBUTES a{};
        a.Size = sizeof(a);
        const DWORD type = GetFileType(stuck[i]);
        if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE || !HidD_GetAttributes(stuck[i], &a)) continue;
        if (padKindFromIds(a.VendorID, a.ProductID) != PAD_NONE) CancelIoEx(stuck[i], nullptr);
    }
    for (auto& c : g_xConnected) c = false;
    for (auto& b : g_padXInput) b = 0;
    g_sdlPad = nullptr;
    g_padSdl = 0; g_padHid = 0; g_padHidSeen = 0; g_padSeen = 0;
    EnumWindows(announceDevices, 0);
    logLine("controller: detection started over%s", n ? " (one was not answering)" : "");
}
// ---------------------------------------------------------------- install

static bool hookAt(void* target, void* detour, void** original, const char* name) {
    if (!target) return false;
    MH_STATUS s = MH_CreateHook(target, detour, original);
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK) logLine("filter %s: %s", name, MH_StatusToString(s));
    return s == MH_OK;
}

#define HOOK(module, name) \
    hookAt((void*)GetProcAddress(module, #name), (void*)h##name, (void**)&o##name, #name)

bool installFilters() {
    if (MH_Initialize() != MH_OK) { logLine("MinHook could not start"); return false; }
    const HMODULE user = GetModuleHandleW(L"user32.dll");
    const HMODULE base = GetModuleHandleW(L"kernelbase.dll");
    if (!user || !base) return false;

    int keyboard = 0, pad = 0;
    keyboard += HOOK(user, GetAsyncKeyState);
    keyboard += HOOK(user, GetKeyState);
    keyboard += HOOK(user, GetKeyboardState);
    keyboard += HOOK(user, GetCursorPos);
    keyboard += HOOK(user, SetCursorPos);
    keyboard += HOOK(user, ShowCursor);
    keyboard += HOOK(user, GetCursorInfo);
    keyboard += HOOK(user, GetRawInputData);
    keyboard += HOOK(user, GetRawInputBuffer);
    keyboard += HOOK(user, PeekMessageW);
    keyboard += HOOK(user, PeekMessageA);
    keyboard += HOOK(user, GetMessageW);
    keyboard += HOOK(user, GetMessageA);

    pad += HOOK(base, GetOverlappedResult);
    pad += HOOK(base, GetOverlappedResultEx);
    pad += HOOK(base, ReadFile);

    // The real XInput libraries, by full path: a mod loader's proxy of the same name ends up here.
    wchar_t dir[MAX_PATH];
    const UINT n = GetSystemDirectoryW(dir, MAX_PATH);
    auto load = [&](const wchar_t* file) -> HMODULE {
        wchar_t path[MAX_PATH + 32];
        lstrcpynW(path, dir, (int)n + 1);
        lstrcatW(path, file);
        return LoadLibraryW(path);
    };
    if (HMODULE x = load(L"\\xinput1_4.dll")) {
        pad += hookAt((void*)GetProcAddress(x, "XInputGetState"), (void*)XInputHook<0>::hook, (void**)&XInputHook<0>::original, "XInputGetState (1.4)");
        pad += hookAt((void*)GetProcAddress(x, (LPCSTR)100), (void*)XInputHook<1>::hook, (void**)&XInputHook<1>::original, "XInputGetStateEx (1.4)");
        pad += HOOK(x, XInputGetKeystroke);
    }
    if (HMODULE x = load(L"\\xinput9_1_0.dll"))
        pad += hookAt((void*)GetProcAddress(x, "XInputGetState"), (void*)XInputHook<2>::hook, (void**)&XInputHook<2>::original, "XInputGetState (9.1.0)");

    logLine("filters: keyboard and mouse %d/13, controller %d/7", keyboard, pad);
    return keyboard == 13 && pad >= 3;
}

void installLateFilters() {
    static bool sdl = false;
    if (!sdl) {
        if (HMODULE m = GetModuleHandleW(L"SDL3.dll")) {
            sdl = true;
            int k = 0;
            k += hookAt((void*)GetProcAddress(m, "SDL_GetGamepadAxis"), (void*)hSdlGamepadAxis, (void**)&oSdlGamepadAxis, "SDL_GetGamepadAxis");
            k += hookAt((void*)GetProcAddress(m, "SDL_GetGamepadButton"), (void*)hSdlGamepadButton, (void**)&oSdlGamepadButton, "SDL_GetGamepadButton");
            k += hookAt((void*)GetProcAddress(m, "SDL_GetJoystickAxis"), (void*)hSdlJoystickAxis, (void**)&oSdlJoystickAxis, "SDL_GetJoystickAxis");
            k += hookAt((void*)GetProcAddress(m, "SDL_GetJoystickButton"), (void*)hSdlJoystickButton, (void**)&oSdlJoystickButton, "SDL_GetJoystickButton");
            k += hookAt((void*)GetProcAddress(m, "SDL_GamepadConnected"), (void*)hSdlConnected, (void**)&oSdlConnected, "SDL_GamepadConnected");
            pSdlName = (SdlName_t)GetProcAddress(m, "SDL_GetGamepadName");
            logLine("filters: SDL3 %d/5", k);
        }
    }
}

}  // namespace fi
