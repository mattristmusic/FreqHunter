# FreqHunter — Documentation

This is the documentation tree for **FreqHunter**, a gamified EQ ear-training audio
plugin. The active **JUCE plugin tree** lives under [`app/`](../app/) (builds via CMake,
promoted from the Phase 4 prototype); these documents define the product it's growing
into — the hybrid JUCE + WebView stack (the plugin hosts the same HTML/Canvas/JS UI as
the free browser build) and most systems remain spec-only.

## How the docs are organized

| Document | Purpose |
| --- | --- |
| [overview.md](overview.md) | **Design source of truth.** Concept, game loop, scoring, difficulty progression, aesthetic. Read this first. |
| [design-principles.md](design-principles.md) | The **decision lens**: design hierarchy, player journey, retention loops, archetypes, the "one more round?" test. |
| [roadmap.md](roadmap.md) | Build plan: the 7-day workshop sprint to pitch + post-pitch milestones + future expansion. |
| [business-planning.md](business-planning.md) | **Operations & go-to-market decisions**: branding, domain, hosting, legal (ToS/Privacy), marketing, distribution, launch readiness, support, accessibility, localization. Complements product specs. |
| [specs/gameplay.md](specs/gameplay.md) | **Authoritative mechanics:** round state machine, scoring math, streak/XP economy, level progression. |
| [specs/dsp.md](specs/dsp.md) | DSP Core: peaking EQ filter, target-frequency RNG, level→(Q,gain) mapping, audio source, real-time safety. |
| [specs/app.md](specs/app.md) | Plugin application shell: JUCE host, parameter tree, plugin formats, WebView UI embedding, persistence. |
| [specs/ux.md](specs/ux.md) | User experience: interaction model, HUD layout, controls, feedback, player flows. |
| [specs/web.md](specs/web.md) | Marketing / landing website **+ host of the free playable browser build**. |
| [specs/server-database.md](specs/server-database.md) | Online leaderboard backend (API + database), **email-gated** entry. Post-pitch milestone. |
| [specs/monetization.md](specs/monetization.md) | Business model (🔄 revised — **web-free / plugin-paid**, free tier de-capped): the free browser build is the whole 20-level game; the paid plugin adds DAW insert + additional modes (CUT) + cosmetics (capability/content/identity, not level count); free **email-gated** leaderboard for stickiness; rejected mechanics; open questions. Not v1. |
| [specs/licensing.md](specs/licensing.md) | Entitlement mechanism: how a copy is unlocked (locked plugin / licensed — no time-limited trial, the browser build is the trial) via JUCE-native product unlocking (RSA-signed key files); where license state is stored (separate from progression). |
| [specs/testing.md](specs/testing.md) | Verification strategy: unit tests for scoring/curve math, DSP correctness, real-time-safety checks, plugin validators, regression. |
| [specs/golden-tables.md](specs/golden-tables.md) | Frozen reference values (ruleset v1) for the XP/Q/gain curves — what the unit tests pin against. |
| [specs/telemetry.md](specs/telemetry.md) | Curve-tuning metrics: guess-error/tier/time-to-commit/drop-off to tune the fixed curve (not runtime DDA). Spec stage. |
| [specs/business-analytics.md](specs/business-analytics.md) | **Analytics dashboard suite** (post-launch, phased): metrics (DAU, adoption, retention, level drop-off) and revenue (MRR, ARPU, cohorts, churn) dashboards for internal team + investors. Telemetry collection, Supabase schema, Stripe integration, Next.js frontend. Three phases: MVP (weeks 1–3), Advanced (weeks 4–6), Predictive (6+). |
| [design/design-system.md](design/design-system.md) | Visual design system: palette, typography, motion, component language. |
| [design/wireframes/README.md](design/wireframes/README.md) | Screen-by-screen wireframes. |
| [pitch/freq_hunter_spec.html](pitch/freq_hunter_spec.html) | The styled HTML pitch deck (spec v0.3 — refreshed June 2026 to match the locked specs). The presentation artifact. |
| [playtests/README.md](playtests/README.md) | Interactive browser playtest harnesses for the spec's "feel" questions (Web Audio + canvas, no build) — **all five signed off June 2026**; the harness now plays the locked rules. Decision-driving probes — not the shipping app. |

## Source of truth & conventions

- **[overview.md](overview.md) + the per-area specs are authoritative.** The HTML
  pitch deck (`pitch/freq_hunter_spec.html`) is the rendered presentation; when it
  and the Markdown disagree, the Markdown is canonical (it's the maintained copy).
- Each spec marks decisions as **🔒 LOCKED** or **❓ OPEN**. Don't resolve open
  questions unilaterally — raise them.
- `TODO:` markers flag content that hasn't been written yet. Filling them in is
  expected work, not an oversight to paper over.

## Status legend

Specs use these tags inline:

- **🔒 LOCKED** — decided; change only with explicit sign-off.
- **❓ OPEN** — undecided; needs a call before implementation.
- **TODO** — not yet specified.
- **v1** / **post-pitch** — scope/milestone markers.
