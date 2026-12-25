// ForceInput - the languages of the menu.
// Each file in lang/ becomes a switch, so the compiler refuses a missing or a doubled line.
#include "text.h"
#pragma clang diagnostic error "-Wswitch"

namespace fi {

#define T(id, words) case T_##id: return words;
#define FI_BEGIN(code) static const wchar_t* code(Text t) { switch (t) {
#define FI_END case T_COUNT: break; } return L""; }

FI_BEGIN(en)
#include "lang/en.h"
FI_END
FI_BEGIN(fr)
#include "lang/fr.h"
FI_END
FI_BEGIN(es)
#include "lang/es.h"
FI_END
FI_BEGIN(de)
#include "lang/de.h"
FI_END
FI_BEGIN(it)
#include "lang/it.h"
FI_END
FI_BEGIN(pt)
#include "lang/pt.h"
FI_END
FI_BEGIN(nl)
#include "lang/nl.h"
FI_END
FI_BEGIN(pl)
#include "lang/pl.h"
FI_END
FI_BEGIN(ru)
#include "lang/ru.h"
FI_END
FI_BEGIN(uk)
#include "lang/uk.h"
FI_END
FI_BEGIN(tr)
#include "lang/tr.h"
FI_END
FI_BEGIN(ar)
#include "lang/ar.h"
FI_END
FI_BEGIN(hi)
#include "lang/hi.h"
FI_END
FI_BEGIN(th)
#include "lang/th.h"
FI_END
FI_BEGIN(vi)
#include "lang/vi.h"
FI_END
FI_BEGIN(id)
#include "lang/id.h"
FI_END
FI_BEGIN(zh)
#include "lang/zh.h"
FI_END
FI_BEGIN(zh_hant)
#include "lang/zh_hant.h"
FI_END
FI_BEGIN(ja)
#include "lang/ja.h"
FI_END
FI_BEGIN(ko)
#include "lang/ko.h"
FI_END

// In the order of the menu. The settings file stores the place in this list: add new languages at the end.
const Language kLanguages[kLanguageCount] = {
    {L"English", LANG_ENGLISH, en},
    {L"Français", LANG_FRENCH, fr},
    {L"Español", LANG_SPANISH, es},
    {L"Deutsch", LANG_GERMAN, de},
    {L"Italiano", LANG_ITALIAN, it},
    {L"Português", LANG_PORTUGUESE, pt},
    {L"Nederlands", LANG_DUTCH, nl},
    {L"Polski", LANG_POLISH, pl},
    {L"Русский", LANG_RUSSIAN, ru},
    {L"Українська", LANG_UKRAINIAN, uk},
    {L"Türkçe", LANG_TURKISH, tr},
    {L"العربية", LANG_ARABIC, ar},
    {L"हिन्दी", LANG_HINDI, hi},
    {L"ไทย", LANG_THAI, th},
    {L"Tiếng Việt", LANG_VIETNAMESE, vi},
    {L"Bahasa Indonesia", LANG_INDONESIAN, id},
    {L"简体中文", LANG_CHINESE, zh},
    {L"繁體中文", LANG_CHINESE_TRADITIONAL, zh_hant},
    {L"日本語", LANG_JAPANESE, ja},
    {L"한국어", LANG_KOREAN, ko},
};

const wchar_t* text(int language, int id) {
    return kLanguages[language < 0 || language >= kLanguageCount ? 0 : language].text((Text)id);
}

int languageOf(WORD windows) {
    const bool traditional = windows == 0x0404 || windows == 0x0C04 || windows == 0x1404;  // Taiwan, Hong Kong, Macao
    windows = traditional ? LANG_CHINESE_TRADITIONAL : PRIMARYLANGID(windows);
    for (int k = 0; k < kLanguageCount; k++) if (kLanguages[k].windows == windows) return k;
    return 0;
}

}  // namespace fi
