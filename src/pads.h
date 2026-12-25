// ForceInput - PlayStation HID input reports: read the buttons, put the report at rest, dead zones.
// Pure functions on a buffer, so tests/ can check them without a controller.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include "state.h"
#include <xinput.h>

namespace fi {

enum PadKind { PAD_NONE = 0, PAD_DUALSENSE, PAD_DUALSHOCK4 };

inline PadKind padKindFromIds(uint16_t vid, uint16_t pid) {
    if (vid != 0x054C) return PAD_NONE;
    switch (pid) {
        case 0x0CE6: case 0x0DF2: return PAD_DUALSENSE;                 // DualSense, Edge
        case 0x05C4: case 0x09CC: case 0x0BA0: return PAD_DUALSHOCK4;   // DS4 v1, v2, USB adapter
        default: return PAD_NONE;
    }
}

inline uint32_t crc32(uint32_t crc, const uint8_t* p, size_t n) {
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

// Bluetooth reports end with a CRC over the 0xA1 HID header and the report.
inline void sealBluetooth(uint8_t* r, size_t size) {
    const uint8_t header = 0xA1;
    uint32_t c = crc32(crc32(0, &header, 1), r, size - 4);
    memcpy(r + size - 4, &c, 4);
}

struct ReportLayout {
    int base = -1;      // left stick X
    bool shortForm = false;   // 10-byte Bluetooth report: same order as a DualShock 4
    bool bluetooth = false;
};

inline ReportLayout layoutOf(PadKind kind, const uint8_t* r, size_t len) {
    ReportLayout l;
    if (kind == PAD_DUALSENSE) {
        if (r[0] == 0x31 && len >= 78) { l.base = 2; l.bluetooth = true; }
        else if (r[0] == 0x01 && len >= 64) l.base = 1;
        else if (r[0] == 0x01 && len >= 10) { l.base = 1; l.shortForm = true; }
    } else if (kind == PAD_DUALSHOCK4) {
        if (r[0] == 0x11 && len >= 78) { l.base = 3; l.bluetooth = true; }
        else if (r[0] == 0x01 && len >= 10) { l.base = 1; l.shortForm = len < 64; }
    }
    return l;
}

inline uint32_t readButtons(PadKind kind, const uint8_t* r, size_t len) {
    const ReportLayout l = layoutOf(kind, r, len);
    if (l.base < 0) return 0;
    const uint8_t* p = r + l.base;
    const bool ds5 = kind == PAD_DUALSENSE && !l.shortForm;
    const uint8_t* b = p + (ds5 ? 7 : 4);
    uint32_t out = 0;
    const int hat = b[0] & 0x0F;  // 0 up, clockwise, 8 at rest
    if (hat == 7 || hat == 0 || hat == 1) out |= PB_UP;
    if (hat >= 1 && hat <= 3) out |= PB_RIGHT;
    if (hat >= 3 && hat <= 5) out |= PB_DOWN;
    if (hat >= 5 && hat <= 7) out |= PB_LEFT;
    if (p[0] < 48) out |= PB_LEFT;
    if (p[0] > 208) out |= PB_RIGHT;
    if (p[1] < 48) out |= PB_UP;
    if (p[1] > 208) out |= PB_DOWN;
    if (b[0] & 0x20) out |= PB_ACCEPT;  // cross
    if (b[0] & 0x40) out |= PB_BACK;    // circle
    if (b[1] & 0x40) out |= PB_L3;
    if (b[1] & 0x80) out |= PB_R3;
    if (ds5 && (b[2] & 0x04)) out |= PB_MENU;
    return out;
}

// Sticks centred, triggers and buttons released, no finger on the touchpad. The rest (battery,
// motion, counters) stays, so the host still sees a healthy, connected controller.
inline bool putAtRest(PadKind kind, uint8_t* r, size_t len) {
    const ReportLayout l = layoutOf(kind, r, len);
    if (l.base < 0) return false;
    uint8_t* p = r + l.base;
    memset(p, 0x80, 4);
    if (kind == PAD_DUALSENSE && !l.shortForm) {
        p[4] = p[5] = 0;
        p[7] = 0x08; p[8] = 0; p[9] = 0; p[10] = 0;
        p[32] |= 0x80; p[36] |= 0x80;
    } else {
        p[4] = 0x08; p[5] = 0; p[6] &= 0xFC;
        p[7] = p[8] = 0;
        if (!l.shortForm && kind == PAD_DUALSHOCK4) { p[34] |= 0x80; p[38] |= 0x80; }
    }
    if (l.bluetooth) sealBluetooth(r, 78);
    return true;
}

// Xbox controllers, and everything else that speaks XInput.
inline uint32_t readButtons(const XINPUT_GAMEPAD& g) {
    uint32_t b = 0;
    if ((g.wButtons & XINPUT_GAMEPAD_DPAD_UP) || g.sThumbLY > 20000) b |= PB_UP;
    if ((g.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) || g.sThumbLY < -20000) b |= PB_DOWN;
    if ((g.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) || g.sThumbLX < -20000) b |= PB_LEFT;
    if ((g.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) || g.sThumbLX > 20000) b |= PB_RIGHT;
    if (g.wButtons & XINPUT_GAMEPAD_A) b |= PB_ACCEPT;
    if (g.wButtons & XINPUT_GAMEPAD_B) b |= PB_BACK;
    if (g.wButtons & XINPUT_GAMEPAD_LEFT_THUMB) b |= PB_L3;
    if (g.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB) b |= PB_R3;
    return b;
}

// ---- sticks: how far they are pushed, and dead zones

struct PadActivity { int left = 0, right = 0; bool used = false; };  // sticks in percent; anything pressed

inline int stickPercent(double x, double y) {
    const double m = std::sqrt(x * x + y * y);
    return m >= 1 ? 100 : (int)(m * 100 + 0.5);
}
// Round dead zone; past it, the stick still covers its whole range. x and y from -1 to 1.
inline void deadZone(double& x, double& y, int percent) {
    if (percent <= 0) return;
    const double m = std::sqrt(x * x + y * y), d = percent / 100.0;
    if (m <= d) { x = y = 0; return; }
    const double k = (m - d) / (1 - d) / m;
    x = x * k < -1 ? -1 : x * k > 1 ? 1 : x * k;
    y = y * k < -1 ? -1 : y * k > 1 ? 1 : y * k;
}

inline PadActivity activityOf(PadKind kind, const uint8_t* r, size_t len) {
    PadActivity a;
    const ReportLayout l = layoutOf(kind, r, len);
    if (l.base < 0) return a;
    const uint8_t* p = r + l.base;
    a.left = stickPercent((p[0] - 128) / 127.0, (p[1] - 128) / 127.0);
    a.right = stickPercent((p[2] - 128) / 127.0, (p[3] - 128) / 127.0);
    const bool ds5 = kind == PAD_DUALSENSE && !l.shortForm;
    const uint8_t* b = p + (ds5 ? 7 : 4);
    const uint8_t* t = p + (ds5 ? 4 : 7);
    a.used = a.left > 25 || a.right > 25 || t[0] > 30 || t[1] > 30 || b[0] != 0x08 || b[1] || (b[2] & 0x07);
    return a;
}
inline void applyDeadZones(PadKind kind, uint8_t* r, size_t len, int left, int right) {
    const ReportLayout l = layoutOf(kind, r, len);
    if (l.base < 0 || (left <= 0 && right <= 0)) return;
    uint8_t* p = r + l.base;
    for (int s = 0; s < 2; s++) {
        const int percent = s ? right : left;
        if (percent <= 0) continue;
        double x = (p[2 * s] - 128) / 127.0, y = (p[2 * s + 1] - 128) / 127.0;
        deadZone(x, y, percent);
        p[2 * s] = (uint8_t)(128 + (int)std::lround(x * 127));
        p[2 * s + 1] = (uint8_t)(128 + (int)std::lround(y * 127));
    }
    if (l.bluetooth) sealBluetooth(r, 78);
}

inline PadActivity activityOf(const XINPUT_GAMEPAD& g) {
    PadActivity a;
    a.left = stickPercent(g.sThumbLX / 32767.0, g.sThumbLY / 32767.0);
    a.right = stickPercent(g.sThumbRX / 32767.0, g.sThumbRY / 32767.0);
    a.used = a.left > 25 || a.right > 25 || g.bLeftTrigger > 30 || g.bRightTrigger > 30 || g.wButtons;
    return a;
}
inline void deadZone16(SHORT& sx, SHORT& sy, int percent) {
    if (percent <= 0) return;
    double x = sx / 32767.0, y = sy / 32767.0;
    deadZone(x, y, percent);
    sx = (SHORT)std::lround(x * 32767);
    sy = (SHORT)std::lround(y * 32767);
}

}  // namespace fi
