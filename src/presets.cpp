// ForceInput - presets.
#include "presets.h"
#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <initguid.h>
#include <knownfolders.h>
#include <objbase.h>
#include <shlobj.h>

namespace fi {

static const wchar_t kExt[] = L".forceinput";
static const wchar_t kHeader[] = L"ForceInput preset";
static std::wstring g_current, g_snapshot;

std::string utf8(const std::wstring& s) {
    std::string out((size_t)WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], (int)out.size(), nullptr, nullptr);
    return out;
}
static std::wstring wide(const char* s, size_t n) {
    std::wstring out((size_t)MultiByteToWideChar(CP_UTF8, 0, s, (int)n, nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, s, (int)n, &out[0], (int)out.size());
    return out;
}

// ---------------------------------------------------------------- folders and files

static std::wstring knownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) out = p;
    CoTaskMemFree(p);
    return out;
}
static std::wstring presetFolder() {
    wchar_t other[MAX_PATH];  // the tests point it elsewhere
    const DWORD n = GetEnvironmentVariableW(L"FORCEINPUT_PRESETS", other, MAX_PATH);
    if (n && n < MAX_PATH) { CreateDirectoryW(other, nullptr); return other; }
    std::wstring f = knownFolder(FOLDERID_Documents);
    if (f.empty()) return f;
    f += L"\\ForceInput";
    CreateDirectoryW(f.c_str(), nullptr);
    f += L"\\Presets";
    CreateDirectoryW(f.c_str(), nullptr);
    return f;
}
static bool exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::wstring pathOf(const std::wstring& name) {
    const std::wstring f = presetFolder();
    return f.empty() ? f : f + L"\\" + name + kExt;
}

static bool readText(const std::wstring& path, std::wstring& out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    char data[8192];
    DWORD n = 0;
    const DWORD size = GetFileSize(f, nullptr);
    const bool ok = size && size <= sizeof(data) && ReadFile(f, data, size, &n, nullptr) && n == size;
    CloseHandle(f);
    if (!ok) return false;
    const size_t bom = n >= 3 && !memcmp(data, "\xEF\xBB\xBF", 3) ? 3 : 0;
    out = wide(data + bom, n - bom);
    return true;
}
static bool writeText(const std::wstring& path, const std::wstring& text) {
    if (path.empty()) return false;
    const std::wstring temp = path + L".new";
    const std::string data = utf8(text);
    HANDLE f = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    const bool ok = WriteFile(f, data.data(), (DWORD)data.size(), &n, nullptr) && n == data.size();
    CloseHandle(f);
    if (ok && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(temp.c_str());
    return false;
}

static void scan(const std::wstring& folder, int place, std::vector<PresetFile>& out) {
    if (folder.empty()) return;
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW((folder + L"\\*" + kExt).c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const std::wstring file = d.cFileName;
        const size_t e = file.size() - (ARRAYSIZE(kExt) - 1);
        if (file.size() < ARRAYSIZE(kExt) || _wcsicmp(file.c_str() + e, kExt)) continue;
        out.push_back({file.substr(0, e), folder + L"\\" + file, place});
    } while (out.size() < 200 && FindNextFileW(h, &d));
    FindClose(h);
}
static void sortByName(std::vector<PresetFile>& v) {
    std::sort(v.begin(), v.end(), [](const PresetFile& a, const PresetFile& b) { return CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) == CSTR_LESS_THAN; });
}
std::vector<PresetFile> listPresets() {
    std::vector<PresetFile> v;
    scan(presetFolder(), 0, v);
    sortByName(v);
    return v;
}
std::vector<PresetFile> listImports() {
    std::vector<PresetFile> v;
    scan(knownFolder(FOLDERID_Downloads), 0, v);
    scan(knownFolder(FOLDERID_Desktop), 1, v);
    sortByName(v);
    return v;
}

// ---------------------------------------------------------------- names

