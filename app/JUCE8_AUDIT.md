# JUCE 8 audit — `app/` plugin tree

**Date:** 2026-06-15 · **Audited against:** JUCE **8.0.6** (the tag pinned at the
time), API surface cross-checked against the JUCE 8.0.6 source on GitHub.
**Latest JUCE 8 at time of audit:** ~8.0.12.

> **Superseded status note:** this file is a historical audit. Since it was written, the
> project moved to JUCE 8.0.13, added the WebView2/WebKitGTK build config, enabled AAX in
> CMake, and the WebView build has passed AU-format testing. The remaining current gaps are
> format-specific validation, especially VST3 host passes and AAX Pro Tools/signing checks.

Findings split into **API correctness** (verified against the real JUCE 8.0.6 headers) and
**build/config/doc gaps** (todos below).

---

## Verdict

The JUCE API usage is **correct against 8.0.6** — both the riskiest area (the
`WebBrowserComponent` native-integration bridge the README flagged as "may need pinning")
and the DSP coefficient math check out. The open items are in the **build configuration**
(Windows WebView2 provisioning), **documentation accuracy** (claims that don't match
reality), and one **central functional gap** (the JS↔C++ bridge is built but unused).

### Verified correct (no action needed)

| Area | What was checked | Result |
| --- | --- | --- |
| WebView Options API | `withNativeIntegrationEnabled()`, `withResourceProvider()`, `withInitialisationData()`, `withEventListener()` | Match 8.0.6 signatures verbatim |
| WebView `Resource` | `{ std::vector<std::byte> data; String mimeType; }` constructed in `provideResource()` | Matches the 8.0.6 struct |
| WebView methods | `getResourceProviderRoot()` (static), `goToURL()`, `emitEventIfBrowserIsVisible(Identifier, var)` | Match |
| Peak filter coeffs | `dsp::IIR::ArrayCoefficients<float>::makePeakFilter` returns `{b0,b1,b2,a0,a1,a2}`; `Coefficients` stores 5 normalised values | `applyCurrentCoefficients()`'s in-place `a0Inv = 1/raw[3]` write to `{b0/a0,b1/a0,b2/a0,a1/a0,a2/a0}` is **exactly** correct; `jassert(size()==5)` holds |
| `ProcessorDuplicator` | `state` is `StateType::Ptr`; `*state` → `Coefficients&`, `.coefficients`, `.getRawCoefficients()` | Correct |
| FFT path | `dsp::FFT{12}`, `WindowingFunction<float>::hann`, `multiplyWithWindowingTable`, `performFrequencyOnlyForwardTransform` into a `2*N` buffer | Correct (scratch sized `2*kFftSize`) |
| Smoothing | `SmoothedValue<float, ValueSmoothingTypes::Multiplicative>`, `setTargetValue/skip/getCurrentValue` | Correct |
| Coeff update threading | `applyCurrentCoefficients()` only ever runs on the audio thread (processBlock) or while suspended (prepareToPlay); message thread only touches atomics | RT-safe by construction |
| CMake basics | `cmake_minimum_required(3.22)`, C++17, `juce_add_plugin` formats/codes, `createPluginFilter()` entry point | Meet JUCE 8 minimums |

---

## TODOs / findings

### HIGH

- [x] **CMake is missing `NEEDS_WEBVIEW2 TRUE`** — [`CMakeLists.txt`](CMakeLists.txt) `juce_add_plugin`
      (lines ~34–47). On **Windows**, the native-integration `WebBrowserComponent`
      (`withResourceProvider` / `withEventListener` / `withInitialisationData`) **requires the
      WebView2 backend**; the legacy IE backend does not support native integration. Without
      `NEEDS_WEBVIEW2 TRUE`, JUCE won't locate/link the WebView2 SDK and the entire bridge is
      a no-op (or fails to build) on Windows. **Fix:** add `NEEDS_WEBVIEW2 TRUE` to
      `juce_add_plugin`, and consider `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` in the
      compile definitions (Windows best-practice static link of the loader).

- [ ] **README claims a CI workflow that does not exist** — [`README.md`](README.md) lines
      ~34–35 say `.github/workflows/build.yml` "builds + tests `app/` on every push/PR." There
      is **no `.github/` directory** in the repo, and `CLAUDE.md` correctly states "There is
      currently no CI workflow." **Fix:** either add the workflow (build + `ctest` on
      Linux/macOS/Windows — note the Windows job needs WebView2 and Linux needs WebKitGTK) or
      delete the claim. A CI build is also the *first real compile* of the plugin, so it
      doubles as the verification gate the README keeps deferring to.

- [x] **README claims a build that never happened** — [`README.md`](README.md) line ~29–30:
      "Verified: Linux x64, GCC 13, JUCE 8.0.6 — VST3 + Standalone link clean." This
      **contradicts** the same file's line ~13 ("can't compile in this environment — CI is the
      first compile") and the top banner ("first cut, not yet verified by a real plugin
      build"), and `CLAUDE.md` ("the plugin has never been compiled"). **Status:** superseded;
      the current docs now record the AU-format WebView build verification.

### MEDIUM

