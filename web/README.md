# web/ — the free browser build (the canonical playable game)

> **The playable game, one self-contained file.** [`index.html`](index.html) is the
> arcade game restored from the June 2026 build: hand-written HTML with **inline CSS +
> classic JS — no modules, no build step**, so it runs from any static host *and* by
> opening the file directly. [`site/index.html`](../site/index.html) embeds it via
> `<iframe>` (the marketing wrapper) — **one game, one file.**

## What's here

| Path | What it is |
| --- | --- |
| `index.html` | **The game.** Pink-noise carrier → highpass → peaking boost; log-frequency scope; XP / level / streak / health HUD; arcade SFX; health bar + GAME OVER; auto-advance. Includes the **Game Over conversion panel (`goPanel`)** that handles magic-link auth signup/login, submissions to the leaderboard, and CTA get-plugin links. It communicates with hosting pages via `postMessage` event handshakes. |
| `leaderboard.html` | **The leaderboard client** (read-only board view) — the **DAILY \| ALL-TIME** two-column layout: peak-ranked rows, reset countdown. Communicates with the live [`server/`](../server/) REST API (`GET /v1/board/daily`, `/v1/board/alltime`) if configured, or falls back to preview sample data. |
| `src/logic/rng.mjs`, `src/logic/scoring.mjs` | The frozen game rules as a **JS mirror of [`app/Source/GameLogic.h`](../app/Source/GameLogic.h)** (seeded target draw, octave-distance tiers, level curves, and the new **`survivalStep`** state processor). Pinned to the same `rng-v1.json` + `survival-v1.json` fixtures as the C++/server. |
| `test/parity.test.mjs` | The parity gate (`node web/test/parity.test.mjs`, 96 assertions) — verifies RNG seed sequences and survival economy step recomputes. |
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
