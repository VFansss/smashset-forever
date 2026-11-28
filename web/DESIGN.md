---
name: SmashSet Forever
description: The web launcher as the game's pause screen, with a dotted grey floor, the stage framed as the pause panel, and Play as CONTINUE.
colors:
  ground: "#a3a3b0"
  ground-dot: "#9696a4"
  ground-edge: "#767682"
  panel: "#e6e8ee"
  panel-line: "#7e7e8c"
  kbd: "#eef0f4"
  pause-frame: "#00a6db"
  pause-fill: "#cde5ef"
  ink: "#14151d"
  ink-2: "#2a2b38"
  ink-3: "#3a4250"
  block-pink: "#f15eb9"
  block-pink-hi: "#fc7ecd"
  block-green: "#55eb8c"
  block-green-hi: "#78f8a8"
  block-blue: "#5a5aea"
  block-blue-hi: "#7f80f9"
  block-pink-front: "#ea51b0"
  block-pink-side: "#bf3c8d"
  block-green-front: "#43c574"
  block-green-side: "#37a560"
  block-blue-front: "#5454ec"
  block-blue-side: "#3e3fcb"
  play: "#da1570"
  play-hover: "#bd115f"
  play-press: "#a10e51"
  play-tint: "#fbe3ee"
  play-ink: "#a8104f"
  action: "#0e74c6"
  action-hover: "#0b67b3"
  action-press: "#095997"
  ok-ink: "#17663f"
  ok-tint: "#e3f6e9"
  warn-ink: "#a8104f"
  warn-tint: "#fbe3ee"
typography:
  brand:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.3rem"
    fontWeight: 900
    lineHeight: 1.1
    letterSpacing: "0.01em"
  headline:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.6rem"
    fontWeight: 900
    lineHeight: 1.15
    letterSpacing: "0.04em"
  title:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.3rem"
    fontWeight: 900
    lineHeight: 1.15
    letterSpacing: "0.04em"
  subtitle:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.15rem"
    fontWeight: 800
    lineHeight: 1.3
  body:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1rem"
    fontWeight: 400
    lineHeight: 1.55
  body-sm:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "0.95rem"
    fontWeight: 400
    lineHeight: 1.55
  label:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "0.85rem"
    fontWeight: 400
    lineHeight: 1.5
  play:
    fontFamily: "system-ui, -apple-system, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP, sans-serif"
    fontSize: "1.25rem"
    fontWeight: 900
    lineHeight: 1
    letterSpacing: "0.06em"
  mono:
    fontFamily: "ui-monospace, Cascadia Mono, SFMono-Regular, Menlo, Consolas, monospace"
    fontSize: "0.9em"
    fontWeight: 400
rounded:
  hair: "4px"
  xs: "6px"
  sm: "7px"
  md: "10px"
  pill: "999px"
spacing:
  xs: "8px"
  sm: "12px"
  md: "16px"
  lg: "24px"
  xl: "32px"
  xxl: "48px"
  section: "56px"
components:
  button-play:
    backgroundColor: "{colors.play}"
    textColor: "#ffffff"
    typography: "{typography.play}"
    rounded: "{rounded.sm}"
    padding: "0 28px"
    height: "56px"
  button-play-hover:
    backgroundColor: "{colors.play-hover}"
  button-play-active:
    backgroundColor: "{colors.play-press}"
  button-play-disabled:
    backgroundColor: "{colors.play-tint}"
    textColor: "{colors.play-ink}"
  button-play-hero:
    backgroundColor: "{colors.play}"
    textColor: "#ffffff"
    rounded: "{rounded.sm}"
    height: "72px"
  button-blue:
    backgroundColor: "{colors.action}"
    textColor: "#ffffff"
    rounded: "{rounded.sm}"
    padding: "0 14px"
    height: "40px"
  button-blue-hover:
    backgroundColor: "{colors.action-hover}"
  button-blue-active:
    backgroundColor: "{colors.action-press}"
  button-blue-disabled:
    backgroundColor: "{colors.panel}"
    textColor: "{colors.ink-3}"
  button-quiet:
    backgroundColor: "transparent"
    textColor: "{colors.ink-2}"
    rounded: "{rounded.xs}"
    padding: "6px 10px"
  button-quiet-hover:
    backgroundColor: "{colors.play-tint}"
    textColor: "{colors.play-ink}"
  tab:
    textColor: "{colors.ink-2}"
    rounded: "{rounded.sm}"
    padding: "0 16px"
    height: "44px"
  tab-selected:
    backgroundColor: "{colors.panel}"
    textColor: "{colors.ink}"
  tab-panel:
    backgroundColor: "{colors.panel}"
    textColor: "{colors.ink}"
    rounded: "{rounded.md}"
    padding: "24px"
  badge-soon:
    backgroundColor: "{colors.play-tint}"
    textColor: "{colors.play-ink}"
    rounded: "{rounded.pill}"
    padding: "1px 7px"
  stage:
    backgroundColor: "{colors.pause-fill}"
    rounded: "{rounded.md}"
    width: "880px"
  step-mark:
    backgroundColor: "{colors.block-pink}"
    textColor: "{colors.ink}"
    rounded: "{rounded.xs}"
    size: "38px"
  dropzone:
    textColor: "{colors.ink-2}"
    rounded: "{rounded.sm}"
    padding: "16px 12px"
    height: "132px"