- [x] **Linux build deps omit WebKitGTK/GTK3** — [`README.md`](README.md) lines ~27–29 and the
      [`CMakeLists.txt`](CMakeLists.txt) header comment (lines ~11–13) list the Linux apt
      packages **without** `libwebkit2gtk-4.1-dev libgtk-3-dev`. Because the build sets
      `JUCE_WEB_BROWSER=1`, `juce_gui_extra` needs WebKitGTK on Linux (CLAUDE.md line ~142 has
      the correct list). A fresh Linux build following the README will fail to configure/link
      the WebView. **Fix:** add the WebKitGTK/GTK3 packages to both lists.

- [x] **WebView2 user-data folder not configured for the plugin context** —
      [`Source/PluginEditor.cpp`](Source/PluginEditor.cpp) lines ~19–30 build `Options{}` with
      no `.withWinWebView2Options(...withUserDataFolder(...))`. In a plugin the WebView2 default
      user-data folder is derived from the **host** process and can be non-writable (e.g. a DAW
      installed under `Program Files`), which makes WebView2 fail to initialise. The README
      (line ~122) already flags this as open. **Fix:** point WebView2 at a writable per-user
      dir, e.g. `File::userApplicationDataDirectory / "FreqHunter" / "WebView2"`.

- [x] **JUCE pin is behind the latest 8.0.x** — [`CMakeLists.txt`](CMakeLists.txt) line ~30
      pins `GIT_TAG 8.0.6`; the latest is ~**8.0.12**. The WebView native-integration API has
      been actively iterated across 8.0.x (bug fixes in resource serving / event delivery), so
      the first real build should pin to a current tag and re-verify. The APIs this code uses
      are present and stable from 8.0.6 → master, so this is a "bump and re-check," not a
      rewrite. **Fix:** bump `GIT_TAG` to the latest 8.0.x and re-run the API checks above.

- [x] **The JS↔C++ bridge is built but dormant** (known, but the central functional gap) —
      confirmed: `web/index.html` never references `window.__JUCE__`, `initialisationData`,
      `fhControl`, or `fhSpectrum`, so the editor's control events
      ([`PluginEditor.cpp`](Source/PluginEditor.cpp) `handleControlEvent`), the `fhSpectrum`
      push (`timerCallback`), the `profile` startup data, and the processor's analysis ring are
      **all unused**. The bundled game runs its own Web Audio, so in the plugin the audio does
      **not** route through `GamifiedEQAudioProcessor`. Tracked in README lines ~110–118.
      **Status:** superseded; `web/index.html` now selects `PluginBridgeTransport` when
      `window.__JUCE__` is present and uses `fhControl`/`fhSpectrum`.

### LOW / nits

- [ ] **Binary-data GLOB vs. resource provider mismatch** — [`CMakeLists.txt`](CMakeLists.txt)
      lines ~62–63 `juce_add_binary_data` GLOBs **only** `../web/index.html`, but
      `provideResource()` / `mimeForExtension()`
      ([`PluginEditor.cpp`](Source/PluginEditor.cpp) lines ~153–190) handle `mjs/css/svg/woff2/
      ttf` and reference "ES module imports." Fine **today** (web/ is one self-contained file),
      but if `web/` ever splits into modules/assets the GLOB will silently fail to bundle them
      and the WebView will 404. **Fix:** broaden the GLOB defensively (e.g. the asset
      extensions the provider serves) or add a comment/assert tying the two together.

- [ ] **Legacy `<JuceHeader.h>` + `juce_generate_juce_header`** — used in all three headers
      and [`CMakeLists.txt`](CMakeLists.txt) line ~50 alongside the modular includes
      (`<juce_dsp/...>`, `<juce_gui_extra/...>`). Works in JUCE 8 but the modern convention is
      modular includes only. **Fix (optional cleanup):** drop `JuceHeader.h` +
      `juce_generate_juce_header(FreqHunter)` and rely on the per-module headers already
      included.

- [ ] **Analysis-ring read is a benign data race** —
      [`PluginProcessor.cpp`](Source/PluginProcessor.cpp) `copyLatestAnalysisSamples` reads
      `float`s (non-atomic) while the audio thread writes them (lines ~299–337). The write
      index uses acquire/release correctly and the comment acknowledges the overwrite-the-
      oldest-few case as invisible on a scope, but the float reads are strictly UB under the
      C++ memory model. Acceptable trade-off for a visualiser (matches common JUCE practice);
      noted only — no change required unless tightening for tooling (TSan).

- [ ] **`getResourceProviderRoot()` called through an instance** —
      [`PluginEditor.cpp`](Source/PluginEditor.cpp) line ~33 calls it via `webView->`; it's a
      `static` method. Legal, trivial style nit — could qualify it
      `juce::WebBrowserComponent::getResourceProviderRoot()`.

- [ ] **`get/setStateInformation` are empty** —
      [`PluginProcessor.cpp`](Source/PluginProcessor.cpp) lines ~86–96. By design (progression
      is a global profile, not per-instance), but it means **no DAW session/preset recall** of
      any per-instance state. The app spec's four per-instance parameters aren't built yet.
      Tracked here so it's a deliberate decision, not an oversight.

---

## Suggested order of work

1. CMake `NEEDS_WEBVIEW2` + Linux WebKitGTK deps (unblocks a real cross-platform build).
2. Stand up CI (`.github/workflows/build.yml`) — the first real compile; then correct/remove
   the false README claims based on what actually builds.
3. Bump the JUCE pin and re-verify the API table above on the first green build.
4. WebView2 user-data folder.
5. Wire (or replace) the dormant bridge — the big one.
