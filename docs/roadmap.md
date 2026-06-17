# Roadmap

The build plan, carried over from the pitch deck. Two horizons: a **7-day workshop
sprint to a live pitch**, then **post-pitch** product milestones.

> Status: **In development**. The 7-day spike has been fully completed, and the online leaderboard backend is implemented.

## To pitch — 7 days

A spike-first plan that stands up the JUCE + WebView integration, then layers the game
on top. See [app spec](specs/app.md) for the integration details each day depends on.

| Day | Phase | Goal |
| --- | --- | --- |
| **1–2** | **SPIKE** | Embed a `juce::WebBrowserComponent` in the existing plugin editor; load a bundled `index.html` from a local origin and prove the C++↔JS bridge both ways (push a value up, call a native function down). Prove the embed + hot reload works. |
| **2–3** | **SCOPE** | Build the spectrum scope as an HTML5 `<canvas>`: log frequency axis, glowing trace, click/drag crosshair that snaps to a frequency. The playfield and demo centerpiece — and the seed of the shared browser-build UI. |
| **3–4** | **LOOP** | Wire the round loop: plant target → audition → commit → octave-distance scoring → reveal. Hold XP/level/streak as JS game state, serialized to JSON. |
| **4–5** | **JUICE** | Layer the arcade feel: scanlines, bloom on perfect, screen-shake, combo counter, level-up banner, chimes + buzzer. Live-tune via CSS/JS hot reload. |
| **5–6** | **DIFFICULTY** | Implement the 20-level Q/gain interpolation (🔒 locked: Q ascends 0.5 → 5.0 with level, per the [DSP spec](specs/dsp.md#level--q-gain-mapping)) and exponential XP wall. Sanity-check early-level feel so the demo is fun, not frustrating. |
| **6–7** | **POLISH + REHEARSE** | Tighten the first 3 levels for a clean 90-second live play-through. Prepare a recorded-clip fallback in case the live build misbehaves on the pitch machine. |

## Post-pitch milestones

- **Online leaderboard** — fully implemented reference service (`server/` directory) with Postgres migrations, daily seeds, magic-link auth, profile sync, and token-gated survival runs.
- **Marketing / web presence** — public landing site, which also **hosts the free browser
  build** (the shared UI front-end). See [web spec](specs/web.md).
- **Business Analytics Dashboard Suite** — internal + investor-facing dashboards (Metrics: DAU, adoption, retention, difficulty tuning; Revenue: MRR, ARPU, conversion, cohorts, churn). Three phases:
  - **Phase 1 (Weeks 1–3 post-launch):** MVP telemetry ingestion, basic DAU + revenue charts, Stripe sync
  - **Phase 2 (Weeks 4–6):** Level drop-off tuning insights, cohort retention curves, nightly aggregation
  - **Phase 3 (6+ weeks):** Churn prediction, A/B test tracking, optional public metrics page
  - See [business-analytics spec](specs/business-analytics.md) for full technical plan.
- **Pure-web/WASM build (future)** — the DSP Core is kept UI-decoupled so the engine stays
  portable beyond the JUCE shell (the browser build already runs it in JS). See
  [app spec](specs/app.md).

## Future expansion (modular, optional)

A backlog of systems inspired by the [design principles](design-principles.md). Each is
**optional and modular** — the architecture should support adding them without
reworking the v1 core, and each must clear the guiding question ("one more round?").
Mechanics detail for the first group is in
[gameplay → future systems](specs/gameplay.md#future-systems-post-v1).

- **Live-ops challenges** — daily challenge (shared seed for all players), weekly
  rotating objectives, limited-time event modes. The **shared daily seed** is flagged as
  the **natural first online feature** (ahead of a general free-play board): it unifies
  fair leaderboards, retention, and trivial anti-cheat in one mechanic — see
  [server & database spec → daily seed](specs/server-database.md#daily-seed--the-natural-first-online-feature).
- **Game modes** — campaign, challenge, endless, competitive, ranked, multiplayer
  experiments, community challenges, educational missions. These split across **two axes** —
  *filter-type* (what you hunt) and *play-format* (how you play it); the timed
  **[Speed Run](specs/gameplay.md#speed-run-competitive-play-format)** competitive format
  (gauntlet sweep through the locked curve; time-attack on the daily, endless for solo) is the
  first format planned beyond the standard progression. See
  [gameplay → two axes of mode](specs/gameplay.md#two-axes-of-mode--filter-type--play-format).
- **Meta-progression** — skill trees, unlock paths (modes, challenge types, themes,
  audio content), achievements.

> Scope discipline: none of the above is v1. They serve the session / long-term
> retention loops and the Competitor / Explorer / Achiever archetypes once the core
> immediate loop is proven.

## Open questions blocking decisions

These should be resolved as the relevant day arrives (details in each spec):

- ✅ Guess input — locked (prototype call, confirmed by the June 2026 playtest):
  hover-preview + **one-click** commit on desktop, drag-and-drop on touch
  ([UX](specs/ux.md#open-questions)).
- ✅ Round timing — locked (June 2026 playtest): **untimed** core loop; a clock belongs
  only to the opt-in Speed Run challenge format
  ([gameplay](specs/gameplay.md#round-state-machine)).
- ✅ Streak definition — locked (June 2026 playtest): any non-MISS tier counts (**CLOSE
  keeps a streak alive**); 1.5× from the arming round
  ([gameplay](specs/gameplay.md#streak--multiplier)).
- ✅ Reveal feedback verbosity — locked (June 2026 playtest): **vague** for the casual
  core loop (marker, no ±cents readout); hidden-target recorded as the competitive-format
  direction ([UX](specs/ux.md#open-questions)).
- ✅ Miss penalty — locked (June 2026 playtest): **keep the −5**, floored at 0 within a
  level ([gameplay](specs/gameplay.md#scoring)).
- ✅ UI stack — locked (June 2026): **JUCE + embedded WebView** rendering the same
  HTML/Canvas/JS front-end as the free browser build (one UI codebase, offline-capable, no
  third-party UI-runtime license) ([app spec](specs/app.md)). None left standing.

## Related

- [Overview](overview.md) · [App spec](specs/app.md) · [Server & database spec](specs/server-database.md)
