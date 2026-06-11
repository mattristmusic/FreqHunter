# Wireframes

Screen layouts for the FreqHunter game UI. Styling is defined in the
[design system](../design-system.md); this doc is about **layout and structure**.

> Status: spec stage. Below is the textual layout from the spec plus a low-fidelity
> ASCII sketch. **`TODO:` add real wireframe images** (PNG/SVG) per screen and link
> them here.

> 🎨 **Wireframes and mockups are done in Figma** (see [design system →
> tooling](../design-system.md#design-tooling)). Export frames to this folder as
> PNG/SVG and embed them below; keep the Figma link in the design system doc.

## In-round HUD (the main playfield)

Three zones, cabinet-style — everything readable at a glance, no nested menus mid-round.

- **Top bar:** `LEVEL · XP BAR · SCORE · STREAK`
- **Center:** the spectrum scope (the playfield) — log-frequency axis, glowing trace,
  click/drag crosshair.
- **Bottom:** `AUDITION / BYPASS / COMMIT` controls + the last-round result readout.

```
┌──────────────────────────────────────────────────────────┐
│  LVL 07   [XP ▓▓▓▓▓░░░░░]   SCORE 1450   STREAK x3 (1.5x) │  ← top bar
├──────────────────────────────────────────────────────────┤
│                                                            │
│        ╱╲          ┊ crosshair                             │
│   ╱╲  ╱  ╲    ╱╲   ┊        ╱╲                             │  ← spectrum scope
│  ╱  ╲╱    ╲╱╲╱  ╲ ╱  ╲╱╲   ╱  ╲   (log-freq, glow trace)  │     (playfield)
│ ─────────────────┊──────────────────────────────────────  │
│  20Hz   100   500   1k    2k   5k   10k         20kHz      │
│                                                            │
├──────────────────────────────────────────────────────────┤
│   [ AUDITION ]   [ BYPASS A/B ]   [ COMMIT ]   GOOD +50    │  ← controls + result
└──────────────────────────────────────────────────────────┘
```

> Note: the `STREAK x3 (1.5x)` readout is correct as sketched — the streak rule is
> 🔒 locked (June 2026): the 1.5× applies **from the arming round onward**, so it shows
> live on the third correct guess ([gameplay spec](../../specs/gameplay.md#streak--multiplier)).
>
> ⚠️ **Bottom bar is stale — predates the locked input model.** The June 2026 lock is
> **hover-preview + one-click commit on the scope** with **no separate COMMIT button**,
> and audio plays continuously (no discrete AUDITION action) — see
> [ux.md → controls](../../specs/ux.md#controls). Of the sketched buttons only
> **BYPASS A/B** survives; the bottom zone needs a redesign pass (likely: bypass +
> last-result readout + the gear/help corner). `TODO:` rework with the screen layouts below.

## Screens still to wireframe (TODO)

- `TODO:` **Title / attract screen** — "insert coin" idle state.
- `TODO:` **Reveal moment** — 🔒 the verbosity is locked (June 2026): **vague** reveal —
  target marker with rounded Hz over the boost bell, **no** ±cents readout
  ([UX spec](../../specs/ux.md#open-questions)). Layout still to be drawn.
- `TODO:` **Level-up banner** — full-screen takeover.
- `TODO:` **Settings / source select** — host signal vs. pink noise + trim, without
  cluttering the cabinet layout.
- `TODO:` **Leaderboard** (post-pitch) — see [server & database spec](../../specs/server-database.md).

## Adding wireframe images

Drop image files in this folder (e.g. `hud.png`, `reveal.png`) and embed them here:

```markdown
![In-round HUD](hud.png)
```

## Related

- [UX spec](../../specs/ux.md) · [Design system](../design-system.md)
