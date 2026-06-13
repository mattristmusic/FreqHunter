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

The contract below was pinned against the Reflex++ API reference (`Reflex++.html`,
stylesheet chapter, June 2026). It is what the
[roadmap's day-4 "live-tune via stylesheet hot reload"](../roadmap.md#to-pitch--7-days)
runs on.

- **The token file is a Reflex GLX stylesheet — [`tokens.txt`](tokens.txt), checked into
  Git** as the implemented source of truth (committed beside this doc; it moves to the
  `:res:FreqHunter/` resource tree at the day-1 spike, unchanged). Reflex stylesheets
  compose via `include: ["tokens.txt", …];`, so the app sheet(s) include it and never
  restate values.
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

Feedback is core to the feel (see [UX spec](../specs/ux.md) for when each fires).
The numbers below are the **as-signed-off baseline mined from the June 2026 playtest
harness** (`docs/playtests/freqhunter-ux.html`) — the feel players approved — promoted
here as the canonical motion tokens. All are hot-reload tunables ([token
contract](#token-export-format-figma--reflex-glx--defined)); tune live, then update
this table.

| Token | Value | Used for |
| --- | --- | --- |
| `motion.press` | 100–120 ms, linear | Button hover/press state changes (`transition:` + `@State`). |
| `motion.pop` | 180 ms, scale 0.85 → 1.0, ease-out | Result banner / HUD element pop-in. |
| `motion.shake` | 320 ms, ±2–4 px horizontal, ~3 decaying cycles, fires **once** | PERFECT screen-shake on the scope frame. |
| `motion.bloomDecay` | 450 ms | Scope flash: inset glow at the tier color (~80 px spread, 0.35–0.4 α) decaying back to the ambient violet glow. PERFECT = green, MISS = magenta; GOOD/CLOSE get no frame flash (the banner + SFX carry them). |
| `motion.xpFill` | 500 ms, `cubic-bezier(.2, .8, .2, 1)` (fast-out, soft settle) | XP bar fill after a score. |
| `motion.levelUpDelay` | 700 ms | Gap between the result banner and the LEVEL-UP banner so the two beats read separately. |
| `motion.banner` | ~2 s hold, then auto-return; any input skips | LEVEL-UP full-screen takeover (locked in [ux.md](../specs/ux.md#screen--navigation-state-machine)). |
| `motion.blink` | 1.1 s, hard 2-step (no fade) | "Insert coin" idle cursor on ATTRACT. |

Rules that ride the tokens:

- **The crosshair never eases.** Hover/drag tracking is 1:1 with the pointer, zero
  smoothing — scope-authentic, and anything else makes the one-click commit feel laggy.
- **One shake per result.** The shake fires once on PERFECT and never stacks or loops;
  MISS gets the glitch/flash, not a shake.
- **Vestibular safety (recommended):** expose a single `motion.juiceScale` (0–1) user
  setting multiplying shake amplitude and glitch intensity, so motion-sensitive players
  can zero it without losing the tier word/color feedback.
- **Reflex mapping:** press/hover states are stylesheet-only (`transition:` + `@State`);
  shake/bloom/XP-charge animate via `GLX::CreateAnimationClock` / `OnClock` driving
  `&name`-bound properties + `Redraw()` (see the [app spec's canvas
  note](../specs/app.md#integration-shape)) — never `Async` clocks in UI code.

The named beats (what fires when) stay as before: **Perfect hit** = shake + flash +
bloom + chime · **Combo** = counter tick · **XP gain** = bar fill + charging hum ·
**Level-up** = takeover banner · **Miss** = red glitch + buzzer · **Idle** = blinking
"insert coin". `TODO:` the combo-tick and XP-hum micro-animations have no harness
baseline — define when the real HUD is built (hot-reload makes this cheap).

## The spectrum scope

- Treat it as a **vector-graphics scope**, not a clinical analyzer.
- **Logarithmic** frequency axis.
- Glowing cyan trace; crosshair snaps to a frequency on click/drag.

## Sound design & audio assets

**Source & licensing (defined): in-house, rendered from the signed-off synth recipes.**
The June 2026 playtest harness synthesizes every cue from oscillator primitives; players
liked them. Render those exact recipes to WAV assets — the sound ships as playtested,
there is nothing to license or attribute, and the recipes below *are* the source of
truth (re-render, don't re-design, unless a recipe is deliberately revised).

**The cue set (as signed off):**

| Cue | Recipe | Duck hold |
| --- | --- | --- |
| **PERFECT** chime | 3 square blips, 880 → 1320 → 1760 Hz (A5·E6·A6) at 0/90/190 ms; 120/160/200 ms long; slight fade across the three. | 500 ms |
| **GOOD** | 2 triangle blips, 660 → 990 Hz (E5·B5) at 0/90 ms; 120/160 ms. | 350 ms |
| **CLOSE** | 1 sine blip, 440 Hz (A4), 140 ms. | 250 ms |
| **MISS** buzzer | 1 sawtooth blip, 110 Hz (A2), 280 ms, slightly hotter than the others. | 400 ms |
| **LEVEL-UP** fanfare | Square arpeggio C5·E5·G5·C6 (523/659/784/1047 Hz), one note per 110 ms, each 180 ms. | 650 ms |

- **Blip envelope (all cues):** 10 ms linear attack → exponential decay to silence over
  the note length — click-free by construction; no other fades needed.
- **Asset spec:** mono WAV, **48 kHz / 24-bit**, peak ≈ **−6 dBFS**, each < 1 s.
  Bundled as Reflex `:res:` resources.
- **Tonal identity:** the tier ladder descends in *brightness and pitch* (square → 
  triangle → sine → sawtooth-low), so tiers are tellable apart by ear alone — the audio
  twin of the never-hue-only rule.

**Ducking (locked behavior — the playtest SFX-audibility fix,
[ux.md → feedback](../specs/ux.md#feedback--juice)):** when a result cue fires, the game
bed (hunt signal) drops to ~**−14 dB** relative (linear ramp, **30 ms**), holds for the
cue's duck-hold time above, then recovers exponentially (**τ ≈ 60 ms**). SFX mix well
above the bed; the hunt signal must never mask the feedback.

**Plugin routing reality (constraint, not aesthetics):** a plugin's only speaker path is
its **own audio output bus**, so SFX are mixed into the output **after** the boost filter
(the game filter must never color the SFX) — and they must be **muted during offline
render** (gate on the host's non-realtime flag) so chimes are never printed into a
client's bounce. The duck applies to the *game bed* inside the plugin, never to the
host's dry signal when bypassed.

`TODO:` (with the HUD build) the **XP charging hum**, **combo tick**, and any
**ambient/idle** energy — no harness baseline exists; design them against the motion
tokens above, same envelope/asset rules.

## Related

- [UX spec](../specs/ux.md) · [Wireframes](wireframes/README.md) · [Web spec](../specs/web.md)
- Reference implementation of all of the above: [the pitch deck](../pitch/freq_hunter_spec.html).
