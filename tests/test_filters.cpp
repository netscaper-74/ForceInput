// Loads the real ForceInput.asi and checks what a program reading input still receives.
//
//   test_filters.exe <ForceInput.asi> [--pad]     --pad also needs a PlayStation controller on USB
//   test_filters.exe <ForceInput.asi> --xbox [proxy.dll]  with a simulated Xbox controller
//   test_filters.exe <ForceInput.asi> --menu <folder>     drives the menu in a window for half a minute
//
// Keys and movements are injected (F24 and a one-pixel nudge), and told apart from real ones.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <hidsdi.h>
#include <setupapi.h>
#include <xinput.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <initializer_list>
#include "../src/pads.h"
#include "MinHook.h"

static int g_fail = 0, g_pass = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    ok ? g_pass++ : g_fail++;
}

typedef void (*SetMode_t)(int);
typedef int (*GetMode_t)();
static SetMode_t setMode;
static GetMode_t getMode;

struct Seen { int rawKey, rawMouse, rawMoved, msgKey, msgMouse; };
static Seen g_seen;
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_INPUT) {
        alignas(8) BYTE data[256] = {};
        UINT n = sizeof(data);
        if (GetRawInputData((HRAWINPUT)b, RID_INPUT, data, &n, sizeof(RAWINPUTHEADER)) != (UINT)-1) {
            RAWINPUT* r = (RAWINPUT*)data;
            if (!r->header.hDevice) {  // injected by this test
                if (r->header.dwType == RIM_TYPEKEYBOARD && r->data.keyboard.VKey) g_seen.rawKey++;
                if (r->header.dwType == RIM_TYPEMOUSE) g_seen.rawMouse++;
                if (r->data.mouse.lLastX || r->data.mouse.lLastY) g_seen.rawMoved++;
            }
        }
    }
    return DefWindowProcW(w, m, a, b);
}
static void pump(int ms) {
    const DWORD end = GetTickCount() + ms;
    while ((LONG)(end - GetTickCount()) > 0) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST) g_seen.msgKey++;
            if (m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST) g_seen.msgMouse++;
            DispatchMessageW(&m);
        }
        Sleep(2);
    }
}

static Seen act(HWND w, int vk) {
    pump(60);
    g_seen = {};
    INPUT in[4]{};
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = (WORD)vk;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    in[2].type = in[3].type = INPUT_MOUSE;
    in[2].mi.dx = 1; in[3].mi.dx = -1;
    in[2].mi.dwFlags = in[3].mi.dwFlags = MOUSEEVENTF_MOVE;
    for (int i = 0; i < 3; i++) SendInput(4, in, sizeof(INPUT));
    PostMessageW(w, WM_KEYDOWN, 'W', 0);
    PostMessageW(w, WM_LBUTTONDOWN, MK_LBUTTON, 0);
    pump(150);
    return g_seen;
}

// ---------------------------------------------------------------- controller

static wchar_t g_padPath[512];
static HANDLE openAgain() {
    return CreateFileW(g_padPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
}
static HANDLE openPad(fi::PadKind& kind, USHORT& size) {
    GUID guid;
    HidD_GetHidGuid(&guid);
    HDEVINFO set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    SP_DEVICE_INTERFACE_DATA d{};
    d.cbSize = sizeof(d);
    HANDLE found = INVALID_HANDLE_VALUE;
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &d) && found == INVALID_HANDLE_VALUE; i++) {
        alignas(8) BYTE buf[1024];
        auto* detail = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)buf;
        detail->cbSize = sizeof(*detail);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &d, detail, sizeof(buf), nullptr, nullptr)) continue;
        HANDLE h = CreateFileW(detail->DevicePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        HIDD_ATTRIBUTES a{};
        a.Size = sizeof(a);
        PHIDP_PREPARSED_DATA pp;
        HIDP_CAPS caps{};
        if (HidD_GetAttributes(h, &a) && (kind = fi::padKindFromIds(a.VendorID, a.ProductID)) != fi::PAD_NONE && HidD_GetPreparsedData(h, &pp)) {
            HidP_GetCaps(pp, &caps);
            HidD_FreePreparsedData(pp);
            if (caps.InputReportByteLength >= 64) { size = caps.InputReportByteLength; found = h; lstrcpynW(g_padPath, detail->DevicePath, 512); continue; }
        }
        CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(set);
    return found;
}