---

# Design System: SmashSet Forever

## Overview

**Creative North Star: "The Pause Screen"**

The page is the game paused. The whole viewport is the logo's grey floor tile, dotted like the in-game floor, and the 4:3 game stage sits on it framed like the pause panel: a cyan frame, a thin white inner line, and a pale cyan interior with scanlines. Play is the CONTINUE button, in magenta. Everything else on the page is quiet ink on grey and stays out of the stage's way.

Density is low and the page carries little text. The brand lives in the header: the official logo (`media/logo.svg`, inlined), the name "SmashSet Forever" in heavy weight (never uppercased), and one tagline. There is no hero headline. The stage holds the action on both visits. A first visit shows three numbered steps (get the free original zip, drop it here, play). A returning visit shows one large PLAY. The only decoration is a playfield re-made in SVG: two rows of isometric brick slabs in the three official block colours, shaded with the logo's own face tones. Nothing on the page is copied or traced from an original game asset.

The owner rejected two worlds, and both rejections are binding. The first was a glaring white landing page with an oversized headline. The second was a dark launcher dashboard of pills and toolbars. The page is light but never white, and blue is never used as a background field.

**Key Characteristics:**
- Mid-grey dotted ground (4px dot grid) as the page background. The page is never white.
- The stage is the pause panel: a 6px cyan frame, a white inner line and a scanlined pale cyan interior, at most 880px wide and 4:3 while the game runs.
- Only three block colours (pink, green, blue), drawn as isometric slabs with the logo's top, front and side tones (step markers are flat or two-tone for numeral contrast).
- One magenta primary action (Play/CONTINUE). Secondary actions use one darkened EXIT blue.
- Headings are system sans in heavy caps (900, uppercase, slightly tracked). No web fonts.
- The Saves area is a folder-tab panel below the stage, linked from the header.

## Colors

A cool grey floor with a cyan pause frame, lit by three toy-block colours and one magenta call to action.

### Primary
- **Continue Magenta** (`play`): the single primary action: Play, Play again, and the hero PLAY on a returning visit. It also provides link underlines and the checkbox accent. Text selection uses `block-pink-hi`. Hover darkens to `play-hover`, press to `play-press`. Its pale `play-tint` with `play-ink` text is the disabled Play state, the quiet-button hover, the "soon" badge and the private-build flag. `play-ink` is also the error status colour. `warn-ink` and `warn-tint` repeat the same magenta pair for warning notices, so warnings stay in the CONTINUE family instead of adding a new hue.

### Secondary
- **Exit Blue** (`action`): every secondary button (GitHub, Full screen, Export saves, Import saves). It is a darkened satellite of the game's EXIT blue, chosen so white text on it measures 4.85:1. Hover goes to `action-hover`, press to `action-press`. It is also the dropzone's hover and drag border.
- **Pause Cyan** (`pause-frame`): only the 6px stage frame. It is the only large blue-family surface, and it is a frame, never a fill.

### Tertiary
- **Block Pink / Green / Blue** (`block-pink`, `block-green`, `block-blue`, with `-hi` top bands): the three official block colours from `media/logo.svg`. They appear only as brick slabs in the decorative playfield and as the numbered step markers (1 pink, 2 green, 3 blue). The green marker doubles as the "done" state with a check. Bricks are isometric slabs that reuse the logo's three face tones per colour: the `-hi` light tone on the top face, `-front` on the front face and `-side` on the right side. The pink and green markers are two-tone: a `-hi` band over the top 32%, then the base colour. The blue marker is flat `block-blue`, because its white numeral measures 5.14:1 there and only 3.3:1 on the light band.

