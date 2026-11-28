# Reverse-Engineering Cache Tools (`tools/re/`)

Helpers that build and query a **local, gitignored** RE cache of `SmashSet.exe` under `_re_scratch/`.
These scripts are our own code and contain nothing from the original game; the cache they produce
(Ghidra project, indexes, decompiled pseudocode) is **never committed** (see [`AGENTS.md`](../../AGENTS.md) §2).

| File | Purpose |
| :--- | :--- |
| [`ExportSmashSetIndex.java`](ExportSmashSetIndex.java) | Ghidra headless post-script: exports `index/*.json` (functions, strings, imports, segments) and decompiled game-range functions (`0x00401000..0x00455000`) to `_re_scratch/`. |
| [`query.py`](query.py) | Fast lookup CLI over the cache (`--stats`, `--func`, `--callers`, `--callees`, `--string`, `--grep`, `--imports`). |

## (Re)generate the cache from scratch

Requires Ghidra `12.2` (`GHIDRA_INSTALL_DIR`) and your own `SmashSet.exe` (e.g. in `_original_gamefiles/`).
Run from the repository root (PowerShell); takes several minutes:

```powershell
New-Item -ItemType Directory -Force _re_scratch\ghidra | Out-Null
& "$env:GHIDRA_INSTALL_DIR\support\analyzeHeadless.bat" _re_scratch\ghidra smashset `
  -import _original_gamefiles\SmashSet.exe `
  -scriptPath tools\re `
  -postScript ExportSmashSetIndex.java "$PWD\_re_scratch"
```

Re-export from an existing project (keeps any manual renames/annotations made in Ghidra):

```powershell
& "$env:GHIDRA_INSTALL_DIR\support\analyzeHeadless.bat" _re_scratch\ghidra smashset `
  -process SmashSet.exe -noanalysis `
  -scriptPath tools\re `
  -postScript ExportSmashSetIndex.java "$PWD\_re_scratch"
```

## Query

```powershell
py tools/re/query.py --stats
py tools/re/query.py --func 0x00406514 --show
py tools/re/query.py --callers 0x00406514
py tools/re/query.py --string Palette
py tools/re/query.py --grep "timeGetTime"
py tools/re/query.py --imports dinput
py tools/re/query.py --cache-dir D:\backup\_re_scratch --stats   # alternate cache location
```

## Backup

The Ghidra project may hold manual renames/annotations that cannot be regenerated. Back up `_re_scratch/`
manually **outside** the repository (never to Git or any public location).