struct PadStats { int reports, atRest, motionChanges; };
static PadStats readPad(HANDLE h, fi::PadKind kind, USHORT size, int count) {
    PadStats s{};
    static uint8_t buf[1024];
    uint8_t lastMotion[12] = {};
    OVERLAPPED ov{};
    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    for (int i = 0; i < count; i++) {
        ResetEvent(ov.hEvent);
        DWORD got = 0;
        if (!ReadFile(h, buf, size, nullptr, &ov) && GetLastError() != ERROR_IO_PENDING) break;
        if (WaitForSingleObject(ov.hEvent, 500) != WAIT_OBJECT_0) { CancelIoEx(h, &ov); GetOverlappedResult(h, &ov, &got, TRUE); break; }
        if (!GetOverlappedResult(h, &ov, &got, FALSE)) break;
        s.reports++;
        uint8_t rest[1024];
        memcpy(rest, buf, got);
        fi::putAtRest(kind, rest, got);
        if (!memcmp(rest, buf, got)) s.atRest++;
        const fi::ReportLayout l = fi::layoutOf(kind, buf, got);
        if (l.base >= 0) {
            const uint8_t* motion = buf + l.base + (kind == fi::PAD_DUALSENSE ? 15 : 12);
            if (memcmp(motion, lastMotion, 12)) s.motionChanges++;
            memcpy(lastMotion, motion, 12);
        }
    }
    CloseHandle(ov.hEvent);
    return s;
}

static void testReports() {
    printf("PlayStation reports (made up)\n");
    uint8_t r[78] = {1, 0x10, 0xF0, 0x80, 0x80, 200, 0, 7, 0x20 | 2, 0x41, 0x06};
    r[33] = 0x11; r[37] = 0x12; r[53] = 0x25;
    const uint32_t b = fi::readButtons(fi::PAD_DUALSENSE, r, 64);
    check((b & fi::PB_LEFT) && (b & fi::PB_DOWN) && (b & fi::PB_RIGHT) && (b & fi::PB_ACCEPT) && (b & fi::PB_L3) && (b & fi::PB_MENU), "DualSense USB: buttons read");
    fi::putAtRest(fi::PAD_DUALSENSE, r, 64);
    check(fi::readButtons(fi::PAD_DUALSENSE, r, 64) == 0 && r[1] == 0x80 && r[5] == 0 && r[8] == 8, "DualSense USB: put at rest");
    check(r[7] == 7 && r[53] == 0x25 && (r[33] & 0x80), "DualSense USB: counter and battery kept, touch lifted");
    // CRC-32 check value from the standard, then the seal on a Bluetooth report
    check(fi::crc32(0, (const uint8_t*)"123456789", 9) == 0xCBF43926u, "Bluetooth: checksum is standard CRC-32");
    uint8_t t[78] = {0x31, 1, 0xFF, 0xFF};
    fi::putAtRest(fi::PAD_DUALSENSE, t, 78);
    uint8_t whole[75] = {0xA1};
    memcpy(whole + 1, t, 74);
    uint32_t crc; memcpy(&crc, t + 74, 4);
    check(t[2] == 0x80 && t[9] == 8 && crc == fi::crc32(0, whole, 75), "DualSense Bluetooth: at rest and sealed");
    uint8_t d[64] = {1, 0, 0, 0, 0, 0x28, 0xFF, 0xFF, 255, 255};
    fi::putAtRest(fi::PAD_DUALSHOCK4, d, 64);
    check(d[1] == 0x80 && d[5] == 8 && d[6] == 0 && d[7] == 0xFC && d[8] == 0 && d[9] == 0, "DualShock 4 USB: put at rest, counter kept");
    check(fi::padKindFromIds(0x046D, 0xC216) == fi::PAD_NONE, "other devices are left alone");
}

// ---------------------------------------------------------------- made-up Xbox controller
// Sits below ForceInput, inside the real xinput1_4.dll: ForceInput meets it like a real one.

static std::atomic<bool> g_fakeOn{false};
static XINPUT_GAMEPAD g_fake{};
static SRWLOCK g_fakeLock = SRWLOCK_INIT;
static XINPUT_STATE g_got{};      // what the program receives
static std::atomic<DWORD> g_gotResult{0};
typedef DWORD(WINAPI* GetState_t)(DWORD, XINPUT_STATE*);

