# UX Spec — User Experience

How the game feels to play: the moment-to-moment interaction model, the HUD, the
controls, and the feedback that makes the loop addictive. Visual styling lives in the
[design system](../design/design-system.md); screen layouts in the
[wireframes](../design/wireframes/README.md).

> Status: spec stage. Several interaction details are still **open questions** — see
> the end of this doc.

## Design principles

- **Cabinet-style, read-at-a-glance.** Everything important is visible at once — no
  nested menus mid-round. The spectrum display *is* the game screen.
- **Juice sells it.** Every action gets immediate, satisfying audio-visual feedback.
- **Honest training.** The fun serves the goal: faster, more precise critical listening.

## The round, from the player's side

1. **HIDE** — the round starts; a target is planted silently. The player sees the
   scope and HUD; no hint where the boost is.
2. **LISTEN** — the player auditions the colored signal. Optional **A/B against
   bypass** lets them compare colored vs. clean.
3. **GUESS** — the player interacts with the spectrum to place a guess; a crosshair
   snaps to a frequency; they **commit** to lock it in.
4. **SCORE** — the result tier (PERFECT/GOOD/CLOSE/MISS) fires with feedback, XP
   updates, the target is revealed, and the next round loads.

See the [gameplay spec](gameplay.md) for the round state machine, scoring tiers, and
the streak multiplier rules; [overview.md](../overview.md) for the summary.

## Screen / navigation state machine

