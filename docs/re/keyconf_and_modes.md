# Key Config Scene, `FontM3.bmp` Audit, and Remaining 1P Modes (`SPEED`, `PANIC`, `GUN`)

This document captures the verified behavioral specifications from static inspection of `SmashSet.exe` (image base `0x00400000`) for `CKeyConfScene`, `CKeyConfMenu`, `FontM3.bmp` / Ranking view usage, the remaining single-player modes (`SPEED`, `PANIC`, `GUN`), and bosses `BigEye3`, `BigEye4`, `Ryman3`, and `Marble_GunBoss`.

---

## 1. `CKeyConfScene` & `CKeyConfMenu`

### 1.1 Overview & Persistence Scope
- **Component**: `CKeyConfScene` (`0x00401270`, vtable `0x004772d8`, `scene_id = 8`) and `CKeyConfMenu` (`0x00446bf1`, vtable `0x0047ec58`).
- **6-Step Sequential Key-Capture Wizard**: Rather than an interactive cursor table with key names, `CKeyConfScene` prompts the player sequentially for 6 keys (`step = 0..5`), displaying only status strings (`---` vs `OK!` / full-width `－－－` vs `ＯＫ！`). Once all 6 keys are captured (`step == 6`), `CKeyConfMenu` (`OK`, `AGAIN`, `EXIT`) morphs open at center `(320, 240)`.
- **Saved Bytes**: Confirming `OK` (`result == 0`) updates **only 6** of the 16 bytes in `Save/KeyConf.sav` via `CKeyConf::SetKey` (`0x0040bcbe`) and saves all 16 bytes via `CKeyConf::Save` (`0x0040ba50`):
  - `step 0` -> offset `0` (`p1.up`)
  - `step 1` -> offset `1` (`p1.down`)
  - `step 2` -> offset `4` (`p1.action[0]`)
  - `step 3` -> offset `8` (`p2.up`)
  - `step 4` -> offset `9` (`p2.down`)
  - `step 5` -> offset `12` (`p2.action[0]`)
  - Offsets `2..3` (`p1.left/right`), `5..7` (`p1.action[1..3]`), `10..11` (`p2.left/right`), and `13..15` (`p2.action[1..3]`) remain unmodified. There is no default-reset button.

### 1.2 Capture & Filtering Rules (`0x00401aa6`)
1. **Release Debounce Latch**: On scene entry and after every accepted or rejected press, `release_armed` resets to `false`. It arms (`true`) only when no unmasked key is held (`GetFirstPressedKey() == -1`, `0x0044de25`, scanning scancodes `0x00..0xFF` ascending).
2. **Silently Masked Keys (`CInput::UpdateKeyboard`, `0x0044d7b8`)**: Scancodes `0x3A` (`DIK_CAPITAL`), `0x70` (`DIK_KANA`), `0x94` (`DIK_KANJI`), and `0xDB` (`DIK_LWIN`) are cleared before capture inspection.
3. **23 Forbidden Keys**: If any of the following scancodes has phase `!= Up` when a capture attempt occurs, the capture fails (resets debounce, plays `SfxId::Baw` `16` unless `DIK_ESCAPE` is pressed):
   - `DIK_ESCAPE` (`0x01`)
   - `DIK_1`..`DIK_8` (`0x02`..`0x09`; top-row digits only — `9`, `0`, and numpad digits are valid)
   - `DIK_RETURN` (`0x1C`), `DIK_NUMPADENTER` (`0x9C`)
   - `DIK_F1`..`DIK_F10` (`0x3B`..`0x44`), `DIK_F11` (`0x57`), `DIK_F12` (`0x58`)
4. **Duplicate Check**: Rejects any key already stored in `captured_keys[0..step-1]` and emits `SfxId::Baw` (`16`).
5. **Accept**: Stores `captured_keys[step] = scancode`, increments `step`, resets `release_armed`, and emits `SfxId::Cat1` (`26`). When `step` reaches `6`, opens `CKeyConfMenu` (`OK`, `AGAIN`, `EXIT`) and pushes item `0`'s description.

