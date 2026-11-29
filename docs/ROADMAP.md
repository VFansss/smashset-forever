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

## Phase 2 — Menus, Save Files & Audio SFX (Complete)

- [x] Reverse engineer bitmap font rendering (`Font1..4.bmp`, `FontMini.bmp`), scrolling background (`CBgScroller`), morphing window (`CMenuWindow`), and description log (`CMessageLog`).
- [x] Implement exact binary parsers/serializers for `Save/GameData.sav`, `Save/Ranking.sav`, and `Save/KeyItemSet.sav`, plus `docs/SAVEDATA.md`.
- [x] Enforce **Original Save Compatibility Invariant**: read/write original `Save/*.sav` files cleanly without ever polluting their binary layouts; persist SmashSet Forever settings (`language`, future engine options) exclusively in `Save/Forever.dat`.
- [x] Implement main menu (`TitleScene`), inner play mode menu (`PlayModeSelectScene` with unlock gating), BGM switching (async non-blocking Win32 MCI worker thread), and clean exit (`EXIT` / `ESC`).
- [x] Add cross-platform `.wav` sound effect playback via SDL3 for all 51 `Data/WAVE/*.wav` files.
- [x] Add key-value localization (`src/translations/`: `EN` default + runtime PE VA extraction for original `JA`), live `F2` language toggle, and 1:1 Windows `"ＭＳ ゴシック"` outlined text renderer.
- [x] Implement `OptionScene` (live sight/BGM/render-mode toggles + `GameData.sav` persistence), `KeyItemScene` (green carpet grid, all 30 Key Item icons/descriptions, `1`–`8` slot assignment + `KeyItemSet.sav` persistence), and one-way Debug Unlock Mode (`--debug` / `"smashdebug"` with disk-save suppression).
- [x] Implement `KeyConfScene` (`Save/KeyConf.sav` 6-step capture wizard + `OK`/`AGAIN`/`EXIT`), `CVsMenuScene`, `CVsRuleScene`, and `CVsHud` (`FontM1.bmp` at `(400, 30)`; RE audit confirmed `FontM3.bmp` is unused and `PlayModeSelectScene` is the sole Ranking display).

## Phase 3 — Gameplay Physics, Stages, Items & Bosses (Complete)

- [x] Reverse engineer ball movement, fixed/floating-point precision, paddle collision, smash/aim sight mechanics (`SightP1.bmp`, `SightP2.bmp`), and bounce angles.
- [x] Reverse engineer block layouts, stage themes (`Palette`), bomb chain reactions, and all item effects (`Item_*.bmp`).
- [x] Reverse engineer and implement all single-player modes (`TRIAL`, `SPEED`, `PANIC`, `GUN`), all bosses (`BigEye1..4`, `SmallEye`, `Ryman1..4`, `UFO1/2`, `Gray1/2`, `Marble_GunBoss`), trophies (`UFO`, `Eye`, `Ryman`, `End`), and complete two-player local `VS` mechanics (`NORMAL`, `SPEED`, `PANIC`, `GUN`, `SURVIVAL`).
- [x] Build deterministic replay and unit tests verifying physics, bosses, modes, KeyConf, and VS scoring parity.

## Phase X — Bugfix & Polishing (Complete)

- [x] Stop active stage BGM upon stage clear so `Clear.wav` plays cleanly without overlap, and restart the next stage's BGM from position 0 after tick 279 (`trial_session.cpp`).
- [x] Eliminate extra startup delay before main menu BGM begins playing by caching persistent Win32 MCI aliases (`win32_midi_music_player.cpp`) and preloading `Title.mid` early in `SDL_AppInit` ahead of WAV loading and window creation (`main_sdl3.cpp`).
- [x] Play the `Bomb1` explosion sound when the `BallBomb` Key Item is used (original `0x00410657` plays it once after detonating around every ball).

## Phase 4 — Remaining Original Parity

