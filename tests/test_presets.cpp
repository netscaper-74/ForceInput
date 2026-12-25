// Presets: names, text form, files, clipboard. Runs on a window station of its own, so the
// clipboard it uses is not the user's.
//   test_presets.exe <empty folder>
#include "../src/pads.h"
#include "../src/presets.h"
#include <cstdio>

using namespace fi;
static int g_fail = 0, g_pass = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    ok ? g_pass++ : g_fail++;
}
static void put(const std::wstring& path, const std::string& data) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD n;
    WriteFile(f, data.data(), (DWORD)data.size(), &n, nullptr);
    CloseHandle(f);
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    const HWINSTA station = CreateWindowStationW(nullptr, 0, GENERIC_ALL, nullptr);
    const bool isolated = station && SetProcessWindowStation(station);
    const std::wstring root = argv[1];
    SetEnvironmentVariableW(L"FORCEINPUT_PRESETS", (root + L"\\presets").c_str());
    CreateDirectoryW((root + L"\\desktop").c_str(), nullptr);
    SetEnvironmentVariableW(L"FORCEINPUT_EXPORT", (root + L"\\desktop").c_str());
    swprintf(g_ini, MAX_PATH, L"%ls\\test.ini", root.c_str());
    put(g_ini, std::string("\xFF\xFE", 2));
    for (int i = 0; i < kFieldCount; i++) g_settings.*kFields[i].value = kFields[i].fallback;

    printf("Names\n");
    check(cleanName(L"  Canap\u00e9 / salon: 1?  ") == L"Canap\u00e9  salon 1", "characters Windows refuses are removed, accents stay");
    check(cleanName(L"..\\..\\evil") == L"....evil" || cleanName(L"..\\..\\evil").find(L'\\') == std::wstring::npos, "no way out of the folder");
    check(cleanName(L"con") == L"_con" && cleanName(L"COM1.x") == L"_COM1.x", "device names are avoided");
    check(cleanName(L"") == L"Preset" && cleanName(L" . . ") == L"Preset", "never empty");
    check(cleanName(std::wstring(100, L'a')).size() == kNameMax, "limited length");

    printf("Files\n");
    g_mode = MODE_PAD; g_settings.deadLeft = 12; g_settings.padLost = 1; g_settings.menuKey = VK_F7;
    check(savePreset(L"Canap\u00e9 \u2605"), "saved, with accents and a symbol");
    check(currentPreset() == L"Canap\u00e9 \u2605" && !currentPresetChanged(), "it is the one in use");
    g_settings.deadLeft = 0;
    check(currentPresetChanged(), "a change is noticed");
    g_mode = MODE_KBM; g_settings.padLost = 0; g_settings.menuKey = VK_F9;
    check(loadPreset(L"Canap\u00e9 \u2605") && g_mode == MODE_PAD && g_settings.deadLeft == 12 && g_settings.padLost == 1, "loaded: every setting is back");
    check(g_settings.menuKey == VK_F9, "the menu key is not part of a preset");
    restoreCurrentPreset();
    check(currentPreset() == L"Canap\u00e9 \u2605" && !currentPresetChanged(), "remembered for the next session, accents included");
    check(freeName(L"Canap\u00e9 \u2605") == L"Canap\u00e9 \u2605 (2)", "a taken name gets a number");
    check(renamePreset(L"Canap\u00e9 \u2605", L"Salon") && listPresets().size() == 1 && listPresets()[0].name == L"Salon" && currentPreset() == L"Salon", "renamed");
    check(renamePreset(L"Salon", L"salon") && listPresets()[0].name == L"salon", "renamed: capitals only");

    printf("Sharing\n");
    std::wstring file, name;
    check(exportPreset(L"salon", file) && file == L"salon.forceinput", "exported");
    check(importPreset(root + L"\\desktop\\" + file, name) && name == L"salon (2)", "imported beside the first one");
    if (isolated) {
        CreateDesktopW(L"test", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        SetThreadDesktop(OpenDesktopW(L"test", 0, FALSE, GENERIC_ALL));
        const HWND w = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
        check(copyPreset(L"salon", w) && pastePreset(w, name) && name == L"salon (3)", "copied as text, pasted");
        check(loadPreset(name) && g_settings.deadLeft == 12, "the pasted one says the same");
    } else printf("  [--] no separate clipboard here: copy and paste not tested\n");
    std::vector<int> v;
    int mode = 0;
    check(readPresetText(L"```\nForceInput preset 1\nName=A/B\nMode=2\nDeadZoneLeft=9999\nIfUnplugged=-4\nMenuKey=27\nDeadZoneRight=abc\nrubbish\n```", name, mode, v) && name == L"AB" && mode == 2, "text pasted from a chat is understood");
    bool sane = true;
    for (int i = 0; i < kFieldCount; i++) sane &= v[(size_t)i] >= kFields[i].min && v[(size_t)i] <= kFields[i].max;
    check(sane, "wild values are brought back within bounds");
    put(root + L"\\bad.forceinput", "MZ\x90 this is not a preset");
    put(root + L"\\big.forceinput", "ForceInput preset 1\r\n" + std::string(100000, 'x'));
    check(!importPreset(root + L"\\bad.forceinput", name) && !importPreset(root + L"\\big.forceinput", name) && !importPreset(root + L"\\none.forceinput", name), "anything else is refused");
    const size_t count = listPresets().size();
    check(deletePreset(L"salon") && listPresets().size() == count - 1, "deleted");

    printf("Dead zones\n");
    uint8_t r[78] = {1, 0x80 + 10, 0x80 - 8, 255, 0x80};
    r[8] = 8;
    applyDeadZones(PAD_DUALSENSE, r, 64, 15, 15);
    check(r[1] == 0x80 && r[2] == 0x80 && r[3] == 255 && r[4] == 0x80, "DualSense: drift removed, full push kept");
    uint8_t t[78] = {0x31, 1, 0x80 + 60, 0x80, 0x80, 0x80};
    applyDeadZones(PAD_DUALSENSE, t, 78, 10, 0);
    uint32_t crc, want;
    memcpy(&crc, t + 74, 4);
    uint8_t whole[75] = {0xA1};
    memcpy(whole + 1, t, 74);
    want = crc32(0, whole, 75);
    check(t[2] > 0x80 && t[2] < 0x80 + 60 && crc == want, "DualSense Bluetooth: eased and sealed again");
    uint8_t still[78], copy[78];
    memcpy(copy, r, 78); memcpy(still, r, 78);
    applyDeadZones(PAD_DUALSENSE, still, 64, 0, 0);
    check(!memcmp(copy, still, 78), "0 %: the report is not touched");

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
