# DSP Spec — DSP Core

The **DSP Core** is the real-time audio engine: the peaking EQ filter, the
target-frequency RNG, and the level→(Q, gain) difficulty mapping. It is **decoupled
from the UI** and portable between the JUCE shell and a future pure-Reflex build.

> Status: spec stage. A first cut of the DSP exists in the [JUCE prototype](../../prototype/)
> (`GamifiedEQAudioProcessor`: a `dsp::ProcessorChain<peaking IIR filter, Limiter>` plus a
> log-biased target RNG), but no extracted, UI-decoupled DSP Core does yet. This document
> specifies intended behavior; `TODO:` marks details still to be decided.

## Responsibilities

- **Peaking EQ filter** — boosts a single target frequency by the level's gain at the
  level's Q. This is the signal coloration the player hunts.
- **Target-frequency RNG** — picks the secret frequency each round.
- **Level → (Q, gain) mapping** — turns the current level (1–20) into filter parameters.
- **Source mixing** — routes either the host insert signal or the internal pink-noise
  generator through the same filter path.
- **Spectrum data** — produces analysis frames for the UI scope (off the audio thread).

The game's detection/scoring logic is **source-agnostic**: both audio paths hit one
filter, so it doesn't matter where the audio came from.

## Peaking EQ filter

- A standard **peaking / bell filter** (biquad). One band.
- Center frequency = the round's secret target.
- Gain and Q come from the level mapping (below).
- Parameter changes should be **smoothed** to avoid zipper noise / clicks, especially
  on round transitions and source switches.

`TODO:` specify filter topology and coefficient formulas (e.g. RBJ cookbook biquad),
sample-rate handling, and stereo/mono channel strategy.

`TODO:` click-free source switching — define the smoothing algorithm (linear fade, equal-power crossfade, ramped gain?) and time constant (e.g. 10 ms) to switch between host signal and pink noise with no audible click or pop.

> **Prototype baseline (as built):** the JUCE prototype builds the band with
> `juce::dsp::IIR::Coefficients::makePeakFilter` (RBJ-cookbook biquad) wrapped in a
> `ProcessorDuplicator`, followed by a **`juce::dsp::Limiter` at a 0 dB threshold** to
> catch clipping from the large low-level boosts (up to +18 dB at level 1). One stereo
> band; coefficients are rebuilt on every target/level change. Parameter changes are
> **not yet smoothed** — round and source transitions can click.

## Target-frequency RNG

- Picks one random frequency per round as the hidden target.
- **v1 default: octave-uniform** (log-uniform) so targets are **pitch-fair**
  (consistent with octave-based scoring), not linearly biased toward highs. The
  prototype's `rand²` low-bias is **dropped** (see baseline note below).
- **Bounded to a tighter, less-extreme musical range** — the deep sub-bass and
  extreme "air" extremes are removed (they feel unfair to hunt) rather than drawing the
  full 20 Hz–20 kHz. Generous soft bounds (e.g. ~30 Hz–18 kHz) with the exact taper a
  **playtest** decision; see the weighting note below.
- **Consecutive-target de-duplication 🔒 LOCKED:** reject a redraw landing within
  **1/3 octave** of the previous round's target, so back-to-back rounds never feel like
  a repeat.

### Perceptual weighting — playtest decision (content-blind, ranked-safe)

> **Key clarification:** a **fixed perceptual weighting curve** (critical-band spacing,
> equal-loudness taper, K-weighting, …) is **content-blind** — it never inspects the
> signal — so it stays **seed-deterministic and ranked-safe**. This is a smarter
> **Approach A**, *not* one of the content-aware strategies (B/C/D/E below), which weight
> by the *signal's own energy* and therefore break server-side recompute. The choice of
> whether (and which) fixed curve to layer on top of the octave-uniform base is left to
> **playtesting** — candidates, with their effect on the draw:

| Basis | Effect on the distribution | Extremes |
| --- | --- | --- |
| **Octave-uniform** (v1 default) | Equal probability per octave; pitch-fair. | Sub-bass & air equally likely (mitigated by the tighter bounds). |
| **Critical-band uniform** (Bark / ERB) | Equal probability per *cochlear* band; below ~500 Hz bands are ~constant-width, so this thins the **deep lows** and concentrates targets in the mid/upper-mid where pitch discrimination is sharpest. | Thins deep lows; mildly favors HF. |
| **Equal-loudness / A-weighting taper** | Rolls off **both** sub-bass **and** extreme top. | Most directly "less extreme." |
| **K-weighting** (BS.1770) | High-pass ~38 Hz **+ a +4 dB HF shelf** → kills sub-bass but **lifts the air band**, pushing targets *up*. | ⚠️ Fights the "less extreme" goal — favors the top end. |

