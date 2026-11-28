# Reverse-Engineering Specification: TRIAL Mode (`SmashSet.exe`)

This document records verified behavioral specifications for **TRIAL mode** in `SmashSet.exe` (image base `0x00400000`, `640x480` at `60` FPS), derived from Ghidra `12.2` static inspection, disassembly, PE data tables, and BMP/SAV inspection.

---

## 1. Scene & Progression (`CTrialScene`, `CSinglePlayScene`)

- **Class hierarchy**: `CTrialScene` (`0x00404653`, `mode_id = 0`) subclasses `CSinglePlayScene` (`0x00403600`, `scene_id = 2`) with shared HUD (`0x00404d49`) and `CSingleField` (`0x004109fb`).
- **Stage goal**: `target_stages = 30` (`0x1E`) if `ranking.trial.cleared == false`, or `123456789` (`0x75BCD15`, Endless mode) once cleared.
- **Boss order** (`0x00404653`, spawned in `0x00417928` on `stage % 10 == 0` indexed by `min(stage / 10 - 1, 6)`):
  - `{0, 1, 2, 3, 4, 5, 4}` -> Stage 10 `BigEye1`, Stage 20 `Ryman1`, Stage 30 `UFO1`, Stage 40 `BigEye2`, Stage 50 `Ryman2`, Stage 60 `UFO2`, Stage 70+ `Ryman2`.
- **`ShortCut` KeyItem (`0x004038e7`)**: In `mode_id == 0` (TRIAL), equipping `ShortCut` (index `20`) advances stage initialization by `+15`, starting directly at **Stage 16**.
- **Stage item-drop pacing** (`0x00404653` -> `CSingleStageLoader` / `Block_Normal::OnDropItem` `0x0042d815`):
  - Normal stages keep base ball initial speed `1.5`, item-drop denominator / max active items `(80, 1)` on stages 1–2, `(65, 2)` on 3–9, `(50, 3)` on 10–19, `(40, 1000)` on 20+.
  - Stage time limit: `4500` frames (`75s`) on normal/bonus stages; `10800` frames (`180s`) on boss stages (`stage % 10 == 0`).
- **BGM selection** (`0x004038e7`, `0x00403a6d`):
  - Enters with `MusicTrack::Bgm1` (`2`).
  - After `279` (`0x117`) ticks on stage entry:
    - `stage % 10 == 0 && (stage == 30 || stage >= 60)` -> `MusicTrack::Boss2` (`5`, `Boss2.mid`)
    - `stage % 10 == 0` -> `MusicTrack::Boss1` (`4`, `Boss1.mid`)
    - `stage % 10 == 5` -> `MusicTrack::Bgm2` (`3`, `Bgm2.mid`)
    - Otherwise -> `MusicTrack::Bgm1` (`2`, `Bgm1.mid`)
- **Stage clear, Game Over, Abort** (`0x00403a6d`, `0x004047d6`, `0x00445f00`):
  - Stage clears when `remaining_marbles == 0 && remaining_bosses == 0 && active_key_item_pickups == 0`.
  - Clearing `stage == target_stages` sets `cleared = true`, updates `Save/Ranking.sav` & `Save/KeyItemSet.sav`, plays `SfxId::Clear` (`14`), renders `Data/BMP/GameClear.bmp` (`640x500`, 5 frames of `640x100` at `(0, 50)`, 8 ticks/frame), spawns celebratory `Effect_Star3` (`type = 3`, 1/frame at `(320, -60)`) + `Effect_Ryman` (`type = 10`, `1/500`/frame), and opens `RESTART` / `EXIT`.
  - Life `== 0` opens `RESTART` / `EXIT` with `SfxId::GameOver` (`15`), stops music, saves `Ranking.sav` & `KeyItemSet.sav`.
  - `ESC` pauses/aborts with `SfxId::Cat2` (`27`), stops music, saves `KeyItemSet.sav` only, opens `RESTART` / `EXIT`.
