# Testing & Verification Spec — How We Know It's Right

The verification strategy for FreqHunter: how DSP correctness, scoring math, difficulty
curves, real-time safety, and persistence are checked. Every other spec defines *what the
product is*; this one defines **how we prove the build matches the spec**.

> Status: spec stage. No code and no test harness exist yet. This doc captures the
> intended approach; `TODO:` marks decisions to make once the project tree lands. It fills
> a structural gap — until now no doc owned "how is correctness verified."

## Why this exists

Two parts of FreqHunter are easy to get *subtly* wrong in ways play-testing won't catch:

1. **The DSP/scoring math** — octave-distance scoring, the level→(Q,gain) interpolation,
   and the XP curve are pure functions with exact expected outputs. They should be
   **unit-tested against the spec's formulas**, not eyeballed.
2. **Real-time safety** — the [DSP Core's "no allocations/locks/IO on the audio
   thread"](dsp.md#real-time-safety-non-negotiable) rule is *non-negotiable* but currently
   has **no verification approach**. A rule with no test is a rule that rots.

## Test layers

| Layer | Covers | Runs |
| --- | --- | --- |
| **Unit (pure logic)** | Octave-distance & tier classification, Q/gain interpolation, XP-curve thresholds, streak/multiplier state, profile max-XP merge. | CI, every commit. |
| **DSP correctness** | Peaking-filter response (does the boost actually land at the target Hz with the level's Q/gain?), pink-noise spectrum, click-free switching. | CI / offline analysis. |
| **Real-time safety** | No allocations/locks/IO on the audio thread; bounded CPU. | Instrumented / sanitizer runs. |
| **Integration** | JUCE↔Reflex embed, game↔DSP control path, persistence round-trip. | Pre-release. |
| **Manual / play-test** | Feel, juice, difficulty ramp, the "one more round?" test, **the Q-inversion A/B** (below). | Workshop & before release. |

> **Q-inversion play-test.** The [Q direction](dsp.md#playtest-validate-the-q-inversion-prototype-toggle)
> (widen-with-difficulty) is a perceptual *hypothesis*, not a provable formula — it can
> only be settled by ear. The next prototype must ship a **dev Q-direction toggle**
> (inverted vs. legacy ramp, gain held constant); run the blind A/B in the workshop and
> record the result here before the direction is treated as locked.

## What to unit-test (against the canonical specs)

These are pure functions with exact expected values — pin them to the owning spec:

- **Octave distance & tiers** — `|log2(guess/target)|` → tier, with the **boundary
  behavior** ([gameplay → scoring](gameplay.md#scoring): inclusive, tightest-first).
  Test the exact boundary cases (a guess *exactly* 1/12 octave away is PERFECT).
- **Level → (Q, gain)** — endpoints and every interpolated level
  ([dsp → level mapping](dsp.md#level--q-gain-mapping)). Once the interpolation formula is
  locked, assert all 20 levels against a golden table.
- **XP-to-advance** — every level threshold ([gameplay → XP economy](gameplay.md#xp-economy--level-progression)),
  once the curve is locked.
- **Streak / multiplier** — arming after 3, 1.5× application, reset on miss — against the
  resolved [streak definition](gameplay.md#streak--multiplier).
- **Profile merge** — `max-XP merge` semantics ([app → persistence](app.md#persistence--progression--locked)):
  concurrent-write scenarios must never lose progress.

> Because the constants live in their owning specs, these tests double as a **drift
> alarm**: if a number changes in a spec but not the golden table (or vice versa), CI
> fails. Keep the golden tables pointing back at the spec section they encode.

## DSP correctness

`TODO:` define the approach:

- **Filter response** — feed an impulse / sweep, FFT the output, assert the peak sits at
  the target frequency with the expected gain and bandwidth for each level's (Q, gain).
- **Pink noise** — verify ~flat energy-per-octave (the property the
  [octave-fair design](dsp.md#audio-source--locked) depends on).
- **Click-free switching** — assert no discontinuity above a threshold across source
  switches and round transitions (the [smoothing requirement](dsp.md#peaking-eq-filter)).
- **Edge cases** — sample-rate / buffer-size changes and suspend/resume
  ([dsp → audio I/O edge cases](dsp.md#audio-io-edge-cases)) once their behavior is
  specified.

## Real-time safety

`TODO:` pick the mechanism(s) to enforce the
[non-negotiable RT rules](dsp.md#real-time-safety-non-negotiable):

- An **allocation/lock detector** on the audio thread (e.g. a real-time sanitizer, or a
  guard that traps `malloc`/lock calls during `processBlock`).
- A **CPU budget** assertion tied to the
  [app performance budget](app.md#system-requirements--performance-budget) once those
  numbers are set.
- Thread-sanitizer over the **game↔DSP control hand-off** and the **DSP→UI spectrum
  hand-off** (the lock-free paths in [app → game↔DSP control contract](app.md#game--dsp-control-contract)).

## Plugin validation & host matrix

`TODO:` define:

- **Format validators** — run **pluginval** (and Steinberg's VST3 validator / `auval` for
  AU) as a CI gate across VST3 / AU / AUv3 / CLAP.
- **Host matrix** — the tested-DAW list lives in
  [app → platform-specific details](app.md#platform-specific-details); this spec owns
  *how* each is smoke-tested per release.

## Regression & the difficulty curve

The curve is **hand-tuned** and will be **retuned between releases**
([telemetry spec](telemetry.md)). Each retune must:

- bump the golden tables (Q/gain, XP) **and** the
  [`rulesetVersion` / `rngVersion`](server-database.md#versioning--never-silently-rescore-old-runs)
  in lockstep, so leaderboard scoring stays honest;
- keep old golden tables around as **frozen** references (never silently rescore old runs).

`TODO:` decide the CI stack (test framework, where DSP analysis runs) once the
JUCE/CMake tree exists, and wire validators + sanitizers into it.

## Scope

- **Not a v1 deliverable in itself**, but the unit tests for scoring/interpolation/XP are
  cheap and worth standing up **during** the sprint (they make Day 3 "wire the loop" and
  Day 5 "implement difficulty" verifiable instead of vibes). Full host-matrix and RT
  sanitizer work is pre-launch.

## Related

- [DSP spec](dsp.md) (filter, RT safety, edge cases) · [Gameplay spec](gameplay.md)
  (scoring, XP, streak) · [App spec](app.md) (persistence, control contract, perf budget) ·
  [Telemetry spec](telemetry.md) (curve retuning) ·
  [Server & database spec](server-database.md) (ruleset versioning) · [Overview](../overview.md)