- [x] Increment `GameData+0x04` total play-time frames (`play_time_frames`) each tick and flush `GameData.sav`, `KeyConf.sav`, and `Ranking.sav` on clean application exit (`CGameMain::Shutdown`).
- [x] Add 2-player Gamepad / Joystick support via the SDL3 Gamepad API (`SdlGamepadManager` in `src/platform/input/` + semantic `InputState::pads`), supporting keyboard-free menus, `LB`/`RB` + `X`/`RT` Key Item hotbar 1–8 with visual highlight frame, `START` pause/confirm, `BACK` language toggle, and focus-loss reset across PC/WASM/Android.
- [x] Implement global debug overlays (`Right Alt+Numpad1` FPS counter at `(550, 20)`, `Right Alt+F11` debug spinner toggle at `(624, 464)`) and the mouse-click easter egg message (`"マウスは使用しません(ﾟ∀ﾟ)"` / `"Mouse is not used"` with 1% rare variants), plus full RE documentation (`docs/re/engine_core.md`, `README.md`).
  - [x] *Scope note honored*: `Right Alt+F9` fullscreen hotkey, `Alt+F12` / `Right Ctrl+F11` instant exit, and `Right Alt+F10` frame-step pause omitted per owner note and documented in `docs/re/engine_core.md`.
- [x] Cross-platform startup & display polish: `"Now Loading..."` splash screen, `OPTION -> Full Screen` toggle persisted cleanly in `Save/Forever.dat` (syncing fullscreen window state & cursor hiding in `main_sdl3.cpp`), fully WASM/Linux/Android compatible with zero Win32-specific host hacks.
  - [x] *Scope notes honored*: omitted file-based `window`/`Window.txt` check, omitted Win32 `FindWindowA` single-instance lock, and deferred application icon extraction to Phase A-0.
- [x] Reconcile legacy documentation notes in `docs/re/engine_core.md` (`Right Alt+F9` / `Right Ctrl+F11` / `Right Alt+F10` hotkey behavior, `CScene` base class naming, mouse easter egg, `play_time_frames`, joystick channels), `docs/re/resources.md`, and `docs/SAVEDATA.md`.

## Phase A — Cross-Platform Expansion & Parity Verification

### -1 - Build Orchestrator, Metadata & Monorepo Foundations (Complete)

- [x] Add a single-source-of-truth project metadata & typed links manifest ([`config/project_info.json`](../config/project_info.json) backed by [`config/project_info.schema.json`](../config/project_info.schema.json)): canonical semantic version + typed external links (`repository`, `official`, `download`, `donation`, etc.) automatically propagated into Markdown docs, C++ build metadata (`kProjectLinks`), the WASM web shell, and Android resources.
- [x] Implement a pure Python 3 standard-library CLI & interactive orchestrator at repo root ([`build.py`](../build.py), zero `pip` dependencies via declarative `argparse`, `@dataclass`, and optional TTY menu):
  - [x] Fast selective local builds or matrix (`--target win|linux|macos|wasm|android|all`, `-c debug|release|both`, `test`, `smoke`, `sync`, `info --link-type`).
  - [x] Version stamping & bump helper (`bump` / `sync`) updating `CMakeLists.txt` (dynamically via `config/project_info.json`) and docs consistently (`web/` and `android/` ready for Phase A-1 / A-3).
  - [x] Produce 100% **asset-free** public distributable packages by default (`--package` -&gt; `dist/`, compatible with AGPLv3 and freeware redistribution rules).
  - [x] Provide an explicit opt-in `--private-bundle <zip|dir>` flag generating personal standalone builds strictly inside gitignored `build/private/` (never writing original bytes into `src/` or Git, marked `PRIVATE BUILD — DO NOT REDISTRIBUTE`).
- [x] Unify asset loading behind `IAssetSource` / VFS (`read_bytes(rel_path)`): directory on disk, user-supplied `.zip` at first run (via portable in-memory ZIP reader), or opt-in private bundle — preserving single runtime extraction logic for BMP/WAV/MIDI/`Palette`/stage patterns/249 JA strings across PC, WASM, and Android.
- [x] Establish monorepo top-level layout (`config/`, `tools/`, `src/{core,game,translations,platform}`, `web/`, `android/`, `packaging/`, `tests/`).

### 0 - Platform parity (Complete)

