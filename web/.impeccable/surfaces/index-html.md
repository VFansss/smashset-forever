---
version: 1
slug: "index-html"
primary_target: "index.html"
related_targets: ["style.css","app.js"]
---

# Web launcher (web/index.html)

Scope: the single-page web portal and WASM launcher. Mode: Persuade for first-time visitors (no archive cached), Operate for returning players (archive cached) — the page switches emphasis by state.

Audience and job: curious newcomers must understand within seconds that they can play SmashSet here by bringing the original freeware zip; returning players just press Play.
Action: drop/pick `SmashSet.zip` → Play (with "Start in full screen", remembered in localStorage). Secondary: remove game from browser, export/import saves, diagnostic start, runtime log.
Proof/content: real facts only (original by 2ndGAME 2000–2003, freeware v2.3 on Internet Archive, AGPL source on GitHub, nothing uploaded). No game imagery.
Constraints: light theme, WCAG AA, asset-free, English, same published file set (index.html, style.css, app.js, project_info.json, smashset.js, smashset.wasm) or update verify-site.sh + stage_wasm_site.
Unresolved: future save-transfer section (QR / audio); not built now.

## Direction contract

THESIS: The category standard, executed impeccably: a clean browser-game page in the PICO-8 / Celeste Classic tradition where the game stage is the page's centre and the only real thing on it. It refuses the dark "launcher dashboard" of pills, badges and toolbars the old shell shipped.

OWN-WORLD: Cool near-white ground, deep ink text, one saturated red for the primary action, and the original game's pastel block colours (pink, mint, sky, lilac, with an orange "hard block") redrawn as flat SVG isometric cubes in the wordmark and as step markers. System sans, heavy display weight, rounded but not pill-shaped controls, hairline borders, soft offset shadows only under the stage.

STORY: A visitor reads one line ("Play SmashSet, the 2001 Japanese block-smasher, right in your browser"), sees the three steps inside the stage (get the free original zip, drop it here, play), trusts the "never leaves this browser" note, and plays. On return, the stage shows only Play.

FIRST VIEWPORT: Slim header (cube wordmark left, GitHub + version right). One-line headline and a short subline above a large centred 4:3 stage (max ~880px wide). Inside the stage, first visit: the three steps with the drop zone as step 2 and a red Play as step 3; returning: a big red Play, the full-screen checkbox under it, input hint (keyboard / gamepad, no mouse), and a quiet "Remove game from this browser". Primary action sits dead centre of the stage.

FORM: category standard (canon), chosen by the owner in round 2; reference PICO-8 / Celeste Classic web pages. seed:ac5513dc0b4d0115

FINISH: unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