std::wstring cleanName(const std::wstring& raw) {
    std::wstring s;
    for (wchar_t c : raw) {
        if (c < 32 || c == 127 || wcschr(L"<>:\"/\\|?*", c)) continue;
        s += c;
    }
    auto trimEnd = [&] { while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); };
    while (!s.empty() && s[0] == L' ') s.erase(0, 1);
    if (s.size() > kNameMax) s.resize(kNameMax);
    if (!s.empty() && s.back() >= 0xD800 && s.back() < 0xDC00) s.pop_back();  // half an emoji
    trimEnd();
    // names Windows keeps for devices
    const std::wstring stem = s.substr(0, s.find(L'.'));
    for (const wchar_t* r : {L"CON", L"PRN", L"AUX", L"NUL"}) if (!_wcsicmp(stem.c_str(), r)) s = L"_" + s;
    if (stem.size() == 4 && iswdigit(stem[3]) && (!_wcsnicmp(stem.c_str(), L"COM", 3) || !_wcsnicmp(stem.c_str(), L"LPT", 3))) s = L"_" + s;
    return s.empty() ? L"Preset" : s;
}
std::wstring freeName(const std::wstring& wanted) {
    const std::wstring base = cleanName(wanted);
    std::wstring name = base;
    for (int i = 2; exists(pathOf(name)) && i < 1000; i++) {
        const std::wstring tail = L" (" + std::to_wstring(i) + L")";
        name = base.substr(0, kNameMax - tail.size()) + tail;
    }
    return name;
}

// ---------------------------------------------------------------- text form

static std::wstring settingsText() {
    std::wstring t = L"Mode=" + std::to_wstring((int)g_mode) + L"\r\n";
    for (int i = 0; i < kFieldCount; i++)
        if (kFields[i].inPreset) t += std::wstring(kFields[i].key) + L"=" + std::to_wstring((int)(g_settings.*kFields[i].value)) + L"\r\n";
    return t;
}
std::wstring presetText(const std::wstring& name) {
    return std::wstring(kHeader) + L" 1\r\nName=" + name + L"\r\n" + settingsText();
}

// Text from anywhere: unknown lines are skipped, numbers are kept within bounds.
bool readPresetText(const std::wstring& text, std::wstring& name, int& mode, std::vector<int>& values) {
    values.assign((size_t)kFieldCount, 0);
    for (int i = 0; i < kFieldCount; i++) values[(size_t)i] = kFields[i].fallback;
    mode = MODE_AUTO;
    bool header = false;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find(L'\n', at);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && iswspace(line.back())) line.pop_back();
        while (!line.empty() && iswspace(line[0])) line.erase(0, 1);
        if (!header) {  // the first real line says what this is; Discord code fences are fine
            if (line.empty() || line.rfind(L"```", 0) == 0) continue;
            if (line.rfind(kHeader, 0) != 0) return false;
            header = true;
            continue;
        }
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        const std::wstring key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == L"Name") { name = cleanName(value); continue; }
        wchar_t* stop = nullptr;
        const long n = wcstol(value.c_str(), &stop, 10);
        if (stop == value.c_str()) continue;
        if (key == L"Mode") mode = n >= 0 && n <= 2 ? (int)n : MODE_AUTO;
        for (int i = 0; i < kFieldCount; i++)
            if (kFields[i].inPreset && key == kFields[i].key) values[(size_t)i] = (int)std::clamp(n, (long)kFields[i].min, (long)kFields[i].max);
    }
    return header;
}

// ---------------------------------------------------------------- actions

static void setCurrent(const std::wstring& name) {
    g_current = name;
    g_snapshot = settingsText();
    WritePrivateProfileStringW(L"ForceInput", L"Preset", name.c_str(), g_ini);
}
const std::wstring& currentPreset() { return g_current; }
bool currentPresetChanged() { return !g_current.empty() && settingsText() != g_snapshot; }

void restoreCurrentPreset() {
    wchar_t name[64];
    GetPrivateProfileStringW(L"ForceInput", L"Preset", L"", name, 64, g_ini);
    std::wstring text, inside;
    int mode;
    std::vector<int> values;
    if (!name[0] || cleanName(name) != name || !readText(pathOf(name), text) || !readPresetText(text, inside, mode, values)) return;
    g_current = name;
    g_snapshot = L"Mode=" + std::to_wstring(mode) + L"\r\n";
    for (int i = 0; i < kFieldCount; i++)
        if (kFields[i].inPreset) g_snapshot += std::wstring(kFields[i].key) + L"=" + std::to_wstring(values[(size_t)i]) + L"\r\n";
}

