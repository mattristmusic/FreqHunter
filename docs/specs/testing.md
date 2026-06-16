# Testing & Verification Spec — How We Know It's Right

The verification strategy for FreqHunter: how DSP correctness, scoring math, difficulty
curves, real-time safety, and persistence are checked. Every other spec defines *what the
product is*; this one defines **how we prove the build matches the spec**.

> Status: first layer **live**. The plugin tree ([`app/`](../../app/)) wires up
> **Catch2/CTest** with the pure-logic unit tests below (scoring boundaries, golden
> tables, streak, XP bank/clamp, RNG contract, profile merge) against `Source/GameLogic.h`,
> plus a **GitHub Actions** build+test workflow. Pluginval level 10, RTSan/TSan, and the
> host matrix remain defined-but-unwired (pre-launch milestones).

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
| **Integration** | JUCE↔WebView bridge (C++↔JS), game↔DSP control path, persistence round-trip. | Pre-release. |
| **Manual / play-test** | Feel, juice, difficulty ramp, the "one more round?" test. | Workshop & before release. |

> **Q direction — locked (owner decision, June 2026).** The
> [Q ramp](dsp.md#level--q-gain-mapping) **ascends** with level (0.5 → 5.0, wide→narrow),
> matching the prototype; the formerly planned dev Q-direction toggle / blind A/B is
> dropped. The level-mapping golden table below pins the locked direction.

## What to unit-test (against the canonical specs)

These are pure functions with exact expected values — pin them to the owning spec:

- **Octave distance & tiers** — `|log2(guess/target)|` → tier, with the **boundary
  behavior** ([gameplay → scoring](gameplay.md#scoring): inclusive, tightest-first).
  Test the exact boundary cases (a guess *exactly* 1/12 octave away is PERFECT).
- **Level → (Q, gain)** — endpoints and every interpolated level
  ([dsp → level mapping](dsp.md#level--q-gain-mapping)): assert all 20 levels against the
  committed **[golden tables](golden-tables.md)** (linear baseline; re-derive if the
  eased-curve A/B lands).
- **XP-to-advance** — every level threshold ([gameplay → XP economy](gameplay.md#xp-economy--level-progression))
  against the same [golden tables](golden-tables.md).
- **Streak / multiplier** — arming after 3, 1.5× application, reset on miss — against the
  resolved [streak definition](gameplay.md#streak--multiplier).
- **Health / survival** ([gameplay → health & survival](gameplay.md#health--survival-lives)) —
  the new fail-state layer is its own pure logic, **independent of the scoring math above**:
  per-tier **damage** mapping (PERFECT/GOOD = 0, CLOSE/MISS chunks), the pool **floors at 0**,
  **refill-to-full on level-up only** (no per-round/per-tier heal), and the **GAME OVER**
  invariant — a K.O. resets run state (health, streak, run score) but **never** mutates the
  level counter or banked XP (it composes with the level-20 clamp and the "level never
  decreases" rule). Critically, assert the health system is **orthogonal**: adding it leaves
  every scoring/XP/[golden-table](golden-tables.md) assertion above **unchanged** (no tier XP
  value moved, so no rngVersion/ruleset bump).
- **Target RNG contract** ([dsp → target RNG](dsp.md#target-frequency-rng)) — over many
  draws: every target inside the locked bounds; **consecutive-target de-dup** holds (no
  draw lands *closer* than 1/3 octave to the previous target; **exactly** 1/3 octave away
  is allowed — pin the boundary); distribution ~octave-uniform (chi-square over per-octave
  bins, loose tolerance); and **seed determinism** — the same `(seed, roundIndex)` always
  reproduces the same target (the [ranked-recompute precondition](server-database.md)).
  The seeded draw (**rngVersion 1**) is additionally pinned to **frozen fixtures**
  (`server/test/fixtures/rng-v1.json`, generated from `GameLogic.h`) that the
  [server](server-database.md)'s TypeScript recompute must reproduce — the
  cross-language parity gate. A fixture failure means the draw changed: that's an
  **rngVersion bump** (new fixture file, old one kept), never a fixture edit.
- **Level-20 clamp / end state** ([gameplay → end state](gameplay.md#end-state)) — at the
  cap, XP past `threshold(20)` never increments the level, never wraps, never overflows;
  the bar reads full; the level counter **never decreases** under any XP sequence.
- **Profile merge** — `max-XP merge` semantics ([app → persistence](app.md#persistence--progression--locked)):
  the lexicographic `(level, xpIntoLevel)` rule and per-counter max, **commutativity**
  (merge(A,B) == merge(B,A)), and concurrent-write scenarios must never lose progress.
- **Profile write protocol** ([app → concurrent instance safety](app.md#concurrent-instance-safety-defined)) —
  integration-level: a multi-thread/multi-process stress test hammering read-merge-write
  saves never produces a torn or regressed file (atomic-rename verified on **Windows**
  too, where `rename` semantics differ); a simulated **partial write / failed rename**
  leaves the original intact; corrupt-file recovery walks the documented
  `.bak → .corrupt-<date> → fresh` ladder ([app → error recovery](app.md#error-recovery-defined)).

> Because the constants live in their owning specs, these tests double as a **drift
> alarm**: if a number changes in a spec but not the golden table (or vice versa), CI
> fails. The tables are committed at [golden-tables.md](golden-tables.md) (ruleset v1)
> and point back at the spec sections they encode.

## DSP correctness

Approach (defined — offline analysis inside the unit-test binary, no host needed):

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

Mechanisms (defined — both, they catch different failures):

- **RealtimeSanitizer (RTSan)** — clang's `-fsanitize=realtime` with
  `[[clang::nonblocking]]` on `processBlock` and the DSP-Core entry points: traps
  allocations, locks, and syscalls on the audio thread in CI (a sanitizer job in the
  matrix). This is the primary detector.
- **Debug-build allocation guard** — a `malloc`/`operator new` trap armed around
  `processBlock` in debug builds, as the always-on belt-and-braces for platforms/compilers
  where RTSan isn't available.
- A **CPU budget** assertion tied to the
  [app performance budget](app.md#system-requirements--performance-budget) (DSP < 1% of a
  core at 48 kHz/512): a benchmark test processing N blocks and asserting wall-time.
- **ThreadSanitizer** over the **game↔DSP control hand-off** and the **DSP→UI spectrum
  hand-off** (the lock-free paths in [app → game↔DSP control contract](app.md#game--dsp-control-contract)),
  exercised by a stress test that hammers parameter changes against a running process loop.

## Plugin validation & host matrix

- **Format validators (defined)** — **pluginval at strictness level 10** as a CI gate on
  every commit that touches the plugin, plus `auval` (macOS runner) for AU and the
  Steinberg VST3 validator. **AAX** additionally requires a Pro Tools smoke test and AAX
  signing/distribution check before release. Tier-1 formats ([app → plugin formats](app.md#plugin-formats))
  gate the build; tier-2 validator failures file issues but don't block.
- **Host matrix smoke test (defined)** — the tested-DAW list lives in
  [app → platform-specific details](app.md#platform-specific-details); per release, each
  tier-1 host gets a manual 5-minute pass from a written checklist: load on a track,
  play a round end-to-end, source-switch, A/B, reopen the editor, save/reload the
  project, check the profile saved. Findings land in the app spec's host-quirks list.

## Regression & the difficulty curve

The curve is **hand-tuned** and will be **retuned between releases**
([telemetry spec](telemetry.md)). Each retune must:

- bump the golden tables (Q/gain, XP) **and** the
  [`rulesetVersion` / `rngVersion`](server-database.md#versioning--never-silently-rescore-old-runs)
  in lockstep, so leaderboard scoring stays honest;
- keep old golden tables around as **frozen** references (never silently rescore old runs).

**CI stack (defined — baseline, wire up when the JUCE/CMake tree lands):**
**Catch2** as the test framework (header-friendly, the de-facto choice in JUCE/audio
projects), driven by **CTest** from the same CMake tree; **GitHub Actions** with macOS +
Windows runners. Jobs: unit + DSP-correctness tests (every commit) → pluginval/auval
(plugin-touching commits) → RTSan/TSan sanitizer matrix (nightly or pre-release). DSP
analysis (FFT asserts) runs inside the test binary via `juce::dsp::FFT` — no external
analysis tooling.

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
