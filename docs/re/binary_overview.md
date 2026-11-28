# Binary & Asset Overview — `SmashSet.exe`

> **Status**: Phase 0 Baseline (verified via PE header parsing, `rea inspect-pe-imports`, Ghidra `12.2` auto-analysis via REA `6.10.1`, and direct file-format inspection).

---

## 1. Executable Identity

| Property | Observed Value |
| :--- | :--- |
| Filename | `SmashSet.exe` |
| Size | 610,304 bytes |
| SHA-256 | `90391bc7d6459c17c1c9870991567aa267c9ed3096d95aa7f86587bc35a1894a` |
| Format / Architecture | PE32 (`0x010b`), x86 (`i386`), Windows GUI subsystem (`4.0`) |
| Compiler / Linker | Microsoft Visual C++ 6.0 (`MajorLinkerVersion = 6`, `MinorLinkerVersion = 0`) |
| PE Timestamp | `Sun Aug 10 19:53:45 2003` |
| Image Base | `0x00400000` |
| Entry Point | `0x00462914` (RVA `0x00062914`) |
| Debug Directory | Absent (`RVA = 0x0`, `Size = 0`) |
| Packing / DRM / Network | None detected; executable is unpacked with no socket or HTTP imports |

---

## 2. PE Sections & Static Analysis Inventory

| Section | Virtual Range | Virtual Size | File Offset |
| :--- | :--- | :--- | :--- |
| `.text` | `0x00401000` – `0x00477000` | `0x00075122` | `0x00001000` |
| `.rdata` | `0x00477000` – `0x0048b000` | `0x0001352a` | `0x00077000` |
| `.data` | `0x0048b000` – `0x00498000` | `0x00009000` | `0x0008b000` |
| `.rsrc` | `0x00498000` – `0x00499000` | `0x00000970` | `0x00094000` |

Ghidra `12.2` default auto-analysis inventory:
- **Procedures**: `5,035`
- **Defined strings**: `885`

---

## 3. Imported DLLs

`SmashSet.exe` imports exactly 8 standard Windows / DirectX 7 DLLs:
- `DDRAW.dll` (`DirectDrawEnumerateA`, `DirectDrawCreate`, `DirectDrawCreateEx`)
- `DSOUND.dll` (ordinal `1` — `DirectSoundCreate`)
- `DINPUT.dll` (`DirectInputCreateA`)
- `WINMM.dll` (`mmioOpenA`, `mmioDescend`, `mmioClose`, `mmioRead`, `mmioAscend`, `mciSendStringA`, `timeGetTime`)
- `KERNEL32.dll`
- `USER32.dll`
- `GDI32.dll`
- `ole32.dll`

---

## 4. External Asset Inventory (`_original_gamefiles`)

Total external files observed: **362** (including dgVoodoo compatibility wrapper `D3D9.dll` + `dgVoodoo.conf`).

| Category | Path | Count | Format / Notes |
| :--- | :--- | :--- | :--- |
| Graphics | `Data/BMP/` (and `BG/`, `Block/`, `Item/`) | 278 `.bmp` | Uncompressed `BI_RGB` (`compression = 0`): `117` 8bpp, `148` 4bpp, `13` 1bpp |
| Stage Styles | `Data/BMP/Palette` | 1 text file (1,447 B) | Shift-JIS comments + 8 `#NAME` blocks (`NORMAL`, `DICE`, `BLOCK`, `OFFICE`, `SHED`, `CITY`, `GARDEN`, `DUNGEON`) with weighted ID lists (`#BK_NORMAL`, `#BK_HARD`, `#BK_BOMB`, `#FL_NORMAL`, `#WALL`) |
| Sound Effects | `Data/WAVE/*.wav` | 51 `.wav` | Standard uncompressed PCM WAVE assets |
| Music | `Data/MIDI/*.mid` | 6 `.mid` | `Title.mid`, `Select.mid`, `Bgm1.mid`, `Bgm2.mid`, `Boss1.mid`, `Boss2.mid`; `Data/Help/Midi.html` notes authoring for Roland SC-88VL (GS reset) |
| Save Data | `Save/*.sav` | 5 `.sav` | `Dummy.sav` (6 B), `GameData.sav` (13 B), `KeyConf.sav` (16 B, DirectInput scancodes), `KeyItemSet.sav` (169 B), `Ranking.sav` (180 B) |
| Manuals / Help | `*.html`, `Data/Help/*.html`, `Data/Help/ss01..14.png` | 4 HTML, 14 PNG | Shift-JIS HTML documentation and `320x240` reference screenshots |

---

## 5. Phase 1 Status & Next Open Questions

Verified in [`docs/re/engine_core.md`](engine_core.md):
1. **Logical Display Mode**: Confirmed **`640 x 480`**, **`16 bpp`**, **`60 FPS`** (`0x0044185f`–`0x0044189a`), windowed if `window`/`Window`/`WINDOW`/`Window.txt` is present.
2. **Color Key & Transparency**: Confirmed `DDCKEY_SRCBLT` uses **`RGB(0, 0, 0)`** (`m_ColorKey = 0` at `0x00450437` / `0x00450ed3`), not palette index `0` alone.
3. **Frame Timing**: Confirmed `timeGetTime()` accumulator targeting `1000.0 / 60.0` ms with `200.0 ms` max delta clamp and `Sleep(1)` wait loop (`0x0044b9f6`–`0x0044bbea`).
4. **Input & Scene Architecture**: Confirmed `CInput` 4-state transition machine (`0..3`) with 4 masked scancodes, `Save/KeyConf.sav` 16-byte layout (`0x0040bc1d`), and all 12 concrete scene classes (`0x004772d8`–`0x00477400`).

Open questions for **Phase 1B / Phase 2**:
1. **Resource ID Table**: Map all sprite surface IDs (`0..355`), WAV IDs, and MIDI IDs loaded in `0x004418d1`–`0x00442458`.
2. **Bitmap Font & Text Renderer**: Reverse engineer `Font1..4.bmp`, `FontM1..4.bmp`, `FontMini.bmp`, and the `Shift-JIS` / ASCII glyph drawing helper (`0x0044c1c0` and text blitter).
3. **Save File Schemas**: Reverse engineer `Save/GameData.sav` (13 B), `Save/KeyItemSet.sav` (169 B), and `Save/Ranking.sav` (180 B).
4. **Title & Menu Logic**: Document `CTitleScene` (`0x00406150`), `CPlayModeSelectScene` (`0x0040511a`), `CKeyConfScene` (`0x00401270`), and `COptionScene` (`0x00402ac0`).
