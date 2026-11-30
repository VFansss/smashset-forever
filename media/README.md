# Media

Repository visual material (logo, screenshots, other graphics). Everything here is original SmashSet Forever
artwork or our own screenshots — never original game assets.

| File | Use |
| :--- | :--- |
| [`banner.svg`](banner.svg) | README header banner (logo + wordmark). Text uses system fonts (`Segoe UI` / `Helvetica Neue` / Arial). |
| [`logo.svg`](logo.svg) | **Build source**: master logo (three isometric blocks + one floor tile). After editing it, run `py build.py icons` to regenerate every platform icon. |
| [`social-preview.svg`](social-preview.svg) → [`social-preview.png`](social-preview.png) | GitHub social preview (1280×640, upload the PNG in **Settings → Social preview**). The README banner centred on its background. After editing it or `banner.svg`, re-render the PNG with a headless browser at 1280×640, e.g. `msedge --headless=new --window-size=1280,640 --screenshot=social-preview.png social-preview.svg`. |
| [`screenshots/`](screenshots) | README gallery (`screenshot-1.png` … `screenshot-4.png`). Captures of the engine running with the player's own original game data, cropped to the 640×480 game area and downscaled to native resolution (lossless PNG). |

Generated icons (committed, do not edit by hand):

| Platform | Output |
| :--- | :--- |
| Windows | `packaging/windows/smashset.ico` (embedded in `smashset.exe` via `packaging/windows/smashset.rc`) |
| Linux | `packaging/linux/icons/hicolor/*/apps/smashset-forever.{png,svg}` |
| macOS | `packaging/macos/smashset.icns` |
| Web | `web/favicon.ico`, `web/apple-touch-icon.png`, `web/icon-192.png`, `web/icon-512.png` |
| Android | `android/app/src/main/res/mipmap-*/ic_launcher.png` |
