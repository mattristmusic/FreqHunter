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

## Filter-type expansion (paid modes) — post-v1

> 🏁 **Post-v1, not core scope.** v1 ships the single peaking-**boost** band above. The
> paid [game-mode ladder](gameplay.md#game-modes-the-filter-type-ladder) (the
> [monetization revenue spine](monetization.md#the-model-in-detail-locked)) needs additional
> filter types in the DSP core. They're recorded here so the core stays ready; none of this
> changes the free v1 build.

Each paid mode hides a different filter. All are standard biquads except the COMBO chain:

| Mode | Filter the DSP core must add | Notes |
| --- | --- | --- |
| **CUT** | Peaking bell with **negative** gain | Same `makePeakFilter` topology as BOOST, gain inverted — cheapest addition. |
| **LOW / HIGH SHELF** | Low-shelf, high-shelf biquads | RBJ shelf coefficients; the "target" is the **corner** frequency, and **slope/shelf-gain** becomes the level knob. |
| **HIGH-PASS / LOW-PASS** | HPF / LPF biquads | The "target" is the **cutoff**; **filter order / Q** becomes the level knob. |
| **COMBO (final boss)** | **Multi-band chain** (several of the above stacked) | Not single-band. Needs a small ordered chain and per-band coefficient management; the heaviest DSP lift. |

- **Reuse, don't fork.** These extend the existing single-band biquad path (RBJ cookbook +
  smoothing + the 0 dB limiter) rather than a new DSP architecture. Detection/scoring stays
  **source-agnostic** and (for single-point modes) reuses the octave-distance model; only the
  coefficient formulas and the level→param mapping differ per mode.
- **Real-time safety still non-negotiable** ([below](#real-time-safety-non-negotiable)) —
  the multi-band COMBO chain must allocate its band array **once** (not per round) and rebuild
  coefficients without locks/allocations on the audio thread, same as the v1 band.
- `TODO:` per-mode coefficient formulas, the per-mode level→param curves
  ([level mapping](#level--q-gain-mapping)), and the COMBO chain length / band-count
  progression. The COMBO **scoring** model is an open gameplay question
  ([gameplay → COMBO](gameplay.md#game-modes-the-filter-type-ladder)).

## Target-frequency RNG

- Picks one random frequency per round as the hidden target.
- Should be drawn on a **logarithmic / octave-uniform** distribution so targets are
  pitch-fair (consistent with octave-based scoring), not linearly biased toward highs.
- Bounded to a sensible audible range.

`TODO:` define the frequency range (e.g. ~20 Hz–20 kHz, or a tighter musical range),
the exact distribution, and whether near-duplicate consecutive targets are rejected.

> **Prototype baseline (as built):** the prototype draws **content-blind** over
> 20 Hz–20 kHz: a uniform random is **squared** (`rand²`) before mapping onto the log
> axis — biasing targets toward **low** frequencies — and any draw landing in
> **20–50 Hz is rejected 50 % of the time**. No consecutive-target de-duplication. Two
> things to reconcile with the goals above: (1) the squared bias **deviates from the
> octave-uniform ideal** (it favors lows instead of staying pitch-fair) — decide whether
> to keep it; (2) being content-blind, it already satisfies the seed-determinism /
> anti-cheat constraint below (it never inspects the signal) and is a concrete instance
> of **Approach A**, not the content-aware strategies.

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

| Parameter | Level 1 | Level 20 |
| --- | --- | --- |
| Q factor | 0.5 (wide) | 5.0 (narrow) |
| Boost gain | 18 dB | 0.5 dB |

- **Interpolate per-level** (linear or eased), **not stepped**, so the ramp feels smooth.
- Easing curve is worth A/B-testing during the workshop.

`TODO:` lock the interpolation function(s). Candidate: linear in level index for a
first pass; revisit with eased curves (e.g. ease-in on gain so early levels stay
forgiving). Document the exact formula once chosen.

> **Prototype baseline (as built):** the prototype interpolates **linearly in level
> index** for both knobs — `Q = 0.5 + (L−1)/19 × (5.0 − 0.5)` and
> `gain = 18 + (L−1)/19 × (0.5 − 18)` dB — i.e. the "linear first pass" candidate above.
> No easing yet.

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

- ❓ Interpolation easing for Q/gain (linear vs. eased) — A/B-test.
- ❓ Target frequency range and distribution bounds.
- ❓ Transport-stopped behavior on the host-insert carrier (pause vs. frozen spectrum).

## Related

- [Overview](../overview.md) · [App spec](app.md) · [UX spec](ux.md)
