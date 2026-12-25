// ForceInput - a click-through window above the game. It never takes the focus and does not touch the
// game's rendering, so it works the same with every launcher and mod loader.
#pragma once
#include "state.h"
#include <algorithm>

namespace fi {
using std::max;
using std::min;
class Overlay {
public:
    void create(const wchar_t* name) {
        WNDCLASSW c{};
        c.lpfnWndProc = DefWindowProcW;
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpszClassName = L"ForceInputOverlay";
        RegisterClassW(&c);
        window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                                 c.lpszClassName, name, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr);
    }
    void show(HBITMAP b, SIZE s, POINT at) {
        if (bitmap) DeleteObject(bitmap);
        bitmap = b; size = s; pos = at;
        target = 255;
        present(true);
    }
    void hide() { target = 0; }
    bool visible() const { return target || alpha; }
    HWND handle() const { return window; }
    void animate() {
        if (alpha == target) return;
        const int step = 42;
        alpha = alpha < target ? min(alpha + step, target) : max(alpha - step, target);
        present(false);
        if (!alpha) {
            ShowWindow(window, SW_HIDE);
            if (bitmap) { DeleteObject(bitmap); bitmap = nullptr; }
        }
    }

private:
    void present(bool raise) {
        if (!window || !bitmap) return;
        HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
        HGDIOBJ old = SelectObject(dc, bitmap);
        POINT zero{0, 0};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, (BYTE)alpha, AC_SRC_ALPHA};
        UpdateLayeredWindow(window, screen, &pos, &size, dc, &zero, 0, &blend, ULW_ALPHA);
        SelectObject(dc, old);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
        if (raise) SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    HWND window = nullptr;
    HBITMAP bitmap = nullptr;
    SIZE size{};
    POINT pos{};
    int alpha = 0, target = 0;
};

static bool gameArea(RECT& r, float& scale) {
    const HWND w = g_gameWindow;
    if (!w || !IsWindow(w) || !GetClientRect(w, &r)) return false;
    POINT p{0, 0};
    ClientToScreen(w, &p);
    OffsetRect(&r, p.x, p.y);
    scale = max(0.6f, (float)(r.bottom - r.top) / 1080.f);
    return r.bottom > r.top;
}

}  // namespace fi
