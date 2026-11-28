# User-Supplied Original Assets & Legal Sourcing

**SmashSet Forever** is distributed strictly **asset-free** under the **GNU Affero General Public License v3.0 (`AGPL-3.0-only`)**. The repository, CI artifacts, and public release packages never contain original *SmashSet* (`SmashSet.exe`) graphics, sound effects, music, or executable files.

---

## Current Project Metadata

<!-- BEGIN:AUTO_PROJECT_META -->
| Field | Value |
| :--- | :--- |
| **Version** | `1.0.1` |
| **License** | `AGPL-3.0-only` |
| **Target Original** | *SmashSet* v2.3 (2000-2003, 2ndGAME) |
| **Repository** | <https://github.com/VFansss/smashset-forever> |
| **⬇️ Download Original Game** | [Internet Archive (SmashSet ver.2.3)](https://archive.org/details/smash-set) — Historical community-preserved copy of the original SmashSet ver.2.3 freeware package |
<!-- END:AUTO_PROJECT_META -->

---

## Download Sources

The original 2000–2003 *SmashSet* freeware distribution permitted unmodified non-commercial redistribution. You can obtain your own unmodified archive from the `download` links below (kept synchronized with [`config/project_info.json`](../config/project_info.json) via `py build.py sync`):

<!-- BEGIN:AUTO_DOWNLOAD_LINKS -->
| Mirror / Source | Link | Notes |
| :--- | :--- | :--- |
| **Internet Archive (SmashSet ver.2.3)** | <https://archive.org/details/smash-set> | Historical community-preserved copy of the original SmashSet ver.2.3 freeware package |
<!-- END:AUTO_DOWNLOAD_LINKS -->

---

## All Project & Support Links

Full typed link directory from [`config/project_info.json`](../config/project_info.json) (filterable in CLI via `py build.py info --link-type <type>`):

<!-- BEGIN:AUTO_PROJECT_LINKS -->
| Type | Resource | Link | Notes |
| :--- | :--- | :--- | :--- |
| `repository` | **SmashSet Forever Repository** | <https://github.com/VFansss/smashset-forever> | Source code, issue tracker, and asset-free releases |
| `official` | **2ndGAME Original Homepage (Historical)** | <http://www.2ndgame.jp/> | Original 2000-2003 developer website listed in the game manual |
| `official` | **Wayback Machine Archive (Original SmashSet Page, 2003)** | <https://web.archive.org/web/20030415181717/http://www.gogp.co.jp/monolith/Smash/Smash.html> | Archived 2003 snapshot of the original Japanese freeware download page (ver.2.1) |
| `download` | **Internet Archive (SmashSet ver.2.3)** | <https://archive.org/details/smash-set> | Historical community-preserved copy of the original SmashSet ver.2.3 freeware package |
| `donation` | **VFansss' PayPal** | <https://paypal.me/VFansss> | Optional support for SmashSet Forever engine development only. Not affiliated with the original author; no rewards or game content in return |
| `credit` | **GeneralUser GS SoundFont (S. Christian Collins)** | <https://www.schristiancollins.com/generaluser> | Free Roland GS SoundFont auto-fetched on WebAssembly for SC-88VL MIDI playback (never bundled in Git) |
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
   py build.py build -t win -c release --private-bundle C:\Downloads\SmashSet.zip
   ```
   > [!CAUTION]
   > Private bundle executables embed your personal copy of *SmashSet*'s assets in memory and are tagged **`PRIVATE BUILD — DO NOT REDISTRIBUTE`**. Never commit `build/private/` or share private binaries publicly. Public packages generated with `--package` always remain 100% asset-free under `dist/`.
