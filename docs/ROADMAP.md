# Roadmap — SmashSet Forever

## Phase 0 — Bootstrap & Windows POC (Complete)
- [x] Establish repository hygiene (`.gitignore`, `.gitattributes`, `.editorconfig`, `.clang-format`), `AGENTS.md`, architecture, style guide, and initial RE baseline.
- [x] Configure CMake + Ninja + C++20 build with `FetchContent` for SDL3.
- [x] Implement `src/core/` foundation: `Framebuffer`, `BmpLoader` (1/4/8/24-bit BI_RGB), `PaletteConfig`, `AssetLocator`, and `Engine`.
- [x] Implement `src/platform/` SDL3 callback host (`--data-dir`, `--smoke-frames`, `--play-midi`) and Win32 MCI MIDI POC player.
- [x] Pass headless unit test suite (including optional verification against all local `_original_gamefiles` BMPs and `Palette`) and SDL3 smoke run.

## Phase 1 — Core Engine, Display & Input Reverse Engineering (Complete)
- [x] Reverse engineer `SmashSet.exe` startup (`0x00462914` -> `WinMain`), DirectDraw surface configuration (`640x480`, `16 bpp`), `RGB(0,0,0)` color-key convention, and frame timing (`1000.0 / 60.0` ms via `timeGetTime`).
- [x] Reverse engineer `DirectInput` 4-state keyboard polling and `Save/KeyConf.sav` 16-byte scancode mapping.
- [x] Document complete 12-scene class/vtable hierarchy (`docs/re/engine_core.md`).
- [x] Map all preloaded sprite/WAV/MIDI resource IDs (`docs/re/resources.md`) and align `Engine` / `src/platform/` with `KeyStateTracker`, `KeyConf`, and audio event dispatch.

## Phase 2 — Menus, Save Files & Audio SFX (In Progress)
- [x] Reverse engineer bitmap font rendering (`Font1..4.bmp`, `FontMini.bmp`), scrolling background (`CBgScroller`), morphing window (`CMenuWindow`), and description log (`CMessageLog`).
- [x] Implement exact binary parsers/serializers for `Save/GameData.sav` and `Save/Ranking.sav`.
- [x] Implement main menu (`TitleScene`), inner play mode menu (`PlayModeSelectScene` with unlock gating), BGM switching, and clean exit (`EXIT` / `ESC`).
- [x] Add cross-platform `.wav` sound effect playback via SDL3 for all 51 `Data/WAVE/*.wav` files.
- [ ] Implement `KeyConfScene`, `KeyItemScene`, `OptionScene`, `Save/KeyItemSet.sav`, and in-game ranking views (`FontM1..3.bmp`).

## Phase 3 — Gameplay Physics, Stages, Items & Bosses
- [ ] Reverse engineer ball movement, fixed/floating-point precision, paddle collision, smash/aim sight mechanics (`SightP1.bmp`, `SightP2.bmp`), and bounce angles.
- [ ] Reverse engineer block layouts, stage themes (`Palette`), bomb chain reactions, and all item effects (`Item_*.bmp`).
- [ ] Reverse engineer boss behaviors (`UFO1/2.bmp`, `BigEye1..4.bmp`, `Ryman*.bmp`, bullets) and two-player / versus mechanics.
- [ ] Build deterministic replay tests verifying physics and scoring parity.

## Phase 4 — Cross-Platform Expansion & Parity Verification
- [ ] Verify native builds and asset resolution on Linux and macOS.
- [ ] Replace Windows-only MCI MIDI dependency with a portable music solution behind `IMusicPlayer`.
- [ ] Add Emscripten (WebAssembly) CMake preset and browser storage/virtual FS support.
- [ ] Add Android SDL3 packaging and touch/controller mapping.