### 1.3 Menu Navigation, Cancellation & Layout (`0x00401398`, `0x00401506`, `0x004017d6`)
- **BGM**: Switches to Track `1` (`Select.mid`) when `bgm_enabled == true`.
- **Cancel (`ESC`)**: At any `step` (`0..6`), plays `SfxId::Cat2` (`27`) and returns to `CTitleScene` without modifying or saving `KeyConf.sav`.
- **`CKeyConfMenu` (`step == 6`)**: Navigates using the **currently saved** `KeyConf` bindings (`p1`/`p2` Up/Down/Action0 + `Enter`/`ESC`):
  - `OK` (`0`): Applies `captured_keys[0..5]` to the 6 slots, writes `Save/KeyConf.sav`, and returns to `CTitleScene`.
  - `AGAIN` (`1`): Re-initializes `CKeyConfScene` (`step = 0`, menu closed, intro log re-pushed) without modifying `KeyConf.sav`.
  - `EXIT` (`2`): Returns to `CTitleScene` without modifying `KeyConf.sav`.
- **Rendering**:
  - Uses scrolling BG + `Panel1` + `Panel2` + `Panel3` (suppressed in simple mode) and `CMessageLog` at `(10, 318)`.
  - Status table at origin `(430, 5)` -> screen rows `y = 25, 45, 65, 85, 105, 125`: label at `x = 430`, status (`---` / `OK!` or JA equivalents) at `x = 550`; row `i == step` is Red, all other rows (and all 6 rows at `step == 6`) are White.
- **Verified String VAs**:
  - Intro log (1 blank + line1 + 1 blank + line2 + line3 + 2 blank): `0x0048b45c`, `0x0048b480`, `0x0048b4a4`.
  - Row labels `0..5`: `0x0048b4c4`, `0x0048b4d4`, `0x0048b4e4`, `0x0048b4f4`, `0x0048b504`, `0x0048b514`.
  - Row status `OK!` / `---`: `0x0048b524`, `0x0048b52c`.
  - `CKeyConfMenu` descriptions (3 blank + 1 line + 3 blank, `0x00446df1`): `0x004903e4` (`OK`), `0x004903f8` (`AGAIN`), `0x0049041c` (`EXIT`).

---

## 2. Scene Table & `FontM3.bmp` / Ranking Audit

### 2.1 Standalone Ranking Screen Status
All `CScene` subclasses (`0x00405d30`) were audited:
- There is **NO** standalone Ranking scene in `SmashSet.exe`.
- `CPlayModeSelectScene` (`scene_id = 1`, `0x0040511a`) is the sole UI that displays `Save/Ranking.sav` stats (`MAX STAGE`, `MAX SCORE`, `MAX SPEED`, `<CLEAR!>` badge) inside `CMessageLog` (`0x00444d86`).

### 2.2 `FontM1.bmp` / `FontM2.bmp` / `FontM3.bmp` Usage
- **`CScene::CScene` (`0x00405d30`)**: Loads `FontM1.bmp`, `FontM2.bmp`, and `FontM3.bmp`, but never renders them in any scene. **`FontM3.bmp` has zero draw callers in the entire binary.**
- **`CSinglePlayHud` (`0x00404d49`)**: Uses `FontM1.bmp` normally and flashes values with `FontM2.bmp` for 20 ticks (`0x14`) on change.
- **`CVsStatusView` (`0x004078e4`, `0x004079cd`)**: Uses `FontM1.bmp` at origin `(400, 30)` to draw `RULE`, `1P WIN`, and `2P WIN`.

---

## 3. Single-Player Modes: `TRIAL`, `SPEED`, `PANIC`, `GUN`

All 4 single-player modes instantiate subclasses of `CSinglePlayScene` (`0x00403600`, `scene_id = 2`):

