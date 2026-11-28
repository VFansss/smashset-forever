# 2-Player Versus Mode (`VS`) Behavioral Specification

This document specifies `CVsMenuScene`, `CVsRuleScene`, `CVsGameScene`, `CVsHud`, Player 2 entities, and all 5 VS rule variants verified from `SmashSet.exe` (image base `0x00400000`, `640×480 @ 60` FPS).

---

## 1. Scene Hierarchy, Persistent In-Memory State, & `CVsHud`

### 1.1 VS Scenes
| Scene | `scene_id` | Ctor VA | `Init` VA | `Update` VA | `Draw` VA | Menu Class | `Panel2.bmp` |
| :--- | :---: | :--- | :--- | :--- | :--- | :--- | :--- |
| `CVsMenuScene` | `3` | `0x004070a6` | `0x00407226` | `0x00407257` | `0x0040742c` | `CVsMenu` (`0x0044609a`) | Drawn |
| `CVsRuleScene` | `4` | `0x0040746f` | `0x004075ef` | `0x00407620` | `0x004078a1` | `CVsRuleMenu` (`0x004463f5`) | Drawn |
| `CVsGameScene` | `5` | `0x00406710` | `0x00406a7b` | `0x00406b13` | `0x00406f78` | `CVsGameMenu` (`0x004469d6`) | Suppressed |

- **Strictly 2P Local**: No CPU AI exists; P1 and P2 are controlled locally via keyboard/gamepad.
- **Session Globals** (kept in RAM across matches, never written to `.sav`):
  - `0x00493ac4`: active VS rule `0..4` (`NORMAL`, `SPEED`, `PANIC`, `GUN`, `SURVIVAL`; default `0`).
  - `0x0049373c`: session `1P WIN` counter (default `0`).
  - `0x00493740`: session `2P WIN` counter (default `0`).

### 1.2 `CVsHud` (`0x004078e4`, `0x004079cd`)
Rendered in all 3 VS scenes using `Data/BMP/FontM1.bmp` at origin `(400, 30)`:
- `(400, 30)` `"RULE "` + `(500, 30)` rule string (`"NORMAL"`, `"SPEED"`, `"PANIC"`, `"GUN"`, `"SURVIVAL"`).
- `(415, 60)` `"1P WIN"` + `(515, 60)` integer `1P WIN`.
- `(430, 90)` `"2P WIN"` + `(530, 90)` integer `2P WIN`.

### 1.3 `CVsMenuScene` & `CVsRuleScene`
- Both switch BGM to Track `1` (`Select.mid`), scroll a random `BG%03d.bmp`, and open a `(320, 240)` menu window.
- **`CVsMenu` (`0x00446105`, `0x004462a5`)**: `START`, `RULE`, `EXIT` (plus `ESC` -> Title).
  - Descriptions (3 blank + 1 line + 3 blank): `0x00490268`, `0x00490280`, `0x004902a0`.
  - Confirming `START` stops BGM and transitions to `CVsGameScene`.
- **`CVsRuleMenu` (`0x00446462`, `0x00446737`, `0x00446437`)**: `NORMAL`, `SPEED`, `PANIC`, `GUN`, `SURVIVAL`, starting with cursor at the active VS rule.
  - Descriptions (2 blank before, 4 blank after except `SURVIVAL` uses 2 lines + 2 blank): `0x004902e8`, `0x00490304`, `0x00490324`, `0x00490348`, `0x00490364` + `0x0049038c`.
  - Confirming an item or pressing `ESC` stores `cursor` into the global rule slot and returns to `CVsMenuScene`.

---

## 2. `CVsGameScene` Lifecycle, BGM, & Result Banners

1. **BGM (`0x00406a7b`, `0x00406b13`)**: Picks `rand() % 3` among Tracks `2` (`Bgm1.mid`), `3` (`Bgm2.mid`), and `4` (`Boss1.mid`). Starts on match entry and ensures active playback after tick `279`.
2. **Stage Setup (`CVsStageLoader`, `0x004180cc`)**:
   - Random palette style and random interior floor pattern (`0..14`).
   - `col = 0, row = 1..9`: `Floor_LifeP2` + `Slider_P2`; `col = 20, row = 1..9`: `Floor_LifeP1` + `Slider_P1`.
   - Top/bottom walls across `col = 1..19` (`WallRyman` 1/3 on `row = 10` in `OFFICE`/`CITY`, plus `Bgm2` track check quirk at `0x00415950`).
   - Interior empty except `SURVIVAL` places indestructible `Block_ItemBoxSurvival` at `(col = 10, row = 5), z = 40`.
3. **Win / Draw / Abort (`0x00405fd8`, `0x00406b13`)**:
   - P1 hitting `0` life signals `2` (`2P WIN`); P2 hitting `0` life signals `1` (`1P WIN`). Simultaneous KO on the same frame transitions `1`/`2` -> `3` (`DRAW`), incrementing both `1P WIN` and `2P WIN`.
   - End-of-round stops BGM and opens `CVsGameMenu` (`"CONTINUE"`, `"EXIT"` at `(320, 240)`). `1`/`2`/`3` play `SfxId::Clear` (`14`) and log `0x0048b8f4` (Cyan), `0x0048b904` (Magenta), or `0x0048b914` (Yellow).
   - Parabolic bouncing banner at `(320, 170 - int(3.0*t - 0.1*t*t))` where `t = anim_tick % 30`: `"1P WIN"` (`Font1.bmp`), `"2P WIN"` (`Font2.bmp`), `"DRAW"` (`Font3.bmp`).

---

