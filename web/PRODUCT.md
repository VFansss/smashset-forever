# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

## Users

Primary: **curious new players** who have never heard of *SmashSet*. They arrive from a link or a post and must understand in a few seconds what this is and that they can play it right now, in the browser.

Returning players (people who already supplied their archive) are the second, frequent case: for them the portal is a launcher, and the only thing that matters is the Play action.

## Product Purpose

The web portal (`web/`, published on GitHub Pages) lets anyone play *SmashSet Forever*, an independent open-source C++20 reimplementation of the 2000–2003 Japanese freeware game *SmashSet*, compiled to WebAssembly, with no install.

Success means a first-time visitor understands the three-step deal (get the original freeware zip from the listed links, drop it on the page, play) and actually starts a game; a returning visitor reaches gameplay in one action.

## Positioning

The game runs fully in the browser on the visitor's own copy of the original freeware archive: the site ships zero original assets, nothing is uploaded anywhere, and the archive and saves stay in the browser's local storage (IndexedDB). It is a faithful reimplementation, not an emulator and not a remake.

## Operating Context

- **Two states drive the page:**
  - **No game loaded (first visit):** a short project description plus a link to the GitHub repository; prominent guidance that downloading the zip from the provided links and loading it here makes the game playable; prominent reassurance that everything stays in the browser cache. The archive download links come from `config/project_info.json` (synced to `web/project_info.json` by `py build.py sync`) and are already shown on the site.
  - **Game already loaded (archive cached):** the preparatory/onboarding content steps back. **Play** is the primary element. Archive management is reduced to a single "remove game from memory" action.
- Under the Play button: a **"Start in full screen"** checkbox whose state is remembered in `localStorage`.
- An icon/indicator states the input model: **play with keyboard or gamepad, no mouse needed** (gamepads via the SDL3 Gamepad API, up to two players; the mouse is never used in-game).
- Saves persist in browser IndexedDB (`/smashset-forever/saves` via IDBFS); Export/Import of `.sav`/`Forever.dat` files already exists.
- The canvas is 640×480 (original resolution); the WASM runtime exposes `window.SmashSetWeb` for telemetry and save flushing.

## Capabilities and Constraints

- **Asset-free, absolute:** no original game imagery anywhere on the site (no screenshots, GIFs, sprites, or audio from *SmashSet*). The visual identity must be built without original assets. See `AGENTS.md` §2.
- **English only** for all portal copy (repository language policy).
- Content stays minimal: a small description and a GitHub link are enough; long docs live in the repository, not on the portal.
- Static, asset-free site: `index.html`, `style.css`, `app.js`, `project_info.json`, plus the build outputs `smashset.js` / `smashset.wasm`. CI (`.github/scripts/verify-site.sh`) checks this exact file list: any change that adds, renames, or removes a published site file MUST update the `expected` list in that script in the same change (and the build step that stages `build/wasm-release/site`).
- No framework; plain HTML/CSS/JS shell around the Emscripten build.
- **Future (not now):** a save-transfer section that uses the portal itself to move saves in and out of the browser via QR codes or even audio data transfer.

## Brand Commitments

- Name: **SmashSet Forever**. The original is *SmashSet* by 2ndGAME (2000–2003); the project is unofficial and must not imply endorsement.
- License shown: AGPL-3.0-only. Version comes from `config/project_info.json`.
- Respectful, preservation-minded tone toward the original author (see the README legal notice).
- **Official logo:** `media/logo.svg` (three isometric blocks on a grey floor tile); platform and web icons are generated from it (`py build.py icons`). Use it wherever the brand appears.
- **Chosen direction (2026-11-28, revised): "pause menu".** The owner rejected the first white build (too white, glaring; oversized "Play SmashSet in your browser" headline) and picked the pause-menu direction: a mid-grey dotted page (the logo's floor tile) with the stage framed like the game's pause panel. Quality bar stays **PICO-8 / Celeste Classic**: game playable on the page, very little text.
- **Block colours: only the three official ones** — pink, green, blue, as in the logo (`#f15eb9`/`#fc7ecd`, `#55eb8c`/`#78f8a8`, `#5a5aea`/`#7f80f9`). No orange or other block colours.
- **Play button = the in-game CONTINUE magenta** (`#da1570`); other buttons are satellites of the EXIT blue (`#158de6`, darkened to `#0e74c6` for white-text contrast). Not too much blue overall: it tires the eyes.
- **Light, never glaring:** no large white or saturated-blue fields; every text pair meets WCAG AA.
- **System fonts only**, no web fonts.
- **No big headline/punchline**: the brand line lives in the header.
- **Saves get their own clearly reachable area** (a "Saves" section linked from the header, with tabs per transfer method), ready for the future QR-code and sound transfer.
- Colour and pattern ideas may be *derived* from the original game, always re-made from scratch in CSS/SVG; no original bitmap, sprite, font, or screenshot is copied, traced, or embedded.

## Evidence on Hand

- Typed external links (repository, historical official pages, Internet Archive download, donation, SoundFont credit) in `config/project_info.json`.
- Third-party credits in `docs/THIRD_PARTY_LICENSES.md` (SDL3, TinySoundFont, GNU Unifont JP, GeneralUser GS).
- No screenshots, testimonials, user counts, or press exist, and none may be invented.

## Product Principles

1. **Play is the product.** Every screen state ends one obvious action away from gameplay; for returning players, Play comes first.
2. **Explain only what blocks playing.** First-run guidance is prominent but short; it fades once the archive is cached.
3. **Trust through transparency.** Say plainly that nothing is uploaded and everything stays in the browser; never imply the site ships or owns the game.
4. **The look comes from the project, not from the game.** No original assets, so identity has to come from type, color, layout, and the 640×480 stage itself.

## Accessibility & Inclusion

The game is keyboard- and gamepad-driven; the portal must be fully operable by keyboard as well, with visible focus states. No other product-specific standard established yet.
