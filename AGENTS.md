# AGENTS.md — SmashSet Forever

This document defines mandatory rules, architecture boundaries, legal and reimplementation policies, and toolchain conventions for all contributors and AI coding agents working on **SmashSet Forever**.

---

## 1. Mission & License

- **Mission**: Build a legal, asset-free, pixel-perfect **independent open-source C++20 engine reimplementation** of the 2000–2003 Japanese freeware PC game *SmashSet* (`SmashSet.exe`), running natively across **Windows, Linux, macOS**, and designed for **Browser (Emscripten/WebAssembly)** and **Android** targets.
- **License**: GNU Affero General Public License v3.0 (`AGPL-3.0`). See [`LICENSE`](LICENSE).

---

## 2. Legal & Reimplementation Policy

1. **No Original Assets or Binaries in Git**:
   - NEVER stage, commit, copy, or embed any file from `_original_gamefiles/`, `Data/`, `Save/`, `SmashSet.exe`, `D3D9.dll`, `dgVoodoo.conf`, `.sav`, `.mid`, or `.sf2` files.
   - `_original_gamefiles/` is for local reverse engineering and developer testing only and must remain ignored by `.gitignore`.
   - Exception: in-game screenshots of the engine running (README/docs gallery) are allowed under `media/screenshots/`. Keep them few, at native 640×480 resolution, and never commit extracted sprites, textures, or other raw asset files.
2. **Independent Engine Reimplementation (Not a Formal Clean-Room, Not a 1:1 Translation)**:
   - This project does **not** claim formal two-team "clean-room" isolation. Instead, it follows the standard open-source engine reimplementation model (comparable to OpenMW, OpenRCT2, OpenXCOM, and ScummVM).
   - Use reverse engineering (`Ghidra` / `REA`) to document verified behavioral specifications—virtual addresses (`0x004xxxxx`), data formats, state transitions, formulas, and invariants—under `docs/re/`.
   - Implement all code in `src/` and `tests/` as original, idiomatic C++20 with our own engine architecture from those documented specifications.
   - NEVER paste raw decompiled output (Ghidra C pseudocode or disassembly) or perform mechanical 1:1 line-by-line translations of decompiled functions into source files.
3. **Asset-Free CI / Test Compatibility**:
   - All default unit tests in `tests/` MUST compile and pass without `_original_gamefiles/` present.
   - Any developer test that inspects local original game assets MUST auto-skip cleanly when `_original_gamefiles/` does not exist on disk.

---

## 3. Language Policy

- All repository artifacts—documentation, source code, comments, tests, CMake scripts, and commit messages—MUST be written in **English**.
- Original Shift-JIS text or asset identifiers from the game may be quoted in `docs/re/` only when documenting original formats/filenames.

---

## 4. Git & Branching Policy

- **Branch Scope**: Never commit directly to `master`. Do each piece of work on a topic branch created from an up-to-date `master` (`feature/<topic>`, `fix/<topic>`, `docs/<topic>`, ...), or on the branch the project owner names. Changes reach `master` only through a pull request, opened when the owner asks.
- **Milestone Commits**: Commit autonomously at clean, verifiable milestones using Conventional Commits (`chore:`, `docs:`, `feat:`, `fix:`, `test:`, `refactor:`).
- **Pre-Commit Verification**: Always check `git status` and `git diff --cached --name-only` before every commit to guarantee zero leakage of `_original_gamefiles/` or `build/` artifacts.

---

## 5. Architecture Boundaries

1. **`src/core/` & `src/game/`** (`smashset_core`):
   - Pure standard **C++20** only.
   - **Zero** `<SDL3/...>`, `<windows.h>`, Win32, DirectX, or platform-specific headers.
   - Deterministic fixed-timestep simulation (`tick(InputState)` + `render()`), headless-testable without creating a window or audio device.
   - Software pixel-exact `Framebuffer` rendering (`Color32` RGBA8888 / indexed palette support).
2. **`src/platform/`** (`smashset_platform` + `smashset` entry):
   - Thin **SDL3** host using `SDL_MAIN_USE_CALLBACKS` (`SDL_AppInit`, `SDL_AppIterate`, `SDL_AppEvent`, `SDL_AppQuit`) for seamless portability across Windows, Linux, macOS, Emscripten/WebAssembly, and Android.
   - Decoupled audio interfaces such as `IMusicPlayer` (Win32 MCI sequencer for Windows MIDI POC; `NullMusicPlayer` on other platforms until future audio migration).
   - Win32 headers (`<windows.h>`, `<mmsystem.h>`) MUST be strictly isolated to Win32-only translation units and guarded with `WIN32_LEAN_AND_MEAN` and `NOMINMAX`.
