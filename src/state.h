// ForceInput - shared state between the input filters and the menu.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <atomic>
#include <cstdint>

#define FI_VERSION "1.1.0"
#define FI_VERSION_W L"1.1.0"

namespace fi {

enum Mode : int { MODE_AUTO = 0, MODE_PAD = 1, MODE_KBM = 2 };

// What the menu understands from any controller.
enum PadButton : uint32_t {
    PB_UP = 1 << 0, PB_DOWN = 1 << 1, PB_LEFT = 1 << 2, PB_RIGHT = 1 << 3,
    PB_ACCEPT = 1 << 4, PB_BACK = 1 << 5, PB_L3 = 1 << 6, PB_R3 = 1 << 7,
    PB_MENU = 1 << 8,  // DualSense mute button
};

// Every setting is a small number, described once in kFields (settings.cpp).
struct Settings {
    // how the game is controlled: these go into presets
    std::atomic<int> hideCursor, functionKeys, mouseGuard, padLost, deadLeft, deadRight, notifications;
    // the menu itself, and this computer: these don't
    std::atomic<int> rememberMode, notifyPlace, padShortcut, menuKey, menuSize, language;
};
struct Field {
    const wchar_t* key;
    std::atomic<int> Settings::*value;
    int min, max, fallback;
    bool inPreset;
};
extern const Field kFields[];
extern const int kFieldCount;

extern Settings g_settings;
extern std::atomic<int> g_mode;
extern std::atomic<bool> g_menuOpen;     // both devices belong to the menu
extern std::atomic<DWORD> g_drainUntil;  // both stay cut a moment after it closes
extern std::atomic<HWND> g_gameWindow;

// Last state seen from the controllers, before any filtering.
extern std::atomic<uint32_t> g_padHid, g_padXInput[4], g_padSdl;
extern std::atomic<DWORD> g_padSeen;     // GetTickCount of the last report, 0 once unplugged
extern std::atomic<DWORD> g_padHidSeen;  // ... of the last PlayStation report
extern std::atomic<DWORD> g_padUsed;     // ... of the last time something was pressed or pushed
extern std::atomic<int> g_stickLeft, g_stickRight;  // how far each stick is pushed, in percent
extern std::atomic<bool> g_padMissing;   // no controller right now (kept by the menu's thread)
extern std::atomic<const wchar_t*> g_padName;

bool blockKeyboardMouse();
bool blockPad();
bool padStandsIn();       // controller mode, but unplugged and the keyboard may stand in for it
void applyBlockChange();  // call after any change of mode / menu state

// filters.cpp
bool installFilters();
void installLateFilters();  // SDL3, when the launcher or a mod loads it
SHORT realKeyState(int vk);
void redetectPads();
const wchar_t* padSeenByWindows();  // null when Windows itself sees no controller

// menu.cpp
DWORD WINAPI menuThread(void*);

// main.cpp
void logLine(const char* fmt, ...);
void loadSettings();
void saveSettings();
void resetSettings();
void setMode(int mode, const char* why);
extern wchar_t g_ini[MAX_PATH];

}  // namespace fi
