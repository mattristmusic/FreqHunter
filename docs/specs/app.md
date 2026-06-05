# App Spec — Plugin Shell & Architecture

The "app" is the audio plugin itself: the host shell that DAWs load, the parameter
tree, the embedded game UI, and the persistence layer. This doc covers the overall
architecture and the **migration path** from an existing JUCE prototype to a hybrid
**JUCE + Reflex++** stack.

> Status: spec stage. The names below (`PluginProcessor`, `SpectrumComponent`, etc.)
> are **spec names for future code** — no source tree exists yet.

## Plugin formats

Ships as **VST3 / AU / AUv3 / CLAP**. A single C++ stack.

> ⚠️ **Reflex format coverage — verify.** The Reflex++ API reference documents native
> plugin support for **VST and AU only** ("Native real-time audio and plugin support
> including VST and AU"). **AUv3 and CLAP are not mentioned in the reference** — confirm
> Reflex's plugin layer actually targets them before promising all four. (In the hybrid
> stack JUCE owns the plugin wrapper, so JUCE's format support may cover the gap
> regardless — but don't assume Reflex contributes AUv3/CLAP.)

`TODO:` verify format compatibility per platform and macOS/Windows version; document any format-specific limitations or quirks (e.g. does AUv3 on older macOS have sandbox restrictions?). Define which formats are tier-1 (well-tested) vs. tier-2.

## Migration philosophy

There is already a working **JUCE prototype**. Reflex++ is modular and ships a JUCE
integration path, so **nothing is thrown away** — Reflex is adopted incrementally.
JUCE keeps owning the plugin shell and audio lifecycle; Reflex takes over the UI with
a GPU-native, hot-reloadable stack.

## Layered architecture

| Layer | Owns | Notes |
| --- | --- | --- |
| **JUCE — Plugin Host Shell** | VST3/AU/AUv3/CLAP wrapper, parameter tree, DAW lifecycle | Owns the window initially. Existing `PluginProcessor` DSP lives here. |
| **DSP Core (C++)** | Peaking EQ filter, target RNG, level→(Q,gain) mapping | Real-time-safe, UI-decoupled, portable. See [DSP spec](dsp.md). |
| **Reflex++ GLX — Game UI** | Spectrum scope, HUD, arcade feedback | GPU-rendered, no webview. Embedded via `Reflex::System::Window` in the JUCE component. |
| **Reflex++ Data — Game State** | XP, level, streak, thresholds | Introspectable `PropertySet`s, serialized to JSON for save/restore. |

## Prototype → target component mapping

| Prototype (JUCE) | Target stack | Role |
| --- | --- | --- |
| `PluginProcessor` | Keep in JUCE + DSP Core | Filter, audio I/O, parameter tree |
| `SpectrumComponent` | Reflex GLX canvas widget | Log-scale scope, click/drag guessing, glow trace |
| `XPManager` | Reflex Data `PropertySet` | XP/level/streak, thresholds, difficulty scaling |
| `PluginEditor` | Reflex GLX root view | HUD layout, feedback, game-state coordination |

## Why Reflex++ for the UI

- **Hot reload** — live stylesheet editing, no recompile; iterate the arcade look in
  real time (huge during workshop / pitch week).
- **GPU UI, no webview** — glow, scanlines, and the scope are cheap on GPU; one set of
  state, not two. (Footprint: the API reference promises only "small binaries, low memory
  usage" — the **~2.5 MB** figure used in [system requirements](#system-requirements--performance-budget)
  is our own estimate and still needs a real measurement.)
  - 🔧 **No built-in glow/bloom primitive.** Styling provides `Shadow(width; indent;
    colour)` and `InnerShadow` (coloured, blurred), opacity, and gradients — there is **no
    named `glow`/`bloom`/`blur` filter**. The phosphor glow must be *built* from a coloured
    `Shadow`, additive geometry in a `Canvas`/`ColourCanvas`, or a `GraphicCanvas` — cheap
    on GPU, but not a one-line toggle. Plan the look around the primitives that exist.
- **Data-driven state** — `PropertySet` → JSON serialization is built in
  (`Data::EncodePropertySet`/`DecodePropertySet` with `Data::kJSON`) and maps cleanly to
  `XPManager` fields; save/restore for free. Note PropertySet keys are integer IDs, so
  JSON encoding needs a key map (`Data::AcquireKeyMap` + `RegisterKey`) to emit string keys.
- **Async workers** — spectrum analysis off the audio thread; `AttachAwait` ties tasks
  to UI lifetime, so no stalls and no leaks on view destroy.

## Integration shape

From the Reflex JUCE tutorial — JUCE owns `main`, so Reflex links as
`ReflexTargetLibrary` (the path for apps that supply their own entry point):

```cpp
// Main.cpp — JUCEApplication boots Reflex's hot-reload machinery
Bootstrap::Global global;   // REFLEX_BOOTSTRAP_TYPE_APP defined

// MainComponent.cpp — embed a Reflex window in the editor, keep sizes synced
auto window = New<Reflex::System::Window>();
embedAndTrackSize(window);

// reflex_view_demo.cpp — return your root game view
GLX::Object& CreateReflexView() {
    return BuildFreqHunterHUD();   // scope + HUD + controls
}
```

The DSP pushes spectrum data to the GLX scope via a property; the scope's draw lambda
re-runs and reads it **on `Redraw()`**.

> ⚠️ **Verify against the actual tutorial — these symbols are not in the API reference.**
> `ReflexTargetLibrary`, `Bootstrap::Global global;`, `REFLEX_BOOTSTRAP_TYPE_APP`,
> `CreateReflexView()`, and `embedAndTrackSize()` are quoted from the *Reflex JUCE
> integration tutorial*, **not** the Reflex++ API reference (which documents none of
> them). Treat the snippet as illustrative until checked against the real tutorial /
> headers. One known mismatch: the reference documents a lowercase global **instance**
> `Bootstrap::global` (used as `AcquireProperty<T>(Bootstrap::global, "id")`), so the
> capitalised `Bootstrap::Global global;` declaration above needs confirming.

> 🔧 **Canvas is not immediate-mode — the scope must drive its own redraws.** GLX canvas
> callbacks (`SetCanvas` / `SetColourCanvas` / `SetGraphicCanvas`) are **not invoked every
> frame**; they build cached VBO geometry that is reused until something changes. Pushing a
> new spectrum property into the scope **does not** refresh the display on its own — the
> game must call `Redraw()` on the scope object to re-run the draw lambda (typically from
> `OnClock()` for a continuously-animating trace). This is the concrete shape of the
> DSP→UI spectrum contract. Note also: **for UI completion/animation timing use GLX clocks**
> (`GLX::CreateAnimationClock` / `GLX::Object::OnClock`), **not** `Async::CreateClock`/
> `CreatePeriodic`, which the reference explicitly warns against in UI code.

> ❓ **OPEN — Reflex licensing:** confirm terms for plugin distribution before
> committing to the stack. Flag for the pitch. (This is the *runtime-distribution* right
> for Reflex — distinct from the *end-user product* license, which is the
> [licensing spec](licensing.md).)

## Game ↔ DSP control contract

The [integration shape](#integration-shape) above only specifies **one direction** of the
layer crossing — the DSP pushes spectrum frames *up* to the GLX scope. The **control
direction** (game logic *down* into the audio-thread DSP) is the other half of the
contract and is specified here.

- **Round state machine ownership.** The round SM
  ([gameplay → round state machine](gameplay.md#round-state-machine)) is **game-state
  logic**, not audio. It lives on the UI/message thread alongside the Reflex Data
  `PropertySet`, **not** on the audio thread. The DSP Core is a dumb executor: it filters,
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

`TODO:` decide who **draws the target** — the RNG is DSP-Core code, but the *seed* must be
game-owned (ranked play needs a [seed-deterministic round](dsp.md#-cross-spec-conflict--content-aware-selection-vs-server-side-anti-cheat)).
Likely: game logic owns the seed and calls the (pure, RT-safe) RNG, then ships the
resulting target down. `TODO:` pin the exact hand-off primitive (mirror whatever the
spectrum path uses) and where round-advance is triggered (commit → SCORE → HIDE).

## Parameter tree & host-facing state

JUCE owns the parameter tree and the DAW-facing plugin state. Two host contracts are
referenced across the docs but never defined; both are specified (as stubs) here.

### DAW automation surface

`TODO:` define the **parameter tree** — the list of host-visible/automatable parameters,
their ranges, defaults, and labels. Open design question to resolve first: FreqHunter is a
*game*, not a mixing EQ, so it may intentionally expose **little or nothing** automatable
(progression is global, not per-session — see below). Candidates to decide on: **Source
select** (host / pink), **noise trim**, **bypass** (map to the host's standard bypass
param?). Level/XP/score are progression read-outs, almost certainly **not** host-automatable.
Record the decision even if it's "expose nothing but bypass" — an empty surface is still a
contract the formats need.

### Per-instance state (`getState` / `setState`)

Separate from the [global progression profile](#persistence--progression--locked): a DAW
saves/restores each plugin instance with the session. The profile spec says what does **not**
go here (progression); this defines what **does**.

`TODO:` define the per-instance state blob: likely **source select**, **noise trim**, and
**bypass A/B** — the per-track settings a user expects to persist when they reopen a
project. Explicitly **excluded:** XP / level / streak (those are global, by the
[persistence rule](#persistence--progression--locked)) and entitlement (that's the
[licensing spec](licensing.md)). `TODO:` decide whether an in-progress round is restored or
a fresh round starts on project reload (lean: fresh round).

## System requirements & performance budget

`TODO:` define:
- **Minimum OS versions** — e.g. macOS 10.13+, Windows 10 Build 1909+.
- **CPU budget** — target CPU use for DSP + UI (e.g. <2% on a modern quad-core at 48 kHz for both).
- **GPU requirements** — does Reflex++ GLX have a min GPU capability (e.g. OpenGL 3.2, Metal, Direct3D 11)?
- **Memory footprint** — target plugin size in RAM (e.g. <50 MB resident).
- **Plugin load time** — target initialization latency (e.g. <500 ms on typical hardware).
- **Binary size** — expected `.vst3` / `.component` / `.clap` file size. The **~2.5 MB**
  Reflex figure quoted in this spec is an unverified estimate (the API reference only states
  "small binaries, low memory usage") — measure the real linked footprint, including all
  dependencies, before quoting it.

## Persistence & progression 🔒 LOCKED

Progression is **global across instances**, not per-session. XP, level, and streak live
in a single user-level profile rather than baked into each plugin instance's state.

- **v1 — Local global profile:** one JSON profile in an app-support directory,
  read/written by every instance via Reflex Data `PropertySet` → JSON. "Your XP
  follows you everywhere."
- **Max-XP merge on save:** reconcile on save so two open instances can't lose
  progress.
- **Not per-instance:** don't bake progression into per-instance plugin state.
- **Versioned from v1:** the JSON profile **must carry a schema version field from the
  very first release** (e.g. `schemaVersion`). Shipping unversioned and adding it later
  is the painful path — without it, a future field change can't tell "old profile" from
  "corrupt profile," and migration has nothing to branch on. This resolves the prior
  open question to a baseline: *the schema must be versioned*; the field set it governs
  is still `TODO:` below.
- **Next (post-pitch):** an online leaderboard — see [server & database spec](server-database.md).
  Note the server's per-run **`rulesetVersion` / `rngVersion`** (see
  [anti-cheat → versioning](server-database.md#versioning--never-silently-rescore-old-runs))
  are a **separate** concern from this local `schemaVersion` — one versions the *save
  format*, the others version the *rules a run was played under*.

`TODO:` define the JSON profile **field set** (and the migration policy between
`schemaVersion`s) and the app-support directory path per platform (e.g. macOS `~/Library/Application Support/FreqHunter/`, Windows `%APPDATA%\FreqHunter\`). (Resolved: the schema
**is** versioned — see above.)

`TODO:` **concurrent instance safety** — define the race-condition prevention strategy:
- Two instances writing simultaneously (e.g. both commit a round at the same ms): use file-level locking, atomic rename, or read-modify-write?
- Network shares (user on two machines, shared profile): sync mechanism, or local-only baseline?
- Clarify: does "max-XP merge on save" mean the instance with lower XP reads the file before writing, or does it use a last-write-wins conflict resolution?

`TODO:` **error recovery:**
- Corrupted profile file — attempt recovery (e.g. read a backup), or reset to defaults?
- Permissions error (can't write profile) — warning dialog, silent fallback to in-memory state, or crash?
- DSP or audio thread crash — can we detect and restart gracefully, or propagate to host?

## Licensing & entitlement

Whether this install has **additional modes unlocked** (paid/trial) or is running the
**free core** is checked at load. Under the
[locked free-to-play model](monetization.md#the-locked-model-free-to-play-skill-honest)
the free core is the full BOOST game — entitlement gates **additional modes**, never the
core. The full mechanism — provider (**[IndieKey](https://indiekey.io/)**), activation
flow, offline grace, and storage — is owned by the [licensing spec](licensing.md). The
shell's job:

- **Check entitlement at load** and select the **free-core vs. modes-unlocked** surface
  accordingly (the free surface is the entire BOOST core; a license unlocks additional
  modes — the [monetization free/paid boundary](monetization.md#the-model-in-detail-locked),
  now locked).
- **Store entitlement separately from the global profile.** License state is **not
  progression** — it must not live in the [profile JSON](#persistence--progression--locked),
  so it can't be granted by editing the save file. See
  [licensing → where entitlement is stored](licensing.md#where-entitlement-is-stored--separate-from-progression).
- **Not v1 scope** — v1 *is* the free core build (ships unlicensed, no demo to gate);
  activation lands near commercial launch when there are paid modes to unlock, with
  [monetization](monetization.md) and the release `TODO:`s below.

## Platform-specific details

`TODO:` document per-platform considerations:
- **macOS** — code signing / notarization strategy (Developer ID certificate, hardened runtime, entitlements).
- **Windows** — SmartScreen signing, installer strategy (direct `.vst3` download vs. MSI wrapper).
- **DAW compatibility matrix** — tested hosts (Pro Tools, Logic, Ableton, Reaper, Cubase, FL Studio, etc.); flag any known issues or workarounds.
- **Sandbox restrictions** — any AUv3 sandbox concerns on iOS, or Mac App Store sandbox limits?

## Extensibility (keep future modes modular)

v1 is a single game mode (the round loop). The [roadmap](../roadmap.md#future-expansion-modular-optional)
anticipates future modes (campaign, challenge, endless, ranked, …) and meta-progression
(skill trees, unlocks, achievements). The architecture should keep these **optional and
modular** so they can be added without reworking the core:

- Drive modes/challenges from **data** (Reflex Data `PropertySet`s) rather than
  hard-coded flow, so new modes are largely content + config.
- Keep the **DSP Core mode-agnostic** — it filters and scores; it shouldn't know which
  mode is running.
- Gate future systems behind the **global profile** (unlocks, achievements) rather than
  per-instance state.

None of this is v1 build scope — it's a constraint on v1 decisions so the future
backlog stays cheap.

## Release & distribution

`TODO:` define:
- **Version numbering** — semantic versioning (major.minor.patch), or custom scheme?
- **Distribution channels** — direct download from website, Plugin Alliance, Splice, other marketplaces?
- **Update mechanism** — auto-check for updates in-app, or manual check? How are updates installed?
- **Build & release process** — CI/CD pipeline, sign-off checklist, release notes template.
- **License & EULA** — the model is 🔒 [free-to-play](monetization.md) (free core + paid
  modes); still `TODO:` the EULA terms, the mode-unlock trial length (if any), and the
  activation/serial scheme.
- **Installer** — direct file download, DMG (macOS), MSI (Windows), or other?

## Related

- [Overview](../overview.md) · [Design principles](../design-principles.md) · [DSP spec](dsp.md) · [UX spec](ux.md)
- [Server & database spec](server-database.md)
