# Third-Party Licenses & Attributions

**SmashSet Forever** is licensed under **GNU Affero General Public License v3.0 (`AGPL-3.0`)**. See [`LICENSE`](../LICENSE).

---

## 1. GNU Unifont JP (`16.0.04`)

- **Used in**: `src/core/unifont_jp_data.cpp` (`SoftwareTextRenderer`), providing cross-platform Japanese (JIS X 0208 Kanji/Hiragana/Katakana), Latin, Italian, and symbol glyphs (`8x16` / `16x16` bitmap rasterization) on Linux, macOS, Browser (Emscripten/WASM), Android, and optional Windows `--software-text` mode.
- **Origin**: GNU Project / Unifoundry (`https://ftp.gnu.org/gnu/unifont/unifont-16.0.04/`).
- **License**: Dual-licensed under the **SIL Open Font License v1.1 (`OFL-1.1`)** and the **GNU General Public License v2.0 or later (`GPL-2.0-or-later`) with the GNU Font Embedding Exception**.

---

## 2. SDL3 (`release-3.4.20`)

- **Used in**: `src/platform/` (`SDL3::SDL3`, fetched via CMake `FetchContent`).
- **Origin**: Simple DirectMedia Layer (`https://github.com/libsdl-org/SDL`).
- **License**: **zlib License**.
