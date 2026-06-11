# Design System

The FreqHunter visual language: a **late-'80s arcade coin-op** cabinet. Phosphor glow
on near-black, CRT scanlines, chunky pixel type, and a vector-scope spectrum that *is*
the game screen. This doc captures the tokens and rules; layouts live in the
[wireframes](wireframes/README.md).

> The values below are extracted from the styled pitch deck
> ([`../pitch/freq_hunter_spec.html`](../pitch/freq_hunter_spec.html)) and are the
> canonical design tokens.

## Design tooling

- **Figma** is the design tool for visual design, mockups, and UI exploration.
  `TODO:` add the Figma project link here once it exists.
- These Markdown tokens (palette, type, motion) are the **canonical hand-off contract**
  between Figma and the Reflex++ GLX implementation — keep the Figma styles/variables and
  this table in sync (when they diverge, this table wins, as it's what gets implemented).
- The pitch deck HTML is the existing reference implementation of the look; Figma work
  should match it unless intentionally evolving it.

### Token export format (Figma → Reflex GLX) — defined

The contract below was pinned against the Reflex++ API reference (`Reflex++.pdf`,
stylesheet chapter, June 2026). It is what the
[roadmap's day-4 "live-tune via stylesheet hot reload"](../roadmap.md#to-pitch--7-days)
runs on.

- **The token file is a Reflex GLX stylesheet — `tokens.txt`, checked into Git** as the
  implemented source of truth. Reflex stylesheets compose via
  `include: ["tokens.txt", …];`, so the app sheet(s) include it and never restate values.
- **Tokens are *role styles*, not raw constants.** The reference documents **no named
  colour-constant / variable mechanism** in stylesheets — colours are literal RGB tuples
  (`colour: 25,240,212`), and reuse happens through **base styles + `inherit:`**,
  **`@Alias`** (shared reference without copying), and **`@Font` / `@Bitmap` resources**.
  So the export unit is a **semantic role style** (PascalCase), defined once in
  `tokens.txt` and inherited by component styles:

  ```
  // tokens.txt — canonical implemented tokens (this file wins over Figma)
  @Font display: { path: ":res:FreqHunter/fonts/PressStart2P.ttf"; size: 16; };
  @Font readout: { path: ":res:FreqHunter/fonts/VT323.ttf";        size: 28; };
  @Font body:    { path: ":res:FreqHunter/fonts/SpaceMono.ttf";    size: 13; };

  TierPerfect: { fg: Text(font: display; colour: 57,255,20); };   // green  #39ff14
  TierMiss:    { fg: Text(font: display; colour: 255,46,136); };  // magenta #ff2e88
  PanelCard:   { bg: Fill(colour: 13,10,36),                      // bg2    #0d0a24
                     Border(width: 1; colour: 123,92,255); };     // violet #7b5cff
  ```

  Keep the hex value from the palette table as a comment beside each decimal tuple —
  that comment is the join key back to this doc and to Figma.
- **Naming convention:** one role style per semantic use (e.g. `HUDLabel`, `TierPerfect`
  … `TierMiss`, `PanelCard`, `ScopeTrace`, `Crosshair`), named **identically to the
  Figma style** it mirrors. The palette tokens below (`bg`, `cyan`, …) are the
  *vocabulary*; the role styles are the *export units* (a hue may serve several roles).
- **Figma → file: manual transcription for v1.** The 1:1 role-style ↔ Figma-style naming
  makes the diff reviewable by eye; an export script is a post-v1 nicety. Rule kept:
  **when Figma and `tokens.txt` diverge, `tokens.txt` wins** — it's what ships.
- **Hot-reload mechanics (verified):** load via `Bootstrap::SetStyleSheet(view,
  L":res:FreqHunter/styles.txt")` — the Bootstrap path is the documented hot-reload
  route. On every set/reload the framework calls **`OnSetStyle(const Style&)`**; style
  sub-objects there (`style["Section"]["Name"]` lookup) so edits propagate live.
  Anything **runtime-animated** (streak pulse, XP-bar charge) binds with **`&name`**
  dynamic properties so it updates without re-applying styles; simple hover/selected
  feedback uses `transition:` + `@State` blocks in the stylesheet itself.

## Palette

| Token | Hex / value | Use |
| --- | --- | --- |
| `bg` | `#070612` | Primary near-black background |
| `bg2` | `#0d0a24` | Secondary background / panels |
| `cyan` | `#19f0d4` | Primary phosphor accent (scope, headings, crosshair) |
| `magenta` | `#ff2e88` | Secondary accent, MISS / alerts |
| `amber` | `#ffb627` | Tertiary accent, values / labels |
| `violet` | `#7b5cff` | Borders, structural glow |
| `green` | `#39ff14` | PERFECT / success / "insert coin" |
| `paper` | `#e9e6ff` | Primary text |
| `dim` | `#8a86b8` | Secondary / muted text |
| `line` | `rgba(123,92,255,.25)` | Hairline borders |
| `grid` | `rgba(0,255,200,.06)` | Background grid lines |

Tier colors: **PERFECT** = green, **GOOD** = cyan, **CLOSE** = amber, **MISS** = magenta.

### Palette audit (done — June 2026, computed)

**Contrast vs backgrounds — all tokens pass their roles** (WCAG 2.1 AA: 4.5:1 text,
3:1 graphics/large text):

| Token | vs `bg` | vs `bg2` | Verdict |
| --- | --- | --- | --- |
| `paper` | 16.5:1 | 15.9:1 | AAA — body text anywhere. |
| `dim` | 5.9:1 | 5.7:1 | AA pass for normal text. |
| `green` | 14.8:1 | 14.3:1 | Pass. |
| `cyan` | 13.9:1 | 13.3:1 | Pass. |
| `amber` | 11.5:1 | 11.0:1 | Pass. |
| `magenta` | 5.8:1 | 5.5:1 | AA pass — fine for MISS labels. |
| `violet` | 4.6:1 | 4.4:1 | Passes its **graphics/border** role (3:1). ⚠️ Just misses AA (4.5:1) for *normal text on `bg2`* — don't use violet for body copy on panels. |

**Tier-color luminance check — FAILS (as suspected).** The four tier hues are nearly
luminance-identical: green↔cyan **1.07:1**, cyan↔amber 1.21:1, best pair
(green↔magenta) only 2.58:1. With zero color perception the tiers do **not**
self-differentiate.

**CVD simulations (Viénot/Brettel matrices) — each type collapses at least one pair:**

- **Deuteranopia:** PERFECT(green)↔CLOSE(amber) render as near-identical yellows
  (`#dcdc2f` vs `#cfcf17`) — the worst collapse, and it confuses *best* with *barely*.
- **Protanopia:** the same pair weakens (both go yellow); MISS stays distinct.
- **Tritanopia:** PERFECT(green)↔GOOD(cyan) converge (both render cyan).

**Consequence (binding):** tier color may **never appear without its tier word and its
distinct motion** — color is decoration on the label, not the signal. Since the tier
word is always rendered in the standard UI (see
[UX spec → accessibility](../specs/ux.md#accessibility-requirements--audit-before-release)),
a **separate colorblind palette mode is not planned for v1**; the always-on word+motion
pairing is the mitigation of record. Audit any *new* surface that shows tier color
without the word (e.g. a tinted trace or bare streak pips) — that's the pattern this
audit forbids.

## Typography

| Family | Role |
| --- | --- |
| **Press Start 2P** | Display / HUD headings, tier labels, the pixel "cabinet" type. Use sparingly — it's chunky. |
| **VT323** | Readouts, badges, large numeric values (XP, scores). |
| **Space Mono** | Body copy and longer text. |

(Loaded from Google Fonts in the pitch deck; for the plugin UI these become Reflex GLX
font assets — `TODO:` bundle equivalents.)

## Surface treatments

- **CRT scanlines** — repeating horizontal dark lines over everything, `multiply` blend.
- **Vignette** — radial darkening toward the edges.
- **Neon grid** — faint cyan grid on the background field, with violet/magenta radial glows.
- **Phosphor glow** — text and the scope trace carry a colored glow (`text-shadow` /
  bloom). Accents glow in their own hue. ⚠️ **Implementation note:** Reflex GLX has **no
  built-in `glow`/`bloom`/`blur` primitive** — only `Shadow(width; indent; colour)` and
  `InnerShadow`, opacity, and gradients. The glow is built from a coloured `Shadow` (its
  `width` acts as a blur radius), additive geometry in a `Canvas`/`ColourCanvas`, or a
  `GraphicCanvas`. Budget the look around those, not a CSS-style `text-shadow` property.
  See [app spec → why Reflex](../specs/app.md#why-reflex-for-the-ui).
- **Cards/panels** — dark gradient fill, thin violet (`line`) borders, cyan border +
  glow on hover/focus.

## Motion & juice

Feedback is core to the feel (see [UX spec](../specs/ux.md) for when each fires):

- **Perfect hit** — screen-shake + flash + bloom; chime.
- **Combo** — counter tick with sound; 1.5× streak multiplier emphasized.
- **XP gain** — XP bar fills with a charging hum.
- **Level-up** — full-screen takeover banner.
- **Miss** — red glitch + buzzer.
- **Idle** — blinking "insert coin" cursor energy.

`TODO:` define exact durations, easing curves, and shake/bloom intensities (these are
hot-reloadable in Reflex, so tune live during the workshop).

## The spectrum scope

- Treat it as a **vector-graphics scope**, not a clinical analyzer.
- **Logarithmic** frequency axis.
- Glowing cyan trace; crosshair snaps to a frequency on click/drag.

## Sound design & audio assets

`TODO:` define and source:
- **Feedback sounds** — chime (PERFECT), chord/tone (GOOD), lower tone (CLOSE), buzzer (MISS). Specifications: sample rate, duration, format (WAV/FLAC), volume levels (dBFS), fade in/out (to avoid clicks).
- **UI hum** — charging hum for XP bar fill, tick for combo counter.
- **Level-up banner** — full-screen takeover sound.
- **Ambient/idle** — blinking "insert coin" cursor energy sound (very subtle).
- **Licensing & attribution** — in-house creation, licensed from library, or royalty-free? Include in credits/docs.

## Related

- [UX spec](../specs/ux.md) · [Wireframes](wireframes/README.md) · [Web spec](../specs/web.md)
- Reference implementation of all of the above: [the pitch deck](../pitch/freq_hunter_spec.html).
