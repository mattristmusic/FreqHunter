# prototype/ — JUCE prototype

> **Status: Phase 4 builds; earlier phases are source-only snapshots.** This folder
> holds the **JUCE prototype** of the EQ-hunting game — the starting point the
> [specs](../docs/specs/) describe migrating toward a hybrid **JUCE + WebView** stack.
> **`Phase 4 Spec Alignment/` has a committed `CMakeLists.txt`** (fetches JUCE, builds
> VST3 + AU + Standalone — see [Building](#building-phase-4)); phases 0–3 remain
> historical source-only snapshots (to compile one, drop its `Source/` files into a
> JUCE project that links the modules the code `#include`s, `juce_dsp` etc.).

## Layout — incremental phase snapshots

The prototype is captured as a series of **standalone snapshots**, each a full `Source/`
tree at a point in development (not a single evolving project). When in doubt, read the
**latest phase**.

| Phase | Adds | Files |
| --- | --- | --- |
| `Phase 0` | Base EQ game: hidden peak filter + interactive spectrum, no progression. | `PluginProcessor`, `PluginEditor`, `SpectrumComponent` |
| `Phase 0.5` | Iteration on the base (spectrum / editor refinements). | same as Phase 0 |
| `Phase 1` | Introduces the XP/level system. | adds `XPManager` |
| `Phase 2 XP + Levelling` | XP economy + 20-level progression wired into difficulty. | `+ XPManager` |
| `Phase 3 Penalty & Challenge Systems` | MISS penalty + challenge/difficulty systems. | `+ XPManager` |
| `Phase 4 Spec Alignment` | **Latest.** Spec-locked target RNG (octave-uniform 30 Hz–18 kHz + 1/3-oct de-dup), smoothed/click-free parameter changes + bypass ramp via a lock-free UI→audio hand-off, mono+stereo bus support, **global profile persistence** (`ProfileStore`: schema-v1 JSON, max-XP merge, atomic rename, `.bak` recovery), pure logic extracted to a JUCE-free `GameLogic.h` with **Catch2 unit tests** pinning the [golden tables](../docs/specs/golden-tables.md), and the first committed **CMake build**. June 2026: + the frozen **rngVersion-1 seeded draw**, **Speed Run scoring baselines**, and the **pink-noise source** (equal-power crossfade, own trim). | `+ GameLogic.h, ProfileStore, Tests/, CMakeLists.txt` |

Alongside the phases sits [`basic overview.rtf`](basic%20overview.rtf) — the original
development-context note the prototype was built from (project overview, core concept,
key components). Historical; the [docs](../docs/) supersede it as the design source of truth.

> Note the manual **Easy / Medium / Hard** difficulty selector that appears in earlier
> phases was **dropped** in favor of the automatic XP-driven 20-level curve (see
> [gameplay spec → XP economy](../docs/specs/gameplay.md#xp-economy--level-progression)).

## Building (Phase 4)

From `Phase 4 Spec Alignment/` (CMake ≥ 3.22 + a C++17 toolchain; the first configure
fetches JUCE from GitHub, so it needs network):

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Artifacts land in `build/FreqHunter_artefacts/Release/` — **VST3** (all platforms),
**AU** (macOS), and a **Standalone** app for hostless play-testing. On Linux install the
usual JUCE deps first (`libasound2-dev libx11-dev libxext-dev libxrandr-dev
libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev`). Verified: Linux
x64, GCC 13, JUCE 8.0.6 — VST3 + Standalone link clean.

## The real classes (as built, Phase 4)

> These are **prototype implementations** — an experiment to prove the loop is fun, not a
> committed final design or API. Names, responsibilities, and boundaries are expected to
> change; the UI classes in particular are slated to be **rebuilt** as the WebView
> HTML/Canvas/JS UI (see
> [the target-stack mapping](#how-it-maps-to-the-target-stack)). Read this section as
> "what currently exists," not "what ships."

The spec uses the conceptual names `PluginProcessor` / `PluginEditor`; in the code these
are the **file names**, and the classes are named as below.

| File | Class | What it does |
| --- | --- | --- |
| `PluginProcessor.{h,cpp}` | **`GamifiedEQAudioProcessor`** | JUCE `AudioProcessor`. Runs a `dsp::ProcessorChain<peaking IIR filter, Limiter>`. Phase 4: `setBoostParameters(freq, Q, gainDb)` hands a parameter set across a lock-free atomic boundary; the audio thread smooths toward it (~20 ms) and rebuilds coefficients allocation-free per block; `setBoostActive` ramps the wet mix (~15 ms) for click-free A/B. `get/setStateInformation` are **empty stubs** (no persistence yet). |
| `XPManager.{h,cpp}` | **`XPManager`** (a `juce::Component`) | XP/level tracking + difficulty scaling, wrapping the unit-tested `freqhunter::XpBank` and curve functions from `GameLogic.h` (exponential `150 × r^(L−1)` wall, linear 18→0.5 dB gain ramp). `addXP()`, `restoreState()` (profile restore), an `onLevelUp(newLevel, newBoostGain)` callback, and the XP-bar painting. |
| `GameLogic.h` | **`freqhunter::*`** (header-only, JUCE-free) | The pure spec'd rules: octave-distance scoring + tiers, streak/multiplier, XP bank (roll-over/floor/L20 clamp), level curves, target RNG, profile data + max-XP merge. Pinned by `Tests/GameLogicTests.cpp` against the [golden tables](../docs/specs/golden-tables.md). |
| `ProfileStore.{h,cpp}` | **`ProfileStore`** | The global progression profile ([app spec contract](../docs/specs/app.md#persistence--progression--locked)): schema-v1 JSON, read-merge-write saves with atomic rename, `.bak` fallback, corrupt-aside recovery, never-write-back for newer-schema files. |
| `SpectrumComponent.{h,cpp}` | **`SpectrumComponent`** (`Component` + `Timer`) | Log-scale spectrum with hover-preview + click/drag guessing (`onGuessSubmitted(freq)`). Draws a Gaussian "bell" at the guess (`setPeakGainDB`, `setDifficultyMargin`), flashes it for feedback (`flashBell`), and can reveal the target (`revealTargetFrequency`). |
| `PluginEditor.{h,cpp}` | **`GamifiedEQAudioProcessorEditor`** | HUD + game-state coordination: frequency slider, Submit button, score/streak/target/feedback labels, bypass toggle, debug "Next Level" button. Owns `generateNewTargetFrequency()` (Phase 4: the **seeded** spec-locked draw — octave-uniform 30 Hz–18 kHz with 1/3-octave consecutive-target de-dup, advanced from a per-run seed via `freqhunter::SeededTargetSequence`) plus the source-select `Pink Noise` toggle and the per-round streak/score logic. |

## How it maps to the target stack

Per [`CLAUDE.md`](../CLAUDE.md) and the [app spec](../docs/specs/app.md), nothing here is
throwaway — JUCE keeps the plugin shell and audio while an embedded WebView takes over the
UI (the same HTML/Canvas/JS front-end as the free browser build):

| Prototype | Target | Role |
| --- | --- | --- |
| `GamifiedEQAudioProcessor` | Keep in JUCE + extract a DSP Core | Filter, audio I/O, parameter tree |
| `SpectrumComponent` | HTML5 `<canvas>` scope (JS) | Log-scale scope + guessing |
| `XPManager` | JS game-state object → JSON | XP/level/streak, difficulty scaling, persistence |
| `GamifiedEQAudioProcessorEditor` | WebView root document (HTML/JS) | HUD layout, feedback, coordination |

## Where the prototype and specs diverge (worth knowing)

The prototype predates several spec decisions; these are **known gaps**, not bugs:

- ✅ **Persistence** — built in Phase 4: `ProfileStore` implements the
  [app spec](../docs/specs/app.md) contract (global schema-v1 `profile.json`,
  read-merge-write with lexicographic max-XP merge, atomic-rename saves, `.bak`
  fallback + corrupt-aside recovery, never-write-back for newer-schema profiles).
  Save points: level-up, every 10 rounds, editor close. `get/setStateInformation`
  stay empty by design — progression is global, not per-instance (the four
  spec'd per-instance parameters aren't built yet).
- **Difficulty mapping** is plain linear (Q and gain); the [DSP spec](../docs/specs/dsp.md)
  leaves the interpolation curve open (linear vs. eased).
- ✅ **Target RNG** — fixed in Phase 4: the spec-locked octave-uniform draw over
  30 Hz–18 kHz with 1/3-octave de-dup (the old `rand²` low bias is gone), now in its
  **seeded pure-function form** (`freqhunter::SeededTargetSequence` /
  `targetForRound(seed, roundIndex, bounds)` in `GameLogic.h`). The per-round draw is a
  deterministic function of `(seed, roundIndex)` — no system RNG on the draw path — so a
  ranked run is reproducible from its seed alone ([leaderboard recompute prerequisite](../docs/specs/dsp.md#-cross-spec-conflict--content-aware-selection-vs-server-side-anti-cheat)).
  The editor seeds one sequence per run (system-random for casual play; a ranked run would
  take the server's seed). This is the frozen **rngVersion-1** draw: the
  [server](../server/) carries a TypeScript port pinned against shared fixtures generated
  from this C++ (`server/test/fixtures/rng-v1.json`). `GameLogic.h` also carries the
  Speed Run time-attack scoring baselines (ramp, level weight, accuracy-gated speed
  bonus) the server recompute mirrors.
- ✅ **Pink-noise source** — built in Phase 4: an internal pink generator (Paul Kellet
  refined filter, per-channel, RT-safe) that **replaces** the host carrier via an
  equal-power (~15 ms) crossfade, with its own trim — the forced bed for v1 ranked play
  ([dsp → audio source](../docs/specs/dsp.md#audio-source--locked)). Source-select (a
  `Pink Noise` toggle) is orthogonal to the Bypass A/B.
- **Gain staging / limiter demotion** ([dsp → gain staging](../docs/specs/dsp.md#input-gain-staging--headroom))
  is not implemented — the 0 dB limiter is still the primary clip catch.

## Known rough edges

Bugs and frayed mechanics — in rough priority order. Items 1, 2, 4, and 5 were fixed in
the Phase 3 source; items 3, 7, and 8 in Phase 4; the rest remain open.

1. ✅ **Fixed — drag no longer spams guess submission.** `mouseDown` / `mouseDrag` used to
   both fire `onGuessSubmitted`, so a single click-drag committed a guess on nearly every
   pixel (re-scoring, re-awarding XP, redrawing the target). Press + drag now only move the
   crosshair (`updatePreviewFromMouse`); the guess commits exactly once on `mouseUp` —
   matching the **hover-preview + click-to-commit** model ([ux.md](../docs/specs/ux.md)).
2. ✅ **Fixed — level-1 difficulty is initialized.** `boostGainForDifficulty` defaulted to
   **12 dB** while the level-1 boost should be 18 dB; the right value was only applied via
   `onLevelUp`, which never fires for the *starting* level. The difficulty logic is now a
   shared `applyDifficultyForLevel` lambda called once at startup with `XPManager`'s
   level-1 (Q, gain) as well as on every level-up.
3. ✅ **Fixed (Phase 4) — persistence.** Progression survives reload via the global
   profile (`ProfileStore`, see divergences above); per-instance plugin state
   (`get/setStateInformation`) intentionally stays empty pending the spec'd
   four-parameter tree.
4. ✅ **Fixed — Score/Streak labels update.** `scoreLabel` and `streakLabel` were set once
   and never touched; they now refresh after each guess (score floored at 0, mirroring the
   XP economy).
5. ✅ **Fixed — PERFECT reveals the target.** All four tiers (PERFECT / GOOD / CLOSE / MISS)
   now call `revealTargetFrequency` for consistent feedback.
6. **One `Timer`, two jobs.** `flashBell` (300 ms) and `revealTargetFrequency` (1000 ms)
   share the single component `Timer`; firing both (any non-PERFECT guess) makes the flash
   colour linger for the full reveal second.
7. ✅ **Fixed (Phase 4) — target RNG matches the spec.** The `rand²` low bias and the
   20–50 Hz coin-flip are gone: the draw is octave-uniform over 30 Hz–18 kHz with
   1/3-octave consecutive-target de-duplication ([dsp → target RNG](../docs/specs/dsp.md#target-frequency-rng)).
8. ✅ **Fixed (Phase 4) — parameter path is lock-free and smoothed.** The message thread
   publishes `(freq, Q, gain)` through atomics; the audio thread picks the set up at the
   block boundary, smooths ~20 ms, and rebuilds coefficients allocation-free
   (`ArrayCoefficients` written in place). Bypass A/B ramps the wet mix ~15 ms. The
   remaining gap vs. the full [RT contract](../docs/specs/dsp.md#real-time-safety-non-negotiable)
   is the seeded-RNG/snapshot shape from [app → control contract](../docs/specs/app.md#game--dsp-control-contract).
9. **The "spectrum" shows no spectrum.** `SpectrumComponent` draws a synthetic Gaussian
   bell at the guess position, not an FFT of the audio. The real analyzer (dsp.md) is
   unbuilt.

When the hybrid stack and a build system land, update this file and the per-spec status
banners to match what's actually present.
