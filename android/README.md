# SmashSet Forever — Android

The Android app (ROADMAP Phase A-3): the shared C++20 engine and SDL3, packaged with Gradle. It needs
Android 10 (API 29) or newer and runs on phones, tablets and Android handhelds (e.g. Retroid Pocket).

| Piece | Where |
| :--- | :--- |
| Native engine (`libmain.so`, SDL3 linked statically) | the repository's [`CMakeLists.txt`](../CMakeLists.txt), built by the Android Gradle Plugin |
| SDL3 Java glue (`org.libsdl.app`, vendored from SDL `release-3.4.20`) | `app/src/main/java/org/libsdl/app/` |
| First-run screen, game activity | `app/src/main/java/io/github/vfansss/smashsetforever/` |
| Version, download links | [`config/project_info.json`](../config/project_info.json) (read at build time) |

## What players see

1. **First run**: a screen asks for the original game `.zip` (system file picker, no storage permission) and
   lists the download links from `project_info.json`; tapping one opens the browser. The archive is checked
   (`Data/BMP/Palette` at its root or in one top-level folder) and copied into app storage
   (`files/game/SmashSet.zip`). Nothing is extracted or uploaded.
2. **Later runs** go straight to the game. Leaving the game with its own **EXIT** returns to the app menu
   ("Thanks for playing", **Play again**, **Change game files**). The menu follows the web portal's design
   (`web/DESIGN.md`). Long-pressing the app icon also offers **Change game files**.
3. **Saves** use the original formats in app storage (`files/Save/`), are flushed whenever the app goes to the
   background, and are included in Android backup (the game archive is not).
4. **Not on Android (yet)**: VS mode, `KEY CONF` (there is no keyboard to remap) and `OPTION -> Full Screen` (the
   app is always full screen) are hidden.

### Controls

The 4:3 picture is letterboxed; on wide screens the side bands hold the touch controls. They hide while a
physical controller or keyboard is used and come back on the next touch.

| Action | Touch | Controller (same as the web and desktop versions) |
| :--- | :--- | :--- |
| Move paddle / menu cursor | Left band: **▲** / **▼** (slide between them) | D-pad / left stick |
| Forward: confirm, open the aim sight | Right band, bottom: **▶** | **A** |
| Back: menus back, pause menu | Right band, middle: hold **✕** for half a second (marked HOLD, it fills up; or the system Back) | **B** (or the system Back) |
| Key Items | Hold **1-4** (left) or **5-8** (right) and drag Down/Right/Up/Left | **LB** / **RB** move the yellow hotbar cursor, **X** / **RT** use the item (in KEY-ITEM: assign the selected item to that slot) |
| Pause / language | — | **START** / **SELECT** |

Touch slots go counterclockwise from the bottom: Down is the first slot of the group (1 or 5), then Right, Up
and Left. While an item button is held, the radial shows each slot's equipped Key Item icon. ✕ needs a short
hold so a swipe from the screen edge (to show the system bars) never triggers it. In KEY-ITEM the same item
gestures assign the selected item to slots 1–8.

## Development setup (command line only, no Android Studio)

Everything installs per user, without administrator rights. Sizes are approximate.

| Component | Version | Install | Size |
| :--- | :--- | :--- | :--- |
| JDK | 21 (17–21 work) | e.g. Microsoft Build of OpenJDK 21 / Temurin 21. JDK 25 is too new for this Gradle setup | 300 MB |
| Android command-line tools | latest | zip from <https://developer.android.com/studio#command-line-tools-only>, unpacked to `<sdk>/cmdline-tools/latest/` | 150 MB |
| Platform tools (`adb`) | latest | `sdkmanager --install platform-tools` | 15 MB |
| SDK platform | `android-37.0` | `sdkmanager --install platforms/android-37.0` | 70 MB |
| NDK | `29.0.14206865` | `sdkmanager --install ndk/29.0.14206865` | 2.5 GB |
| CMake | `4.1.2` | `sdkmanager --install cmake/4.1.2` | 70 MB |
| Gradle | `9.8.2` | nothing: the committed wrapper downloads it (checksum-pinned) | 150 MB + caches |
| Emulator + Android 10 image (optional) | latest / `android-29;default;x86_64` | `sdkmanager --install emulator system-images/android-29/default/x86_64` | 2 GB + AVD |

Recent `sdkmanager` versions take package paths with `/` (older ones with `;`). The Android Gradle Plugin also
installs a missing NDK, CMake or platform by itself when the licenses are accepted.

On Windows (PowerShell), with the SDK in `%USERPROFILE%\tools\android-sdk` (where `build.py` looks first):

```powershell
$sdk = "$env:USERPROFILE\tools\android-sdk"
# 1. unpack commandlinetools-win-*_latest.zip so that $sdk\cmdline-tools\latest\bin\sdkmanager.bat exists
# 2. use JDK 21 for the SDK tools in this shell and install the packages
$env:JAVA_HOME = "C:\Program Files\Microsoft\jdk-21.0.13.102-hotspot"
& "$sdk\cmdline-tools\latest\bin\sdkmanager.bat" --licenses
& "$sdk\cmdline-tools\latest\bin\sdkmanager.bat" --install platform-tools platforms/android-37.0 ndk/29.0.14206865 cmake/4.1.2
[Environment]::SetEnvironmentVariable("ANDROID_HOME", $sdk, "User")
```