static DWORD WINAPI fakeGetState(DWORD user, XINPUT_STATE* s) {
    if (user != 0 || !g_fakeOn) return ERROR_DEVICE_NOT_CONNECTED;
    static DWORD packet;
    AcquireSRWLockShared(&g_fakeLock);
    s->Gamepad = g_fake;
    ReleaseSRWLockShared(&g_fakeLock);
    s->dwPacketNumber = ++packet;
    return ERROR_SUCCESS;
}
static void fakePad(WORD buttons, SHORT lx = 0, SHORT ly = 0, BYTE rt = 0) {
    AcquireSRWLockExclusive(&g_fakeLock);
    g_fake = {buttons, 0, rt, lx, ly, 0, 0};
    ReleaseSRWLockExclusive(&g_fakeLock);
}
static GetState_t g_poll = XInputGetState;
static DWORD WINAPI poller(void*) {  // like a launcher: all the time
    for (;; Sleep(4)) {
        XINPUT_STATE s{};
        const DWORD r = g_poll(0, &s);
        AcquireSRWLockExclusive(&g_fakeLock);
        g_got = s;
        ReleaseSRWLockExclusive(&g_fakeLock);
        g_gotResult = r;
    }
}
static XINPUT_GAMEPAD got() { AcquireSRWLockShared(&g_fakeLock); XINPUT_GAMEPAD g = g_got.Gamepad; ReleaseSRWLockShared(&g_fakeLock); return g; }
static bool installFake() {
    void* original;
    if (MH_Initialize() != MH_OK) return false;
    HMODULE x = LoadLibraryW(L"C:\\Windows\\System32\\xinput1_4.dll");
    for (void* t : {(void*)GetProcAddress(x, "XInputGetState"), (void*)GetProcAddress(x, (LPCSTR)100)})
        if (MH_CreateHook(t, (void*)fakeGetState, &original) != MH_OK || MH_EnableHook(t) != MH_OK) return false;
    CloseHandle(CreateThread(nullptr, 0, poller, nullptr, 0, nullptr));
    return true;
}
static bool load(const wchar_t* asi) {
    HMODULE m = LoadLibraryW(asi);
    if (!m) { printf("cannot load the plugin: %lu\n", GetLastError()); return false; }
    setMode = (SetMode_t)GetProcAddress(m, "ForceInput_SetMode");
    getMode = (GetMode_t)GetProcAddress(m, "ForceInput_GetMode");
    return true;
}

