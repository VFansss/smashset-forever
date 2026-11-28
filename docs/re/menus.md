# Menu Systems, Bitmap Fonts, Scrolling Background, Title & Play Mode Scenes — `SmashSet.exe`

> **Status**: Phase 2A Verified Specification (derived from disassembly of `SmashSet.exe` around `0x0040511a`–`0x00406514` and `0x0043e810`–`0x0044cc6c`, plus binary header inspection of UI BMP assets).

---

## 1. Scrolling Background & HUD Panels (`CBgScroller`: `0x0043e810` – `0x0043ebc8`)

Every menu scene owns a background scroller (`Scene + 0x20`) containing one background tile sprite and three static panel sprites:

- `Panel1.bmp` (`472×170`, 8bpp): top/right header panel blitted at `(168, 0)` with `RGB(0,0,0)` color key.
- `Panel2.bmp` (`304×140`, 8bpp): center panel blitted at `(168, 170)` for all scenes except IDs `2`, `5`, and `6` (both `TitleScene` (`0`) and `PlayModeSelectScene` (`1`) draw `Panel2.bmp`).
- `Panel3.bmp` (`472×170`, 8bpp): bottom/left description & status panel blitted at `(0, 310)`.

### Initialization & Scrolling Motion
1. `LoadTile(bg_index)` (`0x0043e9c3`): attempts `Data\BMP\BG\BG%03d.bmp`, falling back to `Data\BMP\BG\BG_Default.bmp`. Picks a random direction `dir ∈ {0, 1, 2, 3}`.
2. `Update()` (`0x0043eaa9`): applies per-frame velocity and increments `pos_x`, `pos_y`:
   - `dir = 0`: `(-0.5, -0.25)` px/frame
   - `dir = 1`: `(-0.5, +0.25)` px/frame
   - `dir = 2`: `(+0.5, -0.25)` px/frame
   - `dir = 3`: `(+0.5, +0.25)` px/frame
3. `Draw()` (`0x0043ebc8`):
   - Suppressed completely when `GameData::is_simple_mode()` (`display_flags & 2`) is non-zero (`0x00403580`).
   - Wraps `(pos_x - 320, pos_y - 240)` modulo tile width/height `(tw, th)` to find negative/wrapped origin `start_x = -tw + wrap_x`, `start_y = -th + wrap_y`, and tiles `ceil(640 / tw) + 1` columns by `ceil(480 / th) + 1` rows across the `640×480` backbuffer, followed by `Panel1`, `Panel3`, and `Panel2`.

---

## 2. Bitmap Fonts & Colored Status Text (`0x0044104f`, `0x004411b4`, `0x0044cc6c`)

### Bitmap Font Sheets (`0x0044104f`, `0x004411b4`)
- ASCII range: glyphs cover printable ASCII `0x21..0x7F` (`0x20` space advances cursor without blitting) arranged in an **8 columns × 12 rows** grid starting at index `ch - 0x20`:
  - `glyph_w = width / 8`, `glyph_h = height / 12`.
  - `Font1.bmp` – `Font4.bmp` (`192×288` 4bpp): `24×24` per glyph.
  - `FontM1.bmp` – `FontM3.bmp` (`112×192` 4bpp): `14×16` per glyph.
  - `FontMini.bmp` (`64×108` 4bpp): `8×9` per glyph.
- When draw-centered mode (`CDraw + 0x38`) is active, X shifts by `-((len * gw) / 2 - gw / 2) - gw / 2` and Y shifts by `-gh / 2`.

### Message Color Table (`0x0044cc6c`)
Used by `CMessageLog` (`0x0044c1c0` / `0x0044c06d`, `WIN32` `COLORREF` `0x00BBGGRR` converted below to RGB):

| Index | Name | Hex (`0xBBGGRR`) | RGB (`R, G, B`) |
| :--- | :--- | :--- | :--- |
| `0` | White | `0x00FFFFFF` | `(255, 255, 255)` |
| `1` | Red | `0x006464FF` | `(255, 100, 100)` |
| `2` | Green | `0x0064FF64` | `(100, 255, 100)` |
| `3` | Light Blue | `0x00FF8C78` | `(120, 140, 255)` |
| `4` | Yellow | `0x0064FFFF` | `(255, 255, 100)` |
| `5` | Magenta | `0x00FF64FF` | `(255, 100, 255)` |
| `6` | Cyan | `0x00FFFF64` | `(100, 255, 255)` |
| `7` | Gray | `0x00A0A0A0` | `(160, 160, 160)` |

GDI debug/status strings render a 1px dark outline (`0x323232`) in 8 cardinal/diagonal offsets around the foreground text (`0x0044c1c0`).

---

## 3. Morphing Menu Window (`CMenuWindow`: `0x00449260` – `0x00449b20`)

`CMenuWindow` draws an animated bordered frame around menu items using:
- `Data\BMP\WindowBG.bmp` (`640×32` 1bpp, alternating black `(0,0,0)` color-key rows and cyan `(0,166,219)` scanlines), tiled vertically in `32`-pixel strips across `[left - 6, top - 6, w + 12, h + 12]`.
- `Data\BMP\WindowH.bmp` (`640×6` 1bpp) across top `(left, top - 6)` and bottom `(left, bottom)` for width `w`.
- `Data\BMP\WindowV.bmp` (`6×480` 1bpp) across left `(left - 6, top)` and right `(right, top)` for height `h`.
- `Data\BMP\WinCorner.bmp` (`12×12` 1bpp) sliced into four `6×6` corners: `TL=(0,0)`, `BL=(0,6)`, `TR=(6,0)`, `BR=(6,6)` (verified argument order in `0x00449343`–`0x004493ff`).

