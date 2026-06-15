# app/ — FreqHunter plugin (in development)

> **The active JUCE plugin tree** — promoted from the Phase 4 prototype, now the trunk
> v1 grows on. JUCE owns the plugin shell, audio, parameter tree, and persistence; the DSP,
> game logic, profile store, and pink-noise source are the keepers. The **UI has been
> swapped to an embedded WebView** (`JUCE_WEB_BROWSER=1`): the editor hosts a
> `juce::WebBrowserComponent` running the shared HTML/Canvas/JS front-end in
> [`web/`](../web/) — the **same UI as the free [browser build](../docs/specs/web.md)** —
> bundled as binary data and served from a local origin (offline). The JUCE-native
> `SpectrumComponent`/`XPManager` UI was removed.
>
> ⚠️ **The WebView swap is a first cut, not yet verified by a real plugin build** (needs
> JUCE + WebKitGTK/WebView2; can't compile in this environment — the first build is the
> first compile). A **JUCE 8 audit** ([`JUCE8_AUDIT.md`](JUCE8_AUDIT.md), June 2026)
> cross-checked the C++ against the JUCE 8.0.6 source: the C++↔JS bridge **and** the DSP
> coefficient math are correct against 8.0.6, but the audit flags open build-config and doc
> todos (Windows `NEEDS_WEBVIEW2`, Linux WebKitGTK deps, WebView2 user-data folder, the JUCE
> pin trailing latest, and the dormant bridge). See it before treating this tree as done.

## Building

CMake ≥ 3.22 + a C++17 toolchain. The first configure fetches JUCE (8.0.6) from GitHub, so
it needs network:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Artifacts land in `build/FreqHunter_artefacts/Release/` — **VST3** (all platforms),
**AU** (macOS), and a **Standalone** app for hostless play-testing. On Linux install the
usual JUCE deps first, **including WebKitGTK/GTK3** (required by `JUCE_WEB_BROWSER=1`):
`libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev
libfreetype6-dev libfontconfig1-dev libwebkit2gtk-4.1-dev libgtk-3-dev`. On **Windows** the
native-integration WebView needs WebView2 — see [`JUCE8_AUDIT.md`](JUCE8_AUDIT.md) (the
`NEEDS_WEBVIEW2` todo). ⚠️ **Not yet compiled** — this tree has never been built; the API
usage is verified against the JUCE 8.0.6 source ([audit](JUCE8_AUDIT.md)) but the first real
build is still pending.