- **HUD** (`0x00404d49`, `0x00404f23`, `0x00404fe2`):
  - `FontM1.bmp` (normal) and `FontM2.bmp` (flashes for `20` frames when value changes).
  - Origin `(440, 70)`: `STAGE` at `(440, 70)` + value at `(520, 70)`; `SCORE` at `(455, 100)` + value at `(535, 100)`; `SPEED` (`int(max_ball_speed * 1000.0)`) at `(470, 130)` + value at `(550, 130)`.

---

## 2. `Save/Ranking.sav` Serialization & Checksum (`0x0040bff3`..`0x0040c624`)

- `Save/Ranking.sav` is `180` bytes = `4` entries (`Trial, Speed, Panic, Gun`) × `45` bytes:
  - `+0x00` (`int32`): `version` (default `15`)
  - `+0x04` (`uint8`): `cleared` (`0` or `1`)
  - `+0x05` (`3 × int32`): `top_stages[0..2]`
  - `+0x11` (`3 × int32`): `top_scores[0..2]`
  - `+0x1D` (`3 × int32`): `top_speeds[0..2]`
  - `+0x29` (`int32`): `checksum`
- **Top-3 insertion (`0x0040be27`)**: Non-zero values are inserted into descending order (shifting lower slots down while `value >= slot[i]`).
- **Checksum (`0x0040c0e2`)**:
  - Let `term(v) = ((v % 511) * (v % 511)) % 256` (signed remainder `v % 0x1FF`).
  - `checksum = term(version) + term(cleared ? 1 : 0) + sum(term(top_stages[i]) + term(top_scores[i]) + term(top_speeds[i]))` for `i = 0..2`.
  - Default entry (`version = 15`, `cleared = 0`, all metrics `0`) yields `(15 * 15) % 256 = 225` (`0xE1`), verified byte-for-byte against `Save/Ranking.sav`.

---

## 3. Isometric Grid, Projection, and Stage Patterns (`0x0040ffd0`, `0x0040e880`, `0x00415350`, `0x0041729d`)

- **Grid**: `21` columns (`col = 0..20`) × `11` rows (`row = 0..10`), each tile `12 × 12` world units (`x ∈ [0, 252]`, `y ∈ [0, 132]`).
  - `col = 0, row = 1..9`: P2 `Slider` + `Floor_LifeP2` (P2 absent in 1P -> silent solid wall).
  - `col = 20, row = 1..9`: P1 `Slider` + `Floor_LifeP1`.
  - `row = 0, 10, col = 1..19`: Top & bottom `Wall` borders (`WallRyman` with `1/3` chance on `row = 10` in `OFFICE`/`CITY`).
  - `col = 1..19, row = 1..9`: Playable interior.
- **Projection & Polar Trig**:
  - `screen_x(x, y) = int(2.0 * x - y + 134.0)` (`0x0040e880`)
  - `screen_y(x, y) = int(x + 2.0 * y - 18.0)` (`0x0040e8a0`)
  - `INV_SQRT5 = 1.0 / sqrt(5.0) ≈ 0.4472135955`
  - Polar velocity (`0x00461ff4` = `sin`, `0x00461f44` = `cos`): `vx = sin(angle) * speed`, `vy = -cos(angle) * speed`.
- **Stage Pattern Tables (`0x00477750`, `0x00479f64`)**:
  - `15` floor patterns (`0x00477750`, values `0..2`) and `17` block height patterns (`0x00479f64`, values `0..9`).
  - Each pattern is stored in PE `.rdata` as `9 rows × 19 cols` (`0x2AC` bytes per pattern: `row * 19 * 4 + col * 4`).
