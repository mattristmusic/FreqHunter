# App Spec — Plugin Shell & Architecture

The "app" is the audio plugin itself: the host shell that DAWs load, the parameter
tree, the embedded game UI, and the persistence layer. This doc covers the overall
architecture and the **migration path** from an existing JUCE prototype to a hybrid
**JUCE + Reflex++** stack.

> Status: spec stage. The names below (`PluginProcessor`, `SpectrumComponent`, etc.)
> are **spec names for future code** — no source tree exists yet.

## Plugin formats

Ships as **VST3 / AU / AUv3 / CLAP**. A single C++ stack.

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
  state, not two; ~2.5 MB binary footprint.
- **Data-driven state** — `PropertySet` → JSON serialization is built in and maps
  cleanly to `XPManager` fields; save/restore for free.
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
reads it on redraw.

> ❓ **OPEN — Reflex licensing:** confirm terms for plugin distribution before
> committing to the stack. Flag for the pitch.

## System requirements & performance budget

`TODO:` define:
- **Minimum OS versions** — e.g. macOS 10.13+, Windows 10 Build 1909+.
- **CPU budget** — target CPU use for DSP + UI (e.g. <2% on a modern quad-core at 48 kHz for both).
- **GPU requirements** — does Reflex++ GLX have a min GPU capability (e.g. OpenGL 3.2, Metal, Direct3D 11)?
- **Memory footprint** — target plugin size in RAM (e.g. <50 MB resident).
- **Plugin load time** — target initialization latency (e.g. <500 ms on typical hardware).
- **Binary size** — expected `.vst3` / `.component` / `.clap` file size (Reflex is ~2.5 MB per the spec; include all dependencies).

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
- **License & EULA** — commercial, trial, freemium, or open-source? How long is the trial? Activation/serial number scheme?
- **Installer** — direct file download, DMG (macOS), MSI (Windows), or other?

## Related

- [Overview](../overview.md) · [Design principles](../design-principles.md) · [DSP spec](dsp.md) · [UX spec](ux.md)
- [Server & database spec](server-database.md)
