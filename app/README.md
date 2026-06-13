# app/ — FreqHunter plugin (in development)

> **The active JUCE plugin tree** — promoted from the Phase 4 prototype, now the trunk
> v1 grows on. JUCE owns the plugin shell, audio, and parameter tree; the DSP, game logic,
> persistence, and pink-noise source are the keepers. The **UI is still the JUCE-native
> prototype UI** (`SpectrumComponent` + `PluginEditor`, `JUCE_WEB_BROWSER=0`); the locked
> target stack is **JUCE + an embedded WebView** running the same HTML/Canvas/JS front-end
> as the free [browser build](../docs/specs/web.md) — swapping the UI is the next migration
> step (see [How it maps to the target stack](#how-it-maps-to-the-target-stack)).

## Building

CMake ≥ 3.22 + a C++17 toolchain. The first configure fetches JUCE (8.0.6) from GitHub, so
it needs network:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Artifacts land in `build/FreqHunter_artefacts/Release/` — **VST3** (all platforms),
**AU** (macOS), and a **Standalone** app for hostless play-testing. On Linux install the
usual JUCE deps first (`libasound2-dev libx11-dev libxext-dev libxrandr-dev
libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev`). Verified: Linux
x64, GCC 13, JUCE 8.0.6 — VST3 + Standalone link clean.

**Tests:** `ctest --test-dir build` runs the Catch2 unit tests (`Tests/GameLogicTests.cpp`
pins the JUCE-free `Source/GameLogic.h` against the
[golden tables](../docs/specs/golden-tables.md)). CI
(`.github/workflows/build.yml`) builds + tests `app/` on every push/PR.

## The classes (as built)

> These came from the prototype — an experiment to prove the loop is fun. The **DSP, game
> logic, and persistence are committed direction**; the **UI classes are slated to be
> replaced** by the WebView HTML/Canvas/JS front-end (see
> [the target-stack mapping](#how-it-maps-to-the-target-stack)).

The spec uses the conceptual names `PluginProcessor` / `PluginEditor`; in the code these
are the **file names**, and the classes are named as below.

| File | Class | What it does |
| --- | --- | --- |
| `PluginProcessor.{h,cpp}` | **`GamifiedEQAudioProcessor`** | JUCE `AudioProcessor`. Runs a `dsp::ProcessorChain<peaking IIR filter, Limiter>`. `setBoostParameters(freq, Q, gainDb)` hands a parameter set across a lock-free atomic boundary; the audio thread smooths toward it (~20 ms) and rebuilds coefficients allocation-free per block; `setBoostActive` ramps the wet mix (~15 ms) for click-free A/B. `get/setStateInformation` are **empty stubs** (no per-instance persistence yet). |
| `XPManager.{h,cpp}` | **`XPManager`** (a `juce::Component`) | XP/level tracking + difficulty scaling, wrapping the unit-tested `freqhunter::XpBank` and curve functions from `GameLogic.h` (exponential `150 × r^(L−1)` wall, linear 18→0.5 dB gain ramp). `addXP()`, `restoreState()` (profile restore), an `onLevelUp(newLevel, newBoostGain)` callback, and the XP-bar painting. |
| `GameLogic.h` | **`freqhunter::*`** (header-only, JUCE-free) | The pure spec'd rules: octave-distance scoring + tiers, streak/multiplier, XP bank (roll-over/floor/L20 clamp), level curves, target RNG, profile data + max-XP merge. Pinned by `Tests/GameLogicTests.cpp` against the [golden tables](../docs/specs/golden-tables.md). The portable core — the same logic the browser build runs in JS. |
| `ProfileStore.{h,cpp}` | **`ProfileStore`** | The global progression profile ([app spec contract](../docs/specs/app.md#persistence--progression--locked)): schema-v1 JSON, read-merge-write saves with atomic rename, `.bak` fallback, corrupt-aside recovery, never-write-back for newer-schema files. |
| `SpectrumComponent.{h,cpp}` | **`SpectrumComponent`** (`Component` + `Timer`) | Log-scale spectrum with hover-preview + click/drag guessing (`onGuessSubmitted(freq)`). Draws a Gaussian "bell" at the guess (`setPeakGainDB`, `setDifficultyMargin`), flashes it for feedback (`flashBell`), and can reveal the target (`revealTargetFrequency`). **→ WebView canvas.** |
| `PluginEditor.{h,cpp}` | **`GamifiedEQAudioProcessorEditor`** | HUD + game-state coordination: frequency slider, Submit button, score/streak/target/feedback labels, bypass toggle, debug "Next Level" button. Owns `generateNewTargetFrequency()` (the **seeded** spec-locked draw — octave-uniform 30 Hz–18 kHz with 1/3-octave consecutive-target de-dup, advanced from a per-run seed via `freqhunter::SeededTargetSequence`) plus the source-select `Pink Noise` toggle and the per-round streak/score logic. **→ WebView root document.** |

## How it maps to the target stack

Per [`CLAUDE.md`](../CLAUDE.md) and the [app spec](../docs/specs/app.md), nothing here is
throwaway — JUCE keeps the plugin shell and audio while an embedded WebView takes over the
UI (the same HTML/Canvas/JS front-end as the free browser build):

| This tree (JUCE) | Target | Role |
| --- | --- | --- |
| `GamifiedEQAudioProcessor` | Keep in JUCE + extract a DSP Core | Filter, audio I/O, parameter tree |
| `SpectrumComponent` | HTML5 `<canvas>` scope (JS) | Log-scale scope + guessing |
| `XPManager` | JS game-state object → JSON | XP/level/streak, difficulty scaling, persistence |
| `GamifiedEQAudioProcessorEditor` | WebView root document (HTML/JS) | HUD layout, feedback, coordination |

**The next migration step** is the UI swap: turn on `JUCE_WEB_BROWSER=1`, embed a
`juce::WebBrowserComponent`, load the shared front-end from a bundled local origin, and
wire the C++↔JS bridge ([app spec → integration shape](../docs/specs/app.md#integration-shape)).
Until then the JUCE-native UI above is the working reference build.

## Status vs. the specs

What the spec contract requires and where this tree stands:

- ✅ **Persistence** — `ProfileStore` implements the [app spec](../docs/specs/app.md)
  contract (global schema-v1 `profile.json`, read-merge-write with lexicographic max-XP
  merge, atomic-rename saves, `.bak` fallback + corrupt-aside recovery, never-write-back
  for newer-schema profiles). Save points: level-up, every 10 rounds, editor close.
  `get/setStateInformation` stay empty by design — progression is global, not per-instance
  (the four spec'd per-instance parameters aren't built yet).
- ✅ **Target RNG** — the spec-locked octave-uniform draw over 30 Hz–18 kHz with 1/3-octave
  de-dup, in its **seeded pure-function form** (`freqhunter::SeededTargetSequence` /
  `targetForRound(seed, roundIndex, bounds)` in `GameLogic.h`): a deterministic function of
  `(seed, roundIndex)`, so a ranked run is reproducible from its seed alone
  ([leaderboard recompute prerequisite](../docs/specs/dsp.md#-cross-spec-conflict--content-aware-selection-vs-server-side-anti-cheat)).
  This is the frozen **rngVersion-1** draw; the [server](../server/) carries a TypeScript
  port pinned against shared fixtures generated from this C++
  (`server/test/fixtures/rng-v1.json`). `GameLogic.h` also carries the Speed Run scoring
  baselines the server recompute mirrors.
- ✅ **Pink-noise source** — an internal pink generator (Paul Kellet refined filter,
  per-channel, RT-safe) that **replaces** the host carrier via an equal-power (~15 ms)
  crossfade, with its own trim ([dsp → audio source](../docs/specs/dsp.md#audio-source--locked)).
  Source-select (a `Pink Noise` toggle) is orthogonal to the Bypass A/B.
- ✅ **Lock-free, smoothed parameter path** — the message thread publishes `(freq, Q, gain)`
  through atomics; the audio thread picks the set up at the block boundary, smooths ~20 ms,
  and rebuilds coefficients allocation-free. Bypass A/B ramps the wet mix ~15 ms.
- ⬜ **Difficulty mapping** is plain linear (Q and gain); the [DSP spec](../docs/specs/dsp.md)
  leaves the interpolation curve open (linear vs. eased).
- ⬜ **Gain staging / limiter demotion** ([dsp → gain staging](../docs/specs/dsp.md#input-gain-staging--headroom))
  is not implemented — the 0 dB limiter is still the primary clip catch.
- ⬜ **Real spectrum analyzer** — `SpectrumComponent` draws a synthetic Gaussian bell at the
  guess position, not an FFT of the audio. The analyzer ([dsp → spectrum analysis](../docs/specs/dsp.md#spectrum-analysis--ui))
  is unbuilt; it lands with the WebView UI (FFT off the audio thread → canvas scope).

## Known rough edges (open)

- **One `Timer`, two jobs.** `flashBell` (300 ms) and `revealTargetFrequency` (1000 ms)
  share the single component `Timer`; firing both (any non-PERFECT guess) makes the flash
  colour linger for the full reveal second.
- **The "spectrum" shows no spectrum** — the synthetic bell stands in for the real analyzer
  (above). The WebView UI migration is where the true log-scale FFT scope arrives.

When the WebView UI lands, update this file and the per-spec status banners to match
what's actually present.
