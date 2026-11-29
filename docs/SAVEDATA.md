# Save Data & Configuration Specification — SmashSet Forever

This document covers the [original SmashSet save formats](#original-smashset-save-formats)
and the [save features added by SmashSet Forever](#smashset-forever-additions).

---

## Original SmashSet save formats

> [!IMPORTANT]
> **Project Goal & Invariant**: **SmashSet Forever** MUST remain **100% read/write compatible** with original *SmashSet* `Save/*.sav` files (`GameData.sav`, `KeyConf.sav`, `KeyItemSet.sav`, and `Ranking.sav`).
>
> **Never extend, add custom fields to, or alter the binary format of original `.sav` files.** Any new or engine-specific persistent settings added by SmashSet Forever (such as UI language selection or future platform/emulator preferences) MUST live in `Save/Forever.dat`.

All multi-byte integers in original `.sav` files use **little-endian** byte order.

### `Save/GameData.sav` — **13 bytes**
Verified in `CGameData` constructor (`0x00407cd0`), serializer (`0x00407d70`), and loader (`0x00407e5d`).

| Offset | Size | Type | Field | Default / Notes |
| :--- | :--- | :--- | :--- | :--- |
| `0x00` | 4 | `int32` | `version` | `15` (`0x0F`) |
| `0x04` | 4 | `int32` | `play_time_frames` | Total play-time frame counter incremented every frame (`0x00407d56`) and flushed on clean exit |
| `0x08` | 1 | `uint8` | `bgm_enabled` | `1` = BGM ON, `0` = BGM OFF (`0x00408132`) |
| `0x09` | 4 | `int32` | `display_flags` | Bit `0` (`0x004035e0`): Sight Type (`0` = A `[SPACE]`, `1` = B `[UP]+[DOWN]`).<br>Bit `1` (`0x00403580`): Draw Type (`0` = Normal A, `1` = Simple B).<br>Out-of-range values (`> 3` or `< 0`) clamp to `0` on load (`0x00407e5d`). |

---

### `Save/KeyConf.sav` — **16 bytes**
Verified in `CKeyConfig` defaults (`0x0040bc1d`), serializer (`0x0040ba50`), and loader (`0x0040baf8`). Stores raw DirectInput (`DIK_*`) scancodes.

| Offset | Size | Type | Field | Default Scancodes |
| :--- | :--- | :--- | :--- | :--- |
| `0x00..0x03` | 4 | `uint8[4]` | `p1` directions | Up `0xC8`, Down `0xD0`, Left `0xCB`, Right `0xCD` |
| `0x04..0x07` | 4 | `uint8[4]` | `p1` action[0..3] | `0x39` (`DIK_SPACE`) × 4 |
| `0x08..0x0B` | 4 | `uint8[4]` | `p2` directions | Up `0x1E` (`A`), Down `0x2C` (`Z`), Left `0x4B` (`Numpad4`), Right `0x4D` (`Numpad6`) |
| `0x0C..0x0F` | 4 | `uint8[4]` | `p2` action[0..3] | `0x9C` (`DIK_NUMPADENTER`) × 4 |

---

### `Save/KeyItemSet.sav` — **169 bytes**
Verified in `CKeyItemManager` (`0x004226e0`), serializer (`0x00423e11`), and loader (`0x00424092`).

| Offset | Size | Type | Field | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `0x00` | 4 | `int32` | `version` | `19` (`0x13`) |
| `0x04` | 4 | `int32` | `item_count` | Always `30` (`0x1E`) |
| `0x08..0x7F` | 120 | `int32[30]` | `owned_counts` | Owned stack count per catalog index `0..29` (`0` = unowned) |
| `0x80..0x9F` | 32 | `int32[8]` | `equipped_slots` | Catalog index `0..29` assigned to hotbar slots `1..8`, or `-1` (`0xFFFFFFFF`) if empty |
| `0xA0..0xA2` | 3 | `uint8[3]` | `hidden_barrier_found` | One-time stage pickup flags (`0x00422640`) for Barrier spots |
| `0xA3..0xA5` | 3 | `uint8[3]` | `hidden_recover3_found` | One-time stage pickup flags (`0x00422660`) for Recover3 spots |
| `0xA6..0xA8` | 3 | `uint8[3]` | `hidden_machinegun_found` | One-time stage pickup flags (`0x00422680`) for MachineGun spots |

#### Catalog Order (`0..29`)

| Index | Asset Stem (`KeyItem_*.bmp`) | Max Count | Type | Category / Activation |
| :---: | :--- | :---: | :--- | :--- |
| `0` | `Barrier` | 3 | Active | Temporary ball-damage shield |
| `1` | `Recover1` | 5 | Active | Restore 1 HP |
| `2` | `Recover3` | 3 | Active | Restore 3 HP |
| `3` | `Quick` | 5 | Active | Increase paddle speed |
| `4` | `Long` | 5 | Active | Extend paddle width |
| `5` | `MachineGun` | 3 | Active | Fire shots from aim sight |
| `6` | `Death` | 6 | Passive | Auto-reflect Game Over drops |
| `7` | `Damage1` | 6 | Passive | Auto-reflect 1-Damage drops |
| `8` | `Damage3` | 6 | Passive | Auto-reflect 3-Damage drops |
| `9` | `Slow` | 6 | Passive | Auto-reflect Speed Down drops |
| `10` | `Short` | 6 | Passive | Auto-reflect Short Paddle drops |
| `11` | `Blind` | 6 | Passive | Auto-reflect Blind drops |
| `12` | `Switch` | 6 | Passive | Auto-reflect Reverse Control drops |
| `13` | `Stop` | 6 | Passive | Auto-reflect Freeze drops |
| `14` | `Lock` | 6 | Passive | Auto-reflect Sight Lock drops |
| `15` | `StagePass` | 4 | Active | Skip current non-boss stage |
| `16` | `Init` | 2 | Active | Reset paddle length, speed, and life |
| `17` | `Clean` | 9 | Active | Cure status effects |
| `18` | `BallBomb` | 25 | Active | Detonate 5x5 area around ball |
| `19` | `Present` | 1 | Passive | Bonus presents chance |
| `20` | `ShortCut` | 1 | Passive | Start Trial mode at Stage 16 |
| `21` | `BallMiss` | 1 | Passive | Chance to evade ball damage |
| `22` | `ItemMiss` | 1 | Passive | Chance to evade negative items |
| `23` | `BigBall` | 1 | Passive | Larger ball |
| `24` | `2ndBall` | 1 | Passive | Extra harmless ball |
| `25` | `SlowBall` | 1 | Passive | Slower ball acceleration |
| `26` | `UFO` | 1 | Trophy | Trial clear proof (no effect) |
| `27` | `Eye` | 1 | Trophy | Speed clear proof (no effect) |
| `28` | `Ryman` | 1 | Trophy | Panic clear proof (no effect) |
| `29` | `End` | 1 | Trophy | Gun clear proof (no effect) |

---

### `Save/Ranking.sav` — **180 bytes**
Verified in `0x0040c534` (Save), `0x0040c624` (Load), and `0x0040bff3` (mode record write). Contains **4 consecutive 45-byte records** in mode order:

1. `[0]` `TRIAL` (`0x00..0x2C`)
2. `[1]` `SPEED` (`0x2D..0x59`)
3. `[2]` `PANIC` (`0x5A..0x86`)
4. `[3]` `GUN` (`0x87..0xB3`)

Layout of each 45-byte (`0x2D`) entry:

| Relative Offset | Size | Type | Field | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `0x00` | 4 | `int32` | `version` | `15` (`0x0F`) |
| `0x04` | 1 | `uint8` | `cleared` | Non-zero if mode has been cleared (unlocks next mode) |
| `0x05` | 12 | `int32[3]` | `max_stage_triple` | Highest stage reached (`value` at `[0]`) |
| `0x11` | 12 | `int32[3]` | `max_score_triple` | Highest score achieved (`value` at `[0]`) |
| `0x1D` | 12 | `int32[3]` | `max_speed_triple` | Highest speed recorded (`value` at `[0]`) |
| `0x29` | 4 | `int32` | `validation_tag` | Computed integrity tag (`0x0040c0e2`) |

---

## SmashSet Forever additions

### Engine settings in `Save/Forever.dat`

All persistent settings introduced by **SmashSet Forever** live exclusively in **`Save/Forever.dat`**, leaving all `.sav` files untouched on disk.

Format: plain UTF-8 `key=value` lines (`#` comments, forward-compatible unknown-key ignoring):

```ini
# SmashSet Forever engine settings (kept separate from original Save/*.sav files)
version=1
language=en
fullscreen=false
```

Currently supported keys:
- `version`: positive integer schema version (currently `1`).
- `language`: `en` (default) or `ja`. Updated automatically on disk when toggling language with `F2` (unless debug mode is active or `--data-dir` is read-only).
- `fullscreen`: `false` (default, `640x480` resizable window) or `true` (fullscreen display with hidden mouse cursor). Updated automatically on disk when toggled via `OPTION -> Full Screen`.

---

### Key Item hotbar controls

Original `SmashSet.exe` binds hotbar slot assignment inside `CKeyItemScene` (`0x0042454f`)
to `F1`–`F8` and number keys `1`–`8`. SmashSet Forever uses number keys `1`–`8`
(`DIK_1..DIK_8`) for the keyboard binding, keeping function keys free for shortcuts such
as `F2` for the language toggle. Both games store assignments in `equipped_slots[0..7]`
in `KeyItemSet.sav`.

### Debug Unlock Mode (`--debug` / `smashdebug`)

For development and playtesting, **SmashSet Forever** includes a one-way in-memory **Debug Unlock Mode**:

- **Activation**:
  - Launch with `--debug` on the command line, OR
  - Type **`smashdebug`** on the keyboard while on the Main Menu (`TitleScene`).
  - Internally backed by `DebugCheatDetector` (sequence matcher decoupled from raw Win32/SDL events so future platforms such as Android can plug in button/touch command sequences cleanly).
- **Audio & Visual Feedback**:
  - Plays `GetKeyItem.wav` (`SfxId::GetKeyItem`) once upon activation and displays a flashing 4-color square indicator at `(624, 464)` (mirroring original debug flag `DAT_00493a90` behavior at `0x00442a52`).
- **Behavior**:
  - Unlocks all single-player modes (`SPEED`, `PANIC`, `GUN`) in `PlayModeSelectScene` and grants maximum stack counts for all 30 Key Items in memory (`KeyItemSet::unlock_all_max()`).
  - **One-way for the session**: once enabled, debug mode cannot be deactivated until exiting the application.
  - **Disk Save Protection**: while debug mode is active, **all writes to `Save/GameData.sav`, `Save/KeyItemSet.sav`, and `Save/Forever.dat` are suppressed**, ensuring real player save files are never overwritten with unlocked debug state.

### Memory Card audio transfer

Open **SAVEDATA** on the title screen or **Memory Card** in the web portal before Play.
Choose **Receive audio** on one device, then **Send audio** on the other. Bring the
sending speaker close to the receiving microphone and raise the media volume as long
as the speakers sound clean. The microphone meter shows the incoming level.
The sender repeats the signal until canceled, so the receiver can join after playback starts.
Stop the sender when the receiving device shows the save preview, then lower its media
volume. The receiver checks the signal and shows changes to unlocks, records, and items
before asking to overwrite the save.
Audio transfers preserve the destination's `KeyConf.sav` and `Forever.dat`. The web portal's
**File** tab can back up or import both.

**Reset savegame** restores the defaults for `GameData.sav`, `KeyItemSet.sav`, and
`Ranking.sav`. Wait 15 seconds after selecting the action, then confirm again. The game
also updates its live state and returns to the title menu. The portal offers the same
reset while the game is closed. Both leave `KeyConf.sav` and `Forever.dat` alone.

#### Transfer format

The transfer contains the 362 original bytes of `GameData.sav`, `KeyItemSet.sav`, and
`Ranking.sav`, in that order. The frame header contains ASCII `SSMC` (4 bytes), version
`1` (1 byte), codec (1 byte), and little-endian body length (2 bytes). Codec 0 is raw.
Codec 1 uses literals and encodes repeated bytes or a literal `FF` as `FF count value`.
The sender uses the smaller body. A little-endian CRC32 of the header and body closes the
frame. The receiver requires exactly 362 decoded bytes and validates the original save formats.

The modem sends at 200 bit/s at 48 kHz with 18.4 kHz for zero and 18.8 kHz for one.
Receivers can also decode the 1200 Hz and 2400 Hz signals sent by older builds at 200
or 400 bit/s. The web developer panel links to an Audio Probe that repeats the two
high-frequency tones for testing the speaker-to-microphone path.
The sender transmits 160 alternating bits, starting with zero, then the MSB-first sync
word `92E59A6C` and the frame, MSB first per byte. Each repetition includes a 500 ms silent
gap. The receiver listens for up to 45 seconds per attempt and reports a timeout on
screen. A restore keeps a pending journal until all three files have been replaced, so an
interrupted restore can be completed when the save next opens.

#### Testing the acoustic path

The [Audio Probe](../web/audio-probe.html) ships at `/audio-probe.html` on the web build.
It plays the two high-frequency tones repeatedly at low gain and reports each tone
separately on the receiver. Use it to check the speaker-to-microphone path independently
of the save modem. Use HTTPS or localhost for web microphone capture. Microphone
permission still has to be granted by the browser and operating system.

The in-game and portal microphone meters show the overall input level. **Signal locked**
means the receiver found the modem's sync word. The overwrite preview appears after the
complete frame passes the CRC32 and save format checks. If the meter moves but the
receiver keeps searching, use the probe to check both tones. If the receiver locks
without showing the preview, it has not accepted a complete packet and the sender can
keep repeating. Keep the devices close and use a playback level that sounds clean.

During browser testing, a Windows laptop and a Retroid Pocket 6 transferred saves in both
directions, including playing and unlocking content on the handheld before sending the
updated save back. An Android phone also sent valid saves, though its transmissions
sometimes needed several repetitions. An earlier probe using 18.6 kHz and 19.4 kHz
detected both tones during local playback on the laptop. Neither tone was detected
through the tested Remote Desktop connection. These observations apply to the devices
and settings tested.
The C++ tests use synthetic PCM and cover both bands, weak signals, legacy timing, and
joining after playback starts. Native desktop acoustic transfer and Android native
capture were not part of the reported hardware tests.
