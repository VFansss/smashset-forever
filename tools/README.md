# Auxiliary Tools

The main interactive and CLI monorepo build orchestrator lives at the repository root in [`build.py`](../build.py) (`py build.py`).

This directory (`tools/`) is reserved for auxiliary developer scripts, reverse-engineering helpers, and asset-analysis utilities. Python orchestrator tests live in [`tests/test_build_tool.py`](../tests/test_build_tool.py).

| Path | Purpose |
| :--- | :--- |
| `icons.py` | Rasterizes `media/logo.svg` into Windows/Linux/macOS/Web/Android icons (`py build.py icons`) |
| [`re/`](re/README.md) | Ghidra export post-script + query CLI for the local gitignored `_re_scratch/` RE cache |
| `generate_cp932_table.py` | Generates the portable Shift-JIS (CP932) -> UTF-8 table in `src/core/shift_jis.cpp` |
| `generate_unifont_table.py` | Generates the embedded GNU Unifont JP glyph table in `src/core/unifont_jp_data.cpp` |
