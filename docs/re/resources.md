# Preloaded Resource Tables & Persistent Save Schemas — `SmashSet.exe`

> **Status**: Phase 1B Verified Specification (derived from static analysis of `SmashSet.exe` at image base `0x00400000`, PE resource inspection, and binary verification of `Save/GameData.sav` and `Save/Ranking.sav`).

---

## 1. Startup Resource Preloading (`0x004418d1`)

After clearing the screen and presenting `"Now Loading..."`, startup (`0x0044245a` -> `0x004418d1`) preloads core sprites, all 51 WAV sound effects, and all 6 MIDI BGM tracks.

### 1.1 Preloaded Sprite Surface Slots (`0x00` – `0x27`)

Sprite loader (`0x0044b793`) assigns sequential slot indices starting at `0` for commonly reused effects, fonts, HUD panels, gauges, and block tiles. On-demand scene/font sprites (such as `Title.bmp`, `BG%03d.bmp`, `FontM1..3.bmp`, `Window*.bmp`, `WinCorner.bmp`) allocate higher free slots in `CSurfaceManager` (`0..355`).

| Slot | Hex | Relative Asset Path | Slot | Hex | Relative Asset Path |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0` | `0x00` | `Data\BMP\Effect_Spark.bmp` | `20` | `0x14` | `Data\BMP\Block\Burn.bmp` |
| `1` | `0x01` | `Data\BMP\Effect_Star1.bmp` | `21` | `0x15` | `Data\BMP\Block\Floor_Default.bmp` |
| `2` | `0x02` | `Data\BMP\Effect_Star2.bmp` | `22` | `0x16` | `Data\BMP\Block\Block_Bomb01.bmp` |
| `3` | `0x03` | `Data\BMP\Effect_Clock1.bmp` | `23` | `0x17` | `Data\BMP\Block\Block_ItemBox.bmp` |
| `4` | `0x04` | `Data\BMP\Effect_Clock2.bmp` | `24` | `0x18` | `Data\BMP\Block\Block_MinusItem01.bmp` |
| `5` | `0x05` | `Data\BMP\Font1.bmp` | `25` | `0x19` | `Data\BMP\Block\Block_PlusItem01.bmp` |
| `6` | `0x06` | `Data\BMP\Font2.bmp` | `26` | `0x1A` | `Data\BMP\Block\Floor_LifeP1_OFF.bmp` |
| `7` | `0x07` | `Data\BMP\Font3.bmp` | `27` | `0x1B` | `Data\BMP\Block\Floor_LifeP1_ON.bmp` |
| `8` | `0x08` | `Data\BMP\Bullet.bmp` | `28` | `0x1C` | `Data\BMP\Block\Floor_LifeP2_OFF.bmp` |
| `9` | `0x09` | `Data\BMP\Panel1.bmp` | `29` | `0x1D` | `Data\BMP\Block\Floor_LifeP2_ON.bmp` |
| `10` | `0x0A` | `Data\BMP\Panel2.bmp` | `30` | `0x1E` | `Data\BMP\Block\Marble00.bmp` |
| `11` | `0x0B` | `Data\BMP\Panel3.bmp` | `31` | `0x1F` | `Data\BMP\Block\Marble01.bmp` |
| `12` | `0x0C` | `Data\BMP\GaugeBarrier.bmp` | `32` | `0x20` | `Data\BMP\Block\Marble02.bmp` |
| `13` | `0x0D` | `Data\BMP\GaugeBase.bmp` | `33` | `0x21` | `Data\BMP\Block\Marble03.bmp` |
| `14` | `0x0E` | `Data\BMP\GaugeBlind.bmp` | `34` | `0x22` | `Data\BMP\Block\Slider_P1.bmp` |
| `15` | `0x0F` | `Data\BMP\GaugeClipper.bmp` | `35` | `0x23` | `Data\BMP\Block\Slider_P1_Barrier.bmp` |
| `16` | `0x10` | `Data\BMP\GaugeLock.bmp` | `36` | `0x24` | `Data\BMP\Block\Slider_P2.bmp` |
| `17` | `0x11` | `Data\BMP\GaugeMachineGun.bmp` | `37` | `0x25` | `Data\BMP\Block\Slider_P2_Barrier.bmp` |
| `18` | `0x12` | `Data\BMP\GaugeStop.bmp` | `38` | `0x26` | `Data\BMP\Block\Shadow_Block.bmp` |
| `19` | `0x13` | `Data\BMP\GaugeSwitch.bmp` | `39` | `0x27` | `Data\BMP\Block\Shadow_Marble.bmp` |

---

### 1.2 Sound Effect (WAV) ID Table (`0x01` – `0x33`)

`CSound::Load` (`0x0044f45a`) loads uncompressed PCM RIFF/WAVE files into explicit DirectSound slots `1..51`. `CSound::Play` (`0x0044f6ed`) restarts the buffer from offset `0` if already playing. Inspection of all 51 original WAV assets confirms standard uncompressed PCM across mono/stereo, 8/16-bit, and `11025`/`22050`/`44100` Hz formats.

| ID | Hex | Relative Asset Path | Primary Context / Role |
| :--- | :--- | :--- | :--- |
| `1` | `0x01` | `Data\WAVE\Hit1.wav` | Ball impact 1 |
| `2` | `0x02` | `Data\WAVE\Hit2.wav` | Ball impact 2 |
| `3` | `0x03` | `Data\WAVE\Hit3.wav` | Ball impact 3 |
| `4` | `0x04` | `Data\WAVE\Hit4.wav` | Ball impact 4 |
| `5` | `0x05` | `Data\WAVE\Smash.wav` | Smash shot |
| `6` | `0x06` | `Data\WAVE\Sight.wav` | Aim sight activation |
| `7` | `0x07` | `Data\WAVE\Barrier.wav` | Barrier reflect |
| `8` | `0x08` | `Data\WAVE\Damage1.wav` | Player damage |
| `9` | `0x09` | `Data\WAVE\Miss.wav` | Ball missed / life lost |
| `10` | `0x0A` | `Data\WAVE\Break1.wav` | Block break 1 |
| `11` | `0x0B` | `Data\WAVE\Break2.wav` | Block break 2 |
| `12` | `0x0C` | `Data\WAVE\Bomb1.wav` | Bomb explosion 1 |
| `13` | `0x0D` | `Data\WAVE\Bomb2.wav` | Bomb explosion 2 |
| `14` | `0x0E` | `Data\WAVE\Clear.wav` | Stage clear |
| `15` | `0x0F` | `Data\WAVE\GameOver.wav` | Game over |
| `16` | `0x10` | `Data\WAVE\Baw.wav` | **Menu locked / invalid action buzz** |
| `17` | `0x11` | `Data\WAVE\Reflection.wav` | Marble / wall reflection |
| `18` | `0x12` | `Data\WAVE\Drop.wav` | Item drop |
| `19` | `0x13` | `Data\WAVE\Count.wav` | Countdown / score tally |
| `20` | `0x14` | `Data\WAVE\Start.wav` | Stage start |
| `21` | `0x15` | `Data\WAVE\AllClear.wav` | All stages cleared |
| `22` | `0x16` | `Data\WAVE\GetKeyItem.wav` | Key-item acquired |
| `23` | `0x17` | `Data\WAVE\KeyItem.wav` | Key-item trigger |
| `24` | `0x18` | `Data\WAVE\Pi.wav` | UI tick / option toggle |
| `25` | `0x19` | `Data\WAVE\Select.wav` | **Menu cursor movement** |
| `26` | `0x1A` | `Data\WAVE\Cat1.wav` | **Menu confirm** |
| `27` | `0x1B` | `Data\WAVE\Cat2.wav` | **Menu cancel / back** |
| `28` | `0x1C` | `Data\WAVE\Poko.wav` | Pop effect |
| `29` | `0x1D` | `Data\WAVE\MachineGun.wav` | Machine gun burst |
| `30` | `0x1E` | `Data\WAVE\Bullet.wav` | Projectile fire |
| `31` | `0x1F` | `Data\WAVE\Pinch.wav` | Pinch warning |
| `32` | `0x20` | `Data\WAVE\ItemOpen.wav` | Item box open |
| `33` | `0x21` | `Data\WAVE\Item_Barrier.wav` | Barrier item pickup |
| `34` | `0x22` | `Data\WAVE\Item_Recover1.wav` | Recover +1 |
| `35` | `0x23` | `Data\WAVE\Item_Recover3.wav` | Recover +3 |
| `36` | `0x24` | `Data\WAVE\Item_Quick.wav` | Speed-up item |
| `37` | `0x25` | `Data\WAVE\Item_Long.wav` | Wide paddle item |
| `38` | `0x26` | `Data\WAVE\Item_MachineGun.wav` | Machine-gun item |
| `39` | `0x27` | `Data\WAVE\Item_Death.wav` | Instant damage/death item |
| `40` | `0x28` | `Data\WAVE\Item_Damage1.wav` | Damage -1 item |
| `41` | `0x29` | `Data\WAVE\Item_Damage3.wav` | Damage -3 item |
| `42` | `0x2A` | `Data\WAVE\Item_Slow.wav` | Slow-down item |
| `43` | `0x2B` | `Data\WAVE\Item_Short.wav` | Narrow paddle item |
| `44` | `0x2C` | `Data\WAVE\Item_Blind.wav` | Blind item |
| `45` | `0x2D` | `Data\WAVE\Item_Switch.wav` | Reverse-controls item |
| `46` | `0x2E` | `Data\WAVE\Item_Stop.wav` | Freeze paddle item |
| `47` | `0x2F` | `Data\WAVE\Item_Lock.wav` | Lock paddle item |
| `48` | `0x30` | `Data\WAVE\KeyItem_Pass.wav` | Pass key-item |
| `49` | `0x31` | `Data\WAVE\KeyItem_Init.wav` | Init key-item |
| `50` | `0x32` | `Data\WAVE\KeyItem_Clean.wav` | Clean key-item |
| `51` | `0x33` | `Data\WAVE\KeyItemReflection.wav` | Reflection key-item |

---

### 1.3 Music (MIDI) ID Table (`0` – `5`)

| Track ID | Relative Asset Path | Usage |
| :--- | :--- | :--- |
| `0` | `Data\MIDI\Title.mid` | Main title screen (`CTitleScene`) |
| `1` | `Data\MIDI\Select.mid` | Menu selection scenes (`CPlayModeSelectScene`, etc.) |
| `2` | `Data\MIDI\Bgm1.mid` | Stage BGM 1 |
| `3` | `Data\MIDI\Bgm2.mid` | Stage BGM 2 |
| `4` | `Data\MIDI\Boss1.mid` | Boss BGM 1 |
| `5` | `Data\MIDI\Boss2.mid` | Boss BGM 2 |

Music control helpers (`0x00401220` stop, `0x00402390` play, `0x00402400` active track ID) loop BGM only when `GameData::bgm_enabled` (`0x00402470`) is `true`. Note: DirectSound playback calls check whether DirectSound initialization succeeded; WinMM MCI plays MIDI asynchronously in `0x0044e9d5`+.

---

## 2. Save File Binary Schemas

### 2.1 `Save/GameData.sav` (`0x00407cd0`, `0x00407d30`, `0x00407d70`, `0x00407e5d`)

Exact file size: **13 bytes** (little-endian).

| Offset | Size | Type | Field Role | Default (`0x00407cd0`/`0x00407d30`) | Notes |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0x00` | 4 | `int32_t` | Format version / header tag | `15` (`0x0F`) | Loaded into `CGameData+0x08` |
| `0x04` | 4 | `int32_t` | `play_time_frames` | `0` | Loaded into `CGameData+0x0C`; incremented `+1` every frame (`0x00407d56`) and saved on exit |
| `0x08` | 1 | `uint8_t` | BGM enabled flag (`0` / `1`) | `1` (`true`) | Loaded into `CGameData+0x10` (`0x00402470`) |
| `0x09` | 4 | `int32_t` | Display / effect mode flags | `0` | Bit `0` (`val & 1`): Sight Type B (`UP+DOWN` toggle); bit `1` (`val & 2`, `0x00403580`): simple rendering mode. Clamped to `0` if `(uint)val > 3` on load (`0x00407e5d`) |