**Tests:** `ctest --test-dir build` runs the Catch2 unit tests (`Tests/GameLogicTests.cpp`
pins the JUCE-free `Source/GameLogic.h` against the
[golden tables](../docs/specs/golden-tables.md)). ⚠️ **There is no CI yet** — run the build +
`ctest` locally before merging. Standing up `.github/workflows/build.yml` (which would be the
plugin's first real compile) is an open todo in the [audit](JUCE8_AUDIT.md).

## The classes (as built)

C++ now owns the shell, audio, and persistence; the UI/game-flow moved to the WebView
front-end in [`web/`](../web/). The spec uses the conceptual names `PluginProcessor` /
`PluginEditor`; in the code these are the **file names**, and the classes are named below.

| File | Class | What it does |
| --- | --- | --- |
| `PluginProcessor.{h,cpp}` | **`GamifiedEQAudioProcessor`** | JUCE `AudioProcessor`. Runs a `dsp::ProcessorChain<peaking IIR filter, Limiter>`. `setBoostParameters(freq, Q, gainDb)` hands a set across a lock-free atomic boundary; the audio thread smooths (~20 ms) and rebuilds coefficients allocation-free per block; `setBoostActive` ramps the wet mix (~15 ms) for click-free A/B; pink source + equal-power crossfade. **Also feeds a RT-safe spectrum-analysis ring** (`copyLatestAnalysisSamples`) the editor drains for the scope. |
| `PluginEditor.{h,cpp}` | **`GamifiedEQAudioProcessorEditor`** | Hosts a `juce::WebBrowserComponent` running the `web/` UI: a **resource provider** serves the bundled assets from a local origin; the **`fhControl` event** carries JS→C++ control (setBoost/active/source/trim, saveProfile) to the DSP; a 30 Hz timer windows+FFTs the analysis ring and pushes log-binned **`fhSpectrum`** frames C++→JS; startup data (sampleRate, fftSize, profile) goes via `initialisationData`. |
| `GameLogic.h` | **`freqhunter::*`** (header-only, JUCE-free) | The pure spec'd rules: octave-distance scoring + tiers, streak/multiplier, XP bank, level curves, seeded target RNG, profile merge. Pinned by `Tests/GameLogicTests.cpp` against the [golden tables](../docs/specs/golden-tables.md). **The canonical rules — mirrored by `web/src/logic` (the UI) and `server/`, all pinned to the same `rng-v1.json` fixtures.** |
| `ProfileStore.{h,cpp}` | **`ProfileStore`** | The global progression profile ([app spec contract](../docs/specs/app.md#persistence--progression--locked)): schema-v1 JSON, read-merge-write saves with atomic rename, `.bak` fallback, corrupt-aside recovery, never-write-back for newer-schema files. `loadProfileJson`/`saveProfileJson` bridge it to the WebView. |

*(The JUCE-native `SpectrumComponent` and `XPManager` were removed in the WebView swap —
the scope is now an HTML5 `<canvas>` in `web/src/ui/scope.mjs` and XP/level/streak live in
the JS round engine.)*

## How the UI works now

The editor is a thin host; the game lives in [`web/`](../web/) and runs identically in the
plugin and the browser build. The only difference is the **transport**: in the plugin the
JS calls down to this C++ DSP over the WebView event bridge and the C++ pushes spectrum
frames up; in the browser the same JS drives Web Audio directly.

| Concern | Plugin (here) | Browser build |
| --- | --- | --- |
| Audio / filter | C++ `GamifiedEQAudioProcessor` (RBJ peak filter) | Web Audio `BiquadFilter` |
| Spectrum | C++ FFT → `fhSpectrum` frames | `AnalyserNode` |
| Game logic, scope, HUD | **shared** `web/src` | **shared** `web/src` |
| Profile I/O | `ProfileStore` (JSON file) | `localStorage` |

See [`web/README.md`](../web/README.md) and
[app spec → integration shape](../docs/specs/app.md#integration-shape).

## Status vs. the specs

What the spec contract requires and where this tree stands:

- ✅ **Persistence** — `ProfileStore` implements the [app spec](../docs/specs/app.md)
  contract (global schema-v1 `profile.json`, read-merge-write with lexicographic max-XP
  merge, atomic-rename saves, `.bak` fallback + corrupt-aside recovery, never-write-back
  for newer-schema profiles). Save points: level-up, every 10 rounds, editor close.
  `get/setStateInformation` stay empty by design — progression is global, not per-instance
  (the four spec'd per-instance parameters aren't built yet).
- ✅ **Target RNG** — the spec-locked octave-uniform draw over 60 Hz–14 kHz with 1/3-octave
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
- ✅ **Real spectrum analyzer** — a RT-safe ring in the processor captures the post-filter
  mono mix; the editor windows + FFTs it off the audio thread (`juce::dsp::FFT`, 4096) and
  pushes log-binned dB frames to the WebView scope ([dsp → spectrum analysis](../docs/specs/dsp.md#spectrum-analysis--ui)).
  The synthetic-bell stand-in is gone with the WebView swap.
- ✅ **WebView UI** — the editor hosts the shared `web/` front-end (first cut). See
  [How the UI works now](#how-the-ui-works-now).
- ⬜ **Difficulty interpolation curve** still linear (Q and gain); the spec leaves
  linear-vs-eased open.

## Known rough edges (open)

- **The WebView UI is the standalone browser game (Web Audio), not yet wired to the DSP.**
  The editor bundles + serves [`web/index.html`](../web/README.md) — the canonical free
  browser build — but that game runs its **own** Web Audio carrier, so in the plugin it
  doesn't route through `GamifiedEQAudioProcessor`. The editor's `fhControl`/`fhSpectrum`
  bridge + the analysis ring are built but **dormant** (nothing in the served game calls
  them). Re-integrating (point the game's audio/scope at the C++ DSP via the bridge, or give
  the plugin its own thin UI over the shared rules) is the open follow-up.
- **WebView swap unverified by a real build** — the C++↔JS bridge follows the JUCE 8
  `juce_gui_extra` API. The [audit](JUCE8_AUDIT.md) confirmed the `WebBrowserComponent::Options`
  method names and the `initialisationData`/event API **do** match the JUCE 8.0.6 source, so the
  remaining risk is link/runtime (WebView2 backend, WebKitGTK), not API drift.
- **WebView2 user-data folder** (Windows) may need configuring on some hosts; defaults are
  assumed for now (audit todo — point WebView2 at a writable per-user dir).

**Full todo list:** [`JUCE8_AUDIT.md`](JUCE8_AUDIT.md) tracks the open JUCE-8 build-config and
doc items with file:line references and a suggested order of work. When the first real plugin
build lands, work that list and update this file + the per-spec status banners to match what's
actually present.
