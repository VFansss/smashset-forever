# Building SmashSet Forever

Everything below is for developers. Players only need the [How to Play](README.md#how-to-play) section of the README.

## Prerequisites

- **CMake** >= 3.24, **Ninja**, a **C++20** compiler, **Python 3** (standard library only).
- Network access on the first configure: CMake `FetchContent` downloads **SDL3** (`release-3.4.20`) and
  **TinySoundFont** (`a3621a1`).
- **Windows**: MinGW-w64 GCC (tested with w64devkit GCC 16.2.0). MinGW is the GNU compiler for Windows; it builds
  native `.exe` files without Visual Studio.
- **Linux**: system `gcc`/`g++` plus the SDL3 development headers (X11/Wayland, ALSA/PulseAudio, udev, ...). The exact
  package list used by CI is in [`.github/actions/setup-build/action.yml`](.github/actions/setup-build/action.yml).
- **macOS**: Xcode command-line tools (Apple Clang) + `brew install cmake ninja`.
- **Web (WASM)**: Emscripten SDK; see [`docs/WASM.md`](docs/WASM.md). CI pins Emscripten `7.0.1`.
- **Android**: JDK 21 + Android SDK command-line tools, NDK `29.0.14206865`, CMake `4.1.2`, all installable
  from the command line (no Android Studio); see [`android/README.md`](android/README.md).

## Build orchestrator (`build.py`) — recommended

```powershell
py build.py                   # interactive menu (build profiles, tests, serve, sync, bump, ...)
py build.py profiles          # list named build profiles
py build.py build --profile dev
```

### Build profiles

Named step lists live in [`config/build_profiles.json`](config/build_profiles.json), so local work and CI stay explicit
and only build what they need:

| Profile | Use | Builds |
| :--- | :--- | :--- |
| `dev` | Everyday local loop | Host debug + unit tests |
| `dev-web` | Local browser testing | Multi-file WASM release |
| `ci-test` | CI on every push/PR | Host release + unit tests |
| `ci-web` | CI GitHub Pages deploy | Multi-file WASM release |
| `dev-android-arm64` | Local Android loop on a device | Debug APK for 64-bit ARM phones/handhelds |
| `dev-android-x86_64` | Local Android loop on the emulator | Debug APK for x86_64 |
| `ci-android` | CI on every push/PR | arm64-v8a debug APK + Android lint |
| `release-android` | Tagged releases | Signed universal APK, all ABIs (needs the signing secrets) |
| `release` | Tagged releases | Asset-free packages for every target buildable on the host |

Steps whose target cannot be built on the current host are skipped with a notice. Add or edit profiles in the JSON file.

### Ad-hoc builds

```powershell
py build.py info                                  # version, links, toolchain detection
py build.py build -t win -c both --test           # target: win|linux|macos|wasm|android|all, config: debug|release|both
py build.py build -t win -c release --test --smoke --package
py build.py test                                  # build + CTest
py build.py smoke                                 # 30-frame SDL3 smoke run (needs local original assets)
```

### Web (WASM)

```powershell
py build.py build -t wasm -c release              # -> build\wasm-release\site\
py build.py serve -c release --port 8080          # http://127.0.0.1:8080/

# Local-only offline single-file HTML (open via file://, never built by CI or shipped in releases):
py build.py build -t wasm -c release --single-file   # -> build\wasm-release-singlefile\site\index.html
```

### Android

```powershell
py build.py build --profile dev-android-arm64    # -> build\android-debug\SmashSetForever-arm64-v8a.apk (devices)
py build.py build --profile dev-android-x86_64   # -> build\android-debug\SmashSetForever-x86_64.apk (emulator)
py build.py build -t android -c release --test   # -> build\android-release\SmashSetForever-universal.apk + lint
```

Debug APKs need no setup; signed release APKs are covered in [Android release signing](#android-release-signing).
Toolchain setup, the emulator and installing on a device: [`android/README.md`](android/README.md).

### Android release signing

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
`SMASHSET_ANDROID_KEY_PASSWORD` (see [`RELEASING.md`](RELEASING.md#android-signing-secrets)). It decodes the
keystore into a temporary file for the build and deletes it afterwards. The universal APK is a required release
asset (`smashset-forever-X.Y.Z-android-universal-release.apk`): without the secrets no release is published.

### Packaging & private builds

- `--package` writes **asset-free** distributable zips to `dist/<version>/` (Android: the signed `.apk` itself;
  unsigned release APKs and APKs containing original game files are refused).
- `--private-bundle <dir|zip>` creates a personal build with your own game data embedded, strictly inside gitignored
  `build/private/` (marked `PRIVATE BUILD — DO NOT REDISTRIBUTE`; refused by `--package`). See [`docs/ASSETS.md`](docs/ASSETS.md).

### Metadata & versioning

- `py build.py sync` propagates [`config/project_info.json`](config/project_info.json) (version, links) into README,
  docs, CMake, and the web shell; `--check` fails if anything is stale.
- `py build.py icons [windows|linux|macos|web|android]` regenerates platform icons from
  [`media/logo.svg`](media/logo.svg) (pure Python, no extra tools). Outputs are committed; see [`media/README.md`](media/README.md).
- `py build.py bump patch|minor|major` / `--set X.Y.Z` bumps the version. Release flow: [`RELEASING.md`](RELEASING.md).

## Plain CMake (without `build.py`)

```powershell
# Windows / MinGW
cmake --preset win-mingw-debug
cmake --build --preset win-mingw-debug
ctest --preset win-mingw-debug --output-on-failure

# Optimized executable -> build\win-mingw-release\smashset.exe
cmake --preset win-mingw-release
cmake --build --preset win-mingw-release --target smashset
```

On Linux/macOS use the `default-debug` / `default-release` presets. `smashset.exe` is statically linked against SDL3
(no extra DLLs required).
