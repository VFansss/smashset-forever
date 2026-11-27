# Web / Emscripten Shell (Phase A-1)

This directory is reserved for the **Browser (WebAssembly / Emscripten)** frontend of **SmashSet Forever**.

Planned responsibilities (`docs/ROADMAP.md` Phase A -> `1 - WASM/Browser`):
- HTML/CSS/JS shell synchronized with `config/project_info.json` (version & asset download links)
- Drag-and-drop / file picker onboarding for user-supplied `SmashSet.zip` archives (loaded directly via `ZipAssetSource`)
- IndexedDB persistence for `Save/*.sav` and `Save/forever.dat`, plus `.sav` import/export
- Extensible JS <-> WASM UI/telemetry bridge built on top of the SDL3 callback runtime (`src/platform/`)