- **Palette Style Selection (`0x0041789d`)**: `styles[(stage / 5) % styles.size()]` across `NORMAL, DICE, BLOCK, OFFICE, SHED, CITY, GARDEN, DUNGEON`.
- **Normal Stage Placement (`0x0041729d`)**:
  - Stages 1–2 use block pattern `0`; stage `>= 3` chooses `0` (50%) or `rand() % 17` (50%).
  - Stack height `1` cells have `1/70` (`1/15` in `OFFICE`) chance to become `Block_Hard`. Blocks spawn at `z = (col - 1) * 400 + 300` and cascade downward (`vz -= 1.2`, clamped `-40.0`, `SfxId::Drop` `18`).
  - Spawns `5..8` `Block_Bomb`, optional `Block_PlusItem` (`1/6` if `Present` equipped), `Block_MinusItem` (stage `>= 3` `1/3` chance: `10` on `stage > 19` with `1/26`, else `1..3` with `1/10` or `1`), optional `Block_Goki` (`1/3` on `GARDEN`/`SHED`), and `1` `Marble` (`col, row ∈ [1..9]`) whose HP = `min(1 + nearby_5x5_bombs, 4)` (`0x00432621`).
- **Bonus Stages (`stage % 10 == 5`, `0x00416227`)**:
  - `rand() % 6` if `BallBomb` equipped, else `rand() % 4`: `0` = 7× `Ryman4` + 2 `Marble`, `1` = 13×9 `Block_Normal(35)` + 2 `Marble`, `2` = 13×9 animated `Block_Normal(50..53)` + 2 `Marble`, `3` = 6×9 `Block_MinusItem` + 4 `Marble`, `4` = 7×7 checkerboard `Block_Hard` + 1 `Marble`, `5` = 9×12 alternating stack at `col = 11` + 1 `Marble`.

---

## 4. Paddle (`CBar`), Sight (`CSight`), Ball (`CBall`), Bullet (`CBullet`), Gauges (`CGauge`)

- **Paddle P1 (`0x0040ca30`..`0x0040e137`)**:
  - Fixed `x = 240.0`, initial `y = 66.0`, `speed = 0.7` (clamped `[0.2, 10.0]`), `segments = 6` (`[0, 12]`), `life = 5` (`[0, 9]`).
  - Half-length `half = segments * 2 + 4`; paddle Y clamped `[12 + half, 120 - half]`.
  - Velocity integration: `vy += dir * speed`, `y += vy`, `vy *= 0.6` (`|vy| < 0.05 -> 0`).
  - Ball catch hitbox (`0x0040dcba`): `(y - half - 4.0, y + half)`.
  - Life reaching `1` plays `SfxId::Pinch` (`31`) and animates `Pinch.bmp` (`100x400`, frames `0, 1, 2, 1`) at `(540, 380)`. Life reaching `0` triggers Game Over.
- **Sight (`0x0042c510`..`0x0042cb90`)**:
  - Type A (`display_flags & 1 == 0`): toggle on Action JustPressed (`Space` / P1 Action). Type B: Action OR `Up`+`Down` pressed within `hold_frames < 3`.
  - Anchor `(240.0, bar.y)`, center angle `3π/2`, clamped `[9π/8, 15π/8]`, step `±0.04` rad/frame (`Up` increases angle, `Down` decreases). `Switch` swaps Up/Down.
  - Serve lock: `180` frames (`3s`), forces Sight ON; on `0`, launches ball `i` at `angle = sight.angle + i * 0.2`, `speed = base_speed * 1.4`, closes Sight (`SfxId::Sight` `6`).
- **Ball (`0x00435920`..`0x0043661c`)**:
  - Normal radius `9 * kInvSqrt5 + 1.0 ≈ 5.025`; `BigBall` radius `13.5 * kInvSqrt5 + 1.0 ≈ 7.037`. `2ndBall` spawns extra ball with `owner = 0` (no damage to P1 on miss).
  - TRIAL initial `base_speed = 1.5`, growth `+0.00003`/frame (`+0.000018` with `SlowBall`).
  - Speed regulator: if `smash_timer > 0 && speed < 5.0` -> `×1.35`; else `< base_speed` -> `×1.05`; `> base_speed` -> `×0.96`.
  - Smash (`SetSmash(true)`): `smash_timer = 70`, rescales current speed to `1.0`, `mass = 2 * base_mass`, emits 5 `Star1`/frame.
  - Catching with Sight ON activates Smash along `sight.angle` (`SfxId::Smash` `5`); without Sight adds `ball.vy += bar.vy * 0.4`.
  - `ENDLESS` anti-stall: `900/960/1020` frames warn + `SfxId::Pi` (`24`), `1080` frames blasts ball at `3.5 * base_speed` in random direction (`SfxId::Break1` `10`).
