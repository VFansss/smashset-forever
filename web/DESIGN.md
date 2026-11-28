---
name: SmashSet Forever
description: A clean, bright browser-game page where the 4:3 game stage is the centre and the only real thing on it.
colors:
  primary: "#cf2a20"
  primary-hover: "#b3221a"
  primary-press: "#961c15"
  primary-tint: "#fdecea"
  block-pink: "#ff8fc4"
  block-mint: "#7bdcae"
  block-sky: "#88c2ff"
  block-lilac: "#b4a2ff"
  block-orange: "#ff9a4a"
  ground: "#f5f7fb"
  surface: "#ffffff"
  surface-sunk: "#eef2f8"
  playfield-ground: "#fbfcfe"
  ink: "#1b2130"
  ink-2: "#4a5468"
  ink-3: "#5f6a80"
  line: "#dbe1ec"
  line-strong: "#c3ccdb"
  ok-ink: "#17663f"
  ok-tint: "#e5f7ee"
  warn-ink: "#8a3b00"
  warn-tint: "#fff1e3"
  focus: "#2f6fe0"
  stage-black: "#000000"
typography:
  display:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "clamp(2rem, 1.2rem + 3.4vw, 3.4rem)"
    fontWeight: 850
    lineHeight: 1.05
    letterSpacing: "-0.03em"
  headline:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.6rem"
    fontWeight: 800
    letterSpacing: "-0.01em"
  title:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.3rem"
    fontWeight: 800
    letterSpacing: "-0.01em"
  lede:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.08rem"
    fontWeight: 400
    lineHeight: 1.55
  body:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1rem"
    fontWeight: 400
    lineHeight: 1.55
  label:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "0.88rem"
    fontWeight: 600
  play:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.25rem"
    fontWeight: 800
    letterSpacing: "0.01em"
  mono:
    fontFamily: "ui-monospace, Cascadia Mono, SFMono-Regular, Menlo, Consolas, monospace"
    fontSize: "0.92em"
rounded:
  xs: "4px"
  sm: "8px"
  mark: "9px"
  md: "12px"
spacing:
  xs: "4px"
  sm: "8px"
  md: "12px"
  lg: "16px"
  xl: "24px"
  2xl: "32px"
  3xl: "48px"
  section: "72px"
components:
  button-play:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.surface}"
    typography: "{typography.play}"
    rounded: "{rounded.sm}"
    padding: "0 28px"
    height: "56px"
  button-play-hover:
    backgroundColor: "{colors.primary-hover}"
  button-play-active:
    backgroundColor: "{colors.primary-press}"
  button-play-disabled:
    backgroundColor: "{colors.primary-tint}"
    textColor: "{colors.primary-press}"
  button-play-ready:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.surface}"
    rounded: "{rounded.sm}"
    height: "72px"
  button-ghost:
    backgroundColor: "{colors.surface}"
    textColor: "{colors.ink}"
    typography: "{typography.label}"
    rounded: "{rounded.sm}"
    padding: "0 12px"
    height: "36px"
  button-ghost-hover:
    backgroundColor: "{colors.surface-sunk}"
  button-quiet:
    backgroundColor: "transparent"
    textColor: "{colors.ink-2}"
    rounded: "6px"
    padding: "6px 10px"
  button-quiet-hover:
    backgroundColor: "{colors.primary-tint}"
    textColor: "{colors.primary-press}"
  dropzone:
    backgroundColor: "{colors.surface-sunk}"
    textColor: "{colors.ink-2}"
    rounded: "{rounded.sm}"
    padding: "16px 12px"
  dropzone-filled:
    backgroundColor: "{colors.ok-tint}"
    textColor: "{colors.ok-ink}"
  step-mark:
    backgroundColor: "{colors.block-pink}"
    textColor: "{colors.ink}"
    rounded: "{rounded.mark}"
    size: "36px"
  step-mark-done:
    backgroundColor: "{colors.block-mint}"
    textColor: "{colors.ink}"
  stage:
    backgroundColor: "{colors.surface}"
    rounded: "{rounded.md}"
    width: "880px"
  notice-ok:
    backgroundColor: "{colors.ok-tint}"
    textColor: "{colors.ok-ink}"
    rounded: "{rounded.sm}"
    padding: "10px 14px"
  notice-warn:
    backgroundColor: "{colors.warn-tint}"
    textColor: "{colors.warn-ink}"
    rounded: "{rounded.sm}"
    padding: "10px 14px"
  header-link:
    backgroundColor: "{colors.surface}"
    textColor: "{colors.ink}"
    rounded: "{rounded.sm}"
    padding: "7px 12px"
