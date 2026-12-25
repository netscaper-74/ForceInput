// ForceInput - drawing of the menu and of the notifications.
#include "ui.h"
#include <algorithm>
#include <cwchar>
#include <objidl.h>
using std::max;
using std::min;
#include <gdiplus.h>

namespace fi {
using namespace Gdiplus;

const wchar_t* text(int language, int id) {
    static const wchar_t* const table[T_COUNT][3] = {
#define FI_ROW(id, en, fr, es) {en, fr, es},
        FI_TEXTS(FI_ROW)
#undef FI_ROW
    };
    return table[id][language < 0 || language > 2 ? 0 : language];
}

std::wstring keyName(int vk) {
    wchar_t out[40];
    if (vk >= VK_F1 && vk <= VK_F24) { swprintf(out, 40, L"F%d", vk - VK_F1 + 1); return out; }
    UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    switch (vk) {  // the grey keys share their scan code with the numeric pad
        case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_DIVIDE: scan |= 0x100;
    }
    if (!scan || !GetKeyNameTextW((LONG)(scan << 16), out, 40)) swprintf(out, 40, L"0x%02X", vk);
    return out;
}

// ---------------------------------------------------------------- helpers

static const Color kBack(228, 12, 12, 14), kWhite(255, 240, 240, 240), kGrey(255, 160, 160, 164), kLine(255, 70, 70, 74),
    kBar(255, 236, 236, 236), kBlack(255, 16, 16, 18);

struct Canvas {
    HBITMAP bitmap = nullptr;
    Bitmap* image = nullptr;
    Graphics* g = nullptr;
    Canvas(int w, int h) {
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        bitmap = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        image = new Bitmap(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        g = new Graphics(image);
        g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g->Clear(kBack);
    }
    ~Canvas() { delete g; delete image; }
};

enum Align { LEFT, RIGHT };
static float write(Graphics& g, const wchar_t* s, float size, bool bold, const Color& c, float x, float y, float w, float h, Align a) {
    FontFamily family(L"Segoe UI"), fallback(L"Arial");
    Font font(family.IsAvailable() ? &family : &fallback, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat f(StringFormat::GenericTypographic());
    f.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    f.SetAlignment(a == LEFT ? StringAlignmentNear : StringAlignmentFar);
    f.SetLineAlignment(StringAlignmentCenter);
    f.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush b(c);
    const RectF box(x, y, w, h);
    g.DrawString(s, -1, &font, box, &f, &b);
    RectF used;
    g.MeasureString(s, -1, &font, box, &f, &used);
    return used.Width;
}
static void triangle(Graphics& g, const Color& c, float x, float y, float s, int dir) {  // 0 right, 1 up, 2 down
    SolidBrush b(c);
    const PointF right[] = {{x, y - s}, {x + s, y}, {x, y + s}}, up[] = {{x - s, y}, {x + s, y}, {x, y - s}}, down[] = {{x - s, y}, {x + s, y}, {x, y + s}};
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.FillPolygon(&b, dir == 0 ? right : dir == 1 ? up : down, 3);
    g.SetSmoothingMode(SmoothingModeDefault);
}

// ---------------------------------------------------------------- menu

HBITMAP drawMenu(const MenuView& v, float scale, SIZE& size) {
    const int kVisible = 10;
    const float W = 580, rowH = 32, top = 58, gap = 14, M = 20;
    const float listEnd = top + kVisible * rowH + gap;
    const float H = listEnd + 76;
    size = {(LONG)(W * scale + 0.5f), (LONG)(H * scale + 0.5f)};
    Canvas canvas(size.cx, size.cy);
    Graphics& g = *canvas.g;
    g.ScaleTransform(scale, scale);

    Pen line(kLine, 1);
    const float used = write(g, v.right.c_str(), 15, false, kGrey, W - M - 240, 11, 240, 34, RIGHT);
    write(g, v.title.c_str(), 21, true, kWhite, M, 10, W - 2 * M - used - 16, 34, LEFT);
    g.DrawLine(&line, M, 49.f, W - M, 49.f);

    if (v.typing) {
        Pen box(kWhite, 1.5f);
        g.DrawRectangle(&box, M, top + 40, W - 2 * M, 40.f);
        const float n = write(g, v.input.c_str(), 19, false, kWhite, M + 12, top + 41, W - 2 * M - 30, 38, LEFT);
        SolidBrush caret(kWhite);
        g.FillRectangle(&caret, M + 13 + (v.input.empty() ? 0 : n), top + 49, 2.f, 22.f);
    } else {
        const int count = (int)v.rows.size();
        const int first = max(0, min(v.row - kVisible / 2, count - kVisible));
        SolidBrush bar(kBar);
        float y = top;
        for (int i = first; i < min(count, first + kVisible); i++) {
            const MenuRow& r = v.rows[i];
            if (r.gap && i > first && y + gap + rowH <= listEnd + 1) {
                g.DrawLine(&line, M, y + gap / 2, W - M, y + gap / 2);
                y += gap;
            }
            const bool on = v.row == i;
            if (on) g.FillRectangle(&bar, M - 8, y, W - 2 * M + 16, rowH);
            const Color ink = on ? kBlack : kWhite;
            float x = M, right = W - M;
            if (r.radio) {
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                Pen ring(ink, 1.5f);
                g.DrawEllipse(&ring, M + 2, y + 10, 12.f, 12.f);
                if (r.active) { SolidBrush dot(ink); g.FillEllipse(&dot, M + 5, y + 13, 6.f, 6.f); }
                g.SetSmoothingMode(SmoothingModeDefault);
                x += 26;
            }
            if (r.sub) { triangle(g, on ? kBlack : kGrey, right - 7, y + rowH / 2, 5, 0); right -= 18; }
            float value = 0;
            if (!r.value.empty()) value = 14 + write(g, r.value.c_str(), 16.5f, !r.sub, r.sub && !on ? kGrey : ink, right - 240, y, 240, rowH, RIGHT);
            write(g, r.label.c_str(), 17, r.radio && r.active, ink, x, y, right - x - value, rowH, LEFT);
            y += rowH;
        }
        if (first > 0) triangle(g, kGrey, W / 2, top - 1, 5, 1);
        if (first + kVisible < count) triangle(g, kGrey, W / 2, listEnd + 1, 5, 2);
    }

    g.DrawLine(&line, M, listEnd + 9, W - M, listEnd + 9);
    write(g, v.help.c_str(), 15.5f, false, kWhite, M, listEnd + 15, W - 2 * M, 26, LEFT);
    write(g, v.hint.c_str(), 13.5f, false, kGrey, M, listEnd + 42, W - 2 * M, 22, LEFT);
    g.Flush(FlushIntentionSync);
    return canvas.bitmap;
}

HBITMAP drawToast(const wchar_t* title, const wchar_t* sub, float scale, SIZE& size) {
    const float W = 330, H = 62;
    size = {(LONG)(W * scale + 0.5f), (LONG)(H * scale + 0.5f)};
    Canvas canvas(size.cx, size.cy);
    Graphics& g = *canvas.g;
    g.ScaleTransform(scale, scale);
    write(g, title, 17, true, kWhite, 16, 8, W - 32, 26, LEFT);
    write(g, sub, 14.5f, false, kGrey, 16, 32, W - 32, 22, LEFT);
    g.Flush(FlushIntentionSync);
    return canvas.bitmap;
}

}  // namespace fi
