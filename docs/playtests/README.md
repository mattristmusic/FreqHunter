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

| Question (spec) | Harness toggle (removed after sign-off) | Status |
| --- | --- | --- |
| Guess input: one-click vs. click→COMMIT ([ux.md](../specs/ux.md)) | **Guess input** | ✅ **Signed off (June 2026): one-click wins.** |
| Reveal feedback verbosity ([ux.md](../specs/ux.md)) | **Reveal feedback** (exact / vague / hidden) | ✅ **Signed off (June 2026): vague** for the casual core loop; **hidden target** recorded as the competitive-format idea. |
| Keep the −5 MISS penalty? ([overview.md](../overview.md)) | **Miss penalty** | ✅ **Signed off (June 2026): keep the −5.** |
| Timed vs. untimed rounds ([gameplay.md](../specs/gameplay.md#round-state-machine)) | **Round timing** | ✅ **Signed off (June 2026): untimed** — a clock only fits a challenge format (Speed Run). |
| Streak definition — which tiers count ([gameplay.md](../specs/gameplay.md#streak--multiplier)) | **Streak rule** | ✅ **Signed off (June 2026): CLOSE counts** (any non-MISS keeps a streak). |

**All five feel questions are now signed off** and locked into the specs, and the
⚙ OPEN QUESTIONS toggle panel has been **removed from the harness** — it now plays the
locked rules only (one-click commit, vague reveal, −5 miss penalty, untimed rounds,
CLOSE keeps a streak). The losing variants live in git history if a decision is ever
reopened. The same playtest also
flagged a juice bug: the result **SFX were liked but inaudible over the pink-noise
bed** — the harness now **ducks the bed during result SFX** and runs the SFX hotter, and
the shipping requirement is recorded in [ux.md → Feedback & juice](../specs/ux.md#feedback--juice).

> The **Reflex licensing** question was a business/legal call, not a feel question —
> nothing to playtest, so it was never here. (Since ✅ resolved directly with the Reflex
> team, June 2026 — see the [app spec](../specs/app.md).)

The rest of the harness has always followed the **LOCKED** decisions: octave-distance
scoring and tiers, the pink-noise bed, and the fixed 20-level Q/gain curve
(`levelQ` / `levelGain` / `xpToAdvance` mirror the [gameplay](../specs/gameplay.md) and
[dsp](../specs/dsp.md) specs). The harness reads the locked curve so a playtest doubles
as a sanity check on it before it's frozen into C++.

## Contents

| Path | What it is |
| --- | --- |
| [`freqhunter-ux.html`](freqhunter-ux.html) | The in-round loop — hide / listen / guess / score — playing the **locked rules** (the five feel questions it existed to playtest were signed off June 2026; the toggle panel was removed after sign-off). Moved here from `prototype/`. |

## The iteration loop

The whole point is to **close the loop from playing → a design call** — which is how the
June 2026 sign-off happened:

1. **Play.** Open the harness, press START, play a handful of rounds each way on the
   question being probed. Ask the guiding question from
   [`../design-principles.md`](../design-principles.md): *did it make you want one more round?*
2. **Decide — separately.** What you feel *informs* an OPEN question; it does **not**
   resolve it here. Turning a finding into a 🔒 LOCKED decision still happens in the
   specs, with sign-off. Don't let a playtest silently rewrite a spec.

When a new OPEN question needs a feel test, add a toggle (or a new rig) for it, settle
it, then **strip the toggle once it's locked** — the harness should always play the
current locked ruleset.

## Conventions

- **One self-contained `.html` per harness.** Inline CSS/JS, no build, no dependencies
  beyond Google Fonts — same pattern as the pitch deck. Add a new file (e.g.
  `input-model.html`) only if a question needs an isolated rig; otherwise extend the loop.
- **Keep the LOCKED curve honest.** If you change `levelQ` / `levelGain` / `xpToAdvance`
  or the tier boundaries, you're diverging from the spec — flag it, don't quietly fork.
- **These are scratch, not canon.** The Markdown specs remain the source of truth.
