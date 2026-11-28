# Engine Core, Display, Timing, Input, and Scene Architecture — `SmashSet.exe`

> **Status**: Phase 1A Verified Specification (derived from static disassembly of `SmashSet.exe` at image base `0x00400000`, PE import inspection, and binary verification of `Save/KeyConf.sav` and `Data/BMP/*.bmp`).

---

## 1. Startup & Display Configuration

### Entry Chain
1. PE Entry (`0x00462914`) initializes the MSVC 6.0 CRT and invokes `WinMain` at `0x00449c2f` (`0x004629ef`).
2. `WinMain` (`0x00449c2f`) calls `InitGameConfig` (`0x00441800`), then calls `CApp::Run(hInstance)` (`0x00449f4f`) on the global `g_App` object at `0x00493b20`.

### Windowed vs. Fullscreen Mode Check (`0x00441800` – `0x004418cf`)
`InitGameConfig` checks whether any of the following marker files exist in the working directory via `0x0042fba0`:
- `window` (`0x0048f25c`)
- `Window` (`0x0048f264`)
- `WINDOW` (`0x0048f26c`)
- `Window.txt` (`0x0048f274`)

It then calls `CApp::SetConfig` (`0x00449d91`) with verified display parameters:

| Parameter | Verified Value | Hex / Evidence |
| :--- | :--- | :--- |
| Logical Width | **640** pixels | `0x0044186a` / `0x0044188b` (`push 0x280`) |
| Logical Height | **480** pixels | `0x00441865` / `0x00441886` (`push 0x1e0`) |
| Color Depth | **16 bpp** | `0x00441863` / `0x00441884` (`push 0x10`) |
| Target Frame Rate | **60 FPS** | `0x0044185f` / `0x00441880` (`push 0x3c`) |
| Fullscreen Flag | `0` (windowed) if marker exists, else `1` (fullscreen) | `0x00441861` (`push 0x0`) vs `0x00441882` (`push 0x1`) |
| Window Class Name | `"DEFAULT"` | `0x004910f0` (`CWindow::Create` at `0x00451505`) |
| Window Title | `"スマッシュセット"` (default `"GL3rd"` prior to `SetConfig`) | `0x0048f280`/`0x0048f294` (`0x004910e0` in `CWindow` ctor) |

`CApp::Run` (`0x00449f7b`) calls `FindWindowA("DEFAULT", title)` to block launching a second instance (`"２重起動はできません！"` at `0x00490564`).

### `g_App` (`0x00493b20`) Subsystem Layout

| Offset in `g_App` | Subsystem | Constructor / Init |
| :--- | :--- | :--- |
| `+0x0000` | `CDraw` (DirectDraw 7 + frame timer + surface manager) | `0x0044b2a0` |
| `+0x00c0` | `CInput` (DirectInput 7 keyboard/mouse/joystick) | `0x0044cea0` |
| `+0x0aac` | `CSound` (DirectSound WAV mixer) | `0x0044f140` |
| `+0x0cb8` | `CMidi` / `CDMusic` (WinMM MCI sequencer / DirectMusic) | `0x0044e9d5` |
| `+0x10c4` | `CWindow` (Win32 `HWND`, dimensions) | `0x00451390` |
| `+0x10e8` | `CThread` (game loop worker thread) | `0x00451260` |
| `+0x10f8` | `CKeyHook` (`WH_KEYBOARD` hook) | `0x0044e250` |

---

## 2. Surface Management & Color-Key Semantics

### Surface Slots (`0x0045012e`)
`CSurfaceManager` manages a fixed array of **`358`** (`0x166`) surface pointers:
- Slots `0..355`: offscreen sprite surfaces (`CSpriteSurface`, vtable `0x0047ee50`).
- Slot `356` (`0x164`): primary display surface.
- Slot `357` (`0x165`): backbuffer surface (referenced at `0x0044ba3e` and `0x0044249a`).