### Interpolation & Persistence
- Preset slot `0` (`0x00490470`) initializes to `(cx=320, cy=240, w=0, h=0)`.
- `CMenuBase` restores slot `0` on scene entry (`0x00443c23`), starts a **10-frame** (`duration = 10` at `+0x38`) linear interpolation toward target `(cx, cy, w, h)` (`0x004495b6`, `0x004496a4`), and saves the current rect back to slot `0` on menu destruction (`0x00443bb7`).
- Input and menu item drawing remain disabled until `is_open == true` (`step == 10` or current bounds already match target with non-zero size).

---

## 4. Menu Controller & Navigation (`CMenuBase`: `0x00443b50` – `0x00444314`, `0x00448e13`)

- **Auto-Sizing (`0x00448e13`)**: With `padding = 10`, `w = max(strlen(label) * 24 + 20)` and `h = 10 + N * (24 + 10) = 10 + 34 * N`.
- **Item Positions (`0x004441aa`)**: Item `i` is drawn centered at `(cx, (cy - h / 2) + 22 + i * 34)` using `Font2.bmp` (red) when `i == cursor`, or its unselected font (`Font1.bmp` blue when unlocked, `Font4.bmp` white/dim when locked).
- **Input & Key Repeat (`0x00443c80`)**: Gated by `window.is_open()`:
  - **Up / Down**: Accepts P1 or P2 `up` / `down` (`0..3`, `8..11` in `0x004430b9`). Moves immediately on `JustPressed`; while directional input stays `Held`, increments `repeat_timer` starting from `0`, triggering repeat steps whenever `repeat_timer > 18` (`0x12`) and subtracting `4` from `repeat_timer` (effective 4-frame repeat cadence after an initial ~19-frame delay). Cursor wraps modulo `item_count` and plays `Select.wav` (`0x19`).
  - **Confirm**: Accepts `P1 Action 0`, `P2 Action 0`, or `DIK_RETURN` (`0x1C`) `JustPressed`. Unlocked items set `result = cursor` and play `Cat1.wav` (`0x1A`); locked items reject selection, preserve `result = -1`, and play `Baw.wav` (`0x10`).
  - **Cancel (`0x004439e1`, `0x0044417c`)**: Accepts `DIK_ESCAPE` (`0x01`) or joypad button 5 `JustPressed`. Sets `result = item_count - 1` (the `EXIT` entry) and plays `Cat2.wav` (`0x1B`).

---

## 5. Message Log (`CMessageLog`: `0x004475b0` – `0x00447a9c`)

- Located at `(10, 318)` inside `Panel3.bmp`, size `400 × 154` px, displaying `7` lines of height `22` px (`+4` top offset).
- When `visible_lines.size() > 7`, `scroll_offset` advances by `-(visible_lines.size() - 7) * 1.5` px/frame (`0x00447765`), popping the top line whenever `scroll_offset <= -22.0`.

---

## 6. Scenes Implemented in Phase 2A

### 6.1 `CTitleScene` (`0x00406150` – `0x00406514`) & `CTitleMenu` (`0x00444340` – `0x00444678`)
- **BGM**: Ensures track `0` (`Data\MIDI\Title.mid`) is playing (stops any other track first; suppressed if `bgm_enabled == false`).
- **Background**: `BG002.bmp` with random diagonal scroll direction.
- **Title Graphics (`0x00406514`)**:
  - Draws `Data\BMP\Title.bmp` at `(240, 0)` (or fallback header text at `(450, 40)` in simple mode).
  - Draws `"ver.2.3"` in White at `(565, 455)`.
  - Draws controls legend in Yellow at `(450, 90)`, `(450, 110)`, `(450, 130)`.
- **Menu Items (`center = (320, 240)`)**:
  0. `PLAY` -> transitions to `CPlayModeSelectScene`
  1. `VS` -> transitions to `CVsMenuScene` (Phase 3 target)
  2. `KEY CONF` -> transitions to `CKeyConfScene` (Phase 2 target)
  3. `OPTION` -> transitions to `COptionScene` (Phase 2 target)
  4. `EXIT` (also triggered by `ESC`) -> passes `nullptr` to `ChangeScene` (`0x0044298b`), saving config and exiting cleanly.

### 6.2 `CPlayModeSelectScene` (`0x0040511a` – `0x00405566`) & `CPlayModeMenu` (`0x00444867` – `0x00445df6`)
- **BGM**: Switches to track `1` (`Data\MIDI\Select.mid`) if not already playing (suppressed if `bgm_enabled == false`).
- **Background**: Random tile `rand() % 40` (`BG000.bmp`..`BG039.bmp`, fallback `BG_Default.bmp`) with random scroll direction.
- **Menu Items (`center = (320, 200)`)**:
  0. `TRIAL` (always unlocked) -> starts Trial game scene
  1. `SPEED` (unlocked if `ranking.trial.cleared || debug_mode`, else `Font4.bmp` locked) -> starts Speed game scene
  2. `PANIC` (unlocked if `ranking.speed.cleared || debug_mode`, else `Font4.bmp` locked) -> starts Panic game scene
  3. `GUN` (unlocked if `ranking.panic.cleared || debug_mode`, else `Font4.bmp` locked) -> starts Gun game scene
  4. `KEY-ITEM` (always unlocked) -> opens `CKeyItemScene`
  5. `EXIT` (also triggered by `ESC`) -> returns to `CTitleScene` (saving `MenuWindow` rect into slot `0` and restoring `Title.mid`).
- **Description Panel (`0x00444d86`)**: Displays mode summary, `MAX STAGE`, `MAX SCORE`, `MAX SPEED`, and `<CLEAR!>` status from `Ranking.sav`, or unlock instructions when a mode is locked.