### Neutral
- **Floor Grey** (`ground`): the page background and the browser theme colour. `ground-dot` draws the 1px dot grid on a 4px pitch. `ground-edge` provides hairline rules (developer tools, footer), the scrollbar thumb and quiet underlines.
- **Pause Fill** (`pause-fill`): the stage interior behind the panels, with 2px white scanlines at 28% alpha.
- **Panel Grey** (`panel`, `panel-line`): the Saves tab panel, the runtime log and the disabled secondary button. This is the lightest large surface, and it is grey, not white. `kbd` is a slightly lighter key-cap fill.
- **Ink** (`ink`, `ink-2`, `ink-3`): primary text and the focus ring, secondary text (most paragraphs), and tertiary text (notes, placeholders, the dashed dropzone border).
- **Status Green** (`ok-ink`, `ok-tint`): the privacy reassurance, the dropzone when it holds a file, and success notices.

### Named Rules
**The Three Blocks Rule.** Block colours are pink, green and blue from the logo, and nothing else. No orange, yellow, red or invented fourth block. A new decorative element that needs colour uses one of these three with the logo's face tones (top, front, side), or it uses no colour.

**The Framed Blue Rule.** Blue lives in the stage frame and in buttons. Never fill a section, card, band or page background with blue or cyan. The test: if a blue area is larger than a button and is not the 6px stage frame, it is wrong.

