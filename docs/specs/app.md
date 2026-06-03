# App Spec — Plugin Shell & Architecture

The "app" is the audio plugin itself: the host shell that DAWs load, the parameter
tree, the embedded game UI, and the persistence layer. This doc covers the overall
architecture and the **migration path** from an existing JUCE prototype to a hybrid
**JUCE + Reflex++** stack.

> Status: spec stage. The names below (`PluginProcessor`, `SpectrumComponent`, etc.)
> are **spec names for future code** — no source tree exists yet.

## Plugin formats

Ships as **VST3 / AU / AUv3 / CLAP**. A single C++ stack.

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
`schemaVersion`s) and the app-support directory path per platform. (Resolved: the schema
**is** versioned — see above.)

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

## Related

- [Overview](../overview.md) · [Design principles](../design-principles.md) · [DSP spec](dsp.md) · [UX spec](ux.md)
- [Server & database spec](server-database.md)