---

### 2.2 `Save/Ranking.sav` (`0x0040c459`, `0x0040c534`, `0x0040c624`, `0x0040c067`)

Exact file size: **180 bytes** = **4 sequential mode records × 45 bytes** corresponding to modes `0=Trial`, `1=Speed`, `2=Panic`, `3=Gun`.

Each 45-byte record has layout (`0x0040bf26`, `0x0040c067`):

| Relative Offset | Size | Type | Field Role | Default |
| :--- | :--- | :--- | :--- | :--- |
| `0x00` | 4 | `int32_t` | Version / header tag | `15` (`0x0F`) |
| `0x04` | 1 | `uint8_t` | Mode cleared flag (`0` / `1`) | `0` (`false`) |
| `0x05` | 12 | `int32_t[3]` | Best stage triple (primary value at `[0]`) | `{0, 0, 0}` |
| `0x11` | 12 | `int32_t[3]` | Best score triple (primary value at `[0]`) | `{0, 0, 0}` |
| `0x1D` | 12 | `int32_t[3]` | Best speed triple (primary value at `[0]`) | `{0, 0, 0}` |
| `0x29` | 4 | `int32_t` | Integrity checksum (`0x0040c0e2`) | `0xE1` (for all-zero defaults) |

`Load` (`0x0040c067`) reads all 45 bytes per mode and validates stream state, discarding the trailing checksum `int32` without gating mode unlock checks. Unlock state for `PlayModeSelectScene` reads the `+0x04` `cleared` flag via `0x00405c10`.