**The Never White Rule.** No large white field. White appears only as thin lines (the stage's inner line, step dividers, scanlines, the ring around Play), as text on coloured buttons, and as translucent washes (`rgb(255 255 255 / 0.55–0.85)`) on small elements. The largest light surface is `panel` grey.

**The One Continue Rule.** Magenta fills only Play-type buttons. Any other button is Exit Blue or quiet.

## Typography

**Display Font:** none. There is no display face. Headings use the system sans in heavy caps. The brand name uses the same sans at 900 in its own casing.
**Body Font:** the system sans stack (`system-ui`, then `-apple-system`, Segoe UI, Roboto, Helvetica Neue, Arial, Noto Sans JP).
**Label/Mono Font:** the system monospace stack (`ui-monospace`, Cascadia Mono, SFMono-Regular, Menlo, Consolas) for file names, key caps and the runtime log.

**Character:** game-menu lettering made from the platform's own sans. Weight 900, uppercase and 0.04em tracking give headings the feel of a pause-menu label without loading a font file. Body text stays plain and readable.

### Hierarchy
- **Headline** (900, 1.6rem, uppercase, 0.04em): section headings (Saves, Controls, About, Thanks for playing). This is the largest heading on the page, and there is no larger one.
- **Brand** (900, 1.3rem, 1.1, 0.01em, never uppercased): "SmashSet Forever" in the header, written exactly as is (1.1rem on phones).
- **Title** (900, 1.3rem, 1.15, uppercase, 0.04em): step names inside the stage.
- **Subtitle** (800, 1.15rem, sentence case): sub-heads inside the Saves panel (Export, Import).
- **Play** (900, 1.25rem, uppercase, 0.06em): the Play button label. It grows to 1.6rem on the returning-visit hero and shrinks to 1.05rem on the small variant.
- **Body** (400, 1rem, 1.55): running text. `body-sm` (0.95rem) is used inside the stage and panels. Paragraphs are capped at 60–65ch, the footer note at 75ch.
- **Label** (400–700, 0.82–0.92rem): status line, hints, checkbox labels, notes, tab and nav labels (700). The status line and version use tabular numerals.

### Named Rules
**The No Headline Rule.** No hero headline or punchline. The brand line sits in the header next to the logo, and the page `h1` is visually hidden. Nothing on the page is set larger than 1.6rem except the hero PLAY label.

**The System Only Rule.** No web fonts, ever. All lettering, including headings, comes from the system stacks above.

**The SmashSet Name Rule.** The game is always written "SmashSet" (capital S, lowercase mash, capital S, lowercase et), and the project "SmashSet Forever". Never uppercase it, space it or recase it, even where headings around it are set in caps.

## Layout

The page is one centred column, at most 1040px wide with a 16px side gutter. The header spans that width. The logo, name and tagline sit on the left. On the right are a "Saves" anchor link and the blue GitHub button. Below the header, every content block (stage, Saves, Details, developer tools, footer) is centred at a maximum of 880px.

The stage is a single grid cell. The canvas and the state panels (setup, ready, exit) are stacked in it, so a panel takes the 4:3 box and grows taller only when its content needs the room (on phones). Panels have about 92px of top padding to clear the two brick rows (26px tall each, at 18px and 46px from the top) and 56px at the bottom. In full screen the whole stage goes edge to edge on black, and the canvas is letterboxed at 4:3.

Rhythm: inner gaps use the 8, 12, 16 and 24px steps. Column gaps are 32–48px. Sections are separated by 56–64px. The setup panel is a three-column grid with 44px gutters, and the columns are divided by 2px white rules drawn in the gutter, so no step becomes a box.

Responsive behaviour:
- **820px and below:** the steps stack into rows, with the marker to the left of the content and the dividers turned horizontal. The playfield keeps only one brick row. The privacy note moves to the top of the setup panel. Saves, Export/Import and the Details columns all go to one column.
- **560px and below:** the logo shrinks to 44px. Nav links collapse to icons, and their text labels stay in the markup as visually hidden accessible names. Tabs stretch to equal widths and hide their "soon" badges. The controls list stacks.

## Elevation & Depth

Depth is mostly frame and tone, with a few soft, low-alpha drop shadows on objects that should feel like they sit on the floor. The stage casts one long, soft shadow onto the ground. Buttons cast a short neutral ink shadow. Nothing uses hard offset shadows or glow.

### Shadow Vocabulary
- **Stage lift** (`box-shadow: inset 0 0 0 2px #fff, 0 22px 40px -22px rgb(20 21 29 / 0.6)`): the pause panel resting on the floor. The inset white ring is the panel's inner line. While the game runs, the ring is dropped and only the lift remains.
- **Continue ring** (`box-shadow: 0 0 0 3px #fff, 0 10px 18px -10px rgb(20 21 29 / 0.55)`): Play only. A white keyline plus a neutral ink shadow.
- **Button lift** (`box-shadow: 0 4px 8px -5px rgb(20 21 29 / 0.5)`): Exit Blue buttons.
- **Block lift** (`box-shadow: 0 3px 6px -2px rgb(20 21 29 / 0.35)`): step markers.
- **Logo lift** (`filter: drop-shadow(0 4px 6px rgb(20 21 29 / 0.25))`): the header logo.

### Named Rules
**The Resting Object Rule.** Shadows are soft and point down, as if the object rests on the floor. They are always neutral ink (`rgb(20 21 29 / …)`), never tinted with the object's hue. Hover lifts an object by 1px with `translateY(-1px)` and press returns it to rest. Never use offset block shadows.

## Shapes

Corners are gently rounded and consistent. Containers (the stage and the tab panel) use 10px. Buttons, tabs, the dropzone, notices and flags use 7px. Key caps, step markers and quiet buttons use 6px. Inline code and the focus outline use 4px. The only fully round shape is the small "soon" badge (999px). Brick slabs are hard-edged isometric parallelograms with no rounding, matching the logo's blocks. Folder tabs round only their top corners (7px 7px 0 0) and join the panel below. The selected tab overlaps the panel border by 1px. Key caps have a 2px bottom border to read as physical keys. The dropzone has a 2px dashed border that turns solid green when it holds a file.

## Components

### Buttons
Chunky and toy-like, with one loud action and many calm ones.
- **Shape:** gently rounded (7px), no border.
- **Play (primary):** Continue Magenta, white heavy-caps label with a play icon, 56px tall with 28px side padding, and the Continue ring. The returning-visit hero is 72px tall at 1.6rem. A 48px small variant is used for Play again. Disabled is the pale magenta tint with magenta ink and an inset 2px magenta line. It is never grey.
- **Exit Blue (secondary):** 40px tall, 14px side padding, white 700-weight label at 0.92rem with an inline SVG icon and a 7px gap. Disabled turns panel grey with tertiary ink and an inset hairline.
- **Hover / Focus:** hover darkens the fill one step and lifts by 1px, with a 140ms transition on the `cubic-bezier(0.16, 1, 0.3, 1)` ease-out. Press darkens a second step and drops back. Focus is a 3px ink outline with a 2px offset. The running canvas uses a 3px white inset outline instead.
- **Quiet:** transparent with secondary ink, 6px radius. Hover shows the pale magenta tint. It is used for "Remove game from this browser" and the diagnostic start.

### Folder Tabs (Saves)
- **Style:** 44px tabs with an icon and a 700-weight label. At rest they are translucent panel grey (45%, 75% on hover). The selected tab is solid `panel` with a `panel-line` border that merges into the tab panel.
- **Soon badge:** a small pill in pale magenta tint with magenta ink, uppercase 0.72rem at 800 weight. It marks unbuilt transfer methods (QR code, Sound). Hidden on phones.
- **Panel:** `panel` grey, 1px `panel-line` border, 10px radius, 24px padding (18px on phones).

### Dropzone
- **Style:** a 2px dashed tertiary-ink border, 7px radius, white wash at 60%, centred upload icon, title with a magenta-underlined "choose a file", and a live status line. 132px minimum height (104px on phones).
- **States:** hover and drag-over switch the border to Exit Blue and the wash to 85%. With a file, the border is solid Status Green on the green tint, and the status text is green and bold.

### Stage (signature)
The pause panel: a 6px Pause Cyan frame, 10px radius, a white inner line, the Pause Fill interior with 2px white scanlines on a 4px period, and the Stage lift shadow. It holds the canvas and one state panel at a time. While the game runs it goes black and frameless inside. The decorative playfield is two rows of isometric SVG brick slabs across the top, cycling pink, green and blue. Each slab is 26px tall, with its top, front and side faces in the logo's tones. The playfield is `aria-hidden` and ignores pointer input. There is no paddle or ball. On load, the brick rows drop in by 8px over 650ms, with the second row 80ms later. This is skipped under reduced motion.

### Step Markers
38px squares with 6px corners, coloured pink, green and blue in that order. Pink and green are two-tone blocks. Blue is flat so its white numeral keeps 5.14:1 contrast. Numerals are 900 weight, in ink on pink and green and white on blue. Markers carry the Block lift shadow. A finished step turns green and shows a masked SVG check instead of its number.

### Links and Navigation
- Links are ink text with a 2px Continue Magenta underline at a 3px offset. Hover shifts the text to `play-press`. Footer links use a 1px `ground-edge` underline that turns magenta on hover.
- The header nav is a 700-weight icon link (Saves) and the Exit Blue GitHub button. Below 560px both collapse to icons, and their labels stay as visually hidden text so they keep an accessible name.

### Notices and Status
- **Privacy note / success notice:** Status Green tint with green ink, 7px radius, and a leading lock icon on the privacy note.
- **Status line:** small secondary ink under the stage, with tabular numerals and items separated by a middle dot. Errors switch to `play-ink`.
- **Warning notice:** `warn-tint` with `warn-ink` (the CONTINUE magenta pair), 7px radius.
- **Key caps:** a mono label on `kbd` fill with a `panel-line` border, a 2px bottom border and a 6px radius.

## Do's and Don'ts

### Do:
- **Do** keep the page on the dotted Floor Grey ground (`#a3a3b0` with a 4px dot grid), and keep the browser `theme-color` matched to it.
- **Do** frame the game as the pause panel: a 6px Pause Cyan frame, a white inner line and a scanlined Pause Fill interior, at most 880px wide.
- **Do** use Continue Magenta (`#da1570`) for Play and only for Play-type actions. Every other button is Exit Blue (`#0e74c6`) with white text, or quiet.
- **Do** colour blocks and markers only with the three official block colours from `media/logo.svg`. Bricks are isometric slabs with the logo's top, front and side tones. The pink and green markers are two-tone with the `-hi` band on top. The blue marker is flat so its white numeral keeps 5.14:1.
- **Do** inline the official `media/logo.svg` in the header next to the name and one tagline.
- **Do** set headings in the system sans at 900 weight, uppercase, 0.04em tracking.
- **Do** keep Saves as a folder-tab panel (File now, with QR code and Sound marked "soon") that is reachable from the header.
- **Do** draw all decoration (brick slabs, icons) fresh in SVG and CSS, with inline SVG icons from the page sprite.
- **Do** write the game's name as "SmashSet" and the project's as "SmashSet Forever", in exactly this casing.

### Don't:
- **Don't** use orange, or any block colour other than the official pink, green and blue.
- **Don't** fill large areas with white or saturated blue. Blue is confined to the stage frame and buttons.
- **Don't** add a big headline or punchline above or beside the stage. The header carries the brand.
- **Don't** load web fonts or font files of any kind.
- **Don't** copy, trace or embed any original game asset (bitmap, sprite, font, screenshot, audio).
- **Don't** return to the rejected worlds: the glaring white landing page with an oversized headline, or the dark launcher dashboard of pills and toolbars.
- **Don't** add a paddle, ball or other playfield props to the decoration. The owner removed them as unrelated to the game.
- **Don't** uppercase or recase "SmashSet" or "SmashSet Forever".
- **Don't** use hard offset shadows. Depth is a soft, neutral ink shadow pointing down.