---

# Design System: SmashSet Forever

## Overview

**Creative North Star: "The Bright Arcade Cabinet"**

The page is a clean browser-game page in the PICO-8 / Celeste Classic tradition: one large 4:3 stage sits dead centre, and everything else (a slim header, one headline, a short details block, a footer) stays quiet around it. The stage is the cabinet; the rest of the page is the wall it stands against. Before the game runs, the stage is dressed as a game screen (a two-row brick wall, a paddle and a ball drawn as flat shapes over a faint pastel grid) and holds the setup steps or a single big Play. Once the game runs, the stage turns black and the canvas owns it.

The world is light, cool and colourful without glare: a cool near-white ground, deep blue-black ink, one saturated red that means "play", and the original game's pastel block colours used as small, flat pieces of colour (wordmark cubes, step markers, bricks). Density is low; copy is short. Controls are rounded but never pill-shaped, edges are hairlines, and depth is reserved for the stage and the Play button.

Every colour and shape is re-made from scratch in CSS and inline SVG. The palette is derived from the original game's block colours; no original bitmap, sprite, font, screenshot or audio is copied, traced or embedded, and none may be added.

**Key Characteristics:**
- One centred 4:3 stage (max 880px) is the page's focal point and its only lifted surface.
- Light theme only; every text pair meets WCAG AA (measured minimum 4.84:1; white on red Play 5.24:1).
- One red for the primary action; pastel block colours as flat accents, never as text.
- System sans at heavy display weights (800 to 850) with tight negative tracking.
- Flat SVG playfield (bricks, paddle, ball) and isometric cube wordmark, all redrawn, never traced.
- Hairline borders (1px), soft radii (8px controls, 12px stage).

## Colors

Cool paper and ink, one arcade red, and five pastel block colours borrowed in spirit from the original game and redrawn as flat fills.

### Primary
- **Arcade Red** (primary): the Play button, the brand word "SmashSet" in the headline, link underlines, download icons, checkbox accents and the playfield ball. It always means "this is the game" or "go".
- **Pressed Red** (primary-hover, primary-press): hover and active steps of Play; primary-press also carries error status text and the text of the disabled Play and the private-build flag.
- **Red Blush** (primary-tint): the disabled Play fill, the private-build flag and the quiet-button hover wash.

### Secondary
- **Block Pastels** (block-pink, block-mint, block-sky, block-lilac, block-orange): the original game's block colours, re-made. Pink, sky and lilac fill step markers 1 to 3; mint marks a completed step and a filled dropzone border; sky marks the dropzone hover border; all five fill the brick rows. Orange is the rare "hard block", used once per brick row. The wordmark cubes use pink, mint and sky with two darker hand-picked side shades per cube for the isometric faces.

### Neutral
- **Cool Paper** (ground): the page background and `theme-color`.
- **White** (surface): the stage, header link, ghost buttons, console log.
- **Sunk Paper** (surface-sunk): the dropzone well, inline code, ghost hover.
- **Playfield Paper** (playfield-ground): the stage panels' ground under the pastel grid.
- **Deep Ink** (ink): headings, body, paddle, step-marker numerals.
- **Slate Ink** (ink-2): secondary prose, lede, step copy, hints.
- **Quiet Ink** (ink-3): metadata, version, footer, status line; the lightest text colour allowed.
- **Hairline** (line, line-strong): borders and dividers; line-strong on hover and on kbd keys.
- **Status pairs** (ok-ink on ok-tint, warn-ink on warn-tint): privacy note, ready status, save notices.
- **Focus Blue** (focus): the 3px focus outline, and only that.
- **Stage Black** (stage-black): the running stage and canvas backdrop.

### Named Rules
**The One Red Rule.** Red is the action colour. Only Play, the brand word, link underlines, download icons, checkbox accents and the ball use the full red; nothing else competes with it, and no second saturated accent is introduced.

