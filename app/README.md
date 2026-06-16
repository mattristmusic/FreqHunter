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
> ✅ **The WebView swap has built and passed AU-format testing.** The plugin now uses JUCE
> 8.0.13 and the shared WebView front-end as the tested UI path. VST3 and AAX still need
> their own host-format validation before release, and AAX also requires the usual Pro Tools
> signing/distribution path.

## Building

CMake ≥ 3.22 + a C++17 toolchain. The first configure fetches JUCE (8.0.13) from GitHub, so
it needs network:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Artifacts land in `build/FreqHunter_artefacts/Release/` — **VST3** (all platforms),
**AU** (macOS), **AAX** (macOS/Windows), and a **Standalone** app for hostless play-testing.
On Linux install the
usual JUCE deps first, **including WebKitGTK/GTK3** (required by `JUCE_WEB_BROWSER=1`):
`libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev
libfreetype6-dev libfontconfig1-dev libwebkit2gtk-4.1-dev libgtk-3-dev`. On **Windows** the
native-integration WebView uses WebView2 (`NEEDS_WEBVIEW2 TRUE` +
`JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` are configured in CMakeLists.txt; a writable
user-data folder is set in PluginEditor.cpp). **AAX builds are configured via JUCE's
bundled AAX SDK**, but Pro Tools loading/distribution still requires AAX signing and
validation outside the normal VST3/AU build loop.

**Tests:** `/Applications/CMake.app/Contents/bin/ctest --test-dir app/build` runs the Catch2 unit tests (`Tests/GameLogicTests.cpp`
pins the JUCE-free `Source/GameLogic.h` against the [golden tables](../docs/specs/golden-tables.md) and verifies `SurvivalRun` correctness).
⚠️ **There is no CI yet** — run the build + tests locally before merging.

### Building Installers

After building the plugin, create OS-native installers:

```sh
# Windows (NSIS installer + portable ZIP; requires NSIS)
cd build && cpack -C Release -G NSIS && cpack -C Release -G ZIP

# macOS (DMG disk image; optional code-signing/notarization)
cd packaging/macos && bash build-dmg.sh

# Linux (AppImage + DEB package; requires linuxdeploy)
cd packaging/linux && bash build-appimage.sh
```

All installers output to `build/FreqHunter_Installers/`. See [`packaging/README.md`](packaging/README.md) and
the [installer spec](../docs/specs/installers.md) for full details (code-signing, notarization, distribution).

## The classes (as built)

C++ now owns the shell, audio, and persistence; the UI/game-flow moved to the WebView
front-end in [`web/`](../web/). The spec uses the conceptual names `PluginProcessor` /
`PluginEditor`; in the code these are the **file names**, and the classes are named below.

| File | Class | What it does |
| --- | --- | --- |
| `PluginProcessor.{h,cpp}` | **`GamifiedEQAudioProcessor`** | JUCE `AudioProcessor`. Runs a `dsp::ProcessorChain<peaking IIR filter, Limiter>`. `setBoostParameters(freq, Q, gainDb)` hands a set across a boundary; audio thread smooths (~20 ms); `setBoostActive` ramps wet mix (~15 ms); pink source + equal-power crossfade. Also supports **master muting** via `masterMute` atomic flag. Feeds a RT-safe spectrum-analysis ring for the scope. |
| `PluginEditor.{h,cpp}` | **`GamifiedEQAudioProcessorEditor`** | Hosts a `juce::WebBrowserComponent` running the `web/` UI. The **`fhControl` event** carries JS→C++ control: sets boost parameters, active state, carrier source, trim, saves profile, and handles **`setMute`** (toggles processor muting) and **`bypass`** (using the new `"active"` key). Timer pushes **`fhSpectrum`** frames C++→JS. |
| `GameLogic.h` | **`freqhunter::*`** (header-only, JUCE-free) | Pure gameplay rules: octave-distance scoring + tiers, streak/multiplier, XP bank, level curves, seeded target RNG, profile merge. Now includes the **`SurvivalRun` struct** (XP bank, streak, score, health tracking with distance-scaled damage, and `gameOver` flag). Tested against [golden tables](../docs/specs/golden-tables.md). |
| `ProfileStore.{h,cpp}` | **`ProfileStore`** | The global progression profile: schema-v1 JSON, read-merge-write saves with atomic rename, `.bak` fallback, corrupt-aside recovery. `loadProfileJson`/`saveProfileJson` bridge it to the WebView. |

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
- ✅ **WebView UI** — the editor hosts the shared `web/` front-end and this path has built
  and passed AU-format testing. See [How the UI works now](#how-the-ui-works-now).
- ⬜ **AAX validation** — the CMake target is enabled, but Pro Tools loading, AAX signing,
  and installer/distribution checks are still release gates.
- ⬜ **Difficulty interpolation curve** still linear (Q and gain); the spec leaves
  linear-vs-eased open.

## Known rough edges (open)

- **Plugin-format validation is still incomplete.** The WebView bridge is active and has
  passed AU-format testing, but VST3 and AAX still need host-format validation before
  release. AAX specifically needs Pro Tools loading plus AAX signing/distribution checks.
- **WebView2 user-data folder** (Windows) may need host-by-host verification even though the
  plugin now configures a writable folder in `PluginEditor.cpp`.

**Historical audit:** [`JUCE8_AUDIT.md`](JUCE8_AUDIT.md) records the earlier JUCE-8 API and
build-config review. Some items in that audit are now stale because the WebView build has
landed and AU-format testing works; keep this README and the specs as the current status.
