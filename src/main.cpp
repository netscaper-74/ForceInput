// ForceInput - plugin entry, settings and log.
#include "state.h"
#include "text.h"
#include <cstdarg>
#include <cstdio>
#include <cwchar>

namespace fi {

// Name in the settings file, where it lives, lowest, highest, default, part of presets.
const Field kFields[] = {
    {L"HideCursor", &Settings::hideCursor, 0, 1, 1, true},
    {L"FunctionKeys", &Settings::functionKeys, 0, 1, 1, true},
    {L"MouseGuard", &Settings::mouseGuard, 0, 1, 0, true},
    {L"IfUnplugged", &Settings::padLost, 0, 1, 0, true},
    {L"DeadZoneLeft", &Settings::deadLeft, 0, 30, 0, true},
    {L"DeadZoneRight", &Settings::deadRight, 0, 30, 0, true},
    {L"Notifications", &Settings::notifications, 0, 1, 1, true},
    {L"RememberMode", &Settings::rememberMode, 0, 1, 1, false},
    {L"NotificationPlace", &Settings::notifyPlace, 0, 2, 0, false},
    {L"PadShortcut", &Settings::padShortcut, 0, 1, 1, false},
    {L"MenuKey", &Settings::menuKey, 8, 254, VK_F3, false},
    {L"MenuSize", &Settings::menuSize, 0, 2, 1, false},
    {L"Language", &Settings::language, 0, kLanguageCount, 0, false},  // 0 Windows, then the order of kLanguages
};
const int kFieldCount = ARRAYSIZE(kFields);

Settings g_settings;
std::atomic<int> g_mode{MODE_AUTO};
std::atomic<bool> g_menuOpen{false};
std::atomic<DWORD> g_drainUntil{0};
std::atomic<HWND> g_gameWindow{nullptr};
std::atomic<uint32_t> g_padHid{0}, g_padXInput[4], g_padSdl{0};
std::atomic<DWORD> g_padSeen{0};
std::atomic<DWORD> g_padHidSeen{0}, g_padUsed{0};
std::atomic<int> g_stickLeft{0}, g_stickRight{0};
std::atomic<bool> g_padMissing{true};
std::atomic<const wchar_t*> g_padName{nullptr};

static HMODULE g_self;
static wchar_t g_folder[MAX_PATH];  // <plugins>\ForceInput
static wchar_t g_log[MAX_PATH];
wchar_t g_ini[MAX_PATH];
static SRWLOCK g_logLock = SRWLOCK_INIT;

static bool draining() {
    const DWORD until = g_drainUntil;
    return until && (LONG)(until - GetTickCount()) > 0;
}
bool padStandsIn() { return g_settings.padLost && g_padMissing; }
bool blockKeyboardMouse() { return (g_mode == MODE_PAD && !padStandsIn()) || g_menuOpen || draining(); }
bool blockPad() { return g_mode == MODE_KBM || g_menuOpen || draining(); }

void logLine(const char* fmt, ...) {
    char text[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(text, sizeof(text), fmt, a);
    va_end(a);
    SYSTEMTIME t;
    GetLocalTime(&t);
    AcquireSRWLockExclusive(&g_logLock);
    if (FILE* f = _wfopen(g_log, L"ab")) {
        fprintf(f, "%02d:%02d:%02d  %s\r\n", t.wHour, t.wMinute, t.wSecond, text);
        fclose(f);
    }
    ReleaseSRWLockExclusive(&g_logLock);
}

static int readInt(const wchar_t* key, int fallback) {
    return (int)GetPrivateProfileIntW(L"ForceInput", key, fallback, g_ini);
}
static void writeInt(const wchar_t* key, int value) {
    wchar_t v[16];
    swprintf(v, 16, L"%d", value);
    WritePrivateProfileStringW(L"ForceInput", key, v, g_ini);
}

void loadSettings() {
    for (auto& f : kFields) {
        const int v = readInt(f.key, f.fallback);
        g_settings.*f.value = v >= f.min && v <= f.max ? v : f.fallback;
    }
    const int mode = readInt(L"Mode", MODE_AUTO);
    g_mode = g_settings.rememberMode && mode >= 0 && mode <= 2 ? mode : MODE_AUTO;
}

void saveSettings() {
    CreateDirectoryW(g_folder, nullptr);
    if (GetFileAttributesW(g_ini) == INVALID_FILE_ATTRIBUTES) {
        // Unicode from the start: preset names may have accents
        if (FILE* f = _wfopen(g_ini, L"wb")) { fwrite("\xFF\xFE", 1, 2, f); fclose(f); }
    }
    writeInt(L"Mode", g_mode);
    for (auto& f : kFields) writeInt(f.key, g_settings.*f.value);
}

void resetSettings() {
    for (auto& f : kFields) g_settings.*f.value = f.fallback;
    logLine("settings: back to default");
    setMode(MODE_AUTO, "reset");
    applyBlockChange();
    saveSettings();
}
void setMode(int mode, const char* why) {
    if (mode < 0 || mode > 2) return;
    const int before = g_mode.exchange(mode);
    applyBlockChange();
    if (before == mode) return;
    static const char* names[] = {"automatic", "controller only", "keyboard and mouse only"};
    logLine("mode: %s (%s)", names[mode], why);
    saveSettings();
}

static DWORD WINAPI start(void*) {
    // Beside the plugin: ForceInput\ForceInput.ini and ForceInput.log
    GetModuleFileNameW(g_self, g_folder, MAX_PATH - 40);
    if (wchar_t* dot = wcsrchr(g_folder, L'.')) *dot = 0;
    CreateDirectoryW(g_folder, nullptr);
    swprintf(g_ini, MAX_PATH, L"%ls\\ForceInput.ini", g_folder);
    swprintf(g_log, MAX_PATH, L"%ls\\ForceInput.log", g_folder);
    DeleteFileW(g_log);

    // Loaded twice (plugins\ and mods\): the first one wins.
    wchar_t name[64];
    swprintf(name, 64, L"Local\\ForceInput-%lu", GetCurrentProcessId());
    CreateMutexW(nullptr, FALSE, name);
    if (GetLastError() == ERROR_ALREADY_EXISTS) { logLine("already loaded in this game: this copy stays idle"); return 0; }

    wchar_t exe[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const wchar_t* slash = wcsrchr(exe, L'\\');
    logLine("ForceInput " FI_VERSION " in %ls", slash ? slash + 1 : exe);

    loadSettings();
    if (GetFileAttributesW(g_ini) == INVALID_FILE_ATTRIBUTES) saveSettings();
    if (!installFilters()) logLine("WARNING: some filters are missing, one device may not be fully cut");
    applyBlockChange();
    return menuThread(nullptr);
}

}  // namespace fi

// For other mods: read or change the mode (0 automatic, 1 controller, 2 keyboard and mouse).
extern "C" __declspec(dllexport) int ForceInput_GetMode() { return fi::g_mode; }
extern "C" __declspec(dllexport) void ForceInput_SetMode(int mode) { fi::setMode(mode, "another mod"); }

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        fi::g_self = self;
        DisableThreadLibraryCalls(self);
        HMODULE pinned;  // the filters live in this module: it must never unload
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&DllMain, &pinned);
        if (HANDLE t = CreateThread(nullptr, 0, fi::start, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
