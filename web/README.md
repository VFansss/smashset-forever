# Web / Emscripten Shell (Phase A-1)

This directory contains the **Browser (WebAssembly / Emscripten)** shell of **SmashSet Forever**.

Features:
- Asset-free HTML/CSS/JS launcher ([`index.html`](index.html), [`style.css`](style.css), [`app.js`](app.js)) synced with [`config/project_info.json`](../config/project_info.json) via [`project_info.json`](project_info.json) (`py build.py sync`)
- Drag-and-drop / file picker onboarding for user-supplied `SmashSet.zip` (loaded in-memory via `ZipAssetSource`) with optional IndexedDB archive caching
- Browser persistent saves via SDL3 `IDBFS` (`/storage`) + pure-JS `Export Saves` (`.zip`) and `Import .sav` buttons
- Live JS <-> WASM telemetry bridge (`window.SmashSetWeb`, tick counter, framebuffer hash probe, save flush)

See [`docs/WASM.md`](../docs/WASM.md) for `emsdk` setup, build, and local HTTP serving (`py build.py serve`).
