# web/ — the shared front-end (browser build + plugin UI)

> **One UI codebase, two surfaces.** This tree is both the free
> [browser build](../docs/specs/web.md) *and* the plugin's UI: the JUCE plugin
> ([`app/`](../app/)) bundles these files and loads them in an embedded WebView
> from a local origin (offline). The only thing that differs between the two
> surfaces is the **transport** (Web Audio vs the JUCE DSP bridge) — everything
> above that seam is identical, which is what keeps gameplay **synchronous**
> across web and plugin (app.md → integration shape).

## Layout

```
web/
  index.html              the page (canvas scope + HUD)
  styles/
    tokens.css            design tokens (the Figma↔CSS contract — design-system.md)
    app.css               layout + arcade surface treatments
  src/
    main.mjs              bootstrap: pick transport, wire engine + UI, start
    logic/                SHARED game logic (no DOM, no audio)
      rng.mjs             frozen seeded target draw  (mirrors GameLogic.h / server)
      scoring.mjs         frozen tiers + level curves (mirrors GameLogic.h / server)
      progression.mjs     XP bank, streak, profile merge
      round.mjs           the round state machine (HIDE/LISTEN/GUESS/SCORE + survival)
      spectrum.mjs        the shared log-frequency display grid
      storage.mjs         profile load/save (localStorage | JUCE bridge)
    transport/            the ONE place the two surfaces differ
      index.mjs           auto-detect + factory (inPlugin() → JUCE, else Web Audio)
      webaudio.mjs        browser: pink noise → peaking BiquadFilter → AnalyserNode
      juce.mjs            plugin: control + spectrum over JUCE's WebView event bridge
    ui/
      scope.mjs           canvas spectrum + one-click guessing
      hud.mjs             level / XP / streak / health / tier feedback / GAME OVER
  test/
    parity.test.mjs       the synchrony gate (see below)
```

## The synchrony guarantee

The game *rules* (seed→target RNG, octave-distance tiers, XP/level curves, Speed
Run scoring) are frozen and exist in **three** implementations that must agree:

- **C++** — [`app/Source/GameLogic.h`](../app/Source/GameLogic.h) (the plugin)
- **TypeScript** — [`server/src/game`](../server/src/game) (the leaderboard recompute)
- **JavaScript** — [`web/src/logic`](src/logic) (this front-end — browser *and* plugin UI)

All three are pinned against the **same** frozen fixtures
([`server/test/fixtures/rng-v1.json`](../server/test/fixtures/rng-v1.json)). The
plugin and the browser run the identical `web/src/logic`, so they can't drift
from each other; the fixtures stop any of the three drifting from the others.

```sh
node web/test/parity.test.mjs     # zero deps; runs in CI (the `web` job)
```

A change to the draw or scoring is a **version bump** (new `rng2.mjs` +
fixture), never an edit in place — same rule as the C++/server.

## Running

- **Browser build:** serve the folder over http and open `index.html` (ES
  modules need http, not `file://`), e.g. `python3 -m http.server` from `web/`.
  Click **insert coin** (browsers gate audio until a gesture) and hunt.
- **Plugin:** built automatically — `app/`'s CMake bundles this tree as binary
  data and the editor serves it from a local origin (no network). See
  [`app/README.md`](../app/README.md).

## The transport contract

Both backends implement the same small interface (`transport/index.mjs`):
`init()`, `setBoost(targetHz, q, gainDb)`, `setBoostActive(on)`,
`setSource('pink'|'insert')`, `setPinkTrimDb(db)`, `readSpectrum(out)` (fills the
shared log grid). The round engine draws the target and computes `(Q, gain)`,
then hands them **down**; the transport only makes sound and reports spectrum —
it never scores. In the plugin the C++ DSP does the audio and pushes spectrum
frames up; in the browser Web Audio does both.
