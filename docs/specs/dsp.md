# DSP Spec — DSP Core

The **DSP Core** is the real-time audio engine: the peaking EQ filter, the
target-frequency RNG, and the level→(Q, gain) difficulty mapping. It is **decoupled
from the UI** and portable between the JUCE shell and a future pure-web/WASM build (the
same logic the free [browser build](web.md) runs in JavaScript).

> Status: spec stage. A first cut of the DSP exists in the [JUCE plugin tree](../../app/)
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

**Topology 🔒 LOCKED:** a single **RBJ-cookbook peaking/bell biquad** (Direct Form I or
TDF-II), exactly the prototype's `juce::dsp::IIR::Coefficients::makePeakFilter`. Cheap,
well-understood, and already proven in the prototype.

- **Coefficients** are recomputed from `(sampleRate, targetHz, Q, gainDb)` whenever the
  target, level, or sample rate changes (off the audio thread or on a control-rate tick;
  the *apply* is smoothed — see [Smoothing & transitions](#smoothing--transitions)).
- **Sample rate:** recompute coefficients on every `prepareToPlay`/spec change so the
  band stays at the right Hz across rate changes. Target frequencies are stored in **Hz**
  (rate-independent); coefficients are the only rate-dependent state.
- **Channels — dual-mono:** the band is a *symmetric* EQ, so both channels share one set
  of coefficients applied independently (the prototype's `ProcessorDuplicator`). No
  mid/side processing. Mono in → one channel; stereo in → both. See
  [Audio I/O edge cases](#audio-io-edge-cases).

> **Clipping is handled by gain staging, not a limiter.** See
> [Input gain staging & headroom](#input-gain-staging--headroom) — a brick-wall limiter
> after the boost would squash the boosted peak, i.e. **attenuate the very cue the player
> is hunting**, corrupting the training signal. The prototype's always-on limiter is
> demoted to a rarely-hit safety net.

> **Prototype baseline (as built):** the JUCE prototype builds the band with
> `makePeakFilter` (RBJ biquad) wrapped in a `ProcessorDuplicator`, followed by a
> **`juce::dsp::Limiter` at a 0 dB threshold** as the *primary* clip catch for the large
> low-level boosts (up to +18 dB at level 1). One band; coefficients are rebuilt
> on every target/level change. Of the two migration fixes flagged here: (1) parameter
> smoothing is **done in the current build** (smoothed coefficients + a wet-mix
> bypass ramp, lock-free UI→audio hand-off); (2) the always-on limiter still needs
> demoting behind input gain staging + a safety-net role.

## Sub-frequency roll-off — out-of-guess-range

> 🔄 **Added — playtest refinement (June 2026, second pass).** Playtesters found energy
> **below the guessable range** distracting and unfair: the scope showed (and the bed
> rumbled with) deep sub-bass content the player can never be asked to hunt — visual and
> sonic noise with no gameplay payload. The fix is a **range-gate high-pass** that rolls off
> everything **below the low edge of the target/guess range**.

- **A fixed high-pass** sits on the **carrier** (both sources — pink noise *and* the host
  insert), **upstream of the analyser tap and the peaking band**, so the rolled-off sub
  region is gone from **both** the audible signal and the displayed spectrum trace. It is a
  *display/range* filter, not part of the hunted coloration — it never moves and is never the
  target.
- **Corner = the low edge of the target range.** The roll-off corner is pinned to the
  **bottom of the [target draw range](#target-frequency-rng)** (the locked lower bound,
  **60 Hz**), so there is **no audible or visible content below the
  lowest frequency a target can occupy** — what you can see/hear maps to what you can be
  asked to guess. The guessable scope axis should be clamped/shaded to the same low edge
  (UX detail — see [ux.md → guess visualization](ux.md#guess-visualization-defined--as-built)).
- **Slope (baseline):** a gentle **2nd-order (12 dB/oct)** high-pass is enough to tame the
  rumble without a hard cliff at the edge; steepen only if playtest wants a cleaner floor.
  Standard RBJ high-pass biquad — cheap, same cookbook family as the peaking band.
- **Top end (optional, parallel):** the playtest finding was specifically about **sub** lows,
  but the same logic applies to the extreme top above the target range's upper bound (14 kHz);
  a matching gentle **low-pass** there is an optional symmetric tidy-up, not required by this
  finding. Decide by ear alongside the [target-range bounds](#perceptual-weighting--playtest-decision-content-blind-ranked-safe).

> **Interaction with the draw bounds.** This roll-off and the target RNG's **tighter bounds**
> are two halves of one idea — the RNG already refuses to *plant* a target in the extreme
> sub/air; this gate also refuses to *show or sound* the carrier there. Keep the two corners
> in sync: the high-pass corner tracks whatever the (playtest-tunable) lower draw bound lands
> at. Pink noise has equal energy per octave so the gate visibly tilts its low end down; on a
> host insert it removes sub rumble the player was never hunting.

> **Real-time safety:** one more fixed biquad on the carrier path — coefficients computed on
> `prepareToPlay`/rate change (the corner is constant, so no per-round rebuild), applied
> allocation-free like the rest of the chain ([real-time safety](#real-time-safety-non-negotiable)).

## Filter-type expansion (paid modes) — post-v1

> 🏁 **Post-v1, not core scope.** v1 ships the single peaking-**boost** band above. The
> paid [game-mode ladder](gameplay.md#game-modes-the-filter-type-ladder) (the
> [monetization revenue spine](monetization.md#the-model-in-detail-revised)) needs additional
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
- **v1 default: octave-uniform** (log-uniform) so targets are **pitch-fair**
  (consistent with octave-based scoring), not linearly biased toward highs. The
  prototype's `rand²` low-bias is **dropped** (see baseline note below).
- **Bounded to a tighter, less-extreme musical range** — the deep sub-bass and
  extreme "air" extremes are removed (they feel unfair to hunt) rather than drawing the
  full 20 Hz–20 kHz. Bounds are **60 Hz–14 kHz** (🔒 locked to the shipped browser build,
  June 2026); whether to layer a fixed perceptual taper on top of the octave-uniform base is
  still a **playtest** decision — see the weighting note below.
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

> **Prototype baseline:** an earlier prototype drew **content-blind** over
> 20 Hz–20 kHz with a `rand²` **low-frequency bias** and a 50 % rejection of 20–50 Hz
> draws, and no consecutive-target de-duplication. **The current build implements
> the locked draw above** — octave-uniform over 60 Hz–14 kHz with the 1/3-octave de-dup —
> dropping both old hacks. Being content-blind, the draw satisfies the
> seed-determinism / anti-cheat constraint below (it never inspects the signal) — a
> concrete instance of **Approach A**, not the content-aware strategies. The draw is now
> in its **seeded pure-function form** (`SeededTargetSequence` / `targetForRound(seed,
> roundIndex, bounds)` in the prototype's `GameLogic.h`): deterministic from `(seed,
> roundIndex)` with no system RNG on the draw path, so a ranked run reproduces from its
> seed — the [control-contract](app.md#game--dsp-control-contract) form that ranked
> recompute requires. This is the frozen **rngVersion-1** algorithm: the
> [server recompute](server-database.md#anti-cheat-) carries a TypeScript port of it,
> pinned bit-for-bit against shared fixtures generated from the C++
> (`server/test/fixtures/rng-v1.json`) — any draw change is an rngVersion bump.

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

`TODO:` *(this Experimental section only — the **v1 default is settled above**: octave-uniform
base, content-blind, with the optional fixed perceptual curve a playtest item.)* If a
**content-aware** strategy (B–E) is ever pursued for casual/offline play: choose it (and
whether it's source-dependent); if perceptual, fix the scale (Mel / Bark / ERB) and the
weight-vs-gate decision, and define the audibility floor. *(Frequency range, bounds, and
1/3-octave de-dup are already locked above and apply regardless of strategy.)*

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

> 🔒 **RESOLVED for v1 — ranked = pink-noise only** (decided 2026-06, with sign-off).
> v1 ranked/leaderboard rounds **force the pink-noise carrier**, so
> log-uniform-on-a-flat-bed is fully seed-deterministic and any content-aware scheme is
> moot for ranked. Casual play keeps the insert signal.
>
> 📌 **Pinned (future, not rejected):** competitive play over **hosted/licensed audio** —
> fixed, server-known *music* carriers (licensed program material the server also holds),
> which would keep server recompute working and could even enable a content-aware
> selector for those rounds. Deliberately parked, not designed: it brings music-licensing
> cost/rights and asset ship/sync weight, so revisit when the competitive layer matures.
>
> Consequence either way: **content-aware selection over the player's arbitrary insert
> signal can never reach ranked** without breaking recompute. Mirrored in
> [server & database → anti-cheat](server-database.md#-cross-spec-conflict--recompute-requires-a-seed-reproducible-round).

## Level → (Q, gain) mapping

> **Canonical source for the Q/gain endpoints.** These two numbers are maintained
> here; other docs (overview, gameplay) link back rather than restating them. The
> XP-to-advance curve is owned by the [gameplay spec](gameplay.md#xp-economy--level-progression).

Difficulty cranks two knobs across 20 levels:

| Parameter | Level 1 (easiest) | Level 20 (hardest) |
| --- | --- | --- |
| Q factor | 0.5 (wide) | 5.0 (narrow) |
| Boost gain | 18 dB | 0.5 dB |

**Q direction 🔒 LOCKED (owner decision, June 2026) — ascending, as the prototype built
it.** **L1 = wide + loud** (Q 0.5, +18 dB): a broad, obvious tonal lift — easy to detect
and forgiving to pin down. **L20 = narrow + quiet** (Q 5.0, +0.5 dB): a faint, surgical
resonance — a needle in the spectrum. **Gain** is the primary detection axis (loud is
obvious, quiet is subtle); **narrowing Q** shrinks the affected region as the gain falls,
so the cue gets both fainter *and* smaller as the player climbs. Difficulty is
**stimulus-only** — the scoring tiers stay **fixed** across all levels (owned by
[gameplay.md](gameplay.md#scoring)); we do *not* also tighten the accuracy window per
level, to avoid double-penalizing.

> **History — the inverted ramp (considered and dropped).** An earlier spec draft
> reversed the direction (Q 5.0 → 0.5, narrow→wide) on the hypothesis that a narrow
> high-Q boost rings as a clear pitch and is therefore *easier* to localize than a wide,
> featureless tilt. The direction was settled by owner call (June 2026) in favor of the
> prototype's ascending ramp — which is also what the signed-off
> [playtest harness](../playtests/README.md) plays (`levelQ`) — and the formerly planned
> dev Q-direction A/B toggle is **dropped**. Don't reintroduce the inversion without
> reopening the decision.

- **Interpolate per-level** (linear baseline), **not stepped**, so the ramp feels smooth.

`TODO:` (A/B during the workshop) — (1) revisit eased curves (e.g. ease-in on gain so
early levels stay forgiving); (2) **rebalance the endpoints** so the hardest level is
*hard-but-doable* — a Q 5.0 / 0.5 dB boost may be effectively inaudible, and the L1
Q 0.5 / +18 dB boost lifts most of the spectrum (mind the
[headroom identity](#input-gain-staging--headroom)). Document the exact formula once tuned.

> **Prototype baseline (as built — matches the locked direction):** the prototype
> interpolates **linearly in level index**: `Q = 0.5 + (L−1)/19 × (5.0 − 0.5)` and
> `gain = 18 + (L−1)/19 × (0.5 − 18)` dB — both ramps match the table above. No easing yet.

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

## Input gain staging & headroom

**The problem.** The boost reaches **+18 dB** (level 1). On the pink-noise bed we control
the level, so headroom is trivial. But on the **player's insert signal** the input level is
unknown — if it peaks near 0 dBFS, a +18 dB boost at a frequency the signal already has
energy in will **clip**. The prototype caught this with an always-on 0 dB limiter.

**Why a limiter is the wrong primary tool.** A brick-wall limiter after the boost
**squashes the boosted peak** — which *is the cue the player is hunting*. It reduces the
apparent boost, pumps, and distorts the spectral shape the round is built on. For a
**detection trainer**, the anti-clip mechanism must **not alter the spectral cue.** So
clipping is handled **before** the filter, by gain staging.

**The headroom identity.** Post-boost peak ≈ `inputPeak_dBFS + boostGain_dB`. To survive
the worst case (level 1, +18 dB) for *any* target position, the input into the filter must
sit at roughly **`peak ≤ −(boostGain + margin)` dBFS** (≈ −19 dBFS at level 1). There's no
free lunch: faithfully showing a +18 dB boost without clipping *requires* the input to have
~18 dB of headroom. Makeup gain on the output would re-introduce the clip at the boosted
band, so in hunt mode the monitored level sits intentionally conservative (the player uses
their monitor controller).

**The mechanism (3 layers, primary → safety):**

1. **Input trim 🔒 + target "green-zone" meter** *(primary, manual).** A user-facing
   **input trim** before the filter, paired with a **headroom meter** that shows the input
   level against a **green target zone** ("God Particle"-style): below green = too quiet
   (poor monitoring / S-N); **in green = safe headroom** for the worst-case boost; above
   green = will clip / safety net engaging. The zone's top is pinned to the worst case
   (level-1 +18 dB, set once so the player never re-trims per level); its bottom is a
   comfortable monitoring floor. This *teaches* gain staging instead of hiding the problem.
2. **Auto-gain assist** *(v1, opt-in mode).** A "set it for me" mode that measures input
   peak between rounds and applies a smoothed trim into the green zone. **Ships in v1**
   (the manual trim + green-zone meter is always available; auto-gain is the one-tap
   convenience on top, off by default so it never surprises an insert chain). **Frozen
   during a round** so it never tracks/pumps mid-hunt (which would alter the cue);
   re-measured at the next HIDE. Real-time-safe: peak tracking + a smoothed gain multiply,
   no allocation.
3. **Safety-net limiter/soft-clip** *(last resort).** The prototype's limiter is **kept but
   demoted** — a gentle true-peak catch for transient overshoots the trim didn't cover, not
   the always-on workhorse. If it engages often, the meter should be nudging the player to
   trim down rather than relying on it.

Pink-noise carrier: generated with built-in headroom, so layers 1–2 are essentially a
no-op there; the green-zone/trim UI is about the **insert path**. The **noise trim**
(locked in [Audio source](#audio-source--locked)) is the pink-bed analogue of the input
trim. Source select + input trim + green-zone meter live together in the UX
**source/settings drawer** (see [UX spec → controls](ux.md#controls)).

### Auto-gain — market scan / candidates to port

> Our need is **narrower** than a general auto-leveler: not program-loudness *riding*, just
> "set the insert so the worst-case +18 dB boost has headroom," measured **between rounds**
> and **frozen during** one. So the bar is low — we likely build a thin controller on a
> portable measurement primitive rather than lift a whole leveler.

**Portable building blocks (license-clean, suitable to port in):**

- **JUCE-native (zero new deps) — recommended v1.** `juce::dsp::BallisticsFilter`
  (peak/RMS envelope follower) → compare to the green-zone target → `juce::dsp::Gain`
  (smoothed). This is enough for headroom auto-set and keeps the DSP Core dependency-free.
- **[libebur128](https://github.com/jiixyj/libebur128) (MIT)** — the standard BS.1770 /
  EBU R128 **LUFS measurement** library. The clean port-in **if** we later want
  loudness-accurate targeting; pairs naturally with the K-weighting discussed in the RNG
  section. Measurement only — the auto-gain controller on top is trivial.
- **chowdsp_utils / Signalsmith DSP (BSD/MIT)** — permissive DSP utility libs with level
  detectors / envelope followers if we want more than JUCE provides.

**Reference products (proprietary — behavioural/UX reference only, *not* portable):**

- **HoRNet TheNormalizer / AutoGain / AutoGain Pro / LU Meter MK2** — closest behavioural
  match: target a peak/RMS/LUFS level, internal or external reference, "continuous" vs.
  one-shot modes. Good model for our between-rounds-vs-continuous choice.
- **Mastering The Mix GAIN** and **Sonible smart:gain** — gain-staging to a **target zone**
  (the green-zone metaphor); **"God Particle"** (Cradle) for the meter aesthetic.

> ⚠️ **Licensing guardrail:** for a closed commercial plugin, pull only **MIT/BSD** (the
> building blocks above) or JUCE-native — **avoid GPL** levelers (e.g. the GPL-3.0
> `rms-leveler`), which would force the whole plugin open. Proprietary plugins can't be
> ported at all (closed source) — they inform the UX/algorithm target, nothing more.

**Auto-gain is in v1** (opt-in mode, JUCE-native primitive as the default starting point).

**Baseline numbers (provisional — concrete so the build can start; tune by ear):**

- **Primitive:** JUCE-native (`BallisticsFilter` + smoothed `Gain`), per the
  recommendation above. **libebur128 is deferred** until/unless LUFS-accurate targeting
  is actually wanted — re-evaluate then, not now.
- **Meter ballistics:** **peak** (sample-peak is sufficient for a headroom meter; true-peak
  is the safety net's job), attack ~**1 ms**, release ~**300 ms** — fast enough to catch
  transients, slow enough to read.
- **Green zone:** top pinned to the worst case + 1 dB margin → **−19 dBFS** (level-1
  +18 dB boost); bottom at **−30 dBFS** (comfortable monitoring floor). In green =
  −30…−19 dBFS input peak.
- **Safety-net limiter:** threshold **−0.3 dBFS** ceiling, fast attack, ~50 ms release —
  character is "invisible catcher," not glue. If it engages more than rarely, the meter
  UI should be visibly out of green (the nudge to trim down).

## Smoothing & transitions

Three distinct transitions must be click-free; each wants a different primitive:

- **Filter coefficient changes** (new target / level): **don't** hard-swap coefficients
  (zipper noise). Either **crossfade the dry→wet** over a short ramp or **smooth the
  gain/Q parameters** toward their new values (one-pole, ~10–30 ms) and rebuild
  coefficients per control tick. Baseline: smoothed parameters, ~20 ms.
- **Boost on/off** (Bypass A/B, and `boostActive`): **ramp the wet mix** in/out over
  ~10–20 ms rather than toggling the processor, so A/B comparison is click-free.
- **Source switch** (insert ⇄ pink noise, replace-style): the two carriers are
  uncorrelated, so use an **equal-power (cosine) crossfade**, ~10–20 ms, to avoid the
  amplitude dip a linear fade gives between uncorrelated signals. Pink-noise start/stop
  uses the same equal-power ramp.

All ramps are pre-sized and allocation-free (see [Real-time safety](#real-time-safety-non-negotiable)).
**Build status:** the current build implements all three — smoothed
coefficient parameters (~20 ms, rebuilt per block via allocation-free
`ArrayCoefficients`) and a ~15 ms wet-mix ramp for the boost on/off A/B, with a
lock-free atomic parameter hand-off from the UI thread. The **source-switch
crossfade** is also present, landing with the pink-noise source: an equal-power
(cosine) ~15 ms fade between the host insert and the internal pink generator
(replace-style), driven by a smoothed source-mix ramp.

## Spectrum analysis → UI

- The scope needs a **log-frequency spectrum** trace.
- Analysis (FFT, etc.) runs **off the audio thread** — push results up to the WebView
  scope (via the C++→JS bridge), where the canvas reads the latest frame in its draw
  loop. See [App spec](app.md) for the DSP→UI plumbing.

**Baseline parameters** (tunable, but concrete so the prototype can be built):

- **FFT size: 4096** at ≤ 48 kHz (≈ 11.7 Hz bin spacing). A good display compromise —
  enough low-end resolution without lag. Scale up (8192) at high sample rates to hold
  resolution if needed. Power-of-two for a radix-2 FFT.
- **Window: Hann**, with **~50–75 % overlap** so the trace stays smooth between frames.
- **Display mapping:** linear bins are **re-binned onto a log-frequency axis** for the
  scope (many FFT bins per octave up high, few down low — average/interpolate into the
  display's log bins). Magnitudes in **dB**.
- **Averaging:** **exponential time-smoothing** per display bin (attack faster than
  release, e.g. ~50 ms / ~250 ms) so the trace is readable, not jittery. Optional light
  spectral smoothing (e.g. 1/24-oct) on top.

**Audio → UI hand-off (lock-free):** the audio thread only **copies samples** into a
**single-producer/single-consumer ring buffer** (no FFT on the audio thread). An **async
worker** drains it, runs the windowed FFT + averaging, and publishes the finished
magnitude frame as a **double-buffered snapshot** (atomic pointer/index swap); the editor
forwards it up to the WebView scope via the C++→JS bridge. No locks, no allocation on
either real-time path. This is the [App spec](app.md) DSP→UI plumbing.

## Real-time safety (non-negotiable)

The DSP Core runs on the audio thread. On that thread:

- **No allocations**, no locks, no logging, no blocking calls, no file/network I/O.
- Pre-allocate all buffers; size them on `prepareToPlay`-equivalent.
- Move spectrum analysis and any I/O to **async workers** off the audio thread.
- Keep the core **UI-decoupled** so it stays portable between the JUCE/C++ plugin and the
  browser build's JS/WASM engine.

## Audio I/O edge cases

- **Mono vs. stereo — support both.** The band is dual-mono (one coefficient set per
  channel), so mono and stereo are the same code path with a different channel count. No
  upmix, no downmix; process whatever channels the host gives us. (An earlier prototype
  was stereo-only; the current build's `isBusesLayoutSupported` accepts mono and stereo,
  input matching output.)
- **Sample-rate changes — recompute coefficients.** Filter coefficients are the only
  rate-dependent state; rebuild them (and the FFT sizing) on every `prepareToPlay`/spec
  change. Targets are stored in Hz, so the hidden target survives a rate change unmoved.
- **Buffer-size changes — pre-allocate for the max block, decouple the FFT.** Size all
  scratch buffers for `maximumBlockSize` on prepare. The spectrum FFT is **decoupled from
  the host block** by the SPSC ring buffer (analysis runs on its own fixed FFT size), so
  host buffer-size changes don't perturb it.
- **Suspend/resume — reset audio state, retain game state.** On suspend/resume, **reset
  filter delay lines and ramps** (avoid stale ringing or a click on resume) and clear the
  analysis ring. **Game/progression state is untouched** — it lives outside the DSP Core
  (see [App spec → persistence](app.md)) and never resets on a transport/suspend event.

## Transport & signal presence

The game runs on the audio thread processing the carrier, but the relationship between the
**DAW transport** (playing / stopped) and the **playable loop** is its own contract — and
the most basic "can I play right now?" question. It differs by source:

- **Host-insert carrier — freeze, don't fail (baseline).** When audio stops (transport
  stopped or a silent passage), the scope **freezes the last spectrum** and shows a
  **"no signal — playback stopped"** hint; the round does **not** auto-pause or auto-fail,
  and **GUESS/commit stay enabled** on the frozen trace (the player may already have heard
  enough). The boost keeps being computed, so it's audible again the instant signal
  returns. The hint also nudges the player toward the **pink-noise** bed for
  transport-independent practice.
- **Pink-noise carrier — transport-independent.** The generator is driven by the **audio
  callback** and ignores transport state, so the player can practice with playback
  stopped. Caveat: a few hosts stop calling `processBlock` entirely when the transport is
  stopped — with no callback there's no way to *produce audio*, so for those hosts
  pink-noise practice needs the track **monitored / record-armed** (most hosts keep
  processing then). A UI-thread tick can keep the **game timer/state** alive but cannot
  generate audio without the callback, so it's a game-state fallback only, not an audio one.
- **Signal-presence detection — gate the insert path.** Gate commit/scoring on an
  **input-level floor** so the player can't "score" against dead air on the insert path
  (this reuses the input meter from [gain staging](#input-gain-staging--headroom)). Since
  v1 target selection is **content-blind** (octave-uniform, not energy-aware), the
  dead-spot interaction that worried the content-aware strategies **doesn't arise for v1** —
  the floor is purely a "is there anything playing?" gate, not a per-band content check.

This is distinct from the per-callback I/O edge cases below (sample rate, buffer size,
suspend) — it's about *whether there's anything to play*, not how a block is processed.

## Open questions

- 🔒 Q direction — **locked (owner decision, June 2026):** ascending with level
  (0.5 → 5.0, wide→narrow), as the prototype built it — see
  [level mapping](#level--q-gain-mapping). The dev A/B toggle is dropped.
- ❓ Interpolation easing for Q/gain (linear baseline vs. eased) — A/B-test.
- ❓ Q/gain endpoint rebalance so the hardest level stays hard-but-doable — A/B-test.
- 🔒 Target-range bounds — **locked (June 2026): 60 Hz–14 kHz**, matching the shipped browser
  build (see [target RNG](#target-frequency-rng)).
- ❓ Perceptual weighting curve for the target draw (plain octave-uniform vs. a fixed
  content-blind curve, layered on top of the locked bounds) — **playtest**.
- 🔄 Sub-frequency roll-off — **added (second playtest, June 2026):** a range-gate high-pass
  on the carrier at the low edge of the guess range, so nothing below the lowest
  guessable target is shown or heard (see
  [Sub-frequency roll-off](#sub-frequency-roll-off--out-of-guess-range)). Corner tracks the
  draw lower bound; slope (12 dB/oct baseline) and an optional top-end low-pass are tuning items.
- ❓ Gain-staging tuning: provisional numbers are now set
  ([baseline](#auto-gain--market-scan--candidates-to-port): peak meter 1 ms/300 ms,
  green zone −30…−19 dBFS, safety ceiling −0.3 dBFS) — confirm by ear during the
  workshop. (Auto-gain itself is **v1** — opt-in mode.)
- ✅ Transport-stopped behavior — baseline set (freeze last spectrum + hint, guess stays
  enabled); revisit feel in playtest.

## Related

- [Overview](../overview.md) · [App spec](app.md) · [UX spec](ux.md)