- **MachineGun (`CBullet`, `0x00436ec0`)**:
  - Fires every `3` frames while `serve_timer == 0`, Sight ON, and `MachineGun` gauge `> 0` (`SfxId::MachineGun` `29`): pos `(237.0, bar.y)`, angle `sight.angle ± 0.05`, speed `[8.00, 8.99]`, radius `4 * kInvSqrt5`. Despawns on first hit (`SfxId::Bullet` `30`).
- **Status Gauges (`0x00418ad0`..`0x00419078`, `0x0040f676`)**:
  - Durations: `Barrier` `1440`, `MachineGun` `480`, `Blind` `660`, `Switch` `480`, `Stop` `240`, `Lock` `600`.
  - Active gauges stack diagonally for P1 at screen `(482 - 24*i, 258 - 12*i)` with `GaugeBase.bmp` + clipped fill via `GaugeClipper.bmp` shifted `(offset / 2, -offset)` where `offset = (remaining * 150) / max_duration`.

---

## 5. Blocks, Bombs, Marbles, Walls, Sliders, & Effects

- **Swept tile collision (`0x0043abae`)**: tests segment against occupied `[col*12 - r, col*12 + 12 + r] × [row*12 - r, row*12 + 12 + r]` boxes. Airborne bottom blocks (`z != 0`) reflect solids without damage.
- **`Block_Normal`**: 1 HP, `+100 * (stage / 15 + 1)` pts; pierces through single-layer blocks cleanly (`SfxId::Break1` `10`); `1/520` KeyItem roll (when lockout `== 0` and no live KeyItem), else `1 / drop_denom` falling item.
- **`Block_Hard`**: HP `1..4` (`W/36` slices), `+150` hit + `+400` break (`SfxId::Poko` `28`).
- **`Block_Bomb`**: `5 × 5` tile explosion + `Burn.bmp` floor scorch + hits entities within `radius + 30.0`, `+350` pts (`SfxId::Bomb1/2`); chain explosions use a `30`-frame fuse.
- **`Block_PlusItem` / `Block_MinusItem` / `Block_Goki`**: Smash-ball only to break (`+2000` / `+2000` / `+1600` pts). `Block_Goki` spawns `CGoki` (`1/100` while `< 20` entities, plus `20` on break).
- **`Marble` (`type = 9`)**: floating stage-clear target; clearing all non-Marble breakable blocks awards `+10,000` All-Clear Bonus (`SfxId::AllClear` `21`).
- **`WallRyman`**: seated salaryman knocked down by Smash Ball or Bullet (`+1000` pts) or Bomb (`+700` pts), with `1/60` chance to float upward.
- **`Slider` & `Floor_Life`**: `col = 20, row = 1..9` displays `life >= 10 - row` with 6-frame `Floor_LifeP1_ON.bmp` (`tick / 5 % 6`); transitions emit 20 `Star1` particles; missed damaging balls (`owner ∈ {1, 3}`) check Barrier -> `BallMiss` (`1/4`) -> `-1` life (`SfxId::Damage1` `8`).
- **All 9 Effects (`0x0043f1cc`..`0x00440c2c`)**: `Star1` (`1`), `Star2` (`2`), `Star3` (`3`), `Spark` (`4`), `Text` (`5`), `Clock` (`6`, Quick/Slow), `Cursor` (`7`, Long/Short), `ReadyGo` (`8`, 200f with `Count` at `1,60,120` & `Start` at `180`), `Ryman` (`10`, GameClear easter egg).

