# Reverse-Engineering Notes — Standards & Workflow

This directory stores independent behavioral and file-format specifications derived from analyzing `SmashSet.exe` and its external data formats.

## Rules

1. **No Raw Decompiler Dumps or 1:1 Code Translations**: Never paste raw Ghidra C pseudocode or full assembly listings into documentation or source files, and do not mechanically translate decompiled functions line-for-line into C++. Summarize exact behavior, state transitions, structs, constants, and formulas in clear English prose and tables.
2. **Cite Evidence Precisely**: Always include:
   - Virtual address or range (`0x004xxxxx`, based on image base `0x00400000`)
   - Evidence source (e.g., Ghidra 12.2 static inspection, PE import table, binary inspection of `Save/*.sav`, observed runtime output)
3. **Separate Verified Facts from Open Questions**: Explicitly distinguish confirmed observations from hypotheses or unverified behaviors.
4. **No Copyrighted Blobs**: Never embed original asset bytes, full game strings dumps, or binary extracts. Small structural hex schemas (such as field offsets in `.sav` files) are acceptable for documentation.

## Suggested Note Structure

- **Component / Address Range**
- **Verified Behavior**
- **Data Structures & Constants**
- **Open Questions / Follow-Up Targets**


## Specifications
- [engine_core.md](engine_core.md) — Startup lifecycle, DirectDraw/Timing, Input abstractions, Scene classes
- [resources.md](resources.md) — Sprite sheets, Audio IDs, binary Save formats, Palette parsing
- [gameplay_physics.md](gameplay_physics.md) — Ball/paddle/sight physics, block grid, Trial stages & items
- [gameplay_bosses.md](gameplay_bosses.md) — Trial bosses (`BigEye1/2`, `Ryman1/2`, `UFO1/2`, `Gray1/2`)
- [keyconf_and_modes.md](keyconf_and_modes.md) — `CKeyConfScene`, `FontM3.bmp` audit, `SPEED`/`PANIC`/`GUN` modes & remaining bosses
- [vs_mode.md](vs_mode.md) — 2-player `VS` scenes, `CVsHud`, P2 mechanics, and all 5 VS rule variants

## Local RE Cache

For fast lookups, a gitignored `_re_scratch/` cache (Ghidra project, indexes, decompiled pseudocode) can be generated and queried with the versioned tools in [`tools/re/`](../../tools/re/README.md). The cache is local-only: never commit it or copy its pseudocode into the repository.