`build.py` finds the SDK through `ANDROID_HOME` / `ANDROID_SDK_ROOT` or the usual locations, and a JDK 17–21
through `SMASHSET_ANDROID_JAVA_HOME`, `JAVA_HOME` or the usual install folders, so a different default
`JAVA_HOME` (e.g. JDK 25 for Ghidra) can stay as it is. Check with `py build.py info`.

## Building

```powershell
py build.py build --profile dev-android-arm64     # debug, 64-bit ARM phones and handhelds (e.g. Retroid Pocket)
py build.py build --profile dev-android-x86_64    # debug, x86_64 emulator
py build.py build --profile release-android       # signed universal release APK (+ lint), as published
py build.py build -t android -c debug             # debug universal APK (all three ABIs, slowest)
```

The APK is copied to `build/android-<config>/SmashSetForever-<abis>.apk`; the name says where it runs
(`arm64-v8a`, `x86_64`, or `universal` for arm64-v8a + armeabi-v7a + x86_64). Published APKs are always
universal. Each ABI and each config (debug/release) has its own native build cache, so the first build of a
new combination compiles SDL3 again (about 10 minutes); later builds only recompile what changed (seconds).
Iterate with a single ABI. Debug builds install next to release builds
(`io.github.vfansss.smashsetforever.debug`). Gradle can also be used directly from `android/`
(`.\gradlew.bat assembleDebug -Psmashset.abis=x86_64`).

## Running

On a phone or handheld, enable **Developer options -> USB debugging** (or **Wireless debugging** on
Android 11+, then `adb pair <ip>:<port>`), and:

```powershell
adb install -r build\android-debug\SmashSetForever-arm64-v8a.apk
adb logcat -s SmashSet SDL   # engine log ([smashset] ...) and SDL messages
```

The emulator needs CPU virtualization: on Windows enable the **Windows Hypervisor Platform** feature (admin,
then reboot):

```powershell
Enable-WindowsOptionalFeature -Online -FeatureName HypervisorPlatform   # elevated PowerShell
```

```powershell
avdmanager create avd -n smashset-api29 -k "system-images;android-29;default;x86_64" -d pixel_6
emulator -avd smashset-api29
```

## Release signing

Release APKs must always be signed with the same key, or installed copies can no longer be updated. Debug
APKs are signed automatically with the Android debug key and need nothing.

**Where the key lives.** Never in Git and never in a path the build assumes. Each machine that builds signed
releases needs its own copy of the keystore file (`.jks`) plus its passwords, kept safe by the owner (the
original is in a private folder on the owner's main PC, with a README). CI gets them from repository secrets.

**How the build finds it.** `android/app/build.gradle.kts` reads four values, each from a Gradle property
first and otherwise from the environment variable of the same name:

| Environment variable | Gradle property | Value |
| :--- | :--- | :--- |
| `SMASHSET_ANDROID_KEYSTORE_PATH` | `smashset.android.keystore.path` | Absolute path to the `.jks` file on this machine |
| `SMASHSET_ANDROID_KEYSTORE_PASSWORD` | `smashset.android.keystore.password` | Keystore password |
| `SMASHSET_ANDROID_KEY_ALIAS` | `smashset.android.key.alias` | Key alias |
| `SMASHSET_ANDROID_KEY_PASSWORD` | `smashset.android.key.password` | Key password |

Without them, release builds are unsigned and `py build.py ... --package` refuses them.

**Setting up another machine** (pick one):

1. *Per user, persistent*: copy the `.jks` somewhere private and add the four properties to the per-user Gradle
   file `~/.gradle/gradle.properties` (`%USERPROFILE%\.gradle\gradle.properties` on Windows). It lives outside
   the repository, so it is never committed:
   ```properties
   smashset.android.keystore.path=C:/Users/me/.smashset-forever-signing/smashset-forever-release.jks
   smashset.android.keystore.password=...
   smashset.android.key.alias=smashset-forever
   smashset.android.key.password=...
   ```
2. *Per shell session*: set the environment variables before building:
   ```powershell
   $env:SMASHSET_ANDROID_KEYSTORE_PATH = "C:\path\to\smashset-forever-release.jks"
   $env:SMASHSET_ANDROID_KEYSTORE_PASSWORD = "..."
   $env:SMASHSET_ANDROID_KEY_ALIAS = "smashset-forever"
   $env:SMASHSET_ANDROID_KEY_PASSWORD = "..."
   py build.py build --profile release-android
   ```

Check the result with `apksigner verify --print-certs build\android-release\SmashSetForever-universal.apk`: the
certificate SHA-256 must be the same for every release.

**CI.** The tag-driven release workflow uses the repository secrets `SMASHSET_ANDROID_KEYSTORE_BASE64` (the
keystore file, base64-encoded), `SMASHSET_ANDROID_KEYSTORE_PASSWORD`, `SMASHSET_ANDROID_KEY_ALIAS` and
`SMASHSET_ANDROID_KEY_PASSWORD` (see [`RELEASING.md`](../RELEASING.md#android-signing-secrets)). It decodes the
keystore into a temporary file for the build and deletes it afterwards. The universal APK is a required release
asset (`smashset-forever-X.Y.Z-android-universal-release.apk`): without the secrets no release is published.
