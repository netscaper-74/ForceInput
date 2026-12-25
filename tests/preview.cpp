// Draws the real menu pages to PNG files (used for docs/, and to check the layout).
//   preview.exe <folder>
#include "../src/presets.h"
#include "../src/ui.h"
#include <cwchar>
#include <objidl.h>
#include <algorithm>
using std::max;
using std::min;
#include <gdiplus.h>

static bool savePng(HBITMAP b, SIZE s, const wchar_t* path) {
    DIBSECTION d{};
    GetObjectW(b, sizeof(d), &d);
    Gdiplus::Bitmap image(s.cx, s.cy, s.cx * 4, PixelFormat32bppPARGB, (BYTE*)d.dsBm.bmBits);
    const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    return image.Save(path, &png, nullptr) == Gdiplus::Ok;
}

int wmain(int argc, wchar_t** argv) {
    using namespace fi;
    const std::wstring out = argc > 1 ? argv[1] : L".";
    SetEnvironmentVariableW(L"FORCEINPUT_PRESETS", (out + L"\\demo").c_str());
    swprintf(g_ini, MAX_PATH, L"%ls\\demo.ini", out.c_str());
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    static const struct { const wchar_t *tag, *presets[3]; } demo[kLanguageCount] = {
        {L"en", {L"Couch", L"Desk", L"Racing"}},
        {L"fr", {L"Canapé", L"Bureau", L"Course"}},
        {L"es", {L"Sofá", L"Escritorio", L"Carreras"}},
        {L"de", {L"Couch", L"Schreibtisch", L"Rennen"}},
        {L"it", {L"Divano", L"Scrivania", L"Corsa"}},
        {L"pt", {L"Sofá", L"Mesa", L"Corrida"}},
        {L"nl", {L"Bank", L"Bureau", L"Racen"}},
        {L"pl", {L"Kanapa", L"Biurko", L"Wyścigi"}},
        {L"ru", {L"Диван", L"Стол", L"Гонки"}},
        {L"uk", {L"Диван", L"Стіл", L"Перегони"}},
        {L"tr", {L"Kanepe", L"Masa", L"Yarış"}},
        {L"ar", {L"الأريكة", L"المكتب", L"السباق"}},
        {L"hi", {L"सोफ़ा", L"डेस्क", L"रेस"}},
        {L"th", {L"โซฟา", L"โต๊ะ", L"แข่งรถ"}},
        {L"vi", {L"Ghế sofa", L"Bàn", L"Đua xe"}},
        {L"id", {L"Sofa", L"Meja", L"Balapan"}},
        {L"zh", {L"沙发", L"书桌", L"赛车"}},
        {L"zh_hant", {L"沙發", L"書桌", L"賽車"}},
        {L"ja", {L"ソファ", L"デスク", L"レース"}},
        {L"ko", {L"소파", L"책상", L"레이싱"}},
    };
    static const struct { const wchar_t* name; int page, row; } pages[] = {
        {L"main", 0, 1}, {L"presets", 1, 2}, {L"preset", 2, 0}, {L"import", 3, 0}, {L"controller", 4, 2}, {L"options", 5, 0}, {L"name", 6, 0}, {L"language", 7, -1}};
    for (int l = 0; l < kLanguageCount; l++) {
        for (int i = 0; i < kFieldCount; i++) g_settings.*kFields[i].value = kFields[i].fallback;
        g_settings.language = l + 1;
        for (auto& p : listPresets()) deletePreset(p.name);
        g_mode = MODE_KBM; savePreset(demo[l].presets[1]);
        g_mode = MODE_PAD; g_settings.deadLeft = 6; savePreset(demo[l].presets[2]);
        g_settings.deadLeft = 0; savePreset(demo[l].presets[0]);
        g_padName = l == 0 ? L"Xbox" : L"DualSense";
        g_stickLeft = 3; g_stickRight = 1;
        for (auto& p : pages) {
            g_padSeen = GetTickCount();
            SIZE s;
            HBITMAP b = previewPage(p.page, p.row < 0 ? l + 1 : p.row, demo[l].presets[0], 1.3333f, s);
            if (!savePng(b, s, (out + L"\\" + p.name + L"-" + demo[l].tag + L".png").c_str())) return 1;
            DeleteObject(b);
        }
        wchar_t sub[96];
        swprintf(sub, 96, text(l, T_MODE_KEPT), text(l, T_PAD));
        SIZE s;
        HBITMAP b = drawToast(text(l, T_PAD_BACK), sub, 1.3333f, s);
        if (!savePng(b, s, (out + L"\\toast-" + demo[l].tag + L".png").c_str())) return 1;
        DeleteObject(b);
    }
    return 0;
}