`TODO:` (playtest) pick whether to keep plain octave-uniform or layer a fixed perceptual
curve, and lock the exact range bounds / taper shape from playtest feedback.

> **Prototype baseline (as built — diverges from the above, fix on migration):** the
> prototype draws **content-blind** over 20 Hz–20 kHz: a uniform random is **squared**
> (`rand²`) before mapping onto the log axis — biasing targets toward **low**
> frequencies — and any draw landing in **20–50 Hz is rejected 50 % of the time**. No
> consecutive-target de-duplication. The v1 spec **drops** both hacks: the `rand²`
> low-bias gives way to the octave-uniform base, and the 20–50 Hz coin-flip gives way to
> a clean tighter lower bound. Being content-blind, the prototype already satisfies the
> seed-determinism / anti-cheat constraint below (it never inspects the signal) — a
> concrete instance of **Approach A**, not the content-aware strategies.

### Selection strategy — design space (Experimental)

> **Status: Experimental / unsettled.** None of the below is locked. Two framing
> facts constrain the whole problem:
> 1. **Scoring stays octave/log₂** (locked, pitch-fair) — this section is only about
>    how the *target frequency* is **drawn**, not how a guess is scored.
> 2. It mainly matters for the **player's insert signal**. The locked **pink-noise**
>    bed has equal energy per octave, so on a log axis it's already flat and
>    **log-uniform random is effectively ideal there.** Any content-aware scheme is
>    really "what to do when the carrier is real program material," and the selector
>    is arguably **source-dependent** (pink noise → straight log-uniform).

Candidate approaches, naïve → principled:

| # | Approach | What it does | Trade-off / failure mode | Status |
| --- | --- | --- | --- | --- |
| **A** | **Log-uniform random** | Pitch-fair, content-blind. Current spec default. | Can land on a dead spot of the insert signal → the "boost" is inaudible and the round feels unfair. | Planned (v1 default) |
| **B** | **Raw FFT energy-weighted** | `P(f) ∝ spectral energy`. | **Bass-biased** — most program material rolls off ~−3 to −6 dB/oct, so this over-picks lows and starves the highs, under-training the region pros most need. | Experimental |
| **C** | **Perceptual-band weighted** | Bin energy into critical/perceptual bands (Mel / Bark / ERB), weight pick probability per band. | Better balance, but raw **Mel spacing** compresses the low end relative to octaves; pure weighting still drifts toward wherever the energy sits. | Experimental |
| **D** | **Content-gated perceptual sampling** (hybrid) | Sample ~log-uniform, but **mask out bands below an audibility/content floor**, then pick among survivors. | Likely sweet spot: keeps even spectral coverage (good trainer) while refusing dead spots; degrades gracefully to plain log-uniform on pink noise. Cost = computing the per-band floor. | Experimental |
| **E** | **Masking-threshold-aware** | Psychoacoustic masking model; only pick targets that would be audible above the masker. | Most principled, heaviest — real-time or precompute cost. | Future Research |

**Two open sub-decisions** (recorded, not resolved):

- **Perceptual scale — Mel vs Bark/ERB.** If the rationale is *detectability/masking*,
  the principled choice is a **critical-band** model (**Bark**, or **ERB** /
  Glasberg–Moore) — those model cochlear filtering. **Mel** is a *pitch-perception*
  scale, i.e. the right tool when the goal is musical-pitch fairness — which octave
  scoring already provides. So "Mel critical-band weighting" mixes two rationales;
  decide whether the axis is for *perceptual spacing* (Mel) or *detectability* (Bark/ERB).
- **Weighting vs gating.** Pure weighting (C) biases toward high-energy regions;
  **gating** (D) — zero out sub-floor bands, then sample log-uniform among the rest —
  preserves even coverage and only fixes A's dead-spot bug.

