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
| **Spectrum click/drag** | Move the crosshair to a candidate frequency. |
| **Commit** | Lock in the current crosshair frequency as the guess. |
| **Source select** | Choose host insert signal vs. internal pink noise (see [DSP spec](dsp.md)). |

## Feedback & juice

- **Perfect hit:** screen-shake + flash + bloom; a satisfying chime.
- **Combo:** counter ticks up with sound; the 1.5× streak multiplier is HUD candy.
- **XP gain:** the XP bar fills with a charging hum.
- **Level-up:** full-screen takeover banner.
- **Miss:** red glitch + buzzer.

Styling/timing of these effects: [design system](../design/design-system.md).

## Open questions

> ❓ **Guess input** — single click-to-commit, or drag-to-confirm with a hold?
> Drag gives a "scrubbing for it" feel that suits the arcade vibe. **Undecided.**

> ❓ **Reveal feedback** — show the exact target frequency + the player's distance in
> cents, or keep it vague to push pure ear training? Leaning toward showing it
> (it teaches), but **undecided.**

> ❓ **Negative XP** — does the −5 miss penalty feel motivating or punishing? Affects
> how a miss is presented. **Undecided** (see [overview](../overview.md)).

`TODO:` first-run / onboarding flow, pause/settings access, and how source selection
and trim are surfaced without cluttering the cabinet layout.

## Related

- [Overview](../overview.md) · [Design system](../design/design-system.md) · [Wireframes](../design/wireframes/README.md)
