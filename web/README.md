# web/ — the free browser build (the canonical playable game)

> **The playable game, one self-contained file.** [`index.html`](index.html) is the
> arcade game restored from the June 2026 build: hand-written HTML with **inline CSS +
> classic JS — no modules, no build step**, so it runs from any static host *and* by
> opening the file directly. [`site/index.html`](../site/index.html) embeds it via
> `<iframe>` (the marketing wrapper) — **one game, one file.**

## What's here

| Path | What it is |
| --- | --- |
| `index.html` | **The game.** Pink-noise carrier → highpass → peaking boost; a log-frequency scope you click to guess; XP / level / streak / health HUD; arcade SFX; the locked second-pass refinements (health bar + GAME OVER, auto-advance, sub roll-off); the **full 20-level ladder** (no free-tier cap — the browser build is the complete game). Self-contained — the only external dependency is Google Fonts. |
| `leaderboard.html` | **The leaderboard client** (read-only board view) — the **DAILY \| ALL-TIME** two-column layout from [`server-database.md`](../docs/specs/server-database.md#board-view-defined--daily--all-time-one-screen): peak-ranked rows, podium accents, a local-time daily-reset countdown, the signed-in player's own row highlighted. Same house style as the game (inline CSS + classic JS, `file://`-capable) and the same `fh:height` embed handshake. Reads the [`server/`](../server/) REST API (`GET /v1/board/daily`, `/v1/board/alltime`) when pointed at one (`?api=` / `<meta name="fh-api-base">` / `window.FH_API_BASE`); **with no backend configured it shows clearly-labelled PREVIEW sample data** (the [leaderboard backend](../docs/specs/server-database.md) is a post-pitch milestone — not live yet). ⚠️ Not embedded into [`site/`](../site/) yet (follow-up). |
| `src/logic/rng.mjs`, `src/logic/scoring.mjs` | The frozen game rules as a **JS mirror of [`app/Source/GameLogic.h`](../app/Source/GameLogic.h)** (seeded target draw, octave-distance tiers, level curves). Pinned to the same `rng-v1.json` fixtures as the C++/server — the cross-implementation spec contract. |
| `test/parity.test.mjs` | The parity gate (`node web/test/parity.test.mjs`, 81 assertions) — runs in CI as the `web` job. |
| `styles/tokens.css` | The canonical design tokens (the Figma↔CSS contract — [design-system.md](../docs/design/design-system.md)). |

## The one gameplay rule that's easy to break

**The scope shows the carrier ONLY — the boost is heard, never seen.** In `buildAudio()`
the analyser taps **post-highpass / pre-peaking**:

```js
noiseSrc.connect(hp);
hp.connect(analyser);          // <-- tap BEFORE the boost
hp.connect(peaking); peaking.connect(master); master.connect(actx.destination);
```

If the analyser is moved after the peaking filter, the hidden boost shows up as a bump on
the scope and the game gives itself away. Don't do that.

## Keep the curve honest

`index.html`'s inline `levelQ` / `levelGain` / `xpToAdvance` and the tier table **mirror the
locked curve** in [gameplay.md](../docs/specs/gameplay.md) + [dsp.md](../docs/specs/dsp.md),
which is parity-pinned in JS at `src/logic/`. Don't fork it here — a curve change is a spec
change (and an `rngVersion`/`rulesetVersion` bump).

## Running

- **Open it:** double-click `index.html`, or serve the folder
  (`python3 -m http.server`) and open `/web/`. Click **START**, set the **VOLUME** (or
  **MUTE**), **A/B with BYPASS (?)**, then click the scope where you think the boost is hiding.
- **In the marketing page:** served beside `site/`, the landing page embeds it
  (`site/index.html` → `<iframe src="../web/">`), so **deploy `site/` + `web/` together**.

## Note on the plugin

The plugin ([`app/`](../app/)) bundles `web/index.html` and shows it in its WebView. In the
browser, this file uses the Web Audio transport; in the plugin, `PluginBridgeTransport`
uses JUCE's `window.__JUCE__` bridge (`fhControl` / `fhSpectrum`) so the C++ processor owns
the carrier/DSP and the WebView owns the HUD, scope, SFX, and game flow. This WebView path
has built and passed AU-format testing; VST3 and AAX still need their own host validation.
