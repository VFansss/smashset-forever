# WebAssembly / Browser Build Guide (`wasm`)

**SmashSet Forever** compiles natively to **WebAssembly (WASM)** + **WebGL** + **WebAudio** via **Emscripten (`emsdk`)** and SDL3's `SDL_MAIN_USE_CALLBACKS`, with **zero asset bundling** in public builds.

---

## 1. Installing / Reinstalling Emscripten (`emsdk`)

Install `emsdk` **outside** the repository (e.g. `%USERPROFILE%\tools\emsdk` on Windows or `~/tools/emsdk` on Linux/macOS):

### Windows (PowerShell)

> [!NOTE]
> Local PowerShell execution policy often blocks `.ps1` scripts, and the bare `python` command on Windows may point to the Microsoft Store alias. Use `py` for the initial `emsdk.py` bootstrap; afterwards `emsdk` uses its own bundled Python automatically (`build.py` also populates `EMSDK_PYTHON` and `EMSDK_NODE` when invoking `emcc.exe`).

```powershell
git clone https://github.com/emscripten-core/emsdk.git %USERPROFILE%\tools\emsdk
py %USERPROFILE%\tools\emsdk\emsdk.py install latest
py %USERPROFILE%\tools\emsdk\emsdk.py activate latest
```

Verify detection in this repository:

```powershell
py build.py info
```

`build.py` automatically detects `EMSDK`, `emcc` in `PATH`, `%USERPROFILE%\tools\emsdk`, or `~/emsdk`. Notice that in Emscripten 7.x (`5.0+` compiler), Windows compiler entrypoints live at `%USERPROFILE%\tools\emsdk\upstream\emscripten\emcc.exe`.

### Linux / macOS

```bash
git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
cd ~/emsdk
./emsdk install latest
./emsdk activate latest
source ./emsdk_env.sh
```

To reinstall or update `emsdk` cleanly later, delete `%USERPROFILE%\tools\emsdk` (or run `git pull` + `py ...\emsdk.py install latest` + `activate latest`).

---

> [!NOTE]
> CI pins Emscripten **7.0.1** (`.github/actions/setup-build/action.yml`). Use the same version locally (`emsdk install 7.0.1` + `emsdk activate 7.0.1`) to reproduce CI builds exactly.

## 2. Building & Running in Browser

### Asset-free Public WASM Build

```powershell
# Configure + build Release WASM and stage runnable files into build\wasm-release\site\
py build.py build -t wasm -c release

# Or build + package an asset-free distributable zip under dist\<version>\:
py build.py build -t wasm -c release --package

# Serve locally on http://127.0.0.1:8080/ with proper application/wasm MIME headers:
py build.py serve -c release --port 8080
```

Once open in your browser:
1. Drag and drop your own legal `SmashSet.zip` archive onto the onboarding panel (or click to browse, or use one of the synchronized historical archive links).
2. Optionally check **Remember it in this browser for next time** (off by default) so you do not have to re-select it on future visits.
3. Click **Play** (also unlocks browser WebAudio for all 51 WAV SFX and asks the browser for persistent storage).

### Offline Single-File HTML Build (`--single-file`, no webserver)

For quick local double-click testing via `file://` without running an HTTP server, add `--single-file` (embeds `-sSINGLE_FILE=1`, CSS, JS, and metadata inside a single self-contained HTML file):

```powershell
py build.py build -t wasm -c release --single-file
# Output: build\wasm-release-singlefile\site\index.html
```

Standard HTTP mode (`py build.py serve`) remains recommended for normal play and hosting because `IndexedDB` persistence (`IDBFS`) and streaming `.wasm` compilation are most reliable under `http://` / `https://` origins.

### Opt-in Private Standalone WASM Build (Local Only)

For personal offline testing without drag-and-drop onboarding:

```powershell
py build.py build -t wasm -c release --private-bundle C:\path\to\SmashSet.zip
py build.py serve -c release --private --port 8080
```

Private bundles stay strictly inside gitignored `build/private/`, carry the `PRIVATE BUILD — DO NOT REDISTRIBUTE` banner, and are refused by `--package`.

---

## 3. Architecture & Current Status

- **Single-threaded WASM (`SDL_PTHREADS=OFF`)**: Runs on any static HTTP server (including `GitHub Pages` and `py build.py serve`) without requiring `COOP`/`COEP` response headers.
- **Virtual Filesystem & Audio**:
  - `ZipAssetSource` (`src/core/zip_archive.cpp`) extracts BMP graphics, `Data/BMP/Palette`, SFX `.wav` streams, MIDI BGM, `Lang/*.txt` translations, `SmashSet.exe` Japanese strings, and stage patterns directly from `/assets/SmashSet.zip` in RAM.
  - `SdlSoundPlayer::load_from_memory` plays all 51 `.wav` SFX via WebAudio.
  - `SdlMidiMusicPlayer` (`src/platform/audio/sdl_midi_music_player.cpp` + `MidiSynthesizer` in `src/core/midi_synth.cpp`) synthesizes all 6 GM `.mid` tracks cleanly in RAM without `.sf2` soundfonts or worker threads.
- **Unicode / Japanese / Italian Rendering**:
  - `SoftwareTextRenderer` (`src/core/software_text_renderer.cpp`) renders outlined (`RGB(50,50,50)`) English, Italian, Japanese (249/249 original strings via portable CP932 decoder), and external `Lang/` UI text via compressed GNU Unifont JP `16.0.04`.
- **Persistent Saves (`IDBFS`)**:
  - The portal mounts the project-namespaced `/smashset-forever/saves` IndexedDB volume before Play (isolated from other sites hosted on the same GitHub Pages origin). The browser and the game use the same save directory (`/smashset-forever/saves/Save`).
  - On Play, after a ZIP import, and after receiving an audio save, the page asks the browser for persistent storage (`navigator.storage.persist()`) and shows the protection status in **Memory Card**.
  - The **Memory Card** panel works without game assets. Use **Send audio** or **Receive audio**, or open **File** to export a ZIP backup or import a ZIP or individual save files. File backup includes saved controls and Forever settings when present.
  - Use **Close game** beside **Full screen** to finish the session and return to the portal controls. While the game is running, sound transfer is available from **SAVEDATA** on the title screen.
  - The hosted app can cache its files for offline use after the initial online visit. Export a ZIP backup to retain progress outside browser storage before clearing the site's data.
