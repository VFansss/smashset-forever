---
version: 1
slug: "index-html"
primary_target: "index.html"
related_targets: ["style.css","app.js"]
---

# Web launcher (web/index.html)

Scope: the single-page web portal and WASM launcher. Mode: Persuade for first-time visitors (no archive cached), Operate for returning players (archive cached) — the page switches emphasis by state.

Audience and job: curious newcomers must understand within seconds that they can play SmashSet here by bringing the original freeware zip; returning players just press Play.
Action: drop/pick `SmashSet.zip` → Play (with "Start in full screen", remembered in localStorage). Secondary: Saves area (export/import now; QR code and sound transfer later), remove game from browser, diagnostic start, runtime log.
Proof/content: real facts only (original by 2ndGAME 2000–2003, freeware v2.3 on Internet Archive, AGPL source on GitHub, nothing uploaded). No game imagery. Official logo: media/logo.svg (inlined).
Constraints: light but never glaring, WCAG AA, asset-free, English, system fonts only, only the three official block colours. Published file set: index.html, style.css, app.js, project_info.json, smashset.js, smashset.wasm + the generated icons (favicon.ico, apple-touch-icon.png, icon-192.png, icon-512.png); any change must update .github/scripts/verify-site.sh and build.py stage_wasm_site.
Unresolved: QR-code and sound save transfer (tabs exist, marked "soon").

## Direction contract

THESIS: The page is the game's pause screen: a dotted grey floor with the game stage framed as the pause panel, and Play as CONTINUE. It refuses both the glaring white landing (rejected by the owner) and the dark launcher dashboard of pills and toolbars.

OWN-WORLD: Mid-grey dotted ground (the logo's floor tile, #a3a3b0); stage with a cyan #00a6db frame, white inner line and pale cyan scanlined interior; only the three official block colours (pink, green, blue from the logo) as brick rows and step markers; Play in CONTINUE magenta #da1570; secondary buttons in an EXIT-blue satellite #0e74c6; system sans in heavy caps for headings. Blue stays confined to the frame and buttons.

STORY: A visitor sees the logo and one brand line, the stage shows three steps (get the free original zip, drop it here, play) with the "never leaves this browser" note, and plays. On return, the stage shows only PLAY. Saves have their own section, one click away from the header.

FIRST VIEWPORT: Header: official logo + SmashSet Forever (brand name always written as is, never all caps) + one-line tagline left; "Saves" link and blue GitHub button right. Directly below, the framed 4:3 stage (max 880px) with two rows of isometric bricks at the top (no paddle or ball); inside, three steps in columns, Play in step 3. Returning: a big magenta PLAY centred, full-screen checkbox, keyboard/gamepad/no-mouse hint, quiet "Remove game from this browser".

FORM: Owner-pinned after round 3: direction C "pause menu" from the steering mock-ups, with the owner's constraints quoted: "come colori dei blocchi usa SOLO i 3 colori ufficiali del gioco", "Non usare font esterni", "non farlo eccessivamente blu", saves area "separata ma facilmente raggiungibile e visibile, tipo tab". seed: none (pinned)

FINISH: unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