### Color-Key Transparency (`0x00450274`, `0x00450437`, `0x00450cd3`)
- `CSurface::CSurface` (`0x00450274`) initializes `m_ColorKey` (`+0x10`) to `0x00000000`.
- `CSurface::SetColorKey` (`0x00450437`) populates a `DDCOLORKEY` struct with `{color, color}` and invokes `IDirectDrawSurface7::SetColorKey(DDCKEY_SRCBLT, &ddck)` (`push 0x8`).
- `CSpriteSurface::Create` (`0x00450cd3`) loads each `.bmp` file via `LoadImageA(..., LR_LOADFROMFILE)` (`0x00450cff`), creates a 16-bit offscreen DirectDraw surface matching the BMP dimensions, blits the GDI DIB onto it via `BitBlt(..., SRCCOPY)` (`0x00450e5a`–`0x00450e83`), and applies `SetColorKey(m_ColorKey)` (`0x00450ed3`–`0x00450eeb`) where `m_ColorKey = 0`.
- **Parity Implication**: Because `LoadImageA` + `BitBlt` resolves BMP palette indices to RGB pixels on a 16-bit surface and keys on `0x00000000`, **transparency matches pure black `RGB(0, 0, 0)`**, not palette index `0` alone. Inspection of original assets (`Ball.bmp`, `FontM1.bmp`, `Bar_P1F.bmp`, `SightP1.bmp`, `Block_Normal00.bmp`, `Item_Barrier.bmp`) confirms multiple distinct palette entries map to `(0, 0, 0)`.

---

## 3. Frame Timing & Frame-Skip Loop (`0x0044b346`, `0x0044b9f6` – `0x0044bbea`)

- `CDraw::SetTargetFps` (`0x0044b33d`–`0x0044b355`) computes `frame_ms = 1000.0 / target_fps` (`double` at `CDraw+0x48`; constant `1000.0` at `0x00477388`). At `60 FPS`, `frame_ms = 16.666666... ms`.
- At the end of each iteration (`0x0044b9f6`–`0x0044bbea`):
  1. On first entry (flag bit `0` in `0x004958c0`), captures initial `timeGetTime()` into `last_time_ms` (`0x004958b8`).
  2. Clears the backbuffer (`0x0044ba35`–`0x0044ba45`, filling slot `0x165` with color `0`).
  3. Updates the FPS counter once `timeGetTime() - fps_epoch_ms >= 1000` (`0x3e8`), storing `frame_counter` (`0x004958c8`) into `CDraw+0x20`.
  4. If `target_fps == 0` (`CDraw+0x1c`), immediately yields `true` with no sleep.
  5. Otherwise accumulates `delta_ms = timeGetTime() - last_time_ms` into `accumulator_ms` (`CDraw+0x40`).
  6. Clamps `accumulator_ms` to `frame_ms` whenever `accumulator_ms >= 200.0` (`0x0047e328`) to prevent runaway catch-up after stalls.
  7. While `accumulator_ms < frame_ms`, subtracts `delta_ms` back out and calls `Sleep(1)` (`0x0044bbc8`).
  8. Once `accumulator_ms >= frame_ms`, subtracts `frame_ms`, snapshots `last_time_ms = timeGetTime()`, and sets frame-skip flag `CDraw+0x04 = 1` if `accumulator_ms >= frame_ms` remains true (returning `false` so the caller renders only when caught up, or `true` when `CDraw+0x04 == 0` and incrementing `frame_counter`).

---

## 4. Input State Machine & `Save/KeyConf.sav`

### Keyboard Polling & 4-State Tracker (`0x0044d7b8` – `0x0044dfd0`)
`CInput::Update` (`0x0044dde3`) updates keyboard (`0x0044d7b8`), mouse (`0x0044d907`), and joystick (`0x0044db40`):
- Polls all `256` DirectInput keyboard bytes (`GetDeviceState(256, buf)`), automatically calling `Acquire()` if `DIERR_INPUTLOST` (`0x8007001e`) or `DIERR_NOTACQUIRED` (`0x8007000c`).
- Masks out 4 IME/Windows scancodes (always treated as released):
  - `0x3A` (`DIK_CAPITAL` / Caps Lock)
  - `0x70` (`DIK_KANA`)
  - `0x94` (`DIK_KANJI`)
  - `0xDB` (`DIK_LWIN`)
- Increments per-key hold frame counter (`CInput + 0x51c + scancode * 4`) by `1` each update, then passes `(state_ptr, pressed_bool, counter_ptr)` to `CInput::UpdateButtonState` (`0x0044df51`):

| Previous State | Raw Input | New State | Side Effect |
| :--- | :--- | :--- | :--- |
| `0` (`Up`) or `3` (`JustReleased`) | Pressed (`1`) | **`2` (`JustPressed`)** | Resets `hold_frames = 0` |
| `2` (`JustPressed`) | Pressed (`1`) | **`1` (`Held`)** | — |
| `1` (`Held`) or `2` (`JustPressed`) | Released (`0`) | **`3` (`JustReleased`)** | — |
| `3` (`JustReleased`) | Released (`0`) | **`0` (`Up`)** | — |
| Unchanged (`1` + Pressed, `0` + Released) | Unchanged | Unchanged | — |

