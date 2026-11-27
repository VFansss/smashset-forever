# User-Supplied Original Assets & Legal Sourcing

**SmashSet Forever** is distributed strictly **asset-free** under the **GNU Affero General Public License v3.0 (`AGPL-3.0-only`)**. The repository, CI artifacts, and public release packages never contain original *SmashSet* (`SmashSet.exe`) graphics, sound effects, music, or executable files.

---

## Current Project Metadata

<!-- BEGIN:AUTO_PROJECT_META -->
| Field | Value |
| :--- | :--- |
| **Version** | `0.1.0` |
| **License** | `AGPL-3.0-only` |
| **Target Original** | *SmashSet* v2.3 (2000-2003, 2ndGAME) |
| **Repository** | <https://github.com/VFansss/smashset-forever> |
<!-- END:AUTO_PROJECT_META -->

---

## Original Game Sources & Community Links

The original 2000–2003 *SmashSet* freeware distribution permitted unmodified non-commercial redistribution. You can obtain your own unmodified copy from the historical links below (automatically kept synchronized with [`config/project_info.json`](../config/project_info.json) via `py tools/build.py sync`):

<!-- BEGIN:AUTO_PROJECT_LINKS -->
| Resource | Link | Notes |
| :--- | :--- | :--- |
| **SmashSet Forever Repository** | <https://github.com/VFansss/smashset-forever> | Source code, issue tracker, and releases |
| **Support / Donations** | <https://github.com/sponsors/VFansss> | Optional project support page |
| **2ndGAME Original Homepage (Historical)** | <http://www.2ndgame.jp/> | Original 2000-2003 developer website listed in the game manual |
| **Wayback Machine Archive (2ndGAME)** | <https://web.archive.org/web/*/http://www.2ndgame.jp/*> | Archived snapshots of the original Japanese distribution site |
| **Internet Archive Search (SmashSet)** | <https://archive.org/search?query=SmashSet> | Community-preserved software archives where SmashSet freeware packages may appear |
| **Vector Software Library Search (SmashSet)** | <https://www.vector.co.jp/vpack/browse/keyword.html> | Japanese freeware catalog that historically hosted 2ndGAME releases |
<!-- END:AUTO_PROJECT_LINKS -->

---

## Supported Ways to Supply Assets at Runtime

1. **Unpacked Folder**:
   Point the engine at the directory containing `Data/` and `SmashSet.exe`:
   ```powershell
   .\smashset.exe --data-dir C:\path\to\SmashSet
   ```
   Or set `SMASHSET_DATA_DIR`, or place `Data/` / `_original_gamefiles/` in the working directory.

2. **Direct `.zip` Archive (`SmashSet.zip`)**:
   No extraction needed! Pass the downloaded freeware `.zip` directly to `--data-dir` (or place `SmashSet.zip` next to the working directory):
   ```powershell
   .\smashset.exe --data-dir C:\Downloads\SmashSet.zip
   ```
   The engine automatically handles archives whose files sit either at root (`Data/BMP/...`) or inside a single top-level wrapper folder (`SmashSet/Data/BMP/...`). Save files remain strictly outside the ZIP on your local writable user preferences directory (`SDL_GetPrefPath`).

3. **Opt-In Personal Standalone Build (`--private-bundle`)**:
   For personal offline convenience only, developers may create a self-contained binary inside gitignored `build/private/`:
   ```powershell
   py tools/build.py build -t win -c release --private-bundle C:\Downloads\SmashSet.zip
   ```
   > [!CAUTION]
   > Private bundle executables embed your personal copy of *SmashSet*'s assets in memory and are tagged **`PRIVATE BUILD — DO NOT REDISTRIBUTE`**. Never commit `build/private/` or share private binaries publicly. Public packages generated with `--package` always remain 100% asset-free under `dist/`.
