# App Spec — Plugin Shell & Architecture

The "app" is the audio plugin itself: the host shell that DAWs load, the parameter
tree, the embedded game UI, and the persistence layer. This doc covers the overall
architecture and the **migration path** from an existing JUCE prototype to a hybrid
**JUCE + WebView** stack — JUCE owns the plugin shell and audio; an embedded
WebView renders the game UI from the **same HTML/Canvas/JS front-end as the free
[browser build](web.md)**.

> Status: **partly built.** The plugin tree is [`app/`](../../app/) and the shared WebView
> UI is [`web/`](../../web/); the editor hosts the WebView running the `web/` front-end
> (built and verified in AU-format testing). Conceptual names below
> (`PluginProcessor`, `PluginEditor`) are the spec roles; the real C++ classes are
> `GamifiedEQAudioProcessor` / `GamifiedEQAudioProcessorEditor`.

## Plugin formats

Ships as **VST3 / AU / AAX / AUv3 / CLAP**. A single C++ stack.

> ✅ **Format coverage — clean under the WebView stack.** **JUCE owns every plugin
> wrapper**, and the UI layer is an **OS-native WebView** (WKWebView on macOS, WebView2
> on Windows) embedded in the JUCE editor — it renders HTML and contributes nothing to
> plugin-format support, so there is no third-party format-coverage gap to verify. All
> formats are exactly as well-supported as JUCE supports them. AAX additionally needs the
> Pro Tools signing/distribution path before public release.

**Format tiers (defined):**