| Parameter | TRIAL (`0`) | SPEED (`1`) | PANIC (`2`) | GUN (`3`) | Evidence VA |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Ctor / Save slot** | `0x00404653` / `ranking.trial` | `0x00404868` / `ranking.speed` | `0x00404a00` / `ranking.panic` | `0x00404b98` / `ranking.gun` | `0x004047d6`..`4cb7` |
| **Unlock Gate** | Always | `ranking.trial.cleared \|\| debug` | `ranking.speed.cleared \|\| debug` | `ranking.panic.cleared \|\| debug` | `0x004448fa` |
| **Target Stages (cleared -> ∞)** | `30` (`123456789`) | `20` (`123456789`) | `20` (`123456789`) | `30` (`123456789`) | `0x00404653`..`4b98` |
| **Initial `base_speed`** | `1.5` | `5.5` | `2.5` | `1.0` | `0x00436860` |
| **`base_speed` growth/f (w/ `SlowBall`)** | `+3e-5` (`+1.8e-5`) | **`+3e-4` (`+1.8e-4`)** | `+3e-5` (`+1.8e-5`) | `+3e-5` (`+1.8e-5`) | `0x0043661c` |
| **Drop Denom / Max Active** | Dynamic `(80,1)/(65,2)/(50,3)/(40,1000)` | Static `(60, 1000)` | Static `(5, 1000)` | Static `(25, 1000)` | `0x00430110` / `430130` |
| **Normal / Boss Timer (frames)** | `4500` / `10800` | `1440` / `10800` | `1440` / `10800` | `720` / **`2700` on St.30**, else `10800` | `0x00414e90` / `411776` |
| **Boss Sequence (`min(stage/10-1, n-1)`)** | `{0, 1, 2, 3, 4, 5, 4}` | `{0, 6}` | `{1, 7}` | `{8, 8, 9}` | `0x00417928` |
| **`Boss2.mid` Threshold (`stage%10==0`)** | `stage==30 \|\| stage>=60` | `stage>=20` | `stage>=20` | `stage>=30` | `0x00403a6d` |
| **`ShortCut` (Start St.16)** | Active | Ignored | Ignored | Ignored | `0x004038e7` |
| **Trophy KeyItem** | `UFO` (`26`) | `Eye` (`27`) | `Ryman` (`28`) | `End` (`29`) | `0x0041b534` / `432766` |

### 3.1 Exhaustive Mode-Specific Gameplay Branches (`0x0040ec80`)
1. **GUN Serve Auto-MachineGun (`0x0040cd54`)**: `MachineGun` gauge still counts down from `480` frames normally in 1P GUN; whenever `serve_timer` transitions `1 -> 0`, the game applies `Item_MachineGun` (refills gauge `480`f, `"MACHINE GUN"` popup, `LogItemMachineGun`, `SfxId::ItemMachineGun`).
2. **GUN Block Drop Weight Override (`0x0042d815`)**: In GUN (`mode == 3`), normal block drops raise `Item_MachineGun` (`5`) weight from `1` to `100` (sum `181`).
3. **GUN Walls (`0x004157dc`)**: `WallRyman` spawns with `1/3` probability on `row = 10` for all palette styles (not restricted to `OFFICE`/`CITY`).
4. **GUN Normal & Bonus Stages (`0x0041729d`, `0x00416227`)**:
   - Normal stages spawn **`2` Marbles** instead of `1`.
   - Bonus stages (`stage % 10 == 5`): `50%` chance of **Bonus Type 6** and `50%` chance of `0..5` (even without `BallBomb`).
   - **Bonus Type 6**: Places `6 × 7 = 42` Marbles across `col = 2..7`, `row = 2..8` at height `z = (col - 1) * 400 + 300`, each initialized to level `rand() % 2` (`1` or `2` HP).
5. **PANIC Normal Stage `Block_MinusItem` (`0x0041729d`)**: Spawns `Block_MinusItem` on **every** normal stage (including Stages 1–2); the `1/26` × `10` burst on `stage > 19` is TRIAL-only (`mode == 0`).
6. **Boss Hints (`0x00411776`)**: `LogHintNoBomb`, `LogHintNoMachineGun`, and `LogHintReflectMinus` are printed on St.10/20/30 **only** in TRIAL (`mode == 0`).

