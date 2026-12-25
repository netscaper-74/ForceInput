// ForceInput - everything the menu says. One file per language in lang/, with the same lines in each.
// To add one: copy lang/en.h, translate it, then add it to text.cpp and to kLanguageCount.
#pragma once
#include <windows.h>

namespace fi {

enum Text {
#define T(id, words) T_##id,
#include "lang/en.h"
#undef T
    T_COUNT
};

struct Language {
    const wchar_t* name;  // as its speakers write it
    WORD windows;         // what Windows calls it: LANG_...
    const wchar_t* (*text)(Text);
};
constexpr int kLanguageCount = 20;
extern const Language kLanguages[kLanguageCount];

const wchar_t* text(int language, int id);
int languageOf(WORD windows);  // the closest one to a language of Windows, English if there is none
int language();                // the one in use: chosen in the menu, or that of Windows (menu.cpp)

}  // namespace fi
