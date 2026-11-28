# Third-Party Libraries & Attributions

**SmashSet Forever** is licensed under the **GNU Affero General Public License v3.0 (`AGPL-3.0-only`)**. See [`LICENSE`](../LICENSE).

We gratefully acknowledge the authors and maintainers of the open-source libraries, fonts, and SoundFont banks used by this project:

| Component | Version / Ref | Author(s) | License | Usage in SmashSet Forever |
| :--- | :--- | :--- | :--- | :--- |
| **SDL3** | `release-3.4.20` | Sam Lantinga & SDL Contributors | `zlib` | Cross-platform windowing, input/gamepads, audio streams, and Emscripten callbacks (`src/platform/`, fetched via CMake `FetchContent`). Its Android Java glue (`org.libsdl.app`, from `android-project/` of the same tag) is vendored unmodified in `android/app/src/main/java/org/libsdl/app/` and must be updated together with the pinned tag |
| **TinySoundFont** | [`a3621a1`](https://github.com/schellingb/TinySoundFont/commit/a3621a19c6504885cd9583e6e26c35bc954fc8ec) (`tsf.h`) | Bernhard Schelling (based on SFZero by Steve Folta) | `MIT` | Pure C++20 in-memory SF2 SoundFont wavetable synthesizer for Roland GS / General MIDI playback (`src/core/soundfont_backend.cpp`, fetched via CMake `FetchContent`) |
| **GNU Unifont JP** | `16.0.04` | Roman Czyborra, Paul Hardy, GNU Project / Unifoundry | `SIL OFL 1.1` / `GPL-2.0-or-later` w/ Font Exception | Embedded `8x16` / `16x16` bitmap glyph subset for Japanese (JIS X 0208), Latin, and Italian software text rendering (`src/core/unifont_jp_data.cpp`) |
| **GeneralUser GS** | `v2.0.3` ([`684543d`](https://github.com/mrbumpy409/GeneralUser-GS/commit/684543d5e5efaef08d02be50dcda8d552478fa60)) | S. Christian Collins | GeneralUser GS License v2.0 | Roland GS SoundFont auto-fetched at runtime in WebAssembly & cached in browser IndexedDB for authentic SC-88VL MIDI playback (**never bundled in Git or `dist/`**) |
| **Android Gradle Plugin / Gradle wrapper** | AGP `9.5.3`, Gradle `9.8.2` | Google / Gradle Inc. | `Apache-2.0` | Android build toolchain (`android/`); the committed `gradle-wrapper.jar` downloads the pinned, checksum-verified Gradle distribution |
| **Emscripten (`emsdk`)** | Build toolchain | Emscripten Contributors | `MIT` / `NCSA` | WebAssembly compiler toolchain (`em++`, IDBFS) used to build the browser port |

---

## 1. SDL3 (`release-3.4.20`)

- **Upstream**: <https://github.com/libsdl-org/SDL>
- **License**: **zlib License**

```text
Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

---

## 2. TinySoundFont (`tsf.h`, commit `a3621a19c6504885cd9583e6e26c35bc954fc8ec`)

- **Upstream**: <https://github.com/schellingb/TinySoundFont>
- **Used in**: `src/core/soundfont_backend.cpp` (`SoundFontBackend` / `MidiSynthesizer`)
- **License**: **MIT License**

```text
Copyright (C) 2017-2023 Bernhard Schelling (Based on SFZero, Copyright (C) 2012 Steve Folta, https://github.com/stevefolta/SFZero)

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## 3. GNU Unifont JP (`16.0.04`)

- **Upstream**: <https://ftp.gnu.org/gnu/unifont/unifont-16.0.04/> / <https://unifoundry.com/unifont/>
- **Used in**: `src/core/unifont_jp_data.cpp` (generated via [`tools/generate_unifont_table.py`](../tools/generate_unifont_table.py)), powering `SoftwareTextRenderer` on Linux, macOS, Browser (Emscripten/WASM), Android, and optional Windows `--software-text` mode.
- **License**: Dual-licensed under the **SIL Open Font License v1.1 (`OFL-1.1`)** and the **GNU General Public License v2.0 or later (`GPL-2.0-or-later`) with the GNU Font Embedding Exception**.

---

## 4. GeneralUser GS (`v2.0.3`, S. Christian Collins)

- **Author Website**: <https://www.schristiancollins.com/generaluser>
- **Official Repository**: <https://github.com/mrbumpy409/GeneralUser-GS> (pinned commit `684543d5e5efaef08d02be50dcda8d552478fa60`)
- **How Used**: *SmashSet*'s 6 `.mid` BGM tracks were originally composed for the **Roland Sound Canvas SC-88VL** (`Roland GS`) hardware synth. On WebAssembly builds, `web/app.js` automatically downloads `GeneralUser-GS.sf2` at runtime in the background and caches it in the user's browser IndexedDB storage with zero manual user upload required, falling back automatically to our built-in 64-voice FM/GS synthesizer when offline. On desktop platforms, users may optionally load it with `--soundfont <path.sf2>` or `SMASHSET_SOUNDFONT`.
- **Policy Note**: Consistent with our asset-free repository policy, **no `.sf2` file is ever committed to Git or bundled in public `dist/` packages**.
- **License**: **GeneralUser GS License v2.0** (free for private or commercial music playback/creation and software projects; see full license in [`documentation/LICENSE.txt`](https://github.com/mrbumpy409/GeneralUser-GS/blob/684543d5e5efaef08d02be50dcda8d552478fa60/documentation/LICENSE.txt)). Per the author's website policy, public links point to <https://www.schristiancollins.com/generaluser>.
