# docs/playtests/ — interactive HTML playtest harnesses

> **Status: decision-driving probes, not the shipping app.** These are throwaway,
> browser-only prototypes built to *playtest the spec's OPEN questions* — the "feel"
> calls that no amount of written spec can settle. They run on Web Audio + canvas in any
> browser, with **no build step**: open the `.html` file directly.
>
> They are **feel-probes, not the shipping build.** They *are* now close kin to the target
> stack, though: the shipping UI is **JUCE + an embedded WebView** running the same
> HTML/Canvas/JS as the [free browser build](../specs/web.md) (see
> [`../specs/app.md`](../specs/app.md) and the plugin tree [`../../app/`](../../app/)) — so
> unlike before, these harnesses share the web platform with the real UI. Still, treat each
> one the way the repo treats the JUCE plugin tree — an experiment to prove a decision, not
> the hardened, shippable game.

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

### Second playtest pass (June 2026) — three refinements now in the harness

A follow-up round of playtesting drove three further changes, all **folded into the specs and
playing in the harness**:

| Finding | What changed | Spec home |
| --- | --- | --- |
| Misses needed **more punishment** | A **Street-Fighter-style health bar**: distance-scaled damage (CLOSE chips, MISS hits hard, PERFECT/GOOD safe), **refill on level-up only**, **GAME OVER** at zero that **keeps level/XP** but resets the run. Layered on top of scoring — XP/tier math unchanged. | [gameplay.md → Health & survival](../specs/gameplay.md#health--survival-lives) |
| The **NEXT ROUND** button broke the rhythm | **Auto-advance** after a short reveal dwell (click to skip the dwell); no button between rounds. | [ux.md → Reveal & auto-advance](../specs/ux.md#reveal--auto-advance-defined) |
| Sub-bass below the guess range was distracting | A **range-gate high-pass** rolls off the carrier below the lowest guessable target (audio + trace), with the out-of-range scope region shaded. | [dsp.md → Sub-frequency roll-off](../specs/dsp.md#sub-frequency-roll-off--out-of-guess-range) |

Unlike the first five, these weren't isolated A/B toggles — they were **refinements the
playtest *asked for*** and the harness now simply plays. Their numbers (health pool/damage,
dwell length, roll-off corner/slope) are **provisional baselines to confirm**, flagged in each
spec's open-questions. The same pass also reframed the **business model** (web-free →
plugin-paid, email-gated board) — a business call, not a feel test, so it lives in
[monetization.md](../specs/monetization.md), not here.

> The **UI stack** choice (JUCE + an embedded WebView running the same HTML/Canvas/JS
> front-end as the free browser build) was an architecture call, not a feel question —
> nothing to playtest, so it was never here. (Locked June 2026 — see the
> [app spec](../specs/app.md).)

The rest of the harness has always followed the **LOCKED** decisions: octave-distance
scoring and tiers, the pink-noise bed, and the fixed 20-level Q/gain curve
(`levelQ` / `levelGain` / `xpToAdvance` mirror the [gameplay](../specs/gameplay.md) and
[dsp](../specs/dsp.md) specs). The harness reads the locked curve so a playtest doubles
as a sanity check on it before it's frozen into C++.

## Contents

> **The in-round loop rig graduated.** `freqhunter-ux.html` — the hide / listen / guess /
> score harness that settled the feel questions — was **promoted into the shipping free
> browser build** in [`web/`](../../web/), embedded by [`site/index.html`](../../site/index.html)
> via `<iframe>` (June 2026 web consolidation): it's now the landing page's playable centerpiece, so the throwaway copy
> here was retired rather than left to diverge. The standalone harness lives in git history
> if a feel question is ever reopened; to probe a *new* one, branch a fresh rig from
> `web/` per the conventions below. This directory remains the **record of the
> playtest decisions** (the tables above).
>
> **Canonical home:** the locked loop is the shared browser+plugin front-end in
> [`web/`](../../web/) (the JUCE WebView UI **and** the free browser build, one codebase);
> [`site/index.html`](../../site/index.html) **embeds `web/`** via `<iframe>`, so the landing
> page and the plugin run the exact same game. To probe a *new* feel question, branch a rig
> from `web/`.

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
