# docs/playtests/ — interactive HTML playtest harnesses

> **Status: decision-driving probes, not the shipping app.** These are throwaway,
> browser-only prototypes built to *playtest the spec's OPEN questions* — the "feel"
> calls that no amount of written spec can settle. They run on Web Audio + canvas in any
> browser, with **no build step**: open the `.html` file directly.
>
> They are **not** the target stack. The shipping UI is **JUCE + Reflex++** (see
> [`../specs/app.md`](../specs/app.md) and [`../../prototype/`](../../prototype/)); a
> browser harness must never be mistaken for it. Treat these the way the repo treats the
> JUCE `prototype/` — an experiment to prove a decision, expected to be thrown away.

## Why this exists

Several questions in [`../roadmap.md`](../roadmap.md#open-questions-blocking-decisions)
are **OPEN** precisely because they're about *how the loop feels in the hand*, not about
math the specs can pin down on paper. Those are cheap to settle by actually clicking
around for a few rounds each way. This directory is where we do that.

| OPEN question (spec) | Toggle in the harness |
| --- | --- |
| ~~Guess input~~ — ✅ since **resolved**: hover-preview + click-to-commit (desktop), drag-and-drop (touch) ([ux.md](../specs/ux.md#open-questions)) | **Guess input** (toggle kept for re-checking the feel) |
| Reveal feedback verbosity ([ux.md](../specs/ux.md)) | **Reveal feedback** (exact / vague / hidden) |
| Keep the −5 MISS penalty? ([overview.md](../overview.md)) | **Miss penalty** |
| Timed vs. untimed rounds ([gameplay.md](../specs/gameplay.md#streak--multiplier)) | **Round timing** |
| Streak definition — which tiers count ([gameplay.md](../specs/gameplay.md#streak--multiplier)) | **Streak rule** |

> The **Reflex licensing** open question is a business/legal call, not a feel question —
> nothing to playtest, so it isn't here.

Everything *outside* those toggles follows the **LOCKED** decisions: octave-distance
scoring and tiers, the pink-noise bed, and the fixed 20-level Q/gain curve
(`levelQ` / `levelGain` / `xpToAdvance` mirror the [gameplay](../specs/gameplay.md) and
[dsp](../specs/dsp.md) specs). The harness reads the locked curve so a playtest doubles
as a sanity check on it before it's frozen into C++.

## Contents

| Path | What it is |
| --- | --- |
| [`freqhunter-ux.html`](freqhunter-ux.html) | The in-round loop — hide / listen / guess / score — with the five OPEN questions exposed as live toggles (⚙ OPEN QUESTIONS). Moved here from `prototype/`. |

## The iteration loop

The whole point is to **close the loop from playing → a design call**:

1. **Play.** Open `freqhunter-ux.html`, press START. Flip a toggle, play a handful of
   rounds, flip it the other way, compare. Ask the guiding question from
   [`../design-principles.md`](../design-principles.md): *did it make you want one more round?*
2. **Decide — separately.** What you felt *informs* the OPEN questions; it does **not**
   resolve them here. Turning a finding into a 🔒 LOCKED decision still happens in the
   specs, with sign-off. Don't let a playtest silently rewrite a spec.

## Conventions

- **One self-contained `.html` per harness.** Inline CSS/JS, no build, no dependencies
  beyond Google Fonts — same pattern as the pitch deck. Add a new file (e.g.
  `input-model.html`) only if a question needs an isolated rig; otherwise extend the loop.
- **Keep the LOCKED curve honest.** If you change `levelQ` / `levelGain` / `xpToAdvance`
  or the tier boundaries, you're diverging from the spec — flag it, don't quietly fork.
- **These are scratch, not canon.** The Markdown specs remain the source of truth.
