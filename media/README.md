# Media

Repository visual material (logo, screenshots, other graphics). Everything here is original SmashSet Forever
artwork or our own screenshots — never original game assets.

| File | Use |
| :--- | :--- |
| [`banner.svg`](banner.svg) | README header banner (logo + wordmark). Text uses system fonts (`Segoe UI` / `Helvetica Neue` / Arial). |
| [`logo.svg`](logo.svg) | **Build source**: master logo (three isometric blocks + one floor tile). After editing it, run `py build.py icons` to regenerate every platform icon. |

Generated icons (committed, do not edit by hand):

| Platform | Output |
| :--- | :--- |
| Windows | `packaging/windows/smashset.ico` (embedded in `smashset.exe` via `packaging/windows/smashset.rc`) |
| Linux | `packaging/linux/icons/hicolor/*/apps/smashset-forever.{png,svg}` |
| macOS | `packaging/macos/smashset.icns` |
| Web | `web/favicon.ico`, `web/apple-touch-icon.png`, `web/icon-192.png`, `web/icon-512.png` |
| Android | `android/app/src/main/res/mipmap-*/ic_launcher.png` |