bool savePreset(const std::wstring& name) {
    if (!writeText(pathOf(name), presetText(name))) { logLine("preset NOT saved (error %lu): %s", GetLastError(), utf8(name).c_str()); return false; }
    setCurrent(name);
    logLine("preset saved: %s", utf8(name).c_str());
    return true;
}
bool loadPreset(const std::wstring& name) {
    std::wstring text, inside;
    int mode;
    std::vector<int> values;
    if (!readText(pathOf(name), text) || !readPresetText(text, inside, mode, values)) { logLine("preset not readable: %s", utf8(name).c_str()); return false; }
    for (int i = 0; i < kFieldCount; i++)
        if (kFields[i].inPreset) g_settings.*kFields[i].value = values[(size_t)i];
    logLine("preset loaded: %s", utf8(name).c_str());
    setMode(mode, "preset");
    saveSettings();
    setCurrent(name);
    return true;
}
bool renamePreset(const std::wstring& from, const std::wstring& to) {
    if (from == to) return true;
    std::wstring text, inside;
    int mode;
    std::vector<int> values;
    if (!readText(pathOf(from), text) || !readPresetText(text, inside, mode, values)) return false;
    if (!MoveFileW(pathOf(from).c_str(), pathOf(to).c_str())) return false;
    // the name is written inside as well: keep both the same
    const size_t a = text.find(L"Name="), b = a == std::wstring::npos ? a : text.find_first_of(L"\r\n", a);
    if (b != std::wstring::npos) { text.replace(a, b - a, L"Name=" + to); writeText(pathOf(to), text); }
    if (g_current == from) { g_current = to; WritePrivateProfileStringW(L"ForceInput", L"Preset", to.c_str(), g_ini); }
    logLine("preset renamed: %s -> %s", utf8(from).c_str(), utf8(to).c_str());
    return true;
}
bool deletePreset(const std::wstring& name) {
    if (!DeleteFileW(pathOf(name).c_str())) return false;
    if (g_current == name) { g_current.clear(); g_snapshot.clear(); WritePrivateProfileStringW(L"ForceInput", L"Preset", L"", g_ini); }
    logLine("preset deleted: %s", utf8(name).c_str());
    return true;
}

bool exportPreset(const std::wstring& name, std::wstring& file) {
    wchar_t other[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"FORCEINPUT_EXPORT", other, MAX_PATH);
    const std::wstring folder = n && n < MAX_PATH ? std::wstring(other) : knownFolder(FOLDERID_Desktop);
    std::wstring text;
    if (folder.empty() || !readText(pathOf(name), text)) return false;
    file = name + kExt;
    for (int i = 2; exists(folder + L"\\" + file) && i < 1000; i++) file = name + L" (" + std::to_wstring(i) + L")" + kExt;
    if (!writeText(folder + L"\\" + file, text)) return false;
    logLine("preset exported: %s", utf8(file).c_str());
    return true;
}

static bool openClipboard(HWND owner) {
    for (int i = 0; i < 5; i++) { if (OpenClipboard(owner)) return true; Sleep(10); }
    return false;
}
bool copyPreset(const std::wstring& name, HWND owner) {
    std::wstring text;
    if (!readText(pathOf(name), text) || !openClipboard(owner)) return false;
    EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool ok = false;
    if (g) {
        if (void* p = GlobalLock(g)) { memcpy(p, text.c_str(), bytes); GlobalUnlock(g); ok = SetClipboardData(CF_UNICODETEXT, g) != nullptr; }
        if (!ok) GlobalFree(g);
    }
    CloseClipboard();
    if (ok) logLine("preset copied: %s", utf8(name).c_str());
    return ok;
}

static bool importText(const std::wstring& text, const std::wstring& fallback, std::wstring& name) {
    std::wstring inside;
    int mode;
    std::vector<int> values;
    if (!readPresetText(text, inside, mode, values)) return false;
    name = freeName(inside.empty() ? fallback : inside);
    // written again from what was understood, never copied as it came
    std::wstring clean = std::wstring(kHeader) + L" 1\r\nName=" + name + L"\r\nMode=" + std::to_wstring(mode) + L"\r\n";
    for (int i = 0; i < kFieldCount; i++)
        if (kFields[i].inPreset) clean += std::wstring(kFields[i].key) + L"=" + std::to_wstring(values[(size_t)i]) + L"\r\n";
    if (!writeText(pathOf(name), clean)) return false;
    logLine("preset imported: %s", utf8(name).c_str());
    return true;
}
bool importPreset(const std::wstring& path, std::wstring& name) {
    std::wstring text;
    if (!readText(path, text)) return false;
    std::wstring file = path.substr(path.find_last_of(L'\\') + 1);
    return importText(text, file.substr(0, file.find_last_of(L'.')), name);
}
bool pastePreset(HWND owner, std::wstring& name) {
    if (!openClipboard(owner)) return false;
    std::wstring text;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT))
        if (const wchar_t* p = (const wchar_t*)GlobalLock(h)) {
            text.assign(p, wcsnlen(p, std::min<size_t>(GlobalSize(h) / sizeof(wchar_t), 4096)));
            GlobalUnlock(h);
        }
    CloseClipboard();
    return importText(text, L"Preset", name);
}

}  // namespace fi
