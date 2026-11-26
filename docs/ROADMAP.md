# Roadmap — SmashSet Forever

## Phase 0 — Bootstrap & Windows POC (Current)
- [x] Establish repository hygiene (`.gitignore`, `.gitattributes`, `.editorconfig`, `.clang-format`), `AGENTS.md`, architecture, style guide, and initial RE baseline.
- [ ] Configure CMake + Ninja + C++20 build with `FetchContent` for SDL3.
- [ ] Implement `src/core/` foundation: `Framebuffer`, `BmpLoader` (1/4/8/24-bit BI_RGB), `PaletteConfig`, `AssetLocator`, and `Engine`.
- [ ] Implement `src/platform/` SDL3 callback host (`--data-dir`, `--smoke-frames`, `--play-midi`) and Win32 MCI MIDI POC player.
- [ ] Pass headless unit test suite (including optional verification against all local `_original_gamefiles` BMPs and `Palette`) and SDL3 smoke run.

## Phase 1 — Core Engine, Display & Input Reverse Engineering
- [ ] Reverse engineer `SmashSet.exe` startup (`0x00462914` -> `WinMain`), DirectDraw surface configuration, logical resolution, color-key convention, and frame timing (`timeGetTime`).
- [ ] Reverse engineer `DirectInput` keyboard polling and `Save/KeyConf.sav` scancode mapping.
- [ ] Document screen state machine (`Title`, `Select`, `MainGame`, `KeyConf`, `Ranking`, `Clear`, `GameOver`).
- [ ] Replace provisional `640x480` / `60 Hz` POC constants with verified engine parameters.

## Phase 2 — Menus, Save Files & Audio SFX
- [ ] Reverse engineer bitmap font rendering (`Font*.bmp`, `FontM*.bmp`) and HUD panels (`Panel1.bmp`, `Panel3.bmp`, gauges).
- [ ] Implement exact binary parsers/serializers for `Save/*.sav` (`GameData.sav`, `KeyConf.sav`, `KeyItemSet.sav`, `Ranking.sav`).
- [ ] Implement title screen, mode/stage selection, key config screen, and high-score ranking screen.
- [ ] Add cross-platform `.wav` sound effect playback via SDL3 for the 51 `Data/WAVE/*.wav` files.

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