// Expects DeadZoneLeft=20, MouseGuard=1 and IfUnplugged=1 in the settings.
static int testXbox(const wchar_t* asi, const wchar_t* proxy) {
    WNDCLASSW c{};
    c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"ForceInputTest";
    RegisterClassW(&c);
    HWND w = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
    RAWINPUTDEVICE rid[2] = {{1, 6, RIDEV_INPUTSINK, w}, {1, 2, RIDEV_INPUTSINK, w}};
    RegisterRawInputDevices(rid, 2, sizeof(rid[0]));
    printf("Xbox controller (simulated)\n");
    if (!installFake()) { check(false, "simulated controller in place"); return 1; }
    HMODULE sdl = LoadLibraryW(L"SDL3.dll");  // the launcher's copy, when it is beside the test
    if (!load(asi)) return 1;
    g_fakeOn = true;
    fakePad(XINPUT_GAMEPAD_X, 30000, 0, 200);
    pump(1500);

    setMode(1); pump(60);
    XINPUT_GAMEPAD g = got();
    check(g.wButtons == XINPUT_GAMEPAD_X && g.bRightTrigger == 200 && g.sThumbLX > 28000, "controller mode: its state arrives");
    Seen s = act(w, VK_NONAME);
    check(!s.rawKey && !s.rawMouse && !s.msgKey, "controller mode: keyboard and mouse cut");
    fakePad(0, 5000, -3000); pump(40); g = got();
    check(!g.sThumbLX && !g.sThumbLY, "dead zone 20 %: a drifting stick reads centred");
    fakePad(0, 32767, 0); pump(40); g = got();
    check(g.sThumbLX == 32767, "dead zone 20 %: pushed to the end is still the end");

    setMode(2); pump(60);
    fakePad(XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_START, 32767, 32767, 255); pump(60);
    g = got();
    XINPUT_GAMEPAD zero{};
    check(g_gotResult == ERROR_SUCCESS && !memcmp(&g, &zero, sizeof(g)), "keyboard mode: connected, but completely at rest");
    s = act(w, VK_NONAME);
    check(s.rawKey >= 6 && s.rawMouse >= 6, "keyboard mode: keyboard and mouse arrive");

    setMode(1); fakePad(0); pump(60);
    g_fakeOn = false; pump(200);
    s = act(w, VK_NONAME);
    check(s.rawKey >= 6 && s.rawMouse >= 6, "unplugged, option on: the keyboard stands in");
    check(getMode() == 1, "unplugged: the mode is kept");
    g_fakeOn = true; fakePad(XINPUT_GAMEPAD_B); pump(200);
    s = act(w, VK_NONAME);
    check(got().wButtons == XINPUT_GAMEPAD_B && !s.rawKey && !s.rawMouse, "plugged back in: controller only again, nothing restarted");

    setMode(0); fakePad(0, 20000, 0); pump(60);
    s = act(w, VK_NONAME);
    check(s.rawMoved == 0 && s.rawKey >= 6, "automatic, mouse guard: moving the mouse is ignored while the stick is pushed");
    fakePad(0); pump(1700);
    s = act(w, VK_NONAME);
    check(s.rawMoved >= 6, "automatic, mouse guard: the mouse is back once the controller rests");

    if (proxy) {
        // A mod loader's own xinput1_4.dll in front of the real one
        SetEnvironmentVariableW(L"VISE_DISABLE_BOOTSTRAP", L"1");
        SetEnvironmentVariableW(L"VISE_XINPUT_NO_BOOTSTRAP", L"1");
        HMODULE p = LoadLibraryW(proxy);
        GetState_t f = p ? (GetState_t)GetProcAddress(p, "XInputGetState") : nullptr;
        check(f && (void*)f != (void*)GetProcAddress(GetModuleHandleW(L"C:\\Windows\\System32\\xinput1_4.dll"), "XInputGetState"), "VISE's xinput1_4.dll loaded");
        if (f) {
            g_poll = f;
            fakePad(XINPUT_GAMEPAD_Y); setMode(1); pump(120);
            check(got().wButtons == XINPUT_GAMEPAD_Y, "through VISE, controller mode: arrives");
            setMode(2); pump(120);
            check(g_gotResult == ERROR_SUCCESS && !got().wButtons, "through VISE, keyboard mode: at rest");
        }
    }
    if (sdl) {
        typedef SHORT(__cdecl * Axis_t)(void*, int);
        Axis_t axis = (Axis_t)GetProcAddress(sdl, "SDL_GetGamepadAxis");
        check(axis && axis(nullptr, 0) == 0, "SDL3 still answers with the filters in it");
    }
    setMode(0);
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    fflush(stdout);
    ExitProcess(g_fail ? 1 : 0);
}

// ---------------------------------------------------------------- menu

static HWND g_front;
static bool tap(BYTE vk) {
    if (GetForegroundWindow() != g_front) { printf("  [--] another window came in front\n"); return false; }  // never type into another window
    keybd_event(vk, 0, 0, 0); pump(60);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0); pump(90);
    return true;
}
static void taps(BYTE vk, int n) { while (n--) tap(vk); }
static void push(WORD button, int n = 1) { while (n--) { fakePad(button); pump(70); fakePad(0); pump(90); } }
static bool saveScreen(const RECT& r, const wchar_t* path) {
    const int w = r.right - r.left, h = r.bottom - r.top;
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, h, 1, 24, BI_RGB, 0, 0, 0, 0, 0};
    void* bits;
    HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, b);
    BitBlt(dc, 0, 0, w, h, screen, r.left, r.top, SRCCOPY | CAPTUREBLT);
    GdiFlush();
    const DWORD size = ((w * 3 + 3) & ~3) * h;
    BITMAPFILEHEADER fh{0x4D42, 54 + size, 0, 0, 54};
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD n;
    WriteFile(f, &fh, 14, &n, nullptr); WriteFile(f, &bi.bmiHeader, 40, &n, nullptr); WriteFile(f, bits, size, &n, nullptr);
    CloseHandle(f);
    SelectObject(dc, old); DeleteObject(b); DeleteDC(dc); ReleaseDC(nullptr, screen);
    return true;
}