**The Pastel-Never-Text Rule.** Block pastels are fills (cubes, markers, bricks, borders). They never carry text and never sit behind light text; text on a pastel is always Deep Ink.

**The Re-made Palette Rule.** Every colour is re-made from the original game's block palette by eye in CSS/SVG. No original asset is sampled, embedded, traced or shipped, now or later.

## Typography

**Display Font:** system-ui (with -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif)
**Body Font:** the same system stack
**Label/Mono Font:** ui-monospace (with Cascadia Mono, SFMono-Regular, Menlo, Consolas, monospace) for code, keys and the runtime log

**Character:** One native sans family carried by weight. Headings jump to 800 to 850 with tight tracking so they read like a game title; body stays at 400 with generous line height.

### Hierarchy
- **Display** (850, clamp(2rem, 1.2rem + 3.4vw, 3.4rem), 1.05): the one-line page headline, max 18ch, balanced.
- **Headline** (800, 1.6rem): Controls / About headings; the exit panel heading uses 850 and -0.02em.
- **Title** (800, 1.3rem): the three step headings inside the stage.
- **Lede** (400, 1.08rem, 1.55): the intro subline, max 58ch; hidden once a game is ready.
- **Body** (400, 1rem, 1.55): prose, max 65ch in details.
- **Label** (600 to 650, 0.85 to 0.92rem): ghost buttons, header link, status line, dropzone title, controls terms. Tabular numerals for version, status and tick counter.
- **Play** (800, 1.25rem, +0.01em): the Play label; 1.6rem in the returning-visit panel, 1.05rem in the small variant.

### Named Rules
**The Weight-Not-Face Rule.** Hierarchy comes from weight and size inside the system stack; no webfont is loaded.

## Layout

A single centred column: the page frame is max 1040px with a 16px side gutter; the stage area, details and footer are capped at 880px. The intro is centred text; the stage is a CSS grid whose single cell holds the canvas (4:3) and whichever panel is active, so a panel can grow taller than 4:3 on phones without breaking the stage.

The first-visit panel lays the three steps in three equal columns with 44px gaps and 1px dividers drawn in the gaps (no step is boxed). The returning panel centres one Play (max 320px wide). Details sit below in a two-column grid (1.1fr / 1fr, 48px gap) 72px under the stage.

Rhythm runs on a 4px base with common steps of 8, 12, 16, 24, 32 and 48px. Breakpoints: at 820px the steps stack into rows (dividers become horizontal), details go single-column, the playfield drops to one brick row, and the privacy note moves above the steps; at 520px the header link collapses to its icon, the version hides and the status bar stacks.

## Elevation & Depth

Flat by default. The page, panels and controls sit on hairlines and tonal steps (paper, white, sunk paper). Two soft, diffuse, downward shadows exist and nothing else is lifted.

### Shadow Vocabulary
- **Stage lift** (`box-shadow: 0 24px 48px -24px rgb(27 33 48 / 0.28), 0 2px 6px rgb(27 33 48 / 0.06)`): the game stage only.
- **Play glow** (`box-shadow: 0 10px 20px -10px rgb(207 42 32 / 0.7)`; hover `0 14px 24px -12px rgb(207 42 32 / 0.75)` with a 1px rise): the Play button only.
- **Disabled ring** (`box-shadow: inset 0 0 0 2px rgb(207 42 32 / 0.35)`): disabled Play, an inset outline rather than a lift.

### Named Rules
**The Two Lifts Rule.** Only the stage and Play cast shadows. Any new surface sits flat on a hairline or a tonal fill.

## Shapes

Gently rounded, never pill-shaped. Controls, dropzone, notices and header link use 8px; the stage uses 12px; step markers use 9px and sit rotated -4deg (they straighten to 0deg when the step is done); inline code and focus outlines use 4px; kbd keys use 6px with a 2px bottom border so they read as keys. Bricks are flat 3px-radius rectangles; the paddle is a 5px-radius bar; the ball is a circle. The wordmark is three flat isometric cubes, each face a separate tone. Icons are inline SVG line icons (2px stroke, round caps and joins) at 1.15em.

## Components

