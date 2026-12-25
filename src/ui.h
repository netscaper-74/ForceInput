// ForceInput - drawing of the menu and of the notifications (GDI+, no dependency).
// Deliberately plain: a list, a highlighted line, values on the right. Like an options menu should be.
#pragma once
#include "state.h"
#include "text.h"
#include <string>
#include <vector>

namespace fi {

struct MenuRow {
    std::wstring label, value;
    bool radio = false, active = false;  // round option button, and whether it is the chosen one
    bool sub = false;                    // opens another page
    bool gap = false;                    // a line above it
};

struct MenuView {
    std::wstring title, right, help, hint;
    std::vector<MenuRow> rows;
    int row = 0;
    bool typing = false;  // a text field instead of the list
    std::wstring input;
};

// 32-bit premultiplied top-down bitmap; the caller frees it with DeleteObject.
HBITMAP drawMenu(const MenuView& v, float scale, SIZE& size);
HBITMAP drawToast(const wchar_t* title, const wchar_t* text, float scale, SIZE& size);

std::wstring keyName(int vk);

// menu.cpp, for tests/preview.cpp
HBITMAP previewPage(int page, int row, const wchar_t* preset, float scale, SIZE& size);

}  // namespace fi