## 3. All 5 VS Rule Specifications (`0x0041309f`, `0x00412978`, `0x00418e38`, `0x00419078`)

| Rule | `id` | Balls | Ball Params | Paddle Params | Special Arena / Status Mechanics |
| :--- | :---: | :--- | :--- | :--- | :--- |
| **`NORMAL`** | `0` | 2 (`owner=0` at P1, `owner=1` at P2) | `base_speed=1.5`, `mass=1.0`, `smash_max=5.0` | `speed=0.7`, `segments=6` | Spawns `Block_ItemBox` at `(10, 5), z=40` (`1/200`/frame when empty). |
| **`SPEED`** | `1` | Same 2 balls | `base_speed=2.2`, `mass=1.0`, `smash_max=8.0` | `speed=2.0`, `segments=8` | No `Block_ItemBox`. |
| **`PANIC`** | `2` | Same 2 balls | Same as `NORMAL` | `speed=0.7`, `segments=6` | `Block_ItemBox` drops 3 items; Slider hits launch 3 negative items (`dir=opp`), Slider misses launch 1 fast positive item (`pattern=1`). |
| **`GUN`** | `3` | Same 2 balls | `base_speed=0.5`, **`mass=10.0`**, `smash_max=5.0` | `speed=0.7`, `segments=6` | Auto-applies `MachineGun` at `serve_timer == 0`; `MachineGun` gauge never decrements. Bullets (`mass=1.0`) elastically collide (`e=0.8`) with balls. |
| **`SURVIVAL`** | `4` | **0 balls** | N/A | `speed=0.85`, `segments=5` | Auto-applies `Lock` at `serve_timer == 0`; `Lock` gauge never decrements; Sight hidden. Indestructible `Block_ItemBoxSurvival` at `(10, 5)` fires mirrored waves. |

---

## 4. P2 Coordinates, Mechanics, & VS Item Drops

### 4.1 P2 Paddle, Sight, Overlays, Gauges, & Life Floor (`0x0040e259`..`0x0040f76e`, `0x0042c8aa`, `0x00430537`)
- **Geometry**: `bar.x = 0.0`, `GetCenterX() = 9.0`, bullet spawn `(15.0, bar.y)`, uses `Bar_P2B/M/F.bmp` (`36×48`). Drawn right after `col == 0` in depth sort (`0x00412e27`).
- **P2 Sight**: Anchor `x = 12.0`, center `π/2`, clamp `[π/8, 7π/8]`, **`Down` -> `angle += 0.04`, `Up` -> `angle -= 0.04`**. Sprite `SightP2.bmp` (`252×252`). Respects `Switch` and Sight Type A/B.
- **P2 Overlays**:
  - `LockP2.bmp` (`72×60`) at `(sx(9.0, y) - 77, sy(9.0, y) - 58)`
  - `Stop.bmp` (`50×70`) at `(sx(9.0, y) - 25, sy(9.0, y) - 80)`
  - `Pinch.bmp` (`100×400`) at **`(0, 0)`** when `P2.life == 1`
  - `Blind.bmp` (`260×260`) home `(-100.0, -100.0)`, active `(62.0, bar.y)`
  - P2 Gauge `i`: world anchor `((i + 1) * 12, 24.0)` -> blit top-left `(50 + 24 * i, 42 + 12 * i)`
- **`Floor_LifeP2` & `Slider_P2`**: Lit `Floor_LifeP2_ON.bmp` when `P2.life >= 10 - row`; loss stars (`Star1` color `5`) drift with `vx = -(rand() % 80) / 10.0, vy = vx * 0.5`.

### 4.2 Sliders, `Block_ItemBox`, `Block_ItemBoxSurvival`, & Item Reflection
- **Slider Damage Ownership (`0x004330b5`)**: P1 takes `-1` only from `owner ∈ {1, 3}` (0 damage from `{0, 2}`); P2 takes `-1` only from `owner ∈ {0, 3}` (0 damage from `{1, 2}`). KeyItem shields/`BallMiss`/`ItemMiss` do not trigger in VS.
- **P2 Item Hitbox (`0x0041c082`)**: Active when `vx < 0.0 && x + 6 > 6.0 && x - 6 < 12.0`. Sight ON reflects along P2 angle (`vx > 0`, speed `6.0`, Magenta log); Barrier ON reflects `(vx = +6.0, vy = 0.0, dir = +1)`.
- **`Block_ItemBox` (`0x0043121b`)**: Breaks ONLY on Smash ball; direction `dir = (ball.vx < 0.0) ? +1 : -1` (evaluated before velocity reflection):
  - `NORMAL`: spawns 1 item with weights `Barrier=6, Recover1=6, Recover3=2, Quick=8, Long=6, MachineGun=1, Death=4, Damage1=12, Damage3=6, Slow=10, Short=12, Blind=10, Switch=12, Stop=12, Lock=12` (sum `119`).
  - `PANIC`: spawns 3 items (patterns `2+(r&1)`, `4+(r&1)`, `6+(r&1)`): `20%` positive pool (`10,30,3,10,10,1`), `20%` 3× `Death`, `60%` negative pool (`4,12,6,10,12,10,12,12,12`).
- **`Block_ItemBoxSurvival` (`0x004317ad`, `0x00431892`)**: Fires mirrored item pairs every `interval` (`55`, `1/20` rolls changing to `55`/`42`/`30`) whenever `serve_timer == 0`. Weights: `Recover1=5, Quick=2, Long=2, Death=2, Damage1=80, Slow=2, Short=1, Stop=1` (sum `95`); mirrored pattern pairs `{(2,3),(3,2),(4,5),(5,4),(6,7),(7,6)}`.
