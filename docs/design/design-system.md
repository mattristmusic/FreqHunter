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

### Token export format (Figma → Reflex GLX)

The tables below are the *human-readable* contract, but the **machine format** that the
Reflex++ GLX UI actually consumes is a separate, currently-undefined contract — and the
[roadmap's day-4 "live-tune via stylesheet hot reload"](../roadmap.md#to-pitch--7-days)
depends on it existing.

`TODO:` define:

- **The stylesheet/token file** Reflex GLX loads — its format (Reflex's own stylesheet
  syntax? a generated JSON/header of tokens?), location, and whether it's **checked into
  Git** (it should be, as the implemented source of truth).
- **The naming convention** mapping these token names (`bg`, `cyan`, `magenta`, motion
  durations…) to Reflex GLX style identifiers, so a value here has exactly one name there.
- **The Figma → file path** — manual transcription for now, or an export step? (The Figma
  link itself is the `TODO:` above.) Keep the rule: **when Figma and this file diverge, the
  file Reflex loads wins** — it's what ships.
- **Hot-reload mechanics** — what Reflex watches and re-reads live, so palette/motion edits
  show without recompiling ([app spec → why Reflex](../specs/app.md#why-reflex-for-the-ui)).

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

`TODO:` **colorblind-friendly palette audit:**
- Verify contrast ratios (WCAG 2.1 AA minimum: 4.5:1 for text, 3:1 for graphics) for standard, deuteranopia, protanopia, and tritanopia vision.
- If needed, define colorblind-friendly mode that adds icons, patterns, or labels to differentiate tiers (e.g. PERFECT = green + ✓, GOOD = cyan + ◆, CLOSE = amber + ◇, MISS = magenta + ✕).
- Ensure scopes and visual feedback are not *only* color-coded.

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
