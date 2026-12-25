# Contributing

Everyone is welcome, in English or French.

**Most useful right now:** trying it with a real Xbox controller, a DualShock 4, or any controller over Bluetooth, and saying what happened in an issue, with `ForceInput.log`.

**Translations.** Except for English and French, they were written by an AI. If you speak one of the other languages, reading it once and fixing what sounds wrong is a real help: one file per language in `src/lang`, and `installer/Texts.cs` for the installer.

## Changing the code

1. Build and test: `.\build.ps1 -Toolchain <llvm-mingw>\bin -Test`
2. Add a test in `tests` when you change how input is filtered.
3. Keep the menu plain: a list, values on the right, no decoration.
4. New text goes in every file of `src/lang`: the compiler refuses a missing line, and the tests refuse a text that does not fit in the menu.
5. To add a language: copy `src/lang/en.h`, translate it, then add it to `src/text.cpp` (at the end of the list), to `kLanguageCount` in `src/text.h`, to `tests/preview.cpp` and to `installer/Texts.cs`.

| File | What it does |
|---|---|
| `src/filters.cpp` | The filters inside the Windows input functions |
| `src/pads.h` | Controller reports: read, put at rest, dead zones |
| `src/menu.cpp`, `src/ui.cpp` | The menu and its drawing |
| `src/text.cpp`, `src/lang` | The languages |
| `src/presets.cpp` | Presets |
| `src/main.cpp` | Loading, settings, log |
| `installer/Setup.cs`, `installer/Texts.cs` | The installer and its texts |

## What will not be accepted

- Files, code or pictures taken from a game, a launcher or another mod
- Anything that gives an advantage online
- Network access, or recording what people type
