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
were **OPEN** precisely because they're about *how the loop feels in the hand*, not about
math the specs can pin down on paper. Those are cheap to settle by actually clicking
around for a few rounds each way. This directory is where we did that — the **June 2026
playtest signed off all five**, and the table below records the outcomes.

| Question (spec) | Toggle in the harness | Status |
| --- | --- | --- |
| Guess input: one-click vs. click→COMMIT ([ux.md](../specs/ux.md)) | **Guess input** | ✅ **Signed off (June 2026): one-click wins.** |
| Reveal feedback verbosity ([ux.md](../specs/ux.md)) | **Reveal feedback** (exact / vague / hidden) | ✅ **Signed off (June 2026): vague** for the casual core loop; **hidden target** recorded as the competitive-format idea. |
| Keep the −5 MISS penalty? ([overview.md](../overview.md)) | **Miss penalty** | ✅ **Signed off (June 2026): keep the −5.** |
| Timed vs. untimed rounds ([gameplay.md](../specs/gameplay.md#round-state-machine)) | **Round timing** | ✅ **Signed off (June 2026): untimed** — a clock only fits a challenge format (Speed Run). |
| Streak definition — which tiers count ([gameplay.md](../specs/gameplay.md#streak--multiplier)) | **Streak rule** | ✅ **Signed off (June 2026): CLOSE counts** (any non-MISS keeps a streak). |

**All five feel questions are now signed off** and locked into the specs (the toggles
remain so the alternatives can still be re-felt; the defaults are the locked choices).
The same playtest also
flagged a juice bug: the result **SFX were liked but inaudible over the pink-noise
bed** — the harness now **ducks the bed during result SFX** and runs the SFX hotter, and
the shipping requirement is recorded in [ux.md → Feedback & juice](../specs/ux.md#feedback--juice).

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
| [`freqhunter-ux.html`](freqhunter-ux.html) | The in-round loop — hide / listen / guess / score — with the five (now signed-off) feel questions exposed as live toggles (⚙ OPEN QUESTIONS); defaults are the locked choices. Moved here from `prototype/`. |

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
