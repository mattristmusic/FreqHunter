# CLAUDE.md

Guidance for AI assistants (Claude Code and others) working in this repository.

## What this repository is

**FreqHunter** is a planned **gamified EQ ear-training audio plugin** — an arcade-styled
game where the plugin hides an EQ boost at a secret frequency and the player hunts it down
on a spectrum display, banking XP across 20 levels of increasing difficulty.

> ⚠️ **Current state: JUCE plugin & Leaderboard server in development.** The repository contains the
> active **JUCE plugin tree** under [`app/`](app/) — `GamifiedEQAudioProcessor` (DSP + analyzer),
> `GamifiedEQAudioProcessorEditor` (hosts the WebView), `ProfileStore`, `GameLogic.h`. It has a **committed CMake build**
> (fetches JUCE; VST3/AU/AAX/Standalone — see [Development workflow](#development-workflow)).
> The **UI has been swapped to the embedded WebView** (`JUCE_WEB_BROWSER=1`): the editor hosts a
> `juce::WebBrowserComponent` running the shared HTML/Canvas/JS front-end in [`web/`](web/) — the
> **same UI as the free browser build**. ✅ WebView is verified in AU-format testing. The online leaderboard backend (`server/`) is
> **fully functional** (daily seeds, server-side anti-cheat recompute, magic-link auth, profile sync, and survival run support).
> Before referencing a class as "present," check whether it actually exists in `app/` or `web/`, or is still a spec name.

### Repository contents

| Path | Purpose |
| --- | --- |
| `README.md` | Entry point: pitch, status, and links into the docs. |
| `CLAUDE.md` | This file. |
| `app/` | **The active JUCE plugin tree**: `GamifiedEQAudioProcessor` (DSP + analyzer, supports master muting), `GamifiedEQAudioProcessorEditor` (hosts the WebView, bridges control events and spectrum analysis), `ProfileStore`, `GameLogic.h` (pure gameplay rules, C++ `SurvivalRun` struct). **Builds via CMake** (VST3/AU/AAX/Standalone; `JUCE_WEB_BROWSER=1`, bundles `web/index.html`). ✅ Verified in AU-format testing; AAX is pending signing validation. See [`app/README.md`](app/README.md). **Installer building** (Windows NSIS, macOS DMG, Linux AppImage) is configured in `app/packaging/` — see [`docs/specs/installers.md`](docs/specs/installers.md). |
| `web/` | **The free browser build (the canonical playable game).** `index.html` is the self-contained arcade game (inline CSS + classic JS, no modules, no build step). Embedded in [`site/index.html`](site/index.html) via `<iframe>`. Features the Game Over conversion panel (`goPanel`), magic-link auth, profile sync, and survival gameplay. `src/logic/{rng,scoring}.mjs` mirrors `GameLogic.h` and is tested against `rng-v1.json` + `survival-v1.json` via `node web/test/parity.test.mjs`. Scope taps pre-filter (never see the boost). See [`web/README.md`](web/README.md). |
| `server/` | **Online-leaderboard backend.** Node/TypeScript REST service + Postgres migrations: daily seeds, run submission with server-side recompute, daily/all-time peak boards, magic-link (passwordless) auth, display/verified profile sync, and signed token-gated survival runs (`survival-v1`). Recompute is pinned by shared fixtures in `server/test/fixtures/rng-v1.json` + `survival-v1.json`. See [`server/README.md`](server/README.md). |
| `site/` | **Marketing landing site — wrapping the free playable game** (v1 of [`docs/specs/web.md`](docs/specs/web.md)): hand-written static HTML, no build step. `index.html` **embeds the shared [`web/`](web/) build via `<iframe>`** (one game codebase — `web/` is canonical, `site/` is the wrapper). **Minimal layout (June 2026 site feedback):** logo → embedded game (flush, the hero — iframe auto-sized via a `postMessage` height handshake, no inner scrollbar) → get the plugin (CTA — ship-ready pricing card; placeholder price/buy links) → leaderboard email-to-compete (⚠️ backend unbuilt — launch-list only); "how it works" + the pitch moved to `manual.html`. The browser build is the **complete 20-level game** (no free-tier level cap — June 2026 de-cap). **Deploy `site/` + `web/` together** (the iframe points at `../web/`). Placeholder form action + privacy page. See [`site/README.md`](site/README.md). |
| `docs/README.md` | Docs index / table of contents. |
| `docs/overview.md` | **The design source of truth** (Markdown): concept, game loop, scoring, difficulty, decisions. |
| `docs/design-principles.md` | The **decision lens**: design hierarchy, player journey, retention loops, archetypes, the "one more round?" test. |
| `docs/roadmap.md` | Build plan: 7-day workshop sprint to pitch + post-pitch milestones + future expansion. |
| `docs/specs/gameplay.md` | **Authoritative mechanics:** round state machine, scoring math, streak/XP economy, level progression. |
| `docs/specs/dsp.md` | DSP Core: filter, target RNG, level→(Q,gain), audio source, real-time safety. |
| `docs/specs/app.md` | Plugin shell & architecture: JUCE host, formats, WebView UI embed, persistence. |
| `docs/specs/ux.md` | Interaction model, HUD, controls, feedback, player flows. |
| `docs/specs/web.md` | Marketing / landing site **+ host of the free playable browser build** (web-free / plugin-paid model). |
| `docs/specs/server-database.md` | Online leaderboard backend (post-pitch milestone). |
| `docs/specs/monetization.md` | Business model (🔄 **revised June 2026 — web-free → plugin-paid, free tier de-capped**): the free **browser build is the whole 20-level game**; the **paid plugin** adds **DAW insert** + **additional modes** (flagship **CUT**) + cosmetics (capability/content/identity, not level count); **email-gated free leaderboard** for stickiness. *(Supersedes the prior "free core BOOST plugin, sell modes on top" and "capped free levels" models.)* Rejected mechanics + open questions. Not v1. |
| `docs/specs/licensing.md` | Entitlement mechanism: how a copy is unlocked (**locked plugin / licensed** — **no time-limited plugin trial**, the free browser build is the trial) via **JUCE-native product unlocking** (`juce_product_unlocking` — RSA-signed, offline-verifiable key files + a storefront and small signing endpoint; IndieKey was dropped June 2026); license state stored separately from progression. Owns the entitlement contract other specs link to. |
| `docs/specs/testing.md` | Verification strategy: unit tests (scoring/curve math), DSP correctness, real-time-safety checks, plugin validators, regression. |
| `docs/specs/golden-tables.md` | Frozen curve reference data (ruleset v1): per-level XP/Q/gain values the unit tests pin against. |
| `docs/specs/telemetry.md` | Curve-tuning metrics (guess-error/tier/time-to-commit/drop-off) to retune the fixed curve toward flow — explicitly **not** runtime DDA. Spec stage. |
| `docs/specs/business-analytics.md` | **Analytics dashboard suite (post-launch, phased):** internal + investor-facing dashboards for metrics (DAU, adoption, retention, level drop-off tuning) and revenue (MRR, ARPU, cohorts, churn). Telemetry collection via plugin/web, Supabase schema + aggregation, Stripe webhook integration, Next.js frontend. MVP (weeks 1–3) → Advanced (4–6) → Predictive (6+). See [`docs/specs/business-analytics.md`](docs/specs/business-analytics.md). |
| `docs/specs/installers.md` | **Build & distribution** — Windows NSIS, macOS DMG (with code-signing/notarization), Linux AppImage. Cross-platform CMake/CPack build targets, platform-specific scripts, code-signing workflows, distribution planning. Placeholder download links on `site/index.html` ready for CDN URLs at launch. |
| `docs/design/design-system.md` | Palette, typography, motion, visual language. Design tooling is **Figma**; these tokens are the canonical Figma↔CSS hand-off contract (the implemented `tokens.css`). |
| `docs/design/wireframes/README.md` | Screen layouts (ASCII sketch + TODO for images). |
| `docs/pitch/freq_hunter_spec.html` | The self-contained styled HTML pitch deck (v0.3 — refreshed June 2026 to match the locked specs). The presentation artifact. |
| `docs/playtests/` | **Interactive browser playtest harnesses** (Web Audio + canvas, no build) for the spec's "feel" questions — guess input, reveal verbosity, miss penalty, round timing, streak rule — **all five signed off June 2026** and locked into the specs; the toggle panel was removed after sign-off. A **second playtest pass (June 2026)** added three refinements the harness now also plays: a **health bar + GAME OVER** (distance-scaled damage, refill on level-up only — a survival layer *on top of* the unchanged scoring/XP math), **auto-advance** between rounds (no NEXT ROUND button), and a **sub-frequency roll-off** below the guessable range. Decision-driving probes, **not** the shipping app. The main rig **graduated into the shipping free build** — its locked loop now lives in the shared front-end [`web/`](web/), which [`site/index.html`](site/index.html) embeds (one game codebase). This directory is now the record of the playtest decisions. |

When the product design is in question, **read `docs/overview.md`** (and the relevant
per-area spec) — the Markdown docs are the maintained, authoritative copy. The HTML deck
at `docs/pitch/freq_hunter_spec.html` is the rendered presentation; when it and the
Markdown disagree, the Markdown wins. (The HTML is a standalone file with inline CSS —
GitHub shows it as raw markup, so download and open it in a browser to view it styled.)

## Product concept (from the spec)

The core gameplay is a four-beat loop, repeated each round:

1. **HIDE** — a peaking filter boosts one random frequency; Q and gain are set by the current level; the target stays secret.
2. **LISTEN** — player auditions the colored signal (optional A/B against bypass) on a log-scale spectrum.
3. **GUESS** — player clicks/drags on the spectrum; a crosshair snaps to a frequency; commit to lock in.
4. **SCORE** — scoring is by **octave distance** from the target (pitch-fair across the spectrum), feeding XP.

Scoring tiers: PERFECT (+100, within 1/12 octave) · GOOD (+50, within 1/3 octave) ·
CLOSE (+10, within 1 octave) · MISS (−5, beyond 1 octave). A 3-in-a-row streak arms a
1.5× XP multiplier until the next miss.

Difficulty (20 levels) cranks two knobs: filter **Q** widens→narrows (0.5 → 5.0 —
🔒 locked June 2026, ascending as the prototype built it: paired with the falling gain,
the boost becomes an ever-smaller, fainter cue to find) and **boost gain** drops
(18 dB → 0.5 dB), while the XP-to-advance wall rises exponentially (~150 → ~2500). Q and
gain should be **interpolated per-level** (linear or eased), not stepped.

Aesthetic: late-'80s arcade coin-op — phosphor glow on near-black, CRT scanlines, pixel
HUD font, vector-scope spectrum, juice (screen-shake/bloom on hits, buzzer on miss).

## Planned architecture (target stack)

The spec defines an incremental migration from an existing **JUCE prototype** to a hybrid
**JUCE + WebView** stack. Nothing is thrown away — JUCE keeps owning the plugin shell and
audio; an embedded WebView takes over the UI, rendering the **same HTML/Canvas/JS
front-end as the free [browser build](docs/specs/web.md)** (one UI codebase for web and
plugin).

Layered design:

- **JUCE — Plugin Host Shell**: VST3/AU/AAX/AUv3/CLAP wrapper, parameter tree, DAW lifecycle. Owns the window and audio. Existing `PluginProcessor` DSP lives here; hosts the WebView via `juce::WebBrowserComponent`.
- **DSP Core (C++)**: peaking EQ filter, target-frequency RNG, level→(Q,gain) mapping. Real-time-safe, decoupled from UI, portable between the JUCE/C++ plugin and the browser build's JS/WASM engine.
- **WebView — Game UI**: spectrum scope, HUD, arcade feedback. HTML5 `<canvas>` + JS, rendered by the OS-native WebView (WKWebView / WebView2). Assets bundled and served from a **local origin** (offline). C++↔JS via JUCE's WebView bridge.
- **Game State (JS)**: XP/level/streak/thresholds as a plain JS state object, serialized to JSON (`JSON.stringify`) for save/restore; the C++ shell does the file I/O.

Prototype → target component mapping:

| Prototype (JUCE) | Target stack | Role |
| --- | --- | --- |
| `PluginProcessor` | Keep in JUCE + DSP Core | Filter, audio I/O, parameter tree |
| `SpectrumComponent` | HTML5 `<canvas>` scope (JS) | Log-scale scope, click/drag guessing, glow trace |
| `XPManager` | JS game-state object → JSON | XP/level/streak, thresholds, difficulty scaling |
| `PluginEditor` | WebView root document (HTML/JS) | HUD layout, feedback, game-state coordination |

Other locked design decisions:

- **Audio source** — the player's own insert signal is primary; an internal **pink-noise generator** is a selectable source that **replaces** the host signal (same filter path, click-free switching, own trim). Detection logic is source-agnostic.
- **Persistence** — progression is **global across instances**, not per-session: a single user-level JSON profile read/written by every instance, with **max-XP merge on save** so two open instances can't lose progress. An online leaderboard (API + DB, called from the WebView UI via `fetch()`) is a **post-pitch** milestone, not v1.

Open questions: **none at the headline level** — but don't resolve per-spec tuning
TODOs unilaterally. The June 2026 playtest locked the five former feel questions:
**one-click** guess input; an **untimed** core loop (timing belongs only to a challenge
format like Speed Run); the streak rule (any non-MISS tier counts, so **CLOSE keeps a
streak alive**); **keep the −5** miss penalty; and a **vague** reveal for the casual
core loop (target marker, no ±cents readout — hidden-target is a recorded direction for
the competitive format). The **Q direction** is locked **ascending** (0.5 → 5.0 with
level, per the prototype — owner decision, June 2026), and the **UI stack** is locked to
**JUCE + an embedded WebView** running the same HTML/Canvas/JS front-end as the free
browser build (June 2026 — no third-party UI-runtime license, offline-capable). See
`docs/overview.md` → "Decisions at a glance" for the maintained locked/open list.

## Development workflow

### Infrastructure & Production Stack

🔒 **LOCKED (June 2026):**

- **Database:** [Supabase PostgreSQL](https://supabase.com/) (serverless, pay-per-request, migrations in `server/migrations/`, built-in auth + magic links, Row-Level Security for access control)
- **Backend hosting:** [Railway.app](https://railway.app/) (Node.js, pay-as-you-go, one-click deploy)
- **Payment processor:** [Stripe](https://stripe.com/) — Stripe Checkout for plugin purchases; webhook integration triggers license key generation
- **License signing:** RSA private key stored securely in Railway's managed secrets (never in code/git)

The backend in `server/` is already production-ready (all 49 tests passing). Deploy by:
1. Creating a Railway project linked to `mattristmusic/freqhunter`
2. Creating a Supabase project for the database
3. Configuring Stripe API keys in Railway secrets
4. Running migrations automatically on first deploy

No third-party UI runtime license required (JUCE + OS-native WebView). See [licensing.md](docs/specs/licensing.md#payment-processing--stripe) and [server-database.md](docs/specs/server-database.md#infrastructure--hosted-stack) for the payment and hosting technical specs.

### Git conventions

- The default branch is `main`. Do **not** commit directly to `main`; work on a feature branch and push there.
- Commit only when the user asks. Write clear, descriptive commit messages.
- Push with `git push -u origin <branch-name>`.
- Do **not** open a pull request unless the user explicitly requests one.

### Building the plugin

The plugin tree is [`app/`](app/). From `app/`:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release   # first configure fetches JUCE (network)
cmake --build build
```

Artifacts: `build/FreqHunter_artefacts/Release/` — VST3 (all platforms), AU (macOS),
AAX (macOS/Windows), Standalone. The build bundles [`web/`](web/) as binary data (the WebView UI) and uses
`JUCE_WEB_BROWSER=1`, so **Linux also needs WebKitGTK** (`libwebkit2gtk-4.1-dev libgtk-3-dev`)
on top of the usual JUCE dev packages (see [`app/README.md`](app/README.md#building)).
AU-format testing has verified the WebView build path; AAX still requires Pro Tools loading
and signing/distribution validation.
`build/` is git-ignored.
**Tests:**
- **C++:** `/Applications/CMake.app/Contents/bin/ctest --test-dir app/build` runs the Catch2 unit tests (`Tests/GameLogicTests.cpp` pins `Source/GameLogic.h` against the [golden tables](docs/specs/golden-tables.md) and verifies `SurvivalRun`).
- **Web:** `node web/test/parity.test.mjs` runs the parity tests (verifying RNG sequence and survival scoring loop against fixtures).
- **Server:** `npm test` inside the `server/` directory runs the backend vitest suite (covering auth, magic links, daily & survival recompute, and endpoints).
There is currently no CI workflow; run all three suites locally before merging.

- Keep the **DSP Core real-time-safe**: no allocations, locks, logging, or blocking calls
  on the audio thread. Move spectrum analysis and any I/O to async workers off the audio thread.
- Keep DSP **decoupled from the UI** so it stays portable between the JUCE/C++ plugin and the browser build's JS/WASM engine.
- Persisted state goes through the JSON profile contract (global, max-XP merge) — don't bake
  progression into per-instance plugin state.

## Conventions for AI assistants

- **Treat the `docs/` Markdown as the design source of truth** (`docs/overview.md` plus the
  per-area specs). The HTML deck is the presentation; the Markdown is canonical. If a request
  conflicts with the specs, surface the conflict rather than silently diverging.
- **Apply the design lens.** FreqHunter is an arcade/progression game first, educational tool
  second. Judge features by the hierarchy in `docs/design-principles.md` (Fun > Replayability >
  Progression > Skill > Education) and the guiding question: *"Does this make the player want
  to play one more round?"* Don't add educational features that fail that test.
- **Guard v1 scope.** Most documented systems (achievements, skill trees, daily/weekly, extra
  modes, risk/reward) are **future**, not v1. The v1 spine is the fixed-loop game with a
  **fixed, hand-tuned 20-level difficulty curve** — runtime adaptive difficulty (DDA) was
  considered and dropped. Don't reintroduce it or pull future systems into v1 without asking.
- **Don't invent project structure.** The active JUCE plugin tree is `app/` (builds via
  CMake) and the shared WebView UI front-end is `web/`. Verify what's actually in `app/` /
  `web/` before referencing a symbol — the C++ classes are now
  `GamifiedEQAudioProcessor` / `GamifiedEQAudioProcessorEditor` / `ProfileStore` (the
  JUCE-native `XPManager` / `SpectrumComponent` were **removed** in the WebView swap; the
  spec's `PluginProcessor` / `PluginEditor` are the conceptual roles + the file names). The
  UI/game-flow now lives in `web/src` (round engine, scope, HUD, transport).
- **Respect "locked" vs. "open" decisions** in the spec. Don't resolve open questions
  unilaterally — ask the user.
- **Keep this file current.** When code, a build system, or tooling is added, update the
  "Repository contents" and "Development workflow" sections to match reality.
