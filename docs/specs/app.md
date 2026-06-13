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

**Format tiers (defined):**

- **Tier-1 (well-tested, launch-blocking):** **VST3** (macOS + Windows) and **AU**
  (macOS). These cover the overwhelming majority of target DAWs and are the formats the
  [host matrix](#platform-specific-details) smoke-tests every release.
- **Tier-2 (shipped, best-effort):** **AUv3** (sandboxed — see the persistence-path
  constraint in [platform-specific details](#platform-specific-details)) and **CLAP**.
  A tier-2 bug never blocks a release of tier-1.
- **Who provides what:** all four wrappers come from **JUCE** (CLAP via the
  `clap-juce-extensions` shim) — per the warning above, **Reflex is not assumed to
  contribute any plugin-format support**; it only renders the UI inside the JUCE editor.
- **Not shipped:** **AAX** is not in the format list, which means **no Pro Tools** —
  an accepted gap for v1 (AAX requires an Avid signing relationship); revisit if demand
  shows up post-launch.

`TODO:` (pre-release) verify per-OS-version quirks in the host matrix — notably AUv3
sandbox behavior on older macOS — and record findings in
[platform-specific details](#platform-specific-details).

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

> ⚠️ **Checked against the API reference (`Reflex++.html`, June 2026) — tutorial symbols
> confirmed absent.** `ReflexTargetLibrary`, `Bootstrap::Global global;`,
> `REFLEX_BOOTSTRAP_TYPE_APP`, `CreateReflexView()`, and `embedAndTrackSize()` appear
> **nowhere in the reference** — they exist only in the *Reflex JUCE integration
> tutorial*. What the reference *does* confirm:
>
> - The **library-mode path is real**: "lower-level modules can be embedded into existing
>   host architectures and initialised independently, allowing integration into other
>   frameworks such as JUCE" (Framework vs library).
> - `System::Window` and `GLX::WindowClient` are documented types — but **no
>   native-parent (HWND/`NSView`) embed call is documented**, so the actual editor-embed
>   API must come from the tutorial/headers.
> - The documented bootstrap global is the lowercase **instance** `Bootstrap::global`
>   (`AcquireProperty<T>(Bootstrap::global, "id")`); the capitalised
>   `Bootstrap::Global global;` declaration above is unconfirmed.
> - For init without owning `main` (our case), the reference recommends
>   `Reflex::Detail::Module` for explicit module-init order and "prefer explicit
>   initialisation over global construction"; it also warns **multi-instance plugin**
>   environments need once-only setup care.
>
> So the snippet stays **illustrative**; pin the real symbols against the tutorial ZIP /
> headers during the [day-1 spike](../roadmap.md).

> 🔧 **Canvas is not immediate-mode — the scope must drive its own redraws.** GLX canvas
> callbacks (`SetCanvas` / `SetColourCanvas` / `SetGraphicCanvas`) are **not invoked every
> frame**; they build cached VBO geometry that is reused until something changes. Pushing a
> new spectrum property into the scope **does not** refresh the display on its own — the
> game must call `Redraw()` on the scope object to re-run the draw lambda (typically from
> `OnClock()` for a continuously-animating trace). This is the concrete shape of the
> DSP→UI spectrum contract. Note also: **for UI completion/animation timing use GLX clocks**
> (`GLX::CreateAnimationClock` / `GLX::Object::OnClock`), **not** `Async::CreateClock`/
> `CreatePeriodic`, which the reference explicitly warns against in UI code.

> ✅ **RESOLVED — Reflex licensing (June 2026):** terms for plugin distribution were
> confirmed directly with the Reflex team; the stack is cleared to commit. `TODO:` file
> the written terms with the release records when the paperwork lands. (This is the
> *runtime-distribution* right for Reflex — distinct from the *end-user product*
> license, which is the [licensing spec](licensing.md).)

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

**Round-advance trigger (defined):** **commit** is the only edge — handled on the UI
thread: commit → score/tier computed (pure math, game-side) → SCORE beat (reveal,
XP/streak update on the Reflex `PropertySet`) → auto-advance to the next HIDE (new draw,
new snapshot down). The audio thread never drives game flow.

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
  copy is trivially cheap — treat anything more as a bug); UI (Reflex GLX + FFT worker)
  < **5%** of one core while animating.
- **GPU:** whatever Reflex GLX minimally requires — `TODO:` (verify against Reflex docs;
  assume OpenGL 3.2 / Metal / D3D11-class until confirmed). Must run on integrated GPUs.
- **Memory:** < **100 MB** resident per instance (the spectrum buffers and GPU atlases
  dominate; the DSP state is negligible).
- **Load time:** < **500 ms** from host instantiation to first editor paint.
- **Binary size:** **measure before quoting** — the **~2.5 MB** Reflex figure used in this
  spec is an unverified estimate (the API reference only states "small binaries, low memory
  usage"). Record the real linked `.vst3`/`.component`/`.clap` sizes once the first build links.

## Persistence & progression 🔒 LOCKED

Progression is **global across instances**, not per-session. XP, level, and streak live
in a single user-level profile rather than baked into each plugin instance's state.

- **v1 — Local global profile:** one JSON profile in an app-support directory,
  read/written by every instance via Reflex Data `PropertySet` → JSON. "Your XP
  follows you everywhere." (**First implementation:** the prototype's Phase 4
  `ProfileStore` realises this contract — JUCE JSON for now, same schema/merge/paths.)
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

Whether this install has the **full plugin unlocked** (paid/trial) or is running the
**plugin demo** is checked at load. Under the revised
[web-free / plugin-paid model](monetization.md#the-model-web-free-plugin-paid-skill-honest)
the free tier is the **browser** build; an installed plugin is the **paid** product —
unlicensed it runs a limited **demo**, a license unlocks the full game + DAW insert + modes.
The full mechanism — provider (**[IndieKey](https://indiekey.io/)**), activation flow, offline
grace, and storage — is owned by the [licensing spec](licensing.md). The shell's job:

- **Check entitlement at load** and select the **demo vs. full-plugin** surface accordingly
  (unlicensed = the limited demo; a license unlocks the full game + insert + modes —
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
  undistributable on modern macOS). Ship universal binaries (arm64 + x86_64).
- **Windows:** **Authenticode-sign** the binaries and installer — budget for an **OV/EV
  certificate** early, since unsigned installers hit SmartScreen walls that kill
  conversions on a free product. Distribution = signed installer (below).
- **DAW compatibility matrix (tier-1 targets):** **Reaper, Ableton Live, Logic Pro,
  Cubase, FL Studio, Studio One** — smoke-tested per release (the *how* is the
  [testing spec](testing.md#plugin-validation--host-matrix)). **Pro Tools is excluded**
  (no AAX — see [plugin formats](#plugin-formats)). GarageBand rides on the AU work.
  Record per-host quirks here as they're found.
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

- Drive modes/challenges from **data** (Reflex Data `PropertySet`s) rather than
  hard-coded flow, so new modes are largely content + config.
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
  within the Reflex licensing terms already confirmed ([above](#integration-shape)).
- **Update mechanism (baseline):** v1 = **manual** (site download). Post-v1: a passive
  in-app **update-available notice** (a version check against the site — no
  auto-download, no installer privileges from inside a host). Folds into the same
  consent surface as [telemetry](telemetry.md) if it phones home.
- **Build & release process:** CI builds + validators per the
  [testing spec](testing.md); signed/notarized artifacts out of CI; a release checklist
  (host-matrix smoke pass, pluginval/auval green, golden tables current) gates every tag.
- **License & EULA** — the model is 🔄 [web-free / plugin-paid](monetization.md) (free
  browser build + paid plugin); still `TODO:` the EULA terms (legal review near launch) and
  the plugin trial length — the activation scheme itself is owned by the
  [licensing spec](licensing.md) (IndieKey).
- **Installer (defined):** macOS **signed `.pkg`** (plugins install into system folders —
  a drag-and-drop DMG can't); Windows **signed Inno Setup/MSI** installing to the
  standard VST3/CLAP paths. Both offer per-format checkboxes.

## Related

- [Overview](../overview.md) · [Design principles](../design-principles.md) · [DSP spec](dsp.md) · [UX spec](ux.md)
- [Server & database spec](server-database.md)
