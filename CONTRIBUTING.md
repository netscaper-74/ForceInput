# Contributing

Everyone is welcome, in English or French.

**Most useful right now:** trying it with a real Xbox controller, a DualShock 4, or any controller over Bluetooth, and saying what happened in an issue, with `ForceInput.log`.

## Changing the code

1. Build and test: `.\build.ps1 -Toolchain <llvm-mingw>\bin -Test`
2. Add a test in `tests` when you change how input is filtered.
3. Keep the menu plain: a list, values on the right, no decoration.
4. New text goes in `src/text.h`, in the three languages.

| File | What it does |
|---|---|
| `src/filters.cpp` | The filters inside the Windows input functions |
| `src/pads.h` | Controller reports: read, put at rest, dead zones |
| `src/menu.cpp`, `src/ui.cpp` | The menu and its drawing |
| `src/presets.cpp` | Presets |
| `src/main.cpp` | Loading, settings, log |
| `installer/Setup.cs` | The installer |

## What will not be accepted

- Files, code or pictures taken from a game, a launcher or another mod
- Anything that gives an advantage online
- Network access, or recording what people type