The [gameplay spec](gameplay.md#round-state-machine) owns the **round** loop
(HIDE → LISTEN → GUESS → SCORE). That's the *inner* loop. This section owns the **outer**
loop — the screens the plugin moves between and how the player gets in and out of a round.
No doc owned this before; the [wireframes](../design/wireframes/README.md#screens-still-to-wireframe-todo)
list the screens, but not the flow between them.

The cabinet screens and their transitions (low-fidelity; `TODO:` lock):

```
  boot ─▶ ATTRACT / TITLE ──play──▶ IN-ROUND ⇄ (round loop)
            ("insert coin")            │  │
              ▲   ▲                     │  └─level-up─▶ LEVEL-UP BANNER ─▶ IN-ROUND
              │   └────────back─────────┤
              │                         └─pause/gear─▶ SETTINGS / SOURCE-SELECT ─▶ IN-ROUND
              └──────────────────────── (later) ─────▶ LEADERBOARD (post-pitch)
```

`TODO:` define:

- **Entry** — does the plugin boot into ATTRACT, or straight into a round? First-run vs.
  returning-player (ties into the onboarding `TODO:` below).
- **Pause / settings access** — how the player reaches SETTINGS / source-select mid-session
  *without* the nested-menu clutter the [cabinet principle](#design-principles) forbids
  (a gear corner? a hold gesture?), and whether the round pauses while there.
- **Where source-select & trim live** — ✅ resolved: a **left-edge source/input drawer**
  (source select + input trim + green-zone meter + noise trim), opened between rounds. See
  [Source & input drawer](#source--input-drawer). This screen owns it.
- **LEVEL-UP banner** — modal takeover that auto-returns to IN-ROUND, or click-to-continue?
- **LEADERBOARD** — post-pitch screen; reachable from ATTRACT
  (see [server & database spec](server-database.md)).

This is the home for the [first-run / onboarding flow](#todos) and pause/settings `TODO:`s
below — they are states in *this* machine, not the round machine.

## HUD layout

Three zones, cabinet-style:

- **Top bar:** LEVEL · XP BAR · SCORE · STREAK.
- **Center:** the spectrum scope — the playfield. Log-frequency axis, glowing trace,
  click/drag crosshair.
- **Bottom:** AUDITION / BYPASS / COMMIT controls + the last-round result readout.

See [wireframes](../design/wireframes/README.md) for the layout sketch.

## Controls

| Control | Action |
| --- | --- |
| **Audition** | Play the colored (filtered) signal. |
| **Bypass (A/B)** | Toggle the EQ boost off to hear the **unfiltered version of the active source** (colored vs. clean). This compares filtered vs. unfiltered audio — it does **not** switch sources, so in pink-noise mode it A/Bs clean vs. boosted pink noise, not the host signal (see [DSP spec → audio source](dsp.md#audio-source--locked)). |
| **Spectrum hover / drag** | Preview the guess: a bell curve tracks the cursor (desktop hover; touch drag). |
| **Commit** | Lock in the current frequency — a **click** (desktop) or **lift / drop** (touch). |
| **Source select** | Choose host insert signal vs. internal pink noise (see [DSP spec](dsp.md)). Lives in the source/input drawer below. |
| **Input trim** | Set the insert level into the safe **green zone** so the worst-case boost has headroom (see [DSP spec → gain staging](dsp.md#input-gain-staging--headroom)). Lives in the drawer. |

`TODO:` define keyboard shortcuts / MIDI CC mappings for Audition, Bypass, Commit, and Source Select so keyboard-only and MIDI-controller players can interact fully.

## Source & input drawer

Source select and level trim are **setup**, not moment-to-moment play, so they don't belong
on the always-visible cabinet face (the [read-at-a-glance principle](#design-principles)
forbids mid-round menu clutter). They live in a **left-edge drawer** that slides out over
the playfield and is meant to be set **between rounds**, then tucked away:

- **Source select** — host **Insert** ⇄ **Pink noise** (replace-style; see
  [DSP spec → audio source](dsp.md#audio-source--locked)).
- **Input trim + green-zone meter** — a **"God Particle"-style headroom meter** with a
  green target band: below = too quiet, **in green = safe headroom** for the worst-case
  (+18 dB) boost, above = clipping / safety net engaging. The player drags the trim until
  the meter sits in green. This is the UI for the DSP
  [gain-staging](dsp.md#input-gain-staging--headroom) system, and it's why the game can drop
  the prototype's always-on limiter (which would squash the very boost being hunted).
  Optional **auto-gain** "set it for me" button.
- **Noise trim** — level for the pink-noise bed (its own trim; see DSP audio source).

This drawer is the screen the [navigation machine](#screen--navigation-state-machine)
calls SETTINGS / SOURCE-SELECT. On the **insert** path the green-zone is the main event; on
the **pink-noise** path headroom is handled internally, so the drawer is mostly source +
noise trim.

## Feedback & juice

- **Perfect hit:** screen-shake + flash + bloom; a satisfying chime.
- **Combo:** counter ticks up with sound; the 1.5× streak multiplier is HUD candy.
- **XP gain:** the XP bar fills with a charging hum.
- **Level-up:** full-screen takeover banner.
- **Miss:** red glitch + buzzer.

> **Prototype baseline (as built):** the result flashes the guess bell by tier —
> **PERFECT green · GOOD blue · CLOSE orange · MISS red** — for ~300 ms. (Hue-dependent;
> see the color-blind accessibility `TODO:` below.)

Styling/timing of these effects: [design system](../design/design-system.md).

## Open questions

> ✅ **Guess input — resolved (from the prototype):** the player **hovers** the scope to
> preview a bell curve that tracks the cursor, then **clicks to lock** the frequency. On a
> touchscreen (iOS / AUv3) the equivalent is **drag-and-drop** — drag to move the bell,
> lift to commit. *Note:* the current prototype also (incorrectly) re-submits a guess on
> every mouse-drag event; the intended model is **one commit per click / drop**, so the
> drag-fires-continuously behavior is a bug to fix, not the design.

> ❓ **Reveal feedback** — show the exact target frequency + the player's distance in
> cents, or keep it vague to push pure ear training? Leaning toward showing it
> (it teaches), but **undecided.**
> **Prototype baseline (as built):** reveals the target as a **white bell curve for ~1 s
> on GOOD / CLOSE / MISS, but not on PERFECT** (your own bell already sits on it). Earlier
> builds drew a cyan vertical line instead. Still **open**: whether to also surface the
> exact Hz + cents distance.

> ❓ **Negative XP** — does the −5 miss penalty feel motivating or punishing? Affects
> how a miss is presented. **Undecided** (see [overview](../overview.md)).

## TODOs

`TODO:` first-run / onboarding flow and pause/settings access. (Source selection + trim
surfacing is resolved — see [Source & input drawer](#source--input-drawer).)

`TODO:` **accessibility:**
- Color-blind-friendly palette (cyan/magenta/green is hue-dependent; define deuteranopia/protanopia/tritanopia modes or verify sufficient luminance contrast).
- Keyboard-only gameplay — is the drag-to-guess interaction viable with keyboard, or do we need click-to-commit as an alternative?
- Audio cue descriptions / visual indicators for deaf/hard-of-hearing players (buzzer on MISS, chime on PERFECT — what's the visual equivalent?).
- Motor accessibility — for players with limited precision, is there a larger target / snap-to-grid option?
- Contrast and readability audit (WCAG 2.1 AA minimum recommended).

`TODO:` guess visualization — when a player commits, does the guess show on the scope (e.g. a crosshair marker, a vertical line, or a band)? Is it cleared on the next round or persists as a memory aid?

> **Prototype baseline (as built):** the guess shows as a **bell curve** at the cursor (a
> synthetic shape, *not* the live filter response), and the revealed target shows as a
> second bell. Both clear after the ~1 s reveal / on the next round (no persistent memory aid).

`TODO:` tutorial / help system — interactive tooltips, static help screen, or in-game demo round? How do new players learn?

## Related

- [Overview](../overview.md) · [Design system](../design/design-system.md) · [Wireframes](../design/wireframes/README.md)