// folder: an empty one, for the presets this test writes
static int testMenu(const wchar_t* asi, const wchar_t* folder) {
    wchar_t p[MAX_PATH], q[MAX_PATH];
    swprintf(p, MAX_PATH, L"%ls\\presets", folder); SetEnvironmentVariableW(L"FORCEINPUT_PRESETS", p);
    swprintf(q, MAX_PATH, L"%ls\\desktop", folder); CreateDirectoryW(q, nullptr); SetEnvironmentVariableW(L"FORCEINPUT_EXPORT", q);
    auto has = [&](const wchar_t* dir, const wchar_t* name) {
        wchar_t f[MAX_PATH];
        swprintf(f, MAX_PATH, L"%ls\\%ls\\%ls.forceinput", folder, dir, name);
        return GetFileAttributesW(f) != INVALID_FILE_ATTRIBUTES;
    };
    WNDCLASSW c{};
    c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"ForceInputMenuTest";
    c.hbrBackground = CreateSolidBrush(RGB(70, 110, 140)); c.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&c);
    if (!installFake()) return 1;
    SetProcessDPIAware();
    const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    g_front = CreateWindowExW(WS_EX_TOPMOST, c.lpszClassName, L"ForceInput menu test", WS_POPUP | WS_VISIBLE, (sw - 1280) / 2, (sh - 960) / 2, 1280, 960, nullptr, nullptr, c.hInstance, nullptr);
    SetForegroundWindow(g_front);
    if (!load(asi)) return 1;
    pump(1200);
    setMode(0);
    if (GetForegroundWindow() != g_front) { printf("window not in front: menu test skipped\n"); return 3; }
    printf("Menu, with the keyboard\n");
    tap(VK_F3); pump(250);
    g_seen = {};
    tap(VK_DOWN);
    check(g_seen.msgKey == 0, "while it is open, the arrows do not reach the game");
    check(getMode() == 0, "moving does not change the mode");
    tap(VK_RETURN); pump(400);
    check(getMode() == 1, "Enter applies: controller only");
    tap(VK_F3); tap(VK_F3);
    check(getMode() == 2, "in controller mode the menu still opens; the key again: keyboard and mouse only");
    tap(VK_F3);
    check(getMode() == 0, "the key again: automatic");

    taps(VK_DOWN, 3); tap(VK_RETURN);  // Presets
    tap(VK_RETURN);                    // Save current settings
    g_seen = {};
    for (char k : {'M', 'O', 'N', ' ', 'T', 'E', 'S', 'T'}) tap((BYTE)k);
    check(g_seen.msgKey == 0, "typing a name does not reach the game");
    tap(VK_RETURN);
    check(has(L"presets", L"mon test"), "preset named and saved: \"mon test\"");
    pump(200);
    RECT r; GetWindowRect(g_front, &r);
    swprintf(q, MAX_PATH, L"%ls\\live.bmp", folder); saveScreen(r, q);
    taps(VK_DOWN, 4); tap(VK_RETURN);
    check(has(L"desktop", L"mon test"), "exported");
    taps(VK_UP, 2); tap(VK_RETURN); tap('2'); tap(VK_BACK); tap(VK_BACK); tap('S'); tap(VK_RETURN);
    check(has(L"presets", L"mon tess") && !has(L"presets", L"mon test"), "renamed: \"mon tess\"");
    taps(VK_DOWN, 5); tap(VK_RETURN);
    check(has(L"presets", L"mon tess"), "delete asks first");
    tap(VK_RETURN);
    check(!has(L"presets", L"mon tess"), "deleted after the second Enter");
    tap(VK_ESCAPE); tap(VK_ESCAPE); pump(400);
    g_seen = {};
    tap(VK_RIGHT);
    check(g_seen.msgKey >= 1, "closed: the keyboard reaches the game again");

    printf("Menu, with an Xbox controller (simulated)\n");
    g_fakeOn = true; pump(300);
    fakePad(XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_THUMB); pump(1000);
    fakePad(0); pump(150);
    push(XINPUT_GAMEPAD_DPAD_DOWN);
    fakePad(XINPUT_GAMEPAD_A); pump(40);
    check(!got().wButtons, "L3 + R3 opens it; its presses do not reach the game");
    pump(40); fakePad(0); pump(500);
    check(getMode() == 1, "A applies: controller only");
    fakePad(XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_THUMB); pump(1000); fakePad(0); pump(150);
    push(XINPUT_GAMEPAD_DPAD_DOWN, 2); push(XINPUT_GAMEPAD_A);  // from "Controller only" to Presets
    push(XINPUT_GAMEPAD_A);
    push(XINPUT_GAMEPAD_DPAD_RIGHT); push(XINPUT_GAMEPAD_DPAD_UP);
    push(XINPUT_GAMEPAD_A);
    check(has(L"presets", L"PresetB"), "preset named letter by letter: \"PresetB\"");
    push(XINPUT_GAMEPAD_B, 3); pump(400);
    setMode(0); pump(300);
    fakePad(XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_THUMB); pump(1000); fakePad(0); pump(150);
    push(XINPUT_GAMEPAD_DPAD_DOWN, 3); push(XINPUT_GAMEPAD_A); push(XINPUT_GAMEPAD_DPAD_DOWN, 2); push(XINPUT_GAMEPAD_A, 2); pump(500);
    check(getMode() == 1, "loading that preset puts its mode back");
    fakePad(XINPUT_GAMEPAD_X); pump(300);
    check(got().wButtons == XINPUT_GAMEPAD_X, "closed: the controller reaches the game again");
    fakePad(0);

    setMode(0); pump(80);
    const int before = ShowCursor(TRUE); ShowCursor(FALSE);
    setMode(1); pump(80);
    const int during = ShowCursor(TRUE); ShowCursor(FALSE);
    setMode(0); pump(80);
    const int after = ShowCursor(TRUE); ShowCursor(FALSE);
    check(before == during && before == after, "cursor hidden, then given back exactly as it was");
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    fflush(stdout);
    ExitProcess(g_fail ? 1 : 0);
}
int wmain(int argc, wchar_t** argv) {
    if (argc > 3 && !wcscmp(argv[2], L"--menu")) return testMenu(argv[1], argv[3]);
    if (argc > 2 && !wcscmp(argv[2], L"--xbox")) return testXbox(argv[1], argc > 3 ? argv[3] : nullptr);
    if (argc < 2) { printf("test_filters.exe <ForceInput.asi> [--pad]\n"); return 2; }
    const bool withPad = argc > 2 && !wcscmp(argv[2], L"--pad");
    testReports();

    WNDCLASSW c{};
    c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"ForceInputTest";
    RegisterClassW(&c);
    HWND w = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
    RAWINPUTDEVICE rid[2] = {{1, 6, RIDEV_INPUTSINK, w}, {1, 2, RIDEV_INPUTSINK, w}};
    check(RegisterRawInputDevices(rid, 2, sizeof(rid[0])), "raw input registered");

    // Opened before the plugin loads, as a host may do.
    fi::PadKind kind = fi::PAD_NONE; USHORT size = 0;
    HANDLE pad = withPad ? openPad(kind, size) : INVALID_HANDLE_VALUE;

    HMODULE m = LoadLibraryW(argv[1]);
    if (!m) { printf("cannot load the plugin: %lu\n", GetLastError()); return 1; }
    setMode = (SetMode_t)GetProcAddress(m, "ForceInput_SetMode");
    getMode = (GetMode_t)GetProcAddress(m, "ForceInput_GetMode");
    Sleep(1200);  // its thread installs the filters

    setMode(0);
    printf("Automatic\n");
    Seen a = act(w, VK_F24);
    check(a.rawKey >= 6 && a.rawMouse >= 6 && a.rawMoved >= 6, "raw keyboard and mouse arrive");
    check(a.msgKey >= 1 && a.msgMouse >= 1, "window messages arrive");
    keybd_event(VK_F23, 0, 0, 0); Sleep(20);
    check(GetAsyncKeyState(VK_F23) & 0x8000, "GetAsyncKeyState sees a held key");
    keybd_event(VK_F23, 0, KEYEVENTF_KEYUP, 0); Sleep(20);

    printf("Controller only\n");
    keybd_event(VK_NONAME, 0, 0, 0); pump(50);  // held while switching
    setMode(1);
    g_seen = {};
    keybd_event(VK_NONAME, 0, KEYEVENTF_KEYUP, 0); pump(80);
    check(g_seen.rawKey == 1, "a key held while switching is released, once");
    Seen k = act(w, VK_NONAME);
    check(k.rawKey == 0, "raw keyboard: nothing arrives");
    check(k.rawMouse == 0 && k.rawMoved == 0, "raw mouse: nothing arrives");
    check(k.msgKey == 0 && k.msgMouse == 0, "window messages: no key, no mouse");
    keybd_event(VK_NONAME, 0, 0, 0); Sleep(20);
    check(!(GetAsyncKeyState(VK_NONAME) & 0x8000), "GetAsyncKeyState: key up");
    BYTE keys[256] = {}; GetKeyboardState(keys);
    check(!(keys[VK_NONAME] & 0x80), "GetKeyboardState: key up");
    keybd_event(VK_NONAME, 0, KEYEVENTF_KEYUP, 0); Sleep(20);
    Seen f = act(w, VK_F24);
    check(f.rawKey >= 6 && f.rawMouse == 0, "F keys still work (default setting), mouse still cut");
    POINT p1, p2, real;
    GetCursorPos(&p1); mouse_event(MOUSEEVENTF_MOVE, 3, 0, 0, 0); Sleep(40); GetCursorPos(&p2);
    mouse_event(MOUSEEVENTF_MOVE, (DWORD)-3, 0, 0, 0);
    check(p1.x == p2.x && p1.y == p2.y, "GetCursorPos: the cursor looks still");
    SetCursorPos(p1.x, p1.y); GetCursorPos(&real);
    check(real.x == p1.x && real.y == p1.y, "SetCursorPos then GetCursorPos agree (no drift)");

    printf("Keyboard and mouse only\n");
    setMode(2);
    Seen b = act(w, VK_NONAME);
    check(b.rawKey >= 6 && b.rawMouse >= 6 && b.msgKey >= 1 && b.msgMouse >= 1, "keyboard and mouse arrive");
    XINPUT_STATE xs{};
    const DWORD xr = XInputGetState(0, &xs);
    if (xr == ERROR_SUCCESS) check(!xs.Gamepad.wButtons && !xs.Gamepad.sThumbLX && !xs.Gamepad.bRightTrigger, "XInput controller at rest");
    else printf("  [--] no XInput controller to test\n");

    if (withPad) {
        printf("Controller on USB\n");
        if (pad == INVALID_HANDLE_VALUE) check(false, "PlayStation controller found");
        else {
            PadStats s = readPad(pad, kind, size, 200);
            printf("       keyboard mode: %d reports, %d at rest, motion changed %d times\n", s.reports, s.atRest, s.motionChanges);
            check(s.reports >= 100 && s.atRest == s.reports, "keyboard mode: every report is at rest");
            check(s.motionChanges > 0, "keyboard mode: the controller still looks alive (motion data)");
            setMode(1); Sleep(300);
            s = readPad(pad, kind, size, 200);
            printf("       controller mode: %d reports, %d at rest\n", s.reports, s.atRest);
            check(s.reports >= 100 && s.atRest < s.reports, "controller mode: its real state arrives");
            setMode(2);
            // Closed and opened again, as a host does after unplugging: ten times, same handle values.
            int bad = 0, reports = 0, reused = 0;
            const HANDLE first = pad;
            for (int i = 0; i < 10; i++) {
                CloseHandle(pad);
                pad = openAgain();
                if (pad == INVALID_HANDLE_VALUE) { bad++; break; }
                reused += pad == first;
                s = readPad(pad, kind, size, 20);
                reports += s.reports;
                if (!s.reports || s.atRest != s.reports) bad++;
            }
            printf("       reopened 10 times: %d reports, handle value reused %d times\n", reports, reused);
            check(!bad, "reconnected controller: cut again from its first report");
            setMode(1); Sleep(300);
            s = readPad(pad, kind, size, 50);
            check(s.reports >= 20 && s.atRest < s.reports, "reconnected controller: works again in controller mode");
            CloseHandle(pad);
        }
    }
    setMode(0);
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    fflush(stdout);
    ExitProcess(g_fail ? 1 : 0);
}