3. **Asset Discovery (`AssetLocator`)**:
   - Runtime lookup order: `--data-dir <path>` -> `SMASHSET_DATA_DIR` -> current working directory (if `Data/BMP` exists) -> `./_original_gamefiles` (local dev fallback) -> working directory, then executable directory: `SmashSet.zip`, any other game `.zip` (must contain `Data/BMP/Palette`), or one subfolder level holding `Data/`.
   - Case-insensitive relative path resolution to ensure Linux/macOS compatibility regardless of case differences in original Windows path strings.

---

## 6. Coding & Safety Standards

- Follow [`docs/STYLE_GUIDE.md`](docs/STYLE_GUIDE.md).
- Compile all project targets with `-Wall -Wextra -Wpedantic` (or `/W4` on MSVC) and keep builds warning-free.
- **Character Classification Safety**: Original files (such as `Data/BMP/Palette`) contain Shift-JIS bytes with the high bit set (`>= 0x80`). NEVER pass a raw `char` to `std::isspace`, `std::isdigit`, or `std::tolower` (undefined behavior on signed `char`); always cast to `unsigned char` first or use explicit ASCII range checks.
- **BMP Binary Layout**: Windows BMP palettes are stored in `BGRA` byte order (not `RGBA`), with 4-byte padded row strides.

---

## 7. Local Windows Toolchain & Reverse-Engineering Environment

- **C++ Toolchain**: `g++` (w64devkit GCC 16.2.0), `cmake` (4.4.4), `ninja` in `PATH`.
- **Build & Test Commands**:
  ```powershell
  cmake --preset win-mingw-debug
  cmake --build --preset win-mingw-debug
  ctest --preset win-mingw-debug --output-on-failure
  ```
- **Android**: SDK in `%USERPROFILE%\tools\android-sdk` (`ANDROID_HOME`; NDK `29.0.14206865`, CMake `4.1.2`, `platforms/android-37.0`, emulator + `android-29` x86_64 image). Gradle runs on **JDK 21** (`C:\Program Files\Microsoft\jdk-21.0.13.102-hotspot`); `build.py` finds it by itself, so `JAVA_HOME` can stay on JDK 25 for Ghidra. Build with `py build.py build --profile dev-android-arm64` (owner's devices are arm64) or `dev-android-x86_64` (emulator); details in [`android/README.md`](android/README.md).
- **Python**: Invoke `py` (Python 3.13.9). Do NOT invoke `python`, which points to the Microsoft Store alias on this machine.
- **PowerShell Shims**: Local execution policy blocks `.ps1` wrappers (`npm.ps1`, `npx.ps1`, `rea.ps1`). Invoke `.cmd` equivalents (`npm.cmd`, `npx.cmd`, `rea.cmd`) when running Node/REA commands.
- **Reverse Engineering**:
  - Ghidra `12.2` is installed at `%USERPROFILE%\tools\ghidra_12.2_PUBLIC` (`GHIDRA_INSTALL_DIR`), using JDK 25 (`C:\Program Files\Microsoft\jdk-25.0.5.102-hotspot`).
  - Document all verified findings under `docs/re/` following [`docs/re/README.md`](docs/re/README.md).
  - **Local Gitignored RE Cache (`_re_scratch/`)**: When present locally, check `_re_scratch/` first for fast vertical-slice lookups instead of re-importing `SmashSet.exe` from scratch:
    - `_re_scratch/ghidra/smashset.gpr` — persistent Ghidra `12.2` project (re-query via `analyzeHeadless.bat _re_scratch/ghidra smashset -process SmashSet.exe -noanalysis`). If `_re_scratch/` is missing, regenerate it with the versioned tools in [`tools/re/`](tools/re/README.md) (`ExportSmashSetIndex.java` Ghidra post-script).
    - `_re_scratch/index/` (`functions.json`, `strings.json`, `imports.json`, `segments.json`) & `_re_scratch/decompiled/game/*.c` (`manifest.json`).
    - Lookup CLI: `py tools/re/query.py --stats | --func <addr|name> [--show] | --callers <addr> | --callees <addr> | --string <substr> | --grep <regex> | --imports <substr>`.
    - Strictly uphold Section 2: NEVER commit `_re_scratch/`, and NEVER copy/paste or mechanically 1:1-translate cached pseudocode into `src/`, `tests/`, or `docs/re/`.
