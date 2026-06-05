# prototype/ — JUCE prototype

> **Status: source-only.** This folder holds the **existing JUCE prototype** of the
> EQ-hunting game — the starting point the [specs](../docs/specs/) describe migrating
> toward a hybrid **JUCE + Reflex++** stack. It is **C++ source only**: there is **no
> build system here** (no `.jucer` / `CMakeLists.txt`), so it does not build as-is. To
> compile, drop a phase's `Source/` files into a JUCE project that links the modules the
> code `#include`s (`juce_dsp`, etc.).
>
> **Related:** The [`ux-iteration/`](../ux-iteration/) folder contains interactive UI
> prototypes and design mockups validated against the [UX spec](../docs/specs/ux.md) and
> [design system](../docs/design/design-system.md) — these inform the Reflex++ UI
> implementation before code begins.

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
| `Phase 3 Penalty & Challenge Systems` | **Latest.** MISS penalty + challenge/difficulty systems. | `+ XPManager` |

> Note the manual **Easy / Medium / Hard** difficulty selector that appears in earlier
> phases was **dropped** in favor of the automatic XP-driven 20-level curve (see
> [gameplay spec → XP economy](../docs/specs/gameplay.md#xp-economy--level-progression)).

## The real classes (as built, Phase 3)

> These are **prototype implementations** — an experiment to prove the loop is fun, not a
> committed final design or API. Names, responsibilities, and boundaries are expected to
> change; the UI classes in particular are slated to be **rebuilt** in Reflex++ (see
> [the target-stack mapping](#how-it-maps-to-the-target-stack)). Read this section as
> "what currently exists," not "what ships."

The spec uses the conceptual names `PluginProcessor` / `PluginEditor`; in the code these
are the **file names**, and the classes are named as below.

| File | Class | What it does |
| --- | --- | --- |
| `PluginProcessor.{h,cpp}` | **`GamifiedEQAudioProcessor`** | JUCE `AudioProcessor`. Runs a `dsp::ProcessorChain<peaking IIR filter, Limiter>`; `updateBoostFilter(freq)` re-derives coefficients from the hidden target, `currentQFactor`, and `boostGainForDifficulty`. `get/setStateInformation` are **empty stubs** (no persistence yet). |
| `XPManager.{h,cpp}` | **`XPManager`** (a `juce::Component`) | XP/level tracking + difficulty scaling. `addXP()`, `getXPProgress()`, `getCurrentLevel()`, and an `onLevelUp(newLevel, newBoostGain)` callback. `getXPThresholdForLevel` is the exponential `300 × r^(L−1)` wall; `getBoostGainForLevel` is the linear 18→0.5 dB ramp. Also paints the XP bar. |
| `SpectrumComponent.{h,cpp}` | **`SpectrumComponent`** (`Component` + `Timer`) | Log-scale spectrum with hover-preview + click/drag guessing (`onGuessSubmitted(freq)`). Draws a Gaussian "bell" at the guess (`setPeakGainDB`, `setDifficultyMargin`), flashes it for feedback (`flashBell`), and can reveal the target (`revealTargetFrequency`). |
| `PluginEditor.{h,cpp}` | **`GamifiedEQAudioProcessorEditor`** | HUD + game-state coordination: frequency slider, Submit button, score/streak/target/feedback labels, bypass toggle, debug "Next Level" button. Owns `generateNewTargetFrequency()` (log-uniform 20 Hz–20 kHz, biased low via rejection sampling) and the per-round streak/score logic. |

## How it maps to the target stack

Per [`CLAUDE.md`](../CLAUDE.md) and the [app spec](../docs/specs/app.md), nothing here is
throwaway — JUCE keeps the plugin shell and audio while Reflex++ takes over the GPU UI:

| Prototype | Target | Role |
| --- | --- | --- |
| `GamifiedEQAudioProcessor` | Keep in JUCE + extract a DSP Core | Filter, audio I/O, parameter tree |
| `SpectrumComponent` | Reflex GLX canvas widget | Log-scale scope + guessing |
| `XPManager` | Reflex Data `PropertySet` | XP/level/streak, difficulty scaling, persistence |
| `GamifiedEQAudioProcessorEditor` | Reflex GLX root view | HUD layout, feedback, coordination |

## Where the prototype and specs diverge (worth knowing)

The prototype predates several spec decisions; these are **known gaps**, not bugs:

- **Persistence** is absent — `get/setStateInformation` are empty stubs, so XP/level
  reset every session; the global, max-XP-merged JSON profile the
  [app spec](../docs/specs/app.md) defines isn't built.
- **Difficulty mapping** is plain linear (Q and gain); the [DSP spec](../docs/specs/dsp.md)
  leaves the interpolation curve open (linear vs. eased).
- **Target RNG** biases toward low frequencies; the DSP spec's selection-strategy `TODO:`
  is still unresolved.
- **Pink-noise source** and click-free source switching (DSP spec) are not implemented.

## Known rough edges (Phase 3)

Bugs and frayed mechanics in the current prototype — in rough priority order. Items 1, 2,
4, and 5 have been **fixed** in the Phase 3 source; the rest remain open.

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
3. **No persistence.** `get/setStateInformation` are empty — progression is lost on
   reload (see divergences above).
4. ✅ **Fixed — Score/Streak labels update.** `scoreLabel` and `streakLabel` were set once
   and never touched; they now refresh after each guess (score floored at 0, mirroring the
   XP economy).
5. ✅ **Fixed — PERFECT reveals the target.** All four tiers (PERFECT / GOOD / CLOSE / MISS)
   now call `revealTargetFrequency` for consistent feedback.
6. **One `Timer`, two jobs.** `flashBell` (300 ms) and `revealTargetFrequency` (1000 ms)
   share the single component `Timer`; firing both (any non-PERFECT guess) makes the flash
   colour linger for the full reveal second.
7. **Target RNG skews low.** `biasedRandVal = randVal²` pushes the log-frequency toward
   20 Hz, so most targets cluster at the low end (then 20–50 Hz is *additionally*
   down-weighted by the rejection step). Revisit against the dsp.md distribution `TODO:` —
   a near-log-uniform draw is probably the intent.
8. **Filter update isn't real-time-safe.** `updateBoostFilter` runs on the message thread
   and writes coefficients the audio thread reads with no synchronization, and
   `makePeakFilter` heap-allocates. Acceptable in a prototype; the spec's
   [real-time-safety](../docs/specs/dsp.md) contract needs an atomic coefficient swap.
9. **The "spectrum" shows no spectrum.** `SpectrumComponent` draws a synthetic Gaussian
   bell at the guess position, not an FFT of the audio. The real analyzer (dsp.md) is
   unbuilt.

When the hybrid stack and a build system land, update this file and the per-spec status
banners to match what's actually present.
