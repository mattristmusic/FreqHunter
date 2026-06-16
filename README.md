# FreqHunter

> 🎯 **A gamified EQ ear-training audio plugin.** Train your ears like an arcade
> cabinet trains your reflexes: the plugin hides an EQ boost at a secret frequency,
> you hunt it down on the spectrum, bank XP, and climb 20 levels of ever-narrower,
> ever-subtler targets.

[![status](https://img.shields.io/badge/status-in%20development%20%2B%20spec-orange)](docs/README.md)
[![spec](https://img.shields.io/badge/spec-v0.3%20locked%20decisions-blueviolet)](docs/overview.md)

---

## ⚠️ Project status

**Plugin & Leaderboard server in development.** The active **JUCE plugin tree** lives under
[`app/`](app/) (builds via CMake for VST3 / AU / AAX / Standalone). Its UI is the **embedded WebView**
running the shared HTML/Canvas/JS front-end in [`web/`](web/) — the **same UI as the free
browser build**. The WebView build is verified in AU-format testing. The online **leaderboard backend**
(`server/`) is **fully implemented** (daily seeds, server-side anti-cheat recompute, magic-link auth, display/verified profile sync, and signed token-gated survival runs). The frontend (`web/`) features the Game Over conversion panel, magic-link signup, and local-profile synchronization. Most other systems are defined in the docs below.

## The loop

Every round is a four-beat arcade loop:

1. **HIDE** — a peaking filter boosts one random frequency (Q + gain set by level); target stays secret.
2. **LISTEN** — audition the colored signal (optional A/B vs. bypass) on a log-scale spectrum.
3. **GUESS** — click/drag on the spectrum; a crosshair snaps to a frequency; commit to lock it in.
4. **SCORE** — scored by **octave distance** from the target (pitch-fair across the spectrum) → XP.

Climb 20 levels as the filter narrows (Q 0.5 → 5.0) and quiets (gain 18 dB → 0.5 dB),
with an exponential XP wall (~150 → ~2500). Late-'80s arcade coin-op aesthetic throughout.

## Documentation

Start at the **[docs index](docs/README.md)**. Key entry points:

| Doc | What's in it |
| --- | --- |
| [Overview](docs/overview.md) | Concept, game loop, scoring, difficulty — the design source of truth (Markdown). |
| [Design principles](docs/design-principles.md) | The decision lens: arcade-first ethos, retention loops, player archetypes, the "one more round?" test. |
| [Roadmap](docs/roadmap.md) | 7-day workshop sprint to pitch + post-pitch milestones + future expansion. |
| [Gameplay spec](docs/specs/gameplay.md) | Round state machine, scoring math, streak/XP economy, level progression. |
| [DSP spec](docs/specs/dsp.md) | Filter, target RNG, level→(Q,gain) mapping, audio source, real-time safety. |
| [App spec](docs/specs/app.md) | Plugin shell: JUCE host, parameters, formats, WebView UI embed, persistence. |
| [UX spec](docs/specs/ux.md) | Interaction model, HUD, feedback, player flows. |
| [Web spec](docs/specs/web.md) | Marketing / landing site. |
| [Server & database spec](docs/specs/server-database.md) | Online leaderboard backend (implemented) with magic-link auth, profile sync, and survival run anti-cheat. |
| [Monetization spec](docs/specs/monetization.md) | Business model (🔄 revised June 2026 — web-free → plugin-paid, free tier de-capped): the free browser BOOST build is the whole 20-level game; the paid plugin adds DAW insert + additional modes (flagship CUT) + cosmetics (capability/content/identity, not level count); free, email-gated leaderboard for stickiness. Not v1. |
| [Licensing spec](docs/specs/licensing.md) | Entitlement mechanism (locked plugin / licensed via JUCE-native product unlocking — no time-limited trial, the browser build is the trial); license state kept separate from progression. |
| [Testing spec](docs/specs/testing.md) | Verification strategy: scoring/curve unit tests, DSP correctness, real-time-safety checks, plugin validators. |
| [Telemetry spec](docs/specs/telemetry.md) | Curve-tuning metrics to retune the fixed difficulty curve — explicitly not runtime DDA. |
| [Design system](docs/design/design-system.md) | Palette, type, motion, visual language. |
| [Wireframes](docs/design/wireframes/README.md) | Screen layouts. |
| [Playtests](docs/playtests/README.md) | Interactive browser harnesses (Web Audio + canvas, no build) for the spec's "feel" questions — all five signed off June 2026; the harness now plays the locked rules. |
| [Pitch deck](docs/pitch/freq_hunter_spec.html) | The styled HTML spec (v0.3 — refreshed to the locked decisions, June 2026). Download + open in a browser to view. |
| [Plugin (app/)](app/README.md) | The active JUCE plugin tree: build instructions, the real classes, status vs. the specs, and how the UI maps to the WebView target stack. |

> 📄 The pitch deck is a self-contained HTML file — GitHub shows it as raw markup.
> Download it and open in a browser to see the styled version.

## Tech stack (planned)

- **JUCE** — plugin host shell (VST3 / AU / AAX / AUv3 / CLAP), parameter tree, DAW lifecycle;
  hosts the UI via `juce::WebBrowserComponent`.
- **DSP Core (C++)** — peaking EQ, target RNG, difficulty mapping; real-time-safe, UI-decoupled.
- **WebView UI (HTML / Canvas / JS)** — the game UI (spectrum scope, HUD, arcade juice),
  rendered by the OS-native WebView (WKWebView / WebView2) from the **same front-end as the
  free [browser build](docs/specs/web.md)** — one UI codebase for web and plugin, bundled and
  served from a local origin so the plugin runs offline.

See the [App spec](docs/specs/app.md) for the migration path from the JUCE prototype.

## Contributing

- Default branch is `main`; work on feature branches.
- The [docs overview](docs/overview.md) is the design source of truth — surface conflicts rather than diverging silently.
- Respect **locked** vs. **open** decisions in the specs; don't resolve open questions unilaterally.
