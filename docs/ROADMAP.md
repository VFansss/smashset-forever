# Roadmap — SmashSet Forever

## Phase 0 — Bootstrap & Windows POC (Complete)

- [x] Establish repository hygiene (`.gitignore`, `.gitattributes`, `.editorconfig`, `.clang-format`), `AGENTS.md`, architecture, style guide, and initial RE baseline.
- [x] Configure CMake + Ninja + C++20 build with `FetchContent` for SDL3.
- [x] Implement `src/core/` foundation: `Framebuffer`, `BmpLoader` (1/4/8/24-bit BI_RGB), `PaletteConfig`, `AssetLocator`, and `Engine`.
- [x] Implement `src/platform/` SDL3 callback host (`--data-dir`, `--smoke-frames`, `--play-midi`) and Win32 MCI MIDI POC player.
- [x] Pass headless unit test suite (including optional verification against all local `_original_gamefiles` BMPs and `Palette`) and SDL3 smoke run.

## Phase 1 — Core Engine, Display & Input Reverse Engineering (Complete)

- [x] Reverse engineer `SmashSet.exe` startup (`0x00462914` -&gt; `WinMain`), DirectDraw surface configuration (`640x480`, `16 bpp`), `RGB(0,0,0)` color-key convention, and frame timing (`1000.0 / 60.0` ms via `timeGetTime`).
- [x] Reverse engineer `DirectInput` 4-state keyboard polling and `Save/KeyConf.sav` 16-byte scancode mapping.
- [x] Document complete 12-scene class/vtable hierarchy (`docs/re/engine_core.md`).
- [x] Map all preloaded sprite/WAV/MIDI resource IDs (`docs/re/resources.md`) and align `Engine` / `src/platform/` with `KeyStateTracker`, `KeyConf`, and audio event dispatch.

## Phase 2 — Menus, Save Files & Audio SFX (In Progress)

- [x] Reverse engineer bitmap font rendering (`Font1..4.bmp`, `FontMini.bmp`), scrolling background (`CBgScroller`), morphing window (`CMenuWindow`), and description log (`CMessageLog`).
- [x] Implement exact binary parsers/serializers for `Save/GameData.sav`, `Save/Ranking.sav`, and `Save/KeyItemSet.sav`, plus `docs/SAVEDATA.md`.
- [x] Enforce **Original Save Compatibility Invariant**: read/write original `Save/*.sav` files cleanly without ever polluting their binary layouts; persist SmashSet Forever settings (`language`, future engine options) exclusively in `Save/forever.dat`.
- [x] Implement main menu (`TitleScene`), inner play mode menu (`PlayModeSelectScene` with unlock gating), BGM switching (async non-blocking Win32 MCI worker thread), and clean exit (`EXIT` / `ESC`).
- [x] Add cross-platform `.wav` sound effect playback via SDL3 for all 51 `Data/WAVE/*.wav` files.
- [x] Add key-value localization (`src/translations/`: `EN` default + runtime PE VA extraction for original `JA`), live `F2` language toggle, and 1:1 Windows `"ＭＳ ゴシック"` outlined text renderer.
- [x] Implement `OptionScene` (live sight/BGM/render-mode toggles + `GameData.sav` persistence), `KeyItemScene` (green carpet grid, all 30 Key Item icons/descriptions, `1`–`8` slot assignment + `KeyItemSet.sav` persistence), and one-way Debug Unlock Mode (`--debug` / `"smashdebug"` with disk-save suppression).
- [ ] Implement `KeyConfScene`, `CVsMenuScene`, and in-game ranking views (`FontM1..3.bmp`).

## Phase 3 — Gameplay Physics, Stages, Items & Bosses

- [ ] Reverse engineer ball movement, fixed/floating-point precision, paddle collision, smash/aim sight mechanics (`SightP1.bmp`, `SightP2.bmp`), and bounce angles.
- [ ] Reverse engineer block layouts, stage themes (`Palette`), bomb chain reactions, and all item effects (`Item_*.bmp`).
- [ ] Reverse engineer boss behaviors (`UFO1/2.bmp`, `BigEye1..4.bmp`, `Ryman*.bmp`, bullets) and two-player / versus mechanics.
- [ ] Build deterministic replay tests verifying physics and scoring parity.

## Phase X - Bugfix & polishing

- [ ] When you finish a level, the background music continue playing. The "new level music" play in the meanwhile, so the two musics overrides. In the original, only the "new level music" play. At the end, the normal level music start playing from scratch

- [ ] When you open the game, the main menu music takes few seconds more than usual to start playing. Check if it's normal / parity with original

## Phase A — Cross-Platform Expansion & Parity Verification

### 0 - Platform parity

- [ ] Design the script that will build the game for every platform, extracts/zip the game asset and pre-build things
- [ ] Replace Win32 CP932 (`MultiByteToWideChar(932)`) Shift-JIS decoder with a portable Shift-JIS -&gt; UTF-8 lookup table so runtime Japanese extraction from `SmashSet.exe` works cleanly across all platforms.
  - [ ] Don't: let the "build script" extract needed assets
- [ ] Expand localization pipeline: support external translation files, additional community languages (e.g., Italian), and a persistent `LANGUAGE` selector inside `OptionScene` stored in an engine config file without altering the 13-byte `Save/GameData.sav` layout.
  - [ ] Use forever.dat new savefile to store preferred language, if changes at least once

- [ ] Replace Windows-only GDI `"ＭＳ ゴシック"` text renderer (`Win32GdiTextRenderer`) with a portable software Japanese/Unicode rasterizer (e.g., Public Domain 16x16 bitmap font or `stb_truetype` font bundle) for Linux, macOS, Browser (Emscripten/WASM), and Android.
- [ ] Replace Windows-only MCI worker-thread music player (`Win32MidiMusicPlayer`) with a portable in-memory MIDI/audio synthesizer behind `IMusicPlayer` for Linux, macOS, Browser (Emscripten/WASM), and Android.

### 1 - WASM/Browser

- [ ] Add Emscripten (WebAssembly) CMake preset and browser storage/virtual FS support.

### 2 - Linux/MacOS

- [ ] Verify native builds and asset resolution on Linux
- [ ] The same, for MacOS

### 3 - Android

- [ ] Add Android SDL3 packaging and touch/controller mapping.