---

## 6. Falling Items, Key Items, Milestones, & Bosses

- **Falling Items (`0..14`)**: `Barrier, Recover1, Recover3, Quick, Long, MachineGun, Death (-10 life), Damage1, Damage3, Slow, Short, Blind, Switch, Stop, Lock`.
- **Paddle item priority (`0x0041c082`)**: Sight Reflection (speed `6.0` along `sight.angle`, `pattern = 11`) -> `ItemMiss` (`1/3` negative items) -> Equipped Shield KeyItem (`6..14`, consumes 1 charge & reflects!) -> Collect -> Missed-paddle Barrier bounce (`(-6.0, 0.0)`).
- **Key Items (`0..29`)**:
  - `F1..F8` in original is mapped in *SmashSet Forever* to `1..8` hotbar keys (keeps `F2` free for live language toggle).
  - Charges refill once at game start (`remaining = owned_count`). Empty/passive/0-charge slots emit `SfxId::Baw` (`16`).
  - `StagePass` (`15`) decrements 1 charge unconditionally and fails on boss stages (`stage % 10 == 0`). On normal stages, destroys all `Marble`s and sets a 2-stage random block KeyItem drop lockout.
  - `BallBomb` (`18`) detonates `5 × 5` blasts around every active ball, then plays `SfxId::Bomb1` (`12`) once (`0x00410657`).
- **Secret Key Item Flags**:
  - Score `>= 500,000` -> `KeyItem_Barrier` (flag `barrier_extra[2]`)
  - Score `>= 1,000,000` -> `KeyItem_Recover3` (flag `recover3_extra[2]`)
  - All `Goki` cleared on a Goki stage -> `KeyItem_Recover3` (`recover3_extra[1]`)
  - Defeat `UFO` (`Gray` chain) with **0 Key Items equipped** -> `KeyItem_Barrier` (`barrier_extra[1]`)
  - Wait `30s` past `TIME OVER` (`timer == -1800`) -> `KeyItem_ItemMiss`
- **TRIAL Bosses**:
  - **`BigEye1` (St.10, 10 HP)** & **`BigEye2` (St.40, 24 HP)**: orbit circle radius `30` around `(66, 66)`, spawn `SmallEye` (`1` HP), **Bomb hits (`-1` HP) immediately spawn 10× `SmallEye`**. Defeat: `+10,000` pts; `BigEye1` drops `BallBomb`/`Death`/`Present`/`Barrier[0]`/`MachineGun[0]`/50% pool; `BigEye2` drops `SlowBall`.
  - **`Ryman1` (St.20, 14 HP)** & **`Ryman2` (St.50, 20 HP)**: stationary; **normal balls deal 0 dmg**, Smash deals `-3`, Bomb deals `-2`, **Bullets deal 0 dmg and trigger immediate negative-item counter-attack**! Periodic item throws (`160f` / `100f`). Defeat: `+20,000` pts; `Ryman1` drops `ShortCut`/`Recover3[0]`/`Barrier[0]`/`MachineGun[0]`/`BigBall`/`2ndBall`/20% pool; `Ryman2` drops `MachineGun[1]`.
  - **`UFO1` (St.30, 6 HP)** & **`UFO2` (St.60, 13 HP)**: **immune to Balls, Bullets, and Bombs**; damaged **only by reflected items** (`item.vx < 0`, `-1` HP). Periodically fires 3× `Item_Short` + `Item_Damage3`. Defeat (`+30,000` / `+50,000` pts) spawns **3× `Gray1` / `Gray2`** (`4` HP each); whenever one Gray dies, survivors heal `+3` / `+5` HP and speed up attacks (`320/200/100` or `270/140/30` frames), evading `2/3` of Bullets (`"MISS"`). Final Gray (`+5,000` each) drops `KeyItem_UFO` (`Gray1`) / `KeyItem_BallMiss` (`Gray2`).