### `Save/KeyConf.sav` Binary Schema (`0x0040b9e0` – `0x0040bc97`)
- Exact size: **16 bytes** (`push 0x10` at `0x0040bac1`).
- Stores raw DirectInput `DIK_*` scancode bytes at `CKeyConf + 0x08 .. +0x17`.
- Verified defaults set by `CKeyConf::SetDefault` (`0x0040bc1d`) and matching `Save/KeyConf.sav` on disk:

| Byte Offset | Role | Default Byte | DirectInput Constant |
| :--- | :--- | :--- | :--- |
| `0` (`+0x08`) | P1 Up | `0xC8` | `DIK_UP` |
| `1` (`+0x09`) | P1 Down | `0xD0` | `DIK_DOWN` |
| `2` (`+0x0A`) | P1 Left | `0xCB` | `DIK_LEFT` |
| `3` (`+0x0B`) | P1 Right | `0xCD` | `DIK_RIGHT` |
| `4` (`+0x0C`) | P1 Action 0 (Smash / Aim) | `0x39` | `DIK_SPACE` |
| `5` (`+0x0D`) | P1 Action 1 | `0x39` | `DIK_SPACE` |
| `6` (`+0x0E`) | P1 Action 2 | `0x39` | `DIK_SPACE` |
| `7` (`+0x0F`) | P1 Action 3 | `0x39` | `DIK_SPACE` |
| `8` (`+0x10`) | P2 Up | `0x1E` | `DIK_A` |
| `9` (`+0x11`) | P2 Down | `0x2C` | `DIK_Z` |
| `10` (`+0x12`) | P2 Left | `0x4B` | `DIK_NUMPAD4` |
| `11` (`+0x13`) | P2 Right | `0x4D` | `DIK_NUMPAD6` |
| `12` (`+0x14`) | P2 Action 0 | `0x9C` | `DIK_NUMPADENTER` |
| `13` (`+0x15`) | P2 Action 1 | `0x9C` | `DIK_NUMPADENTER` |
| `14` (`+0x16`) | P2 Action 2 | `0x9C` | `DIK_NUMPADENTER` |
| `15` (`+0x17`) | P2 Action 3 | `0x9C` | `DIK_NUMPADENTER` |

---

## 5. Main Loop, Singletons, Debug Hotkeys, and Scene Graph

### Thread Startup & Singletons (`0x0044245a` – `0x00442a4f`)
1. `0x0044245a` seeds `srand(time(nullptr))`, draws `"Now Loading..."` centered at `(320, 240)` on the backbuffer (`0x165`), flips, and invokes `LoadAllResources` (`0x004418d1`).
2. `CGameMain::Init` (`0x0044272d`) initializes 5 global singletons and switches to `CTitleScene`:
   - `0x00493a7c`: `g_CurrentScene` (`CScene*`)
   - `0x00493a80`: `g_GameData` (`0x18` bytes, ctor `0x00407cd0`)
   - `0x00493a84`: `g_Ranking` (`0xb0` bytes, ctor `0x0040c459`)
   - `0x00493a88`: `g_KeyConf` (`0x18` bytes, ctor `0x0040b9e0`)
   - `0x00493a8c`: `g_PaletteConfig` (`0x14` bytes, ctor `0x0042b9d7`)
3. `ChangeScene` (`0x0044298b`) destroys any previous `g_CurrentScene`, assigns the new scene instance, and calls `vtable[+0x04]` (`Init()`). Passing `nullptr` saves `GameData`, `Ranking`, and `KeyConf` and terminates the loop.

### Complete Scene Class Table (`0x004772d8` – `0x00477400`)

All scenes share the 4-slot vtable layout `[dtor, Init, Update, Draw]`:

| Scene Role | Ctor | Vtable | `Init` | `Update` | `Draw` |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `CKeyConfScene` | `0x00401270` | `0x004772d8` | `0x00401398` | `0x00401506` | `0x004017d6` |
| `CKeyItemScene` | `0x004024c0` | `0x004772f0` | `0x00402678` | `0x00402765` | `0x004028be` |
| `COptionScene` | `0x00402ac0` | `0x00477308` | `0x00402be1` | `0x00402c2b` | `0x00402e85` |
| `CGameTrialScene` (inherits `CGameBase`) | `0x00404653` | `0x00477334` | `0x004038e7` | `0x00403a6d` | `0x004045cf` |
| `CGameSpeedScene` (inherits `CGameBase`) | `0x00404868` | `0x00477348` | `0x004038e7` | `0x00403a6d` | `0x004045cf` |
| `CGamePanicScene` (inherits `CGameBase`) | `0x00404a00` | `0x0047735c` | `0x004038e7` | `0x00403a6d` | `0x004045cf` |
| `CGameGunScene` (inherits `CGameBase`) | `0x00404b98` | `0x00477370` | `0x004038e7` | `0x00403a6d` | `0x004045cf` |
| `CPlayModeSelectScene` | `0x0040511a` | `0x00477390` | `0x00405231` | `0x00405262` | `0x00405566` |
| `CScene` (base class) | `0x00405f05` | `0x004773a8` | `0x00460f74` | `0x00460f74` | `0x00460f74` |
| `CTitleScene` | `0x00406150` | `0x004773c0` | `0x004062ad` | `0x004062e6` | `0x00406514` |
| `CVsGameScene` | `0x00406710` | `0x004773d8` | `0x00406a7b` | `0x00406b13` | `0x00406f78` |
| `CVsMenuScene` | `0x004070a6` | `0x004773f0` | `0x00407226` | `0x00407257` | `0x0040742c` |
| `CVsRuleScene` | `0x0040746f` | `0x00477400` | `0x004075ef` | `0x00407620` | `0x004078a1` |

