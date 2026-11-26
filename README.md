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

## Running the Phase 0 POC

Point the executable at an existing *SmashSet* directory (containing `Data/`):

```powershell
.\build\win-mingw-debug\smashset.exe --data-dir C:\path\to\SmashSet
```

Useful CLI options:
- `--data-dir <path>`: Explicit directory containing `Data/` (can also be set via `SMASHSET_DATA_DIR`; falls back to `./Data` or `./_original_gamefiles` in local dev).
- `--lang <en|ja>`: Select initial UI language (`en` default, or `ja` to extract original Shift-JIS text from `SmashSet.exe` at runtime; can also be toggled live with `F2`).
- `--debug`: Enable one-way Debug Unlock Mode (unlocks all Play modes and Key Items in memory; suppresses disk save writes). Can also be activated on the Main Menu by typing `smashdebug`.
- `--smoke-frames <N>`: Render `N` frames and exit cleanly (for automated verification).
- `--play-midi`: Allow MIDI sequencer playback even during `--smoke-frames`.
- `--no-audio`: Disable both MIDI BGM and SDL3 SFX playback.

---

## Documentation

- [`AGENTS.md`](AGENTS.md) — Rules, legal/reimplementation policy, branch workflow, and toolchain guide
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — Layered design, SDL3 callbacks, rendering, and audio strategy
- [`docs/SAVEDATA.md`](docs/SAVEDATA.md) — Original `Save/*.sav` formats, `Save/forever.dat`, and Debug Unlock Mode
- [`docs/STYLE_GUIDE.md`](docs/STYLE_GUIDE.md) — C++20 coding conventions and determinism rules
- [`docs/ROADMAP.md`](docs/ROADMAP.md) — Phased reimplementation plan
- [`docs/re/binary_overview.md`](docs/re/binary_overview.md) — Reverse-engineering baseline for `SmashSet.exe`
