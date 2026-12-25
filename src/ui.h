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
extern int g_textsCut;  // texts that did not fit since the start, for tests/test_texts.cpp

std::wstring keyName(int vk);

// menu.cpp, for tests/. note: result of an action, in place of the help. confirm: the row waits for a second Enter.
HBITMAP previewPage(int page, int row, const wchar_t* preset, float scale, SIZE& size, const wchar_t* note = L"", bool confirm = false);
enum Action { A_UP = 1, A_DOWN = 2, A_LEFT = 4, A_RIGHT = 8, A_OK = 16, A_BACK = 32 };
int previewAct(int action);

}  // namespace fi