---

## 4. Remaining Bosses (`boss_id = 6..9`) & Boss Rewards

### 4.1 Boss Entities (`0x00437f31`, `0x00438375`, `0x0043cacd`, `0x00432741`)
- **`BigEye3` (`boss_id = 6`, `0x00437f31`, SPEED St.20+)**:
  - `HP = 17`, `reward_id = 6`, counter-clockwise orbit (`-2π*t/260`), hover `bob_period = 150`.
  - Spawns `SmallEye` every `150` frames (`total_movable < 70` and not during `ReadyGo`).
  - **Bullet-immune**: bullets deal `0` HP and play `SfxId::Hit3` (`3`). Ball Smash deals `-3`, normal ball `-1`, Bomb `-1` (+10 `SmallEye`).
  - Defeat score: `+30,000` (Ball) / `+10,000` (Bomb).
- **`Ryman3` (`boss_id = 7`, `0x0043cacd`, PANIC St.20+)**:
  - `HP = 20`, `reward_id = 7`, `timer = 30`, `period = 60` (same item pool of weight `37` as `Ryman1`).
  - Bomb deals **`-1` HP** (vs `-2` on `Ryman1`/`Ryman2`). Defeat score: `+20,000`.
- **`BigEye4` (`boss_id = 8`, `0x00438375`, GUN St.10 & 20)**:
  - `HP = 27`, `reward_id = 9` (general pool), counter-clockwise orbit, rapid hover `bob_period = 20`.
  - Spawns `SmallEye` every `20` frames (`total_movable < 70` and not during `ReadyGo`).
  - Bullets deal `-1` HP; Ball Smash `-3`, normal `-1`, Bomb `-1` (+10 `SmallEye`).
  - Defeat score: `+30,000` (Ball/Bullet) / `+10,000` (Bomb).
- **`Marble_GunBoss` (`boss_id = 9`, `0x00432741`, GUN St.30+)**:
  - Spawns **`12 × 9 = 108` Marbles** (`col = 1..12`, `row = 1..9`, `z = (col - 1) * 400 + 300`, `hp_index = 3` -> `4` HP each). No entity boss is spawned.
  - Takes `-1` HP from Ball (clears Smash), Bullet, or Bomb.
  - On each Marble break: `1/3` chance to drop a falling item from `(col*12 + 6, row*12 + 6)` with weights `Damage1(7):2, MachineGun(5):1`, movement pattern `2 + rand() % 2`.
  - When the **final** Marble is destroyed (`remaining_marbles == 0`):
    - If `mode == Gun && stage == 30 && owned_counts[29] == 0`: spawns **`KeyItem_End`** (`15 + 29`) at `(18.0, 66.0)`, `pattern = 0`.
    - Else if `hidden_machinegun_found[2] == 0`: spawns **`KeyItem_MachineGun`** (`15 + 5`, `hidden_flag_slot = 2`) at `(18.0, 66.0)`, `pattern = 0`.

### 4.2 Reward Extensions & Trophies (`0x0041b534`, `0x00429e59`..`0x0042a624`)
- `reward_id = 6`: spawns `KeyItem_Eye` (`27`) if `owned_counts[27] == 0`, else general pool (`case 9`).
- `reward_id = 7`: spawns `KeyItem_Ryman` (`28`) if `owned_counts[28] == 0`, else general pool (`case 9`).
- Trophies `UFO` (`26`), `Eye` (`27`), `Ryman` (`28`), and `End` (`29`) are passive items (`max_owned = 1`) with no active or passive gameplay modifier when equipped.
- **Hidden Flag Slot `[2]` Matrix**: `hidden_barrier_found[2]` = 500k score; `hidden_recover3_found[2]` = 1M score; `hidden_machinegun_found[2]` = final `Marble_GunBoss` (when not awarding `KeyItem_End`).