- **Tier-1 (well-tested, launch-blocking):** **VST3** (macOS + Windows) and **AU**
  (macOS). These cover the overwhelming majority of target DAWs and are the formats the
  [host matrix](#platform-specific-details) smoke-tests every release.
- **Tier-1.5 (Pro Tools lane):** **AAX** (macOS + Windows). It ships from the same JUCE/C++
  codebase and is configured in CMake, but release is gated by Pro Tools smoke testing,
  AAX signing, and installer/distribution validation.
- **Tier-2 (shipped, best-effort):** **AUv3** (sandboxed — see the persistence-path
  constraint in [platform-specific details](#platform-specific-details)) and **CLAP**.
  A tier-2 bug never blocks a release of tier-1.
- **Who provides what:** the JUCE-supported wrappers come from **JUCE** (CLAP via the
  `clap-juce-extensions` shim); the **WebView only renders the UI** inside the JUCE
  editor and contributes no plugin-format support.

`TODO:` (pre-release) verify per-OS-version quirks in the host matrix — notably AUv3
sandbox behavior on older macOS — and record findings in
[platform-specific details](#platform-specific-details).

## Migration philosophy

There is already a working **JUCE prototype**. JUCE ships a first-class
`WebBrowserComponent` with a native C++↔JS bridge, so **nothing is thrown away** — the
WebView UI is adopted incrementally. JUCE keeps owning the plugin shell and audio
lifecycle; the WebView takes over the UI by hosting the **same HTML/Canvas/JS front-end
the free [browser build](web.md) already runs** — one UI codebase, rendered both in the
browser and inside the plugin.

## Layered architecture

| Layer | Owns | Notes |
| --- | --- | --- |
| **JUCE — Plugin Host Shell** | VST3/AU/AAX/AUv3/CLAP wrapper, parameter tree, DAW lifecycle | Owns the window and the audio. Existing `PluginProcessor` DSP lives here. Hosts the WebView via `juce::WebBrowserComponent`. |
| **DSP Core (C++)** | Peaking EQ filter, target RNG, level→(Q,gain) mapping | Real-time-safe, UI-decoupled, portable. See [DSP spec](dsp.md). |
| **WebView — Game UI** | Spectrum scope, HUD, arcade feedback | HTML5 `<canvas>` + JS, rendered by the OS WebView (WKWebView / WebView2). The **same front-end as the [browser build](web.md)**; assets bundled and served from a local origin (offline). |
| **Game State (JS)** | XP, level, streak, thresholds | Plain JS state object, serialized to JSON for save/restore. The C++ shell owns the file I/O ([persistence](#persistence--progression--locked)). |

## Prototype → target component mapping

| Prototype (JUCE) | Target stack | Role |
| --- | --- | --- |
| `PluginProcessor` | Keep in JUCE + DSP Core | Filter, audio I/O, parameter tree |
| `SpectrumComponent` | HTML5 `<canvas>` scope (JS) | Log-scale scope, click/drag guessing, glow trace |
| `XPManager` | JS game-state object → JSON | XP/level/streak, thresholds, difficulty scaling |
| `PluginEditor` | WebView root document (HTML/JS) | HUD layout, feedback, game-state coordination |

## Why a WebView for the UI

- **One UI codebase, two surfaces** — the [free browser build](web.md) and the plugin
  render the **identical HTML/Canvas/JS front-end**. The pivot to a free web build makes
  the game UI a web app anyway; hosting that same app in the plugin's WebView means we
  build and tune the scope + HUD **once**, not twice. This is the headline reason.
- **Hot reload, trivially** — edit HTML/CSS/JS and reload the WebView; no recompile to
  iterate the arcade look (huge during workshop / pitch week). The same edit-refresh loop
  the browser build already enjoys.
- **The arcade look is cheap and native to the web** — phosphor glow, CRT scanlines, and
  bloom are one-liners on the web platform (`box-shadow`, `filter: blur()`, `canvas`
  `shadowBlur`, additive `globalCompositeOperation`), so the [design system](../design/design-system.md)
  maps directly to CSS/canvas with **no missing-primitive workarounds**. WebView
  compositing is GPU-accelerated by the OS.
- **Plain-JSON state** — the JS game state serializes to JSON with `JSON.stringify`; no
  key-map or property-set marshalling. It maps cleanly to `XPManager` fields and to the
  [profile schema](#profile-schema-defined--v1-field-set); the C++ shell handles the
  atomic file write.
- **Off-thread work stays simple** — spectrum analysis and any network I/O run as plain
  async JS (or a Web Worker) in the WebView, and the C++ side keeps FFT/analysis off the
  audio thread as today; nothing on the audio path touches the WebView.

## Integration shape

JUCE owns `main` and the editor; the WebView is embedded as a `juce::WebBrowserComponent`
in the plugin editor and loads the bundled UI from a **local resource origin** (no remote
URL — works offline). The C++↔JS contract uses JUCE's built-in WebView bridge:

```cpp
// PluginEditor.cpp — embed the WebView, wire the native bridge, load bundled UI
webView = std::make_unique<juce::WebBrowserComponent>(
    juce::WebBrowserComponent::Options{}
        .withNativeIntegrationEnabled()
        // C++ -> JS: push spectrum frames / round events up to the UI
        .withResourceProvider(serveBundledUiAssets)         // local origin, offline
        // JS -> C++: guesses, parameter changes, source/bypass down to the DSP
        .withNativeFunction("commitGuess", [this](auto args, auto complete) {
            processor.onGuessCommitted(args);                 // -> game/DSP control path
            complete({});
        }));
addAndMakeVisible(*webView);
webView->goToURL(juce::WebBrowserComponent::getResourceProviderRoot()); // index.html
```

- **C++ → JS (spectrum & round events):** the editor pushes each analysed magnitude
  frame and round-state event into the WebView via
  `emitEventIfBrowserIsVisible(...)` (or `evaluateJavascript`); the canvas scope reads
  the latest frame in its `requestAnimationFrame` draw loop. The WebView, not the audio
  thread, drives its own redraws.
- **JS → C++ (control path):** UI actions (commit a guess, switch source, change trim,
  A/B bypass) call registered native functions, which hand the change to the
  [game ↔ DSP control contract](#game--dsp-control-contract) below.
- **Same front-end as the browser build:** the JS talks to a thin **transport** seam — in
  the browser it drives [Web Audio](web.md) directly (pink-noise + filter in an
  `AudioWorklet`); in the plugin the same seam calls the native bridge so the C++ DSP does
  the audio. The scope, HUD, scoring display, and arcade juice above that seam are
  byte-for-byte identical.

> ✅ **No third-party runtime license needed.** The WebView is OS-native (WKWebView /
> WebView2) and the host framework is JUCE (already licensed for distribution). There is
> **no separate UI-framework distribution license** to clear — the *end-user product*
> license is still owned by the [licensing spec](licensing.md) (JUCE-native product
> unlocking), and is a distinct concern.

## Game ↔ DSP control contract

The [integration shape](#integration-shape) above only specifies **one direction** of the
layer crossing — the DSP pushes spectrum frames *up* to the WebView scope. The **control
direction** (game logic *down* into the audio-thread DSP) is the other half of the
contract and is specified here.

- **Round state machine ownership.** The round SM
  ([gameplay → round state machine](gameplay.md#round-state-machine)) is **game-state
  logic**, not audio. It lives in the **WebView UI (JS) on the message thread**, **not**
  on the audio thread. The DSP Core is a dumb executor: it filters,
  generates pink noise, and produces spectrum frames; it does not own game flow.
- **What crosses down.** On **HIDE**, the game logic must hand the DSP: the new **target
  frequency** (drawn by the [target RNG](dsp.md#target-frequency-rng)) and the level's
  **(Q, gain)** ([level mapping](dsp.md#level--q-gain-mapping)). On a **source switch** or
  **trim** change, the new source/trim. On **bypass A/B**, the boost on/off.
- **Real-time-safe hand-off.** This control path crosses *onto* the audio thread, so it is
  bound by the same [RT rules](dsp.md#real-time-safety-non-negotiable) as the spectrum
  path: **no locks, no allocation** on the audio thread. Pass parameter changes via the
  same class of mechanism as the DSP→UI path (lock-free single-writer queue or
  double-buffered snapshot), with the DSP applying them at block boundaries and
  **smoothing** them ([dsp → smoothing](dsp.md#peaking-eq-filter)) to stay click-free.

**Who draws the target (defined):** **game logic owns the seed and the draw.** The RNG
is a **pure function** in DSP-Core code (`(seed, roundIndex, bounds) → targetHz` — so the
same code can run server-side for ranked recompute), but it is *called* by the game
logic on the UI/message thread at HIDE; only the resulting `(targetHz, Q, gainDb)`
crosses down to the audio thread. The DSP never self-draws — that's what keeps ranked
rounds [seed-deterministic](dsp.md#-cross-spec-conflict--content-aware-selection-vs-server-side-anti-cheat).

**Hand-off primitive (defined):** mirror the spectrum path — a **double-buffered
parameter snapshot** (a plain struct: target, Q, gain, source, trims, boost on/off,
flipped by atomic index). The game writes a complete snapshot; the DSP picks it up at
the next block boundary and **smooths** toward it. One mechanism for every control
change keeps the RT audit surface tiny.

**Round-advance trigger (defined):** **commit** is the only edge — handled in the
WebView UI (JS) on the message thread: commit (native call down) → score/tier computed
(pure math, game-side) → SCORE beat (reveal, XP/streak update on the JS game state) →
auto-advance to the next HIDE (new draw, new snapshot down). The audio thread never
drives game flow.

## Parameter tree & host-facing state

JUCE owns the parameter tree and the DAW-facing plugin state. Two host contracts are
referenced across the docs but never defined; both are specified (as stubs) here.

### DAW automation surface

**Defined (baseline): a deliberately minimal surface.** FreqHunter is a *game*, not a
mixing EQ — automating game state from the DAW makes no sense, so the tree exposes only
the audio-utility controls a track needs:

| Parameter | Type / range | Default | Notes |
| --- | --- | --- | --- |
| `bypass` | bool | off | Mapped to the **host's standard bypass** param where the format supports it. This is plugin bypass, *not* the in-game A/B (which is game state, below). |
| `sourceSelect` | choice: Insert / Pink noise | Insert | The [locked source select](dsp.md#audio-source--locked). Exposed so a template/session can pin it. |
| `inputTrim` | −36…+12 dB | 0 dB | The [gain-staging](dsp.md#input-gain-staging--headroom) trim. |
| `noiseTrim` | −36…0 dB | −19 dB | Pink-bed level (default sits in the green zone). |

**Explicitly not exposed:** level / XP / score / streak (global progression, not
per-session — see [persistence](#persistence--progression--locked)), the in-game
audition/A/B/commit actions (game interactions, not automation targets), and auto-gain
enable (a UI toggle; automating it mid-round would alter the cue). If a format demands a
non-empty automatable set beyond `bypass`, the four above are the whole contract.

### Per-instance state (`getState` / `setState`)

Separate from the [global progression profile](#persistence--progression--locked): a DAW
saves/restores each plugin instance with the session. The profile spec says what does **not**
go here (progression); this defines what **does**.

**Defined (baseline):** the per-instance blob is the **parameter tree above plus the
auto-gain toggle** — i.e. `sourceSelect`, `inputTrim`, `noiseTrim`, `bypass`, and
`autoGainEnabled` — the per-track settings a user expects back when they reopen a
project. Serialize via the JUCE parameter/state mechanism with a blob version field.

Explicitly **excluded:** XP / level / streak (global, by the
[persistence rule](#persistence--progression--locked)), entitlement (the
[licensing spec](licensing.md)), and **the in-progress round** — on project reload a
**fresh round starts** (restoring a half-heard hidden target across a session reload is
worthless to the player and would complicate seed handling for nothing).

## System requirements & performance budget

**Targets (provisional — set so the build has a budget to hit; firm up against real
measurements once the tree exists):**

- **Minimum OS versions:** macOS **10.15** (Catalina — keeps notarization/hardened-runtime
  tooling simple), Windows **10 Build 1909+**. 64-bit only; macOS universal (arm64 + x86_64).
- **CPU budget:** DSP < **1%** of one core at 48 kHz/512 (a biquad + pink noise + ring-buffer
  copy is trivially cheap — treat anything more as a bug); UI (WebView canvas + FFT worker)
  < **5%** of one core while animating.
- **GPU:** whatever the OS WebView compositor needs (WKWebView / WebView2 — GPU-accelerated
  by the OS). Must run on integrated GPUs. `TODO:` measure idle vs. animating WebView GPU
  cost once the first build embeds the scope.
- **Memory:** < **100 MB** resident per instance (the WebView process + spectrum buffers
  dominate; the DSP state is negligible). `TODO:` measure the WebView's resident footprint —
  it carries an OS webview process, heavier than a pure-native UI; confirm it fits.
- **Load time:** < **500 ms** from host instantiation to first editor paint (includes
  WebView init + loading bundled assets from the local origin).
- **Binary size:** **measure before quoting.** The bundle is the JUCE wrapper plus the
  HTML/JS/CSS UI assets (small, no shipped browser engine — the WebView is the OS's).
  Record the real linked `.vst3`/`.component`/`.clap` sizes once the first build links.

## Persistence & progression 🔒 LOCKED

Progression is **global across instances**, not per-session. XP, level, and streak live
in a single user-level profile rather than baked into each plugin instance's state.

- **v1 — Local global profile:** one JSON profile in an app-support directory,
  read/written by every instance — the WebView UI serializes its JS game state to JSON
  and the C++ shell does the atomic file I/O. "Your XP follows you everywhere."
  (**First implementation:** the plugin tree's
  `ProfileStore` ([`app/`](../../app/)) realises this contract — JUCE JSON for now, same schema/merge/paths.)
- **Max-XP merge on save:** reconcile on save so two open instances can't lose
  progress.
- **Not per-instance:** don't bake progression into per-instance plugin state.
- **Versioned from v1:** the JSON profile **must carry a schema version field from the
  very first release** (e.g. `schemaVersion`). Shipping unversioned and adding it later
  is the painful path — without it, a future field change can't tell "old profile" from
  "corrupt profile," and migration has nothing to branch on. This resolves the prior
  open question to a baseline: *the schema must be versioned*; the field set it governs
  is defined in the [profile schema](#profile-schema-defined--v1-field-set) below.
- **Next (post-pitch):** an online leaderboard — see [server & database spec](server-database.md).
  Note the server's per-run **`rulesetVersion` / `rngVersion`** (see
  [anti-cheat → versioning](server-database.md#versioning--never-silently-rescore-old-runs))
  are a **separate** concern from this local `schemaVersion` — one versions the *save
  format*, the others version the *rules a run was played under*.

### Profile schema (defined — v1 field set)

`profile.json`, written atomically (below). Fields:

```json
{
  "schemaVersion": 1,
  "level": 7,            // 1–20, monotone non-decreasing
  "xpIntoLevel": 312,    // 0 ≤ x < threshold(level); floored at 0 per gameplay spec
  "lifetime": {          // monotone counters, for HUD stats & future badges
    "totalXpEarned": 4180,
    "roundsPlayed": 96,
    "bestStreak": 11,
    "tierCounts": { "perfect": 12, "good": 30, "close": 39, "miss": 15 }
  },
  "updatedAtUtc": "2026-06-09T12:00:00Z"
}
```

- **Streak is runtime state, not saved** — it resets per session (a multiplier armed
  yesterday shouldn't greet you armed today; it's heat-of-the-moment candy).
- **Earned cosmetic unlocks** (future) get a sibling field here per the
  [earned-vs-purchased split](licensing.md#where-entitlement-is-stored--separate-from-progression);
  purchased entitlement never does.
- **Migration policy:** on load, `schemaVersion <` current → migrate stepwise
  (v1→v2→…), write back at current version. `schemaVersion >` current (downgraded app) →
  read the fields we know, **don't write back** (never destroy a newer profile).
  Missing/unparseable version → treat as corrupt (below).
- **Paths:** macOS `~/Library/Application Support/FreqHunter/profile.json` · Windows
  `%APPDATA%\FreqHunter\profile.json` · Linux `$XDG_CONFIG_HOME/FreqHunter/profile.json`
  (fallback `~/.config/…`). **AUv3 caveat:** the sandbox can't reach the shared path — use
  an app-group container, accepting that AUv3 progression may be container-local
  (see [platform-specific details](#platform-specific-details)).

### Concurrent instance safety (defined)

- **Write protocol: read-merge-write + atomic rename.** On every save: re-read the file,
  **merge** (below), write to a temp file in the same directory, `rename()` over the
  original (atomic on all target platforms). No file locks — the merge makes lost
  updates harmless rather than preventing them.
- **Merge = field-wise monotone max.** "Max-XP merge" precisely: take the **greater of
  `(level, xpIntoLevel)` compared lexicographically** (level first, then XP within equal
  level), and the **max of every lifetime counter** independently. Because every field
  is monotone, merge is commutative — two racing instances converge regardless of write
  order. (So: neither "lower instance reads first" nor "last-write-wins" — *every*
  instance reads-and-merges immediately before writing, and a lost race costs at most
  one round's delta until the next save merges it back.)
- **Save points:** on every level-up, every N (~10) rounds, and editor close — cheap
  writes, small race windows.
- **Network shares / multi-machine:** out of scope — the profile is **local-only** in
  v1. Cross-machine sync is an account feature and belongs to the
  [server spec](server-database.md)'s opt-in online account, not file sync.

### Error recovery (defined)

- **Corrupted profile:** keep a `profile.json.bak` of the last good load. On parse
  failure: try `.bak`; if that also fails, move the corrupt file aside
  (`profile.json.corrupt-<date>`) and start fresh — never silently delete a file that
  might be recoverable, never crash the host over a save file.
- **Unwritable profile** (permissions, read-only dir): continue with **in-memory
  progression** + a non-blocking HUD notice ("progress can't be saved"); retry on next
  save point. No modal dialogs in a plugin.
- **Audio-thread faults:** not catchable/restartable from inside a plugin — don't try.
  The defense is upstream: the [testing spec](testing.md)'s RT-safety and sanitizer
  gates. The game (UI thread) keeps running and saving even if the host mutes a
  misbehaving instance.

## Licensing & entitlement

Whether this install has the **full plugin unlocked** (paid) or is running the **locked plugin**
is checked at load. Under the revised
[web-free / plugin-paid model](monetization.md#the-model-web-free-plugin-paid-skill-honest)
the free tier is the **browser** build (the whole 20-level game, and the trial); an installed plugin
is the **paid** product — unlicensed it runs **locked** (full game on pink noise, BOOST only),
a license unlocks your own audio (DAW insert) + extra modes + cosmetics. **There is no time-limited
plugin trial** — the browser build is the trial. The full mechanism — **JUCE-native [`juce_product_unlocking`](https://docs.juce.com/master/classjuce_1_1OnlineUnlockStatus.html)**
(RSA-signed, offline-verifiable key files) + a storefront and small signing endpoint,
activation flow, and storage — is owned by the [licensing spec](licensing.md). The shell's job:

- **Check entitlement at load** and select the **locked vs. full-plugin** surface accordingly
  (unlicensed = locked — the full game on pink noise, BOOST only; a license unlocks
  your own audio + modes + cosmetics —
  the [monetization free/paid boundary](monetization.md#the-model-in-detail-revised),
  now revised).
- **Store entitlement separately from the global profile.** License state is **not
  progression** — it must not live in the [profile JSON](#persistence--progression--locked),
  so it can't be granted by editing the save file. See
  [licensing → where entitlement is stored](licensing.md#where-entitlement-is-stored--separate-from-progression).
- **Not v1 scope** — v1's free tier is the **browser** build (no install to license);
  the paid plugin's activation lands near commercial launch, with
  [monetization](monetization.md) and the release `TODO:`s below.

## Platform-specific details

- **macOS:** sign with a **Developer ID certificate**, **hardened runtime**, and
  **notarize** every distributed build (unsigned audio plugins are effectively
  undistributable on modern macOS). Ship universal binaries (arm64 + x86_64). AAX
  additionally needs the Avid/PACE signing path before Pro Tools distribution.
- **Windows:** **Authenticode-sign** the binaries and installer — budget for an **OV/EV
  certificate** early, since unsigned installers hit SmartScreen walls that kill
  conversions on a free product. Distribution = signed installer (below). **WebView2
  runtime:** the UI uses the **Evergreen WebView2 Runtime**, preinstalled on current
  Win10/11; the installer **bootstraps it offline** (bundled Evergreen Standalone
  Installer) if absent, so the plugin's UI never depends on a network fetch. Once present,
  the plugin runs **fully offline**.
- **macOS WebView:** the UI uses **WKWebView**, part of the OS — nothing to install, and
  no network dependency. UI assets are bundled and served from a local origin, so the
  game loop runs **fully offline**; the only network touchpoints are the optional
  [online leaderboard](server-database.md) and [license activation](licensing.md) (which
  has offline grace), neither of which gates play.
- **DAW compatibility matrix (tier-1 targets):** **Reaper, Ableton Live, Logic Pro,
  Cubase, FL Studio, Studio One** — smoke-tested per release (the *how* is the
  [testing spec](testing.md#plugin-validation--host-matrix)). **Pro Tools** rides on the
  AAX lane and must get its own smoke pass before an AAX build is advertised. GarageBand
  rides on the AU work. Record per-host quirks here as they're found.
- **Sandbox restrictions:** **AUv3** runs sandboxed — file access is container-scoped, so
  the [global profile path](#profile-schema-defined--v1-field-set) must fall back to an
  app-group container there (progression may not be shared with non-sandboxed formats on
  the same machine — accepted tier-2 limitation, document it user-facing). No Mac App
  Store distribution is planned, so MAS sandbox limits don't apply. iOS/AUv3-mobile is
  future scope.

## Extensibility (keep future modes modular)

v1 is a single game mode (the round loop). The [roadmap](../roadmap.md#future-expansion-modular-optional)
anticipates future modes (campaign, challenge, endless, ranked, …) and meta-progression
(skill trees, unlocks, achievements). The architecture should keep these **optional and
modular** so they can be added without reworking the core:

- Drive modes/challenges from **data** (JSON config consumed by the WebView UI) rather
  than hard-coded flow, so new modes are largely content + config.
- Keep the **DSP Core mode-agnostic** — it filters and scores; it shouldn't know which
  mode is running.
- Gate future systems behind the **global profile** (unlocks, achievements) rather than
  per-instance state.

None of this is v1 build scope — it's a constraint on v1 decisions so the future
backlog stays cheap.

## Release & distribution

- **Version numbering (defined):** **semantic versioning** (`major.minor.patch`).
  Note this is the *release* version — distinct from the profile `schemaVersion` and the
  server's `rulesetVersion`/`rngVersion`, all of which move independently.
- **Distribution channels:** **direct download from the [site](web.md) first** — the
  free **web build** is the acquisition engine and the paid plugin is the direct download;
  no storefront required. Marketplace listings are a post-launch question, decided with
  monetization [Q10 (channel & pricing)](monetization.md#open-business-model-questions) —
  with no third-party UI-runtime license to clear ([above](#integration-shape)).
- **Update mechanism (baseline):** v1 = **manual** (site download). Post-v1: a passive
  in-app **update-available notice** (a version check against the site — no
  auto-download, no installer privileges from inside a host). Folds into the same
  consent surface as [telemetry](telemetry.md) if it phones home.
- **Build & release process:** CI builds + validators per the
  [testing spec](testing.md); signed/notarized artifacts out of CI; a release checklist
  (host-matrix smoke pass, pluginval/auval green, golden tables current) gates every tag.
- **License & EULA** — the model is 🔄 [web-free / plugin-paid](monetization.md) (free
  browser build + paid plugin; **no time-limited plugin trial** — the browser build is the trial,
  and the locked download is the in-DAW taster); still `TODO:` the EULA terms (legal review near
  launch) — the activation scheme itself is owned by the
  [licensing spec](licensing.md) (JUCE-native product unlocking).
- **Installer (defined):** macOS **signed `.pkg`** (plugins install into system folders —
  a drag-and-drop DMG can't); Windows **signed Inno Setup/MSI** installing to the
  standard VST3/CLAP paths. Both offer per-format checkboxes.

## Related

- [Overview](../overview.md) · [Design principles](../design-principles.md) · [DSP spec](dsp.md) · [UX spec](ux.md)
- [Server & database spec](server-database.md)