- [x] Replace Win32 CP932 (`MultiByteToWideChar(932)`) Shift-JIS decoder with a portable Shift-JIS -&gt; UTF-8 lookup table (`src/core/shift_jis.cpp` via `tools/generate_cp932_table.py`) so runtime Japanese extraction from `SmashSet.exe` works identically across all platforms (including extracting the PE32 window icon at runtime via `src/core/pe_icon.cpp` on desktop targets).
- [x] Expand localization pipeline: built-in **Italian (`it`)** translation (`src/translations/translations_it.hpp`), separate non-game **Japanese extra UI labels** (`src/translations/translations_ja_extra.hpp`), external `Lang/*.txt` / `Lang/*.lang` translation loading via `IAssetSource` / disk, `F2` / `Language` row cycling inside `OptionScene`, and `Save/Forever.dat` persistence without altering the 13-byte `Save/GameData.sav` layout.
- [x] Keep native Windows `"ＭＳ ゴシック"` GDI renderer (`Win32GdiTextRenderer`) on Windows by default while implementing a portable software Unicode/Japanese/Italian rasterizer (`SoftwareTextRenderer` backed by compressed GNU Unifont JP `16.0.04` in `src/core/unifont_jp_data.cpp`, with opt-in `--software-text` on Windows) for Linux, macOS, Browser (Emscripten/WASM), and Android.
- [x] Keep native Win32 MCI sequencer (`Win32MidiMusicPlayer`) on Windows by default while implementing a portable in-memory General MIDI synthesizer (`MidiSynthesizer` + `SdlMidiMusicPlayer` via `SDL_AudioStream`, with opt-in `--synth-midi` on Windows) for Linux, macOS, Browser (Emscripten/WASM), and Android.

### 1 - WASM/Browser (Complete)

- [x] Add Emscripten (WebAssembly) CMake presets (`wasm-debug` / `wasm-release`, `SDL_PTHREADS=OFF`, `SDL_EMSCRIPTEN_PERSISTENT_PATH=/storage`), `build.py` toolchain auto-detection + `serve` / `--single-file`, `web/` HTML/CSS/JS shell (synced `project_info.json` archive links, drag-and-drop `SmashSet.zip` with IndexedDB cache, `IDBFS` saves + `.sav` export/import, and `window.SmashSetWeb` telemetry/save bridge) running directly on `ZipAssetSource` + WebGL + WebAudio.

### 2 - Linux/MacOS

- [ ] Verify native builds and asset resolution on Linux
- [ ] The same, for MacOS

### 3 - Android

- [x] Android SDL3 packaging in `android/` (Gradle wrapper + AGP, minSdk 29 / Android 10, `libmain.so` with SDL3
  linked statically, 16 KB page aligned), version and links from `config/project_info.json`.
- [x] First-run `.zip` import through the system file picker (no storage permission), with the download links
  and a "Change game files" launcher shortcut.
- [x] Touch controls in the 16:9 side bands (hold-and-drag Key Item chords with equipped item icons, hold-to-back),
  controllers with the same layout as the web/desktop versions, saves flushed when the app goes to the background.
- [x] Web-styled app menu (steps, PLAY, links, About), in-game EXIT back to it, English/Italian/Japanese.
- [x] `build.py -t android` (arm64 / x86_64 / universal profiles), required CI job (debug APK artifact + lint) and a
  required signed universal APK (`android-universal-release`) in every tagged release, with Gradle/ccache caches.
- [x] Verified on a real device (Retroid Pocket 6, touch and built-in controls); the CI Android job is required.

## Phase B — CI/CD, Web Hosting & Releases

- [x] Named build profiles in [`config/build_profiles.json`](../config/build_profiles.json) (`py build.py profiles`, `py build.py build --profile <name>`) so local and CI builds stay explicit and minimal.
- [x] CI workflow (`ci-test` profile): host **Release-only** build + unit tests on push/PR. Debug builds are local-only and excluded from CI.
- [x] GitHub Pages deploy workflow on push to `master` (`ci-web` profile): multi-file WASM release only; single-file builds are excluded from Pages.
- [x] Tag-driven GitHub Release workflow (`vX.Y.Z` tag, `release` profile): verify tag matches `config/project_info.json`, attach asset-free packages; `-suffix` or non-`master` tags become pre-releases. Single-file HTML stays local-only.
- [x] Make the repository public after the pre-publication audit items are resolved.
- [ ] Fix Linux-only unit test failure (`tests/test_singleplay_modes.cpp:197`, SPEED BigEye3 stage never reaches `GameClear`; suspected cross-platform `std::sin`/`std::cos` libm divergence in physics) and make Linux a required CI/release job again.
- [ ] After CI is green on `master`, add a `required_status_checks` rule to `.github/rulesets/master-require-pr.json`.
- [x] Generate platform icons from [`media/logo.svg`](../media/logo.svg) with `py build.py icons` (Windows `.ico` embedded in `smashset.exe`, Linux hicolor PNGs, macOS `.icns`, Android legacy `mipmap` launcher icons, web favicon/touch icons).
- [ ] Icons follow-ups: Linux `.desktop` entry, macOS `.app` bundle, Android adaptive/monochrome icon.