*(Note: `0x00460f74` is the pure/null stub method in `CScene`; `0x00401220` is a global audio stop helper, not a scene constructor.)*

### 2-Player Joystick Mapping (`0x0044db40`, `0x004430b9`, `0x004439e1`)
- `CInput::UpdateJoy` (`0x0044db40`) polls DirectInput joystick channels `0` (P1) and `1` (P2), mapping signed X/Y axes (`Up`, `Down`, `Left`, `Right`) and buttons `0..3` into 4-state virtual indices `0..7` (P1) and `8..15` (P2).
- `GetPlayerActionState` (`0x004430b9`) reads joystick `N` alongside the configured keyboard `DIK_*` scancode; `IsCancelPressed` (`0x004439e1`) accepts `DIK_ESCAPE` (`0x01`) or either joystick's button `1`.

### Frame Update, Play-Time Counter & Clean Exit Flush (`0x0044291e`, `0x00407d56`, `0x0044298b`)
- Every frame in `CGameMain::Update` (`0x0044291e`), active scene `Update()` runs and `GameData+0x04` (`play_time_frames`) increments by `1` (`0x00407d56`).
- When `ChangeScene(nullptr)` (`0x0044298b`) exits the game, it flushes `GameData.sav`, `Ranking.sav`, and `KeyConf.sav` in sequence before closing the main window.

### Built-In Global Hotkeys, Debug Overlays & Easter Egg (`0x0044245a` – `0x00442f18`)
- `Right Alt` (`0xB8` held) + `F9` (`0x43` just pressed): toggles windowed vs. fullscreen mode via `0x0044a51a` -> `0x0044a5a4` + `ShowCursor`. *(Intentionally omitted in SmashSet Forever in favor of the `OPTION -> Full Screen` toggle stored in `Save/Forever.dat`.)*
- `Right Ctrl` (`0x9D` held) + `F11` (`0x57` just pressed): swaps/reinitializes DirectMusic/MCI audio (`0x0044a548` -> `0x0044ec1c`). *(Omitted in SmashSet Forever.)*
- `Right Alt` (`0xB8` held) + `F10` (`0x44` just pressed): toggles frame-step pause mode (`0x00442dea`); while paused, holding `Tab` (`0x0F`) or pressing `Left Alt` (`0x38`) steps one frame and `Right Alt + F10` resumes. *(Omitted in SmashSet Forever.)*
- `Right Alt` (`0xB8` held) + `Numpad 1` (`0x4F` just pressed): toggles `"FPS : %d"` (`0x0048FC8C`) drawn at `(550, 20)` (`0x00442aa7`–`0x00442b2d`). *(Implemented in SmashSet Forever.)*
- `Right Alt` (`0xB8` held) + `F11` (`0x57` just pressed): toggles a 4-frame colored `"■"` debug spinner drawn at `(624, 464)` cycling colors `Yellow -> Red -> LightBlue -> Green` (`0x00442951`–`0x00442982`, `0x00442cf6`–`0x00442dc7`). *(Implemented in SmashSet Forever.)*
- **Mouse-Click Easter Egg (`0x00442b32`–`0x00442cf1`)**: clicking the Left or Right mouse button while the cursor is inside the client window pushes a white notice into the active scene's `CMessageLog` (`"マウスは使用しません"` at `0x0048FCB4`/`0x0048FCF0`), with a `1/100` chance (`rand() % 100 == 0`) of emitting the rare kaomoji variant `"マウスは使用しません(ﾟ∀ﾟ)"` (`0x0048FC98`, Left) or `"マウスは使用しません（　´_ゝ`）"` (`0x0048FCCC`, Right). *(Implemented in SmashSet Forever with localized EN + runtime-extracted JA support.)*
