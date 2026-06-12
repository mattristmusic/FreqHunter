# Wireframes

Screen layouts for the FreqHunter game UI. Styling is defined in the
[design system](../design-system.md); this doc is about **layout and structure**.

> Status: spec stage. Every screen in the [ux.md navigation
> machine](../../specs/ux.md#screen--navigation-state-machine) has a low-fidelity ASCII
> baseline below — including the leaderboard (dual-board baseline, June 2026). **`TODO:`
> produce the real Figma frames** and export them here as PNG/SVG (see the last section).

> 🎨 **Wireframes and mockups are done in Figma** (see [design system →
> tooling](../design-system.md#design-tooling)). Export frames to this folder as
> PNG/SVG and embed them below; keep the Figma link in the design system doc.

## In-round HUD (the main playfield)

Three zones, cabinet-style — everything readable at a glance, no nested menus mid-round.

- **Top bar:** `LEVEL · XP BAR · SCORE · STREAK`
- **Center:** the spectrum scope (the playfield) — log-frequency axis, glowing trace,
  hover-preview bell; **a click on the scope *is* the commit** (🔒 locked one-click
  model — no separate COMMIT button, and no AUDITION button: audio plays continuously).
- **Bottom:** the **BYPASS A/B** button (the only round-loop button), the last-round
  result readout, and the gear/help corner.

```
┌──────────────────────────────────────────────────────────┐
│  LVL 07   [XP ▓▓▓▓▓░░░░░]   SCORE 1450   STREAK x3 (1.5x) │  ← top bar
├──────────────────────────────────────────────────────────┤
│ ▌                                                          │
│ ▌      ╱╲          ┊ guess bell (tracks hover)             │
│ ▌ ╱╲  ╱  ╲    ╱╲   ┊        ╱╲                             │  ← spectrum scope
│ ▌╱  ╲╱    ╲╱╲╱  ╲ ╱  ╲╱╲   ╱  ╲   (log-freq, glow trace)  │     click = commit
│ ─────────────────┊──────────────────────────────────────  │
│  20Hz   100   500   1k    2k   5k   10k         20kHz      │
├──────────────────────────────────────────────────────────┤
│   [ BYPASS A/B (B) ]         GOOD +50 ×1.5         ⚙  ?   │  ← bypass · result · gear/help
└──────────────────────────────────────────────────────────┘
  ▌ = left-edge tab for the source/input drawer (SETTINGS below)
```

> The `STREAK x3 (1.5x)` readout is correct as sketched — 🔒 locked (June 2026): the
> 1.5× applies **from the arming round onward**, so it shows live on the third correct
> guess ([gameplay spec](../../specs/gameplay.md#streak--multiplier)). Keyboard
> equivalents for every control: [ux.md → keyboard map](../../specs/ux.md#keyboard-map-defined--baseline).

## Title / attract screen

Boot target — the editor **always opens here** ([ux.md → navigation](../../specs/ux.md#screen--navigation-state-machine)).
One click/keypress starts a round; the gear opens the drawer for audio-source sanity
*before* play. The profile strip shows persistent progression (the global profile).

```
┌──────────────────────────────────────────────────────────┐
│                                                            │
│               F R E Q  ·  H U N T E R                      │  ← pixel logo, phosphor glow
│            ── hunt the hidden frequency ──                 │
│                                                            │
│            ▶  INSERT COIN — CLICK TO PLAY  ◀              │  ← blinks (motion.blink)
│                                                            │
│   LVL 07 · ASSISTANT ENGINEER        [LEADERBOARD]         │  ← profile strip (rank title
│                                                    ⚙  ?   │     future; board post-pitch)
└──────────────────────────────────────────────────────────┘
```

## Reveal moment (the SCORE beat)

🔒 Locked **vague** reveal (June 2026): target **marker + rounded Hz** over the frozen
guess bell — **no** ±cents readout ([UX spec](../../specs/ux.md#open-questions)). The
tier banner pops (`motion.pop`) in the tier color with the tier word (the never-hue-only
rule); both clear on the next HIDE.

```
│ ▌      guess bell (frozen on commit)                       │
│ ▌      ╱╲        ▼ TARGET 1.2k                             │  ← marker + rounded Hz only
│ ▌ ────╱──╲───────█──────────────────────────────────────  │
│                                                            │
│                G O O D   + 5 0  ×1.5                       │  ← tier banner (tier color,
│                                                            │     motion.pop, SFX + duck)
```

## Level-up banner

Full-screen takeover, ~2 s, **any input skips** (🔒 never block "one more round" —
[ux.md](../../specs/ux.md#screen--navigation-state-machine)). Fires `motion.levelUpDelay`
after the result banner so the two beats read separately.

```
┌──────────────────────────────────────────────────────────┐
│   ══════════════════════════════════════════════════════  │
│                    ★  LEVEL 08  ★                          │  ← green, pixel display font
│               boost gets smaller · fainter                 │
│   ══════════════════════════════════════════════════════  │
│              (auto-returns ~2 s · any input skips)         │
└──────────────────────────────────────────────────────────┘
```

## Settings / source & input drawer

The left-edge drawer from [ux.md → source & input drawer](../../specs/ux.md#source--input-drawer):
slides over the playfield between rounds; the round simply **waits** (untimed core
loop). Insert path leads with the green-zone meter; pink-noise path is mostly source +
noise trim.

```
┌────────────────┬─────────────────────────────────────────┐
│ SOURCE         │                                          │
│  ( ) INSERT    │                                          │
│  (•) PINK NOISE│        (playfield dimmed —               │
│                │         round waits, untimed)            │
│ INPUT TRIM     │                                          │
│  [────●───]    │                                          │
│  ▁▂▃▄▅░░ ◄green│  ← headroom meter, green target zone     │
│  [ AUTO-GAIN ] │     (−30…−19 dBFS — dsp.md gain staging) │
│                │                                          │
│ NOISE TRIM     │                                          │
│  [──●─────]    │                                          │
│ ◀ CLOSE (Esc)  │                                          │
└────────────────┴─────────────────────────────────────────┘
```

## Leaderboard (dual-board baseline)

Reachable from ATTRACT — see the
[server & database spec → board view](../../specs/server-database.md#board-view-defined--daily--all-time-one-screen).
**Defined (owner direction, June 2026): DAILY and ALL-TIME side by side as two columns** —
the twin high-score tables of an arcade cabinet. Daily left (default focus, reset countdown
in the header), all-time right; rank titles/badges ride beside names, never affecting order.
When weekly/monthly/yearly windows land, a selector swaps the **right** column only.

```
┌──────────────────────────────────────────────────────────┐
│            ★  H I G H   S C O R E S  ★            ← back  │
├─────────────────────────────┬─────────────────────────────┤
│  DAILY — resets in 07:42    │  ALL-TIME                   │
│  ─────────────────────────  │  ─────────────────────────  │
│  1  KAJ        4 820  ★ME   │  1  VOX        6 144        │
│  2  RIN        4 615        │  2  KAJ        5 980        │
│  3  M4X        4 410        │  3  TYL        5 871        │
│  …                          │  …                          │
│ 10  BEX        2 905        │ 10  RIN        4 990        │
│  ─────────────────────────  │  ─────────────────────────  │
│  YOU: #14 · 2 610           │  YOU: #41 · 4 615           │
├─────────────────────────────┴─────────────────────────────┤
│        [ PLAY TODAY'S DAILY ]              ⚙  ?           │
└──────────────────────────────────────────────────────────┘
```

- The **your-rank footer row** per column keeps the board reachable even when the player
  is nowhere near the top 10 (the "you're 4 places off" hook).
- The bottom CTA always routes into today's [Speed Run time-attack](../../specs/gameplay.md#speed-run-competitive-play-format).

## Figma frames (TODO)

The ASCII baselines above define structure; `TODO:` produce real Figma frames per
screen (see [design system → tooling](../design-system.md#design-tooling)) and export
them here as PNG/SVG.

## Adding wireframe images

Drop image files in this folder (e.g. `hud.png`, `reveal.png`) and embed them here:

```markdown
![In-round HUD](hud.png)
```

## Related

- [UX spec](../../specs/ux.md) · [Design system](../design-system.md)
