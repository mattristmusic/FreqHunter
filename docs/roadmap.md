# Roadmap

The build plan, carried over from the pitch deck. Two horizons: a **7-day workshop
sprint to a live pitch**, then **post-pitch** product milestones.

> Status: spec stage — no code yet. This is the intended sequence, not a record of
> completed work.

## To pitch — 7 days

A spike-first plan that stands up the JUCE + Reflex++ integration, then layers the game
on top. See [app spec](specs/app.md) for the integration details each day depends on.

| Day | Phase | Goal |
| --- | --- | --- |
| **1–2** | **SPIKE** | Stand up JUCE + Reflex++ integration from the tutorial ZIP. Get an empty GLX window rendering inside the existing plugin. Prove the embed + hot reload works. |
| **2–3** | **SCOPE** | Build the spectrum scope as a GLX canvas: log frequency axis, glowing trace, click/drag crosshair that snaps to a frequency. The playfield and demo centerpiece. |
| **3–4** | **LOOP** | Wire the round loop: plant target → audition → commit → octave-distance scoring → reveal. Hook XP/level/streak as a Reflex Data `PropertySet`. |
| **4–5** | **JUICE** | Layer the arcade feel: scanlines, bloom on perfect, screen-shake, combo counter, level-up banner, chimes + buzzer. Live-tune via stylesheet hot reload. |
| **5–6** | **DIFFICULTY** | Implement the 20-level Q/gain interpolation and exponential XP wall. Ship a **dev Q-direction toggle** (inverted vs. legacy ramp) to A/B the [Q-inversion hypothesis](specs/dsp.md#playtest-validate-the-q-inversion-prototype-toggle) by ear. Sanity-check early-level feel so the demo is fun, not frustrating. |
| **6–7** | **POLISH + REHEARSE** | Tighten the first 3 levels for a clean 90-second live play-through. Prepare a recorded-clip fallback in case the live build misbehaves on the pitch machine. |

## Post-pitch milestones

- **Online leaderboard** — server + database + API, called from a Reflex `Async::Worker`
  wrapping `System::HttpConnection`. Usernames,
  score submission, ranked board. Full design in
  [server & database spec](specs/server-database.md).
- **Marketing / web presence** — public landing site. See [web spec](specs/web.md).
- **Pure-Reflex build (future)** — the DSP Core is kept UI-decoupled so it stays
  portable beyond the JUCE shell. See [app spec](specs/app.md).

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
- **Reflex licensing terms for plugin distribution** — confirm before committing the
  stack ([app spec](specs/app.md)). The last one standing.

## Related

- [Overview](overview.md) · [App spec](specs/app.md) · [Server & database spec](specs/server-database.md)
