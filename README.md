# SmashSet Forever

**SmashSet Forever** is an open-source, legal, asset-free, **independent C++20 engine reimplementation** of the 2000–2003 Japanese freeware PC game *SmashSet* (`SmashSet.exe`), licensed under the **GNU Affero General Public License v3.0 (AGPLv3)**.

> [!IMPORTANT]
> **Legal & Copyright Notice**: This repository contains **zero original game assets, binaries, graphics, audio, or save data**. You must supply your own legal copy of the original *SmashSet* `Data/` directory to run the game. The engine is written from scratch in modern C++20 from reverse-engineered behavioral and file-format specifications (no copied or 1:1-translated decompiled code).
>
> **SmashSet Forever** is an unofficial, independent open-source project and is not affiliated with, sponsored by, or endorsed by the original author of *SmashSet*. All original game assets and trademarks remain the property of their respective owner.

---

## Project Goals

- **Pixel- & Gameplay-Exact**: Reproduce original rendering, physics, timing, audio triggers, and menu behavior from reverse-engineered specifications.
- **Original Save Compatibility**: Read and write original *SmashSet* `Save/*.sav` files (`GameData.sav`, `KeyConf.sav`, `KeyItemSet.sav`, `Ranking.sav`) cleanly without polluting their binary formats; store SmashSet Forever additions separately in `Save/forever.dat`.
- **Cross-Platform by Design**: Pure C++20 core (`src/core/`, `src/game/`, `src/translations/`) decoupled from an **SDL3** callback host (`src/platform/`), targeting **Windows**, **Linux**, **macOS**, and prepared for **Browser (WebAssembly/Emscripten)** and **Android**.
- **Independent & Testable**: Headless software framebuffer and deterministic fixed-timestep tests run without graphics hardware or original assets.

---

## Building & Testing (Windows / MinGW)

Prerequisites: CMake >= 3.24, Ninja, C++20 compiler (tested with w64devkit GCC 16.2.0), and network access on initial configure for CMake `FetchContent` to download SDL3 (`release-3.4.20`).

```powershell
cmake --preset win-mingw-debug
cmake --build --preset win-mingw-debug
ctest --preset win-mingw-debug --output-on-failure
```

### Building the executable (`smashset.exe`)

```powershell
# Optimized Release build (recommended for playing):
cmake --preset win-mingw-release
cmake --build --preset win-mingw-release --target smashset
# Output: build\win-mingw-release\smashset.exe

# Debug build (with debug symbols, larger exe):
cmake --preset win-mingw-debug
cmake --build --preset win-mingw-debug --target smashset
# Output: build\win-mingw-debug\smashset.exe
```

`smashset.exe` is statically linked against SDL3 (no extra DLLs required). It never contains original game assets: place it anywhere and pass `--data-dir` pointing to your own *SmashSet* folder (the one containing `Data/`, `Save/` and `SmashSet.exe`), or set `SMASHSET_DATA_DIR`.

## Running the game

Point the executable at an existing *SmashSet* directory (containing `Data/`):

```powershell
.\build\win-mingw-debug\smashset.exe --data-dir C:\path\to\SmashSet
```

Useful CLI options:
- `--data-dir <path>`: Explicit directory containing `Data/` (can also be set via `SMASHSET_DATA_DIR`; falls back to `./Data` or `./_original_gamefiles` in local dev).
- `--lang <en|ja>`: Select initial UI language (`en` default, or `ja` to extract original Shift-JIS text from `SmashSet.exe` at runtime; can also be toggled live with `F2`).
- `--debug`: Enable one-way Debug Unlock Mode (unlocks all Play modes and Key Items in memory; suppresses disk save writes). Can also be activated on the Main Menu by typing `smashdebug`.
- `--infinite-items`: Enable the one-way infinite Key Items cheat (hotbar `1`-`8` consumables and passive shields never lose charges). Can also be activated at any time (menu or live in TRIAL) by typing `smashitem`. Does not unlock content and does not block saves.
- `--smoke-frames <N>`: Render `N` frames and exit cleanly (for automated verification; suppresses shutdown save writes).
- `--play-midi`: Allow MIDI sequencer playback even during `--smoke-frames`.
- `--no-audio`: Disable both MIDI BGM and SDL3 SFX playback.

### Controls, Gamepads & Debug Overlays
- **Keyboard-Free 2-Player Gamepad Support**: Plug in up to two controllers via `SdlGamepadManager` (`src/platform/input/sdl_gamepad_manager.cpp`, powered by SDL3's cross-platform Gamepad API for **Windows, Linux, macOS, Browser/WASM, and Android** with hot-plug and automatic focus-loss input clearing):
  - **D-Pad / Left Stick**: Move menu cursor, aim sight, or paddle (and cycle slots `1`–`8` inside `KEY-ITEM` left/right).
  - **A / Y (South / North)**: Confirm menu option, toggle Aim Sight / launch serve, or assign Key Item in `KEY-ITEM`.
  - **B (East)**: Cancel / go back / pause.
  - **START**: Confirm in menus, Pause/Resume during Trial/VS gameplay, or Save & Exit in `KEY-ITEM`.
  - **LB / RB (Left / Right Shoulder)**: Cycle selected Key Item hotbar slot `1`–`8` (renders a yellow highlight frame around the active slot when a gamepad is connected).
  - **X / RT (West / Right Trigger)**: Use the highlighted hotbar Key Item in Trial mode (or assign/toggle slot in `KEY-ITEM`).
  - **SELECT / BACK**: Toggle live `EN` / `JA` language (equivalent to `F2`).
- **Full Screen Mode**: Toggle `OPTION -> Full Screen` in-game (saved in `Save/forever.dat` without touching original `.sav` files); fullscreen automatically hides the mouse cursor.
- **Global Diagnostic Overlays & Easter Egg** (matching `SmashSet.exe`):
  - `Right Alt + Numpad 1`: Toggle live `FPS : <N>` counter at `(550, 20)`.
  - `Right Alt + F11`: Toggle the 4-frame colored corner spinner at `(624, 464)`.
  - **Mouse Click Easter Egg**: Left- or right-clicking the game window prints the original `"Mouse is not used"` (`"マウスは使用しません"` / rare kaomoji variants at 1% chance) notice in the message log.

---

## Documentation

- [`AGENTS.md`](AGENTS.md) — Rules, legal/reimplementation policy, branch workflow, and toolchain guide
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — Layered design, SDL3 callbacks, rendering, and audio strategy
- [`docs/SAVEDATA.md`](docs/SAVEDATA.md) — Original `Save/*.sav` formats, `Save/forever.dat`, and Debug Unlock Mode
- [`docs/STYLE_GUIDE.md`](docs/STYLE_GUIDE.md) — C++20 coding conventions and determinism rules
- [`docs/ROADMAP.md`](docs/ROADMAP.md) — Phased reimplementation plan
- [`docs/re/binary_overview.md`](docs/re/binary_overview.md) — Reverse-engineering baseline for `SmashSet.exe`