`TODO:` choose a selection strategy (and whether it's source-dependent); if perceptual,
fix the scale (Mel / Bark / ERB) and the weight-vs-gate decision; define the audibility
floor. `TODO:` define the frequency range, distribution bounds, and consecutive-target
de-duplication regardless of strategy.

#### ⚠️ Cross-spec conflict — content-aware selection vs. server-side anti-cheat

> **Constraint (hard):** **target selection for ranked/leaderboard play must be
> seed-deterministic** — the target frequency must be reproducible from the round seed
> alone, with no other inputs.

The leaderboard anti-cheat design (see
[server & database spec → anti-cheat](server-database.md#anti-cheat-)) commits to
**recomputing each score server-side** from the submitted `(seed + guesses)`. That only
works if a round is **fully reproducible from the seed**. The content-aware strategies
above (**B / C / D / E**) make the target depend on the **spectral content of the
player's insert signal** — material the server never sees. So those strategies are
**incompatible with server-verified ranked play**: the server can't reproduce a target
it has no spectrum for.

This does **not** block the experimental strategies for **casual / offline / free-play**
— it only constrains **ranked** runs. The locked **pink-noise** bed is already
content-independent and reproducible from a seed, so it satisfies the constraint by
construction.

> ❓ **OPEN — how ranked runs satisfy seed-determinism** (needs a human decision; do not
> resolve here):
> - **(a) Ranked = pink-noise only.** Ranked/leaderboard rounds force the pink-noise
>   carrier, so log-uniform-on-a-flat-bed is fully seed-deterministic and any
>   content-aware scheme is moot for ranked. Casual play may still use the insert signal.
> - **(b) Ranked uses a fixed, server-known carrier.** Ranked rounds run against a
>   fixed reference signal the server also holds, so a content-aware selector is
>   reproducible server-side. Heavier (ship/sync a reference asset; pick the strategy).
>
> Either way, **content-aware selection over the player's arbitrary insert signal cannot
> be used for ranked** without breaking recompute. Decision belongs with the same call
> that picks the selection strategy above.

## Level → (Q, gain) mapping

> **Canonical source for the Q/gain endpoints.** These two numbers are maintained
> here; other docs (overview, gameplay) link back rather than restating them. The
> XP-to-advance curve is owned by the [gameplay spec](gameplay.md#xp-economy--level-progression).

Difficulty cranks two knobs across 20 levels:

| Parameter | Level 1 (easiest) | Level 20 (hardest) |
| --- | --- | --- |
| Q factor | 5.0 (narrow) | 0.5 (wide) |
| Boost gain | 18 dB | 0.5 dB |

**Why Q *widens* with difficulty (inverted from the prototype).** Both knobs must push
difficulty the **same** direction, and they don't if Q narrows as you climb:

- **Narrow, high-Q boost** → a concentrated resonant *tone* with a clear pitch the ear
  latches onto → **easy to localize** the center.
- **Wide, low-Q boost** → a broad, featureless tonal *tilt* with no pitch center →
  **hard to localize** even when audible.
- **Gain** is the *detection* axis: loud (18 dB) is obvious, quiet (0.5 dB) is subtle.

So **L1 = narrow + loud** (an obvious ringing tone, easiest) and **L20 = wide + quiet**
(a subtle broad tilt, hardest). Both knobs now agree. This **reverses the prototype's**
Q direction (and the old "narrower = harder" rationale, which conflated detection with
localization). Difficulty is **stimulus-only** — the scoring tiers stay **fixed** across
all levels (owned by [gameplay.md](gameplay.md#scoring)); we do *not* also tighten the
accuracy window per level, to avoid double-penalizing.

- **Interpolate per-level** (linear baseline), **not stepped**, so the ramp feels smooth.

`TODO:` (A/B during the workshop) — (1) revisit eased curves (e.g. ease-in on gain so
early levels stay forgiving); (2) **rebalance the endpoints** so the hardest level is
*hard-but-doable* — a Q 0.5 / 0.5 dB boost may be effectively inaudible, and an 18 dB
Q 5.0 boost may ring harshly (consider capping the narrow end ~3–4). Document the exact
formula once tuned.

> **Prototype baseline (as built — diverges, fix on migration):** the prototype
> interpolates **linearly in level index** but in the **opposite Q direction** —
> `Q = 0.5 + (L−1)/19 × (5.0 − 0.5)` (narrow at L20) and
> `gain = 18 + (L−1)/19 × (0.5 − 18)` dB. The gain ramp matches the spec; the **Q ramp
> is reversed** and must be flipped to `Q = 5.0 + (L−1)/19 × (0.5 − 5.0)` to match the
> table above. No easing yet.

## Audio source 🔒 LOCKED

The plugin is an insert, so the **player's own signal is the primary carrier**. An
internal **pink-noise generator** is a selectable source.

- **Replace mode:** when the noise source is active, it **replaces** the host signal
  entirely (host signal muted while active) — a clean, repeatable training bed.
- **Why pink:** flat energy per octave matches octave-based scoring; a boost reads
  ~equally at 200 Hz or 8 kHz. Repeatable, with no dependence on program material.
- **Own trim:** the noise source has its own level trim so monitoring stays sane.
- **Click-free:** start/stop and source switching must be click-free (smoothed).
- **Source-select vs. A/B bypass are orthogonal:** *source select* chooses the carrier
  (host insert **or** pink noise, replace-style); the UX *Bypass (A/B)* control then
  toggles the EQ boost on/off for **whichever source is active** (colored vs. clean). In
  pink-noise mode, bypass A/Bs unfiltered vs. boosted pink noise — it never unmutes the
  host. See [UX spec → controls](ux.md#controls).
- White noise is a possible later "easy mode" (brighter = high-freq targets easier).

## Spectrum analysis → UI

- The scope needs a **log-frequency spectrum** trace.
- Analysis (FFT, etc.) runs **off the audio thread** — push results to the UI via a
  property/buffer the GLX scope reads on redraw. See [App spec](app.md) for the
  Reflex data plumbing.

`TODO:` specify FFT size, window, smoothing/averaging, and the audio→UI hand-off
mechanism (lock-free ring buffer or double-buffered snapshot).

## Real-time safety (non-negotiable)

The DSP Core runs on the audio thread. On that thread:

- **No allocations**, no locks, no logging, no blocking calls, no file/network I/O.
- Pre-allocate all buffers; size them on `prepareToPlay`-equivalent.
- Move spectrum analysis and any I/O to **async workers** off the audio thread.
- Keep the core **UI-decoupled** so it stays portable between JUCE and Reflex.

## Audio I/O edge cases

`TODO:` define behavior for:
- **Mono vs. stereo** — support both, or stereo only? If mono, do we upmix or process one channel?
- **Sample rate changes** — how does the filter respond if the host changes sample rate mid-session? Recalculate coefficients on the fly?
- **Buffer size changes** — how does spectrum analysis adapt if the host changes buffer size? Pre-allocate for max size?
- **Plugin suspend/resume** — state of the filter and audio buffers on suspend; do we retain or reset?

## Transport & signal presence

The game runs on the audio thread processing the carrier, but the relationship between the
**DAW transport** (playing / stopped) and the **playable loop** is its own contract — and
the most basic "can I play right now?" question. It differs by source:

- **Host-insert carrier:** the player only hears the boost when **audio is flowing**. With
  the transport stopped (or a silent passage), there's nothing to hunt. `TODO:` define the
  behavior — does GUESS/commit stay enabled on a frozen last-spectrum, or does the round
  pause until signal returns? What does the scope show on silence (flat line / "no signal"
  hint)?
- **Pink-noise carrier:** the internal generator should run **independently of transport**,
  so the player can practice with playback stopped (the clean training bed doesn't need the
  DAW rolling). `TODO:` confirm the generator is driven by the audio callback regardless of
  transport state, and define what happens if a host stops calling `processBlock` entirely
  when stopped (some hosts do) — fall back to a UI-thread tick, or accept "needs transport"?
- **Signal-presence detection:** `TODO:` decide whether to gate the loop on an input-level
  floor (avoid "scoring" against dead air on the insert path) and how that interacts with
  the [content-aware target selection](#selection-strategy--design-space-experimental)
  dead-spot problem.

This is distinct from the per-callback I/O edge cases below (sample rate, buffer size,
suspend) — it's about *whether there's anything to play*, not how a block is processed.

## Open questions

- ❓ Interpolation easing for Q/gain (linear baseline vs. eased) — A/B-test.
- ❓ Q/gain endpoint rebalance so the hardest level stays hard-but-doable — A/B-test.
- ❓ Perceptual weighting curve for the target draw (plain octave-uniform vs. a fixed
  content-blind curve) and the exact tighter range bounds — **playtest**.
- ❓ Transport-stopped behavior on the host-insert carrier (pause vs. frozen spectrum).

## Related

- [Overview](../overview.md) · [App spec](app.md) · [UX spec](ux.md)