### Buttons
- **Play (primary):** Arcade Red fill, white 800 label with a play icon, 8px radius, 56px tall (72px and 1.6rem in the returning panel; 48px small variant on the exit panel), Play glow. Hover deepens to primary-hover and rises 1px; active goes to primary-press and settles. Transitions 140ms with the ease-out curve.
- **Play disabled:** keeps its red identity as Red Blush with Pressed Red text and the inset disabled ring, and a short reason line under it ("why it can't start yet").
- **Ghost:** white fill, 1px hairline, 36px tall, 0.88rem 600 label with icon; hover strengthens the border and sinks the fill. Used for in-game tools (full screen, export/import saves) shown only while the game runs.
- **Quiet:** transparent, Slate Ink, small; hover washes Red Blush with Pressed Red text. Used for the single "Remove game from this browser" action.

### Inputs / Fields
- **Dropzone:** 2px dashed line-strong border, Sunk Paper well, 8px radius, centred upload icon, title and live status. Hover or drag-over turns the border sky with a pale blue fill; a selected file turns it solid mint on ok-tint with ok-ink status.
- **Checkbox:** native 18px checkbox with red accent, label in Slate Ink at 0.88rem.

### Cards / Containers
- **Stage:** white, 1px hairline, 12px radius, Stage lift, overflow hidden. In the running state it becomes Stage Black with a black border and the canvas shows (pixelated rendering, inset focus ring).
- **Stage panels:** Playfield Paper with a faint 36px lilac grid (`rgb(180 162 255 / 0.16)` hairlines), a nod to the game's tiled backgrounds, redrawn.
- **Notices:** ok and warn tints with their ink, 8px radius, 10px 14px padding. The privacy note uses the ok pair with a lock icon.

### Navigation
- **Header:** cube wordmark (800, 1.15rem) left; version in Quiet Ink and a bordered "Source on GitHub" link right. The cubes drop in on load (700ms, staggered 90ms) and the middle cube lifts 2px on hover, only without reduced-motion.
- **Footer:** hairline top border, Quiet Ink at 0.86rem, links in Slate Ink with a line-strong underline that turns red on hover.

### Step Marker (signature)
A 36px rounded square with a heavy numeral in Deep Ink on a block pastel (pink, sky, lilac for steps 1 to 3), rotated -4deg like a block mid-fall. When the step completes it turns mint, straightens, and swaps the numeral for a check, over 300ms.

### Playfield (signature)
Decorative, `aria-hidden`, pointer-events off, behind the panel content. Two brick rows (12 bricks each, 46 by 18 units, 3px radius, block pastels with one orange hard block per row) span the stage width 24px from the sides at 22px and 46px from the top; a Deep Ink paddle (104 by 10px) sits 20px from the bottom with a 12px red ball above and right of centre. Panel padding reserves 92px top and 56px bottom for it. Below 820px it reduces to one brick row 16px in, with no paddle or ball. Drawn as flat SVG rectangles and CSS shapes; nothing is traced from the original sprites.

## Do's and Don'ts

### Do:
- **Do** keep the 4:3 stage centred and dominant (max 880px), with the primary action dead centre inside it.
- **Do** use Arcade Red for Play and the brand word only, with white label text (5.24:1).
- **Do** put Deep Ink, never white, on every block pastel.
- **Do** build all imagery as flat CSS or inline SVG from the re-made palette: cubes, bricks, paddle, ball, grid.
- **Do** keep Quiet Ink (ink-3) as the floor for text colour; verify every new text pair against WCAG AA.
- **Do** show a visible 3px Focus Blue outline on every interactive element, including the canvas.
- **Do** gate decorative motion behind `prefers-reduced-motion: no-preference` and use the ease-out curve `cubic-bezier(0.16, 1, 0.3, 1)`.

### Don't:
- **Don't** add a dark theme or dark page chrome; only the running stage goes black.
- **Don't** embed, trace or sample any original SmashSet asset (screenshots, sprites, fonts, audio, bitmaps).
- **Don't** introduce a second saturated accent or use red for decoration beyond the ball and underlines.
- **Don't** add shadows to anything but the stage and Play.
- **Don't** make controls pill-shaped; 8px is the control radius.
- **Don't** return to the launcher-dashboard look of pills, badges and toolbars around the stage.
