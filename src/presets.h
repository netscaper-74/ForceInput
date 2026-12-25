// ForceInput - presets: named sets of settings, one small text file each.
//
// They live in Documents\ForceInput\Presets, so every launcher on the computer shares them and they
// survive a reinstall. Only the menu's thread uses these functions.
#pragma once
#include "state.h"
#include <string>
#include <vector>

namespace fi {

struct PresetFile { std::wstring name, path; int place = 0; };  // place: 0 Downloads, 1 Desktop

std::vector<PresetFile> listPresets();
std::vector<PresetFile> listImports();  // .forceinput files waiting in Downloads and on the Desktop

// Name of the last preset loaded or saved, empty if none; and whether settings moved since.
const std::wstring& currentPreset();
bool currentPresetChanged();
void restoreCurrentPreset();  // at start, from the settings file

bool savePreset(const std::wstring& name);  // new, or replaced
bool loadPreset(const std::wstring& name);
bool renamePreset(const std::wstring& from, const std::wstring& to);
bool deletePreset(const std::wstring& name);

bool exportPreset(const std::wstring& name, std::wstring& file);  // to the Desktop
bool copyPreset(const std::wstring& name, HWND owner);            // as text, on the clipboard
bool importPreset(const std::wstring& path, std::wstring& name);
bool pastePreset(HWND owner, std::wstring& name);

// For the tests as well.
constexpr size_t kNameMax = 32;
std::wstring cleanName(const std::wstring& raw);     // safe as a file name, never empty
std::wstring freeName(const std::wstring& wanted);   // "Name", or "Name (2)" when taken
std::wstring presetText(const std::wstring& name);   // current settings as text
bool readPresetText(const std::wstring& text, std::wstring& name, int& mode, std::vector<int>& values);
std::string utf8(const std::wstring& s);

}  // namespace fi
