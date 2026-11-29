# Architecture — SmashSet Forever

## 1. Design Goals

**SmashSet Forever** reimplements *SmashSet* (`SmashSet.exe`, 2003) as a deterministic, pixel-exact engine in modern **C++20**, structured so that:
1. All gameplay logic, asset parsing, and rasterization run identically on desktop, web, and mobile without OS dependencies.
2. Original game assets remain completely external to the repository and are discovered dynamically at runtime.
3. Verification relies on deterministic frame hashes, synthetic unit tests, and side-by-side comparison against recorded behavior of the original executable.

### Reimplementation Approach
**SmashSet Forever** is an **independent modern C++20 engine reimplementation** (comparable to OpenMW, OpenRCT2, or ScummVM), rather than a static instruction-level recompiler or a formal two-team clean-room project. Reverse engineering (`Ghidra` / `REA`) establishes exact behavioral and file-format specifications in `docs/re/`, and the engine itself is authored independently in idiomatic C++20 without copying or mechanically translating decompiled functions.

---

## 2. Layered Module Architecture

```text
+---------------------------------------------------------------+
|  src/platform/   (SDL3 Host & Platform Drivers)               |
|  - main_sdl3.cpp (SDL_MAIN_USE_CALLBACKS loop, input mapping) |
|  - audio/IMusicPlayer (Win32 MCI MIDI POC, NullMusicPlayer)   |
+-------------------------------+-------------------------------+
                                | depends on
                                v
+---------------------------------------------------------------+
|  src/game/       (Game States, Entities, Stages, Physics)     |
|  - (Added in Phase 1+)                                        |
+-------------------------------+-------------------------------+
                                | depends on
                                v
+---------------------------------------------------------------+
|  src/core/       (Pure C++20 Engine Primitives)               |
|  - Engine, Framebuffer, BmpLoader, PaletteConfig, AssetLocator|
+---------------------------------------------------------------+
```

### Layer Contracts
- **`src/core/` & `src/game/`**: Pure standard C++20. Zero platform/windowing/audio-SDK headers. Operates strictly via explicit `InputState` inputs, fixed-step `tick()`, and software rendering into `Framebuffer`.
- **`src/platform/`**: Owns the OS window, GPU upload of the software framebuffer, keyboard/controller mapping, high-resolution monotonic frame pacing, and platform audio backends.

---

## 3. Cross-Platform Target Matrix

| Platform | Window & Video | Input | Audio (SFX / Music) | Status |
| :--- | :--- | :--- | :--- | :--- |
| **Windows** | SDL3 (`SDL_MAIN_USE_CALLBACKS`) | SDL3 Keyboard / Gamepad | SDL3 (planned) / Win32 MCI MIDI | Phase 0 POC |
| **Linux** | SDL3 (`SDL_MAIN_USE_CALLBACKS`) | SDL3 Keyboard / Gamepad | Planned (`NullMusicPlayer` stub now) | Target |
| **macOS** | SDL3 (`SDL_MAIN_USE_CALLBACKS`) | SDL3 Keyboard / Gamepad | Planned (`NullMusicPlayer` stub now) | Target |
| **Browser (WASM)** | Emscripten + SDL3 callbacks | SDL3 Web events | Planned (WebAudio / WAV or synth) | Future |
| **Android** | SDL3 Android Activity (`GameActivity`, [`android/`](../android/README.md)) | Touch controls in the side bands / SDL3 Gamepad | SDL3 SFX + built-in MIDI synth | Phase A-3 (released) |

Using **`SDL_MAIN_USE_CALLBACKS`** avoids a blocking `while (running)` loop, which is required for clean browser (`requestAnimationFrame`) and Android lifecycle integration.

---

## 4. Software Rendering & Pixel-Perfect Presentation

The original 2003 executable uses **DirectDraw 7** (`DDRAW.dll`) with indexed BMP assets (1-bit, 4-bit, and 8-bit) and discrete 2D blits. Rather than trying to emulate legacy DirectDraw via shaders or floating-point quads:
1. `Framebuffer` maintains an exact CPU-side pixel buffer (`std::vector<Color32>`, default `640x480` pending Phase 1 RE verification of logical resolution and bit-depth rules).
2. All sprites, backgrounds, fonts, and effects are blitted pixel-for-pixel in integer coordinates with explicit color-key transparency.
3. Each frame is uploaded to a single streaming `SDL_Texture` configured with `SDL_SCALEMODE_NEAREST` and presented using `SDL_SetRenderLogicalPresentation(..., SDL_LOGICAL_PRESENTATION_LETTERBOX)`.
4. Because the entire image is produced in software memory, headless tests can compute a deterministic FNV-1a hash (`Framebuffer::fnv1a_hash()`) on any frame sequence without opening a display.

---

## 5. Original Windows API Mapping

Imports observed in `SmashSet.exe` map cleanly to modern replacements:

| Original 2003 Import | Original Role | SmashSet Forever Replacement |
| :--- | :--- | :--- |
| `DDRAW.dll` | Surface blits, color keys, palette/display mode | Software `Framebuffer` + `BmpLoader` + SDL3 streaming texture |
| `DINPUT.dll` | Keyboard polling (`KeyConf.sav` scan codes) | SDL3 scancode mapping -> deterministic `InputState` |
| `DSOUND.dll` | `.wav` sound effect mixing | SDL3 audio / software mixer (Phase 2) |
| `WINMM.dll` (`mciSendStringA`) | `.mid` background music playback | `IMusicPlayer` (`Win32MidiMusicPlayer` on Windows POC; portable backend later) |
| `WINMM.dll` (`timeGetTime`) | Frame pacing | `SDL_GetTicksNS()` fixed-timestep accumulator |
| `KERNEL32` / `USER32` / `GDI32` | Window lifecycle, file I/O, save files | SDL3 windowing + `std::filesystem` / `AssetLocator` |

---

## 6. Audio / MIDI Strategy

Per `Data/Help/Midi.html`, the original soundtrack (`Data/MIDI/*.mid`) was authored targeting a **Roland SC-88VL** (GS reset) module.
- **Windows POC (current scope)**: `Win32MidiMusicPlayer` invokes `mciSendStringW` (`type sequencer`) to play original `.mid` files directly on Windows with zero external audio dependencies.
- **Future cross-platform migration (out of scope for Phase 0)**: Replace or augment the Windows MCI driver behind `IMusicPlayer` (e.g., pre-rendered `.wav`/`.ogg` tracks or an embedded SoundFont synthesizer) for Linux, macOS, WebAssembly, and Android.

---

## 7. Verification Strategy

1. **Headless Unit Tests (`smashset_tests`)**: Verify BMP decoding, palette config parsing, case-insensitive asset lookup, framebuffer blits, and deterministic hashing in pure C++20.
2. **SDL3 Smoke Run (`--smoke-frames`)**: Verify window initialization, asset loading, fixed-timestep loop, texture upload, and clean shutdown from CLI.
3. **Deterministic Replay & Parity Checks (Phase 1+)**: Record frame hashes across scripted inputs and compare timing, physics coordinates, and pixel frames against the original 2003 executable.
