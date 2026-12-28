![ForceInput V2: controller or keyboard and mouse, on any launcher with VISE](docs/logo-v2.png)

# ForceInput V2

**Controller or keyboard and mouse. Never both.**

Well, both if you want: "never both" is only the catchphrase. In **Automatic** mode you can use the controller and the keyboard and mouse, and the game follows the last one you touched.

A small plugin for GTA VI on PC for any launcher that has the VISE mod loader: VODKA, Vodka Continued, LarpMoreBetter, Clancy, Tequila and others. It cuts the device you are not using, so the game stops jumping from one to the other: no more cursor popping up in the middle of the screen, no more prompts changing because the desk moved.

**[Download V2](https://github.com/netscaper-74/ForceInput/releases/latest)** · [Français](README.fr.md)

## New in V2

- **20 languages**, in the menu and in the installer (2.1.0).
- **Every launcher that has VISE**: VODKA, Vodka Continued, LarpMoreBetter, Tequila and others. The installer looks for VISE, no longer for launcher names.
- **Clancy too**, with or without VISE: the installer knows its folders (2.1.1).
- **The installer finds your launcher by itself**, and tells you when VISE is missing.
- **The zip leaves the launcher's own files alone**: it no longer replaces its README, CHANGELOG and LICENSE.

Coming from 1.0.0? Close the game and install again: your presets and settings are kept. Everything is in the [changelog](CHANGELOG.md).

## What it does

![Main menu](docs/main-en.png)

| | |
|---|---|
| **Automatic** | The game follows the last device you touched, as without the mod. |
| **Controller only** | The keyboard and the mouse do nothing in the game. |
| **Keyboard and mouse only** | The controller stays connected, but does nothing in the game. |

- **Works on its own.** It does not edit any file of the game, the launcher or another mod.
- **Unplug, plug back in, keep playing.** The controller is found again and the mode is kept. Nothing to restart.
- **Presets.** Name them, load them, share them as a file or as text.
- **PlayStation and Xbox controllers**, and those the launcher reads through SDL.
- **20 languages**, following the language of Windows, or the one you choose in **Options > Language**.

## Requirements

- Windows 10 or 11, 64-bit
- A launcher with the VISE mod loader. LarpMoreBetter installs it from its **Mods** tab > **Install VISE**
- VODKA, Vodka Continued and Clancy also work without VISE

## Install

**With the installer.** Close the game, run `ForceInput-Setup.exe`, tick your launcher, click **Install**. If it is not in the list, open the launcher and run the installer again, or use **Add a folder...**

**By hand.** Extract the zip into the launcher's folder, the one with `vise_core.dll` (for LarpMoreBetter, that is `bin`). The file must end up in `plugins\ForceInput.asi`. With VODKA or Vodka Continued without VISE, put `ForceInput.asi` in the `mods` folder instead.

**Clancy**, by hand: `mods\vise\plugins` if you have VISE, `mods` if not. Never both.

**Victory Bogdy** uses ViceHook instead of VISE, and the installer does not handle it: put `ForceInput.asi` in its `mods` folder by hand. If F3 is already taken there, choose another key in Options.

**LarpMoreBetter** can also do it by itself: drop `ForceInput.asi` on its **Mods** tab.

![Installer](docs/setup.png)

## Use

| | Keyboard | Controller |
|---|---|---|
| Open the menu | **F3** | DualSense: **mute button**. Any controller: hold **L3 + R3** |
| Next mode | **F3** again | the same again |
| Move, change | Arrows | D-pad or left stick |
| Select / back | Enter / Esc | A or Cross / B or Circle |

While the menu is open, nothing you press reaches the game.

### Presets

![Presets](docs/presets-en.png)

**Presets > Save current settings** creates one, and you type its name. With a controller: up and down change the letter, right adds one, left removes one.

Open a preset to load, replace, rename, copy, export or delete it.

- **Export to the Desktop** writes a `.forceinput` file.
- **Copy as text** puts it on the clipboard, ready to paste in a chat.
- **Import** takes the copied text, or any `.forceinput` file in Downloads or on the Desktop.

Presets are stored in `Documents\ForceInput\Presets` and shared by all your launchers. They hold the mode, the dead zones, what happens when the controller is unplugged, and the cursor, F-key, mouse and notification options. The menu key, the language and the menu size stay yours.

### Controller

![Controller](docs/controller-en.png)

- **Detect the controller again**, if it stopped answering.
- **If it is unplugged**: wait for it, or allow the keyboard in the meantime.
- **Dead zones** for each stick, with its position shown live. Against drift.

### Options

![Options](docs/options-en.png)

### Languages

![English, French, Spanish, German, Italian, Portuguese, Dutch, Polish, Russian, Ukrainian, Turkish, Arabic, Hindi, Thai, Vietnamese, Indonesian, Simplified and Traditional Chinese, Japanese, Korean](docs/languages.png)

The menu opens in the language of Windows. To change it: **Options > Language**, where each one is written in its own words. In Arabic, the menu reads from right to left.

Except for English and French, the translations were written by an AI and have not been read by native speakers yet. If something sounds wrong in yours, say so in Issues, or fix it in [`src/lang`](src/lang).

Known limit: preset names cannot be typed with a Chinese, Japanese or Korean input method. Latin letters work, and so do names that come with an imported preset.

## Settings file

`ForceInput\ForceInput.ini`, beside the plugin. `ForceInput.log` in the same place says what was detected and every change of mode or preset. It never contains what you type.

## Uninstall

`ForceInput-Setup.exe` > **Remove**, or delete `ForceInput.asi` and the `ForceInput` folder beside it. Your presets stay in `Documents\ForceInput`.

## What has been tested

| | |
|---|---|
| VODKA, Vodka Continued, LarpMoreBetter, Clancy, Tequila | In the game, with a DualSense on USB |
| Victory Bogdy (ViceHook) | In the game, with a DualSense on USB, installed by hand |
| Other launchers with VISE | Installer tested on copies of their folders, **not yet played with: feedback welcome** |
| Keyboard and mouse | Real input, every path below |
| DualSense on USB | Real controller: cut, restored, closed and reopened |
| Xbox | A simulated controller, also through VISE. **Not yet a real one: reports are welcome** |
| DualShock 4, Bluetooth | Made-up reports only |

Known limit: a mod that reads the controller through Microsoft GameInput still sees it in keyboard and mouse mode. The game itself does not.

## Troubleshooting

- **F3 does nothing.** Look at `ForceInput.log`. No file: the plugin is not loaded, check the folder. If another tool uses F3, change the key in Options.
- **The controller is not found.** Controller > Detect the controller again. The message says whether Windows sees it. If Windows does not, it is the cable, the port or Bluetooth.
- **I am locked out.** F3 always works, in every mode. Alt+Tab and Alt+F4 too.

## Antivirus warnings

ForceInput reads and filters input inside the game's process, which is also what some malware does, and it is not signed. An antivirus may therefore complain. The code is here, releases are built by GitHub from it, and `SHA256SUMS.txt` lets you check your download. If in doubt, build it yourself.

**Privacy.** No network access, no recording of keys. Outside the game's process, nothing is changed: your keyboard, mouse and controller work normally in every other program.

## How it works

Every program reads input through a handful of Windows functions. ForceInput places itself inside them, in the game's process only, and answers "nothing happened" for the device that is switched off:

- keyboard and mouse: raw input, key state, window messages, cursor position
- PlayStation: HID reports, put at rest but still alive (battery, motion), with the Bluetooth checksum redone
- Xbox: XInput in `System32`, behind any mod loader's own copy
- others: SDL3

A key held while switching gets released once, so nothing stays stuck.

Other mods can call `ForceInput_GetMode()` and `ForceInput_SetMode(int)`: 0 automatic, 1 controller, 2 keyboard and mouse.

## Building from source

You need Windows and [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw) (ucrt, x86_64).

```powershell
.\build.ps1 -Toolchain C:\llvm-mingw\bin -Test
```

The result is in `dist`. `-TestPad` also runs the tests that need a PlayStation controller on USB and drives the menu on screen for half a minute.

## Open source, for everyone

ForceInput is free and open. Use it, look at how it works, change it, build it into your own mod and share the result, without asking. The only condition is to keep the license text with the code. Ideas, fixes and reports are welcome in Issues and Pull requests: see [CONTRIBUTING.md](CONTRIBUTING.md).

**Made with an AI.** The code, the tests and this page were mostly written by [Claude](https://claude.com/claude-code), Anthropic's AI. The idea, the choices and the in-game testing come from a player who was tired of seeing the cursor pop up mid-game. Anthropic took no part in this project and does not endorse it.

## What is not in here

No game file, no launcher file, no code or picture taken from them or from another mod: only ForceInput's own code and MinHook. It does not download, unlock or patch the game, and gives no advantage in it. It is free, and meant for single-player only. Do not use it online.

## License

[MIT](LICENSE). It includes [MinHook](https://github.com/TsudaKageyu/minhook): see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Unofficial fan project, not affiliated with Rockstar Games, Take-Two, Sony, Microsoft or the launchers named here.
