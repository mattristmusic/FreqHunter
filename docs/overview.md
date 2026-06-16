# FreqHunter — Overview

> **Design source of truth (summary level).** This document distills the product
> design from the v0.2 pitch deck
> ([`pitch/freq_hunter_spec.html`](pitch/freq_hunter_spec.html)) into maintainable
> Markdown. When the deck and this doc disagree, this doc wins. For the **detailed
> mechanics** (state machine, scoring math, XP economy, edge cases) see the
> [gameplay spec](specs/gameplay.md).

## Design philosophy

FreqHunter is designed like a replayable **arcade / progression game**, not educational
software — ear training is the skill exercised, but **engagement is the primary design
concern.** Every feature is judged against one question: *"Does this make the player
want to play one more round?"* The full lens (design hierarchy, player journey,
retention loops, archetypes) is in [design-principles.md](design-principles.md).

## Concept

FreqHunter is a **gamified EQ ear-training audio plugin** styled as a late-'80s
arcade coin-op. The plugin hides an EQ boost at a secret frequency; the player hunts
it down on a spectrum display, banks XP, and climbs 20 levels of progressively
narrower and subtler targets that are harder to pin down. The skills transfer directly to real mixing decisions:
the ear gets faster and more precise.

## The four-beat loop

Every round repeats the same loop, tight enough to be addictive and honest enough to
actually train critical listening:

| Beat | What happens |
| --- | --- |
| **1 · HIDE** | A peaking filter boosts one random frequency. Q + gain are set by the current level. The target stays secret until reveal. |
| **2 · LISTEN** | The player auditions the colored signal, with an optional A/B against bypass, on a logarithmic spectrum. |
| **3 · GUESS** | The player clicks/drags on the spectrum; a crosshair snaps to a frequency; they commit to lock the answer. |
| **4 · SCORE** | Distance in octaves → XP. Streak multiplier applies. Target is revealed, next round loads. |

Two meta-beats wrap the loop: **PROGRESS** (XP banks toward the next level; level-up
narrows Q and drops gain) and **TRANSFER** (the skill maps to real mixing — the
actual product value).

## Scoring

Scoring is by **octave distance** from the target, so it's **pitch-fair** across the
spectrum — being 100 Hz off at 200 Hz is a disaster, but trivial at 10 kHz. Distance
bands map to four tiers — PERFECT (+100), GOOD (+50), CLOSE (+10), MISS (−5). The
**canonical tier/XP table and band thresholds** live in the
[gameplay spec → scoring](specs/gameplay.md#scoring); this overview no longer restates
them, to keep a single source of truth.

**Streak bonus:** three correct guesses in a row arm a **1.5× multiplier** on all
subsequent XP until the next miss. "Correct" is any non-MISS tier — **CLOSE keeps a
streak alive** (🔒 locked by playtest; see the
[gameplay spec → streak](specs/gameplay.md#streak--multiplier)). The combo counter is
front-and-center HUD candy — it's what keeps "one more round" going.

> 🔒 **Negative XP — locked (June 2026 playtest):** the −5 miss penalty **stays**
> (floored at 0 within a level — see the [gameplay spec](specs/gameplay.md#scoring)).
> 🔄 **Plus (second playtest):** a miss now also lands a **[health-bar](specs/gameplay.md#health--survival-lives)
> hit** (toward a GAME OVER) — the "more punishment" the playtest wanted, layered on top of the
> unchanged −5 XP.

## Difficulty progression

Twenty levels. Two knobs get cranked as the player climbs — the filter gets
**narrower** (Q 0.5→5.0, an ever-finer needle to find) and **quieter** (gain 18→0.5 dB, harder to
even hear) — while the XP-to-advance wall rises exponentially (~150→~2500). The
**canonical numbers** live in their owning specs: the Q/gain endpoints in the
[DSP spec → level mapping](specs/dsp.md#level--q-gain-mapping), the XP curve in the
[gameplay spec → XP economy](specs/gameplay.md#xp-economy--level-progression). This
overview gives the endpoints for orientation only.

**Curve note:** interpolate Q and gain **per-level** (linear or eased), not stepped, so
the ramp feels smooth. The easing is worth A/B-testing during the workshop. See
[DSP spec](specs/dsp.md) for the mapping details.

## Aesthetic (summary)

Late-'80s arcade coin-op: phosphor glow on near-black, CRT scanlines, chunky pixel
display font, a vector-scope spectrum that *is* the game screen, and juice
(screen-shake/bloom on perfect hits, buzzer on miss). Full details in the
[design system](design/design-system.md) and [UX spec](specs/ux.md).

## Decisions at a glance

**🔒 Locked**

- **Audio source** — the player's own insert signal is primary; an internal pink-noise
  generator is a selectable source that **replaces** the host signal. ([DSP spec](specs/dsp.md))
- **Persistence** — progression is **global across instances**. v1 is a local JSON
  profile with max-XP merge on save. ([App spec](specs/app.md))
- **Difficulty model** — a **fixed, hand-tuned 20-level curve**; runtime adaptive
  difficulty (DDA) was considered and **dropped for v1**. ([Design principles](design-principles.md), [Gameplay spec](specs/gameplay.md))
- **Business model** — 🔄 **revised (June 2026): web-free → plugin-paid, free tier de-capped.**
  The **free browser build is the complete 20-level game** (pink-noise); the downloadable
  **plugin is the paid product** — a one-time purchase adding the **DAW insert** (hunt your own
  audio), the **additional modes** (flagship **CUT**), and **cosmetics**. The paywall is
  **capability + content + identity, never level count.** The **competitive leaderboard stays
  free but is email-gated** (email = the marketing list). Does **not** change v1 scope.
  *(Supersedes the prior "free full BOOST plugin, sell modes on top" and the interim "capped
  free levels" models.)* ([Monetization spec](specs/monetization.md))

- **Guess input** — 🔒 locked (prototype call, confirmed by the June 2026 playtest):
  **hover-preview + one-click commit** on desktop, drag-and-drop on touch.
  ([UX spec](specs/ux.md#open-questions))
- **Round timing** — 🔒 locked (June 2026 playtest): the core loop is **untimed**; a
  clock only makes sense as a gameplay challenge format — the opt-in competitive
  **[Speed Run](specs/gameplay.md#speed-run-competitive-play-format)** (post-v1) — never
  forced on every round. ([Gameplay spec](specs/gameplay.md#round-state-machine))
- **Streak definition** — 🔒 locked (June 2026 playtest): any non-MISS tier
  (PERFECT/GOOD/**CLOSE**) counts toward a streak; the 1.5× applies from the arming
  round onward. ([Gameplay spec](specs/gameplay.md#streak--multiplier))
- **Reveal feedback** — 🔒 locked (June 2026 playtest): **vague** for the casual core
  loop — reveal the target's position (marker), not the exact ±cents readout. The
  **hidden-target** variant is a recorded direction for the competitive
  [Speed Run](specs/gameplay.md#speed-run-competitive-play-format) format.
  ([UX spec](specs/ux.md#open-questions))
- **Negative XP** — 🔒 locked (June 2026 playtest): **keep the −5** miss penalty
  (floored at 0 within a level). ([Gameplay spec](specs/gameplay.md#scoring))
- **Health / survival bar** — 🔄 added (second playtest, June 2026): a Street-Fighter-style
  **health bar** for "more punishment" — distance-scaled damage (CLOSE chips, MISS hits hard;
  PERFECT/GOOD safe), **refills on level-up only**, and a **GAME OVER** at zero that **keeps
  level/XP** but resets the run. Layered on top of scoring — the XP/tier math is unchanged.
  ([Gameplay spec](specs/gameplay.md#health--survival-lives))
- **Auto-advance** — 🔄 added (second playtest, June 2026): the SCORE beat **auto-advances**
  after a short reveal dwell; the manual **NEXT ROUND** button is gone.
  ([UX spec](specs/ux.md#reveal--auto-advance-defined))
- **Sub-frequency roll-off** — 🔄 added (second playtest, June 2026): a range-gate high-pass
  rolls off the carrier **below the lowest guessable target**, so nothing out of guess range is
  shown or heard. ([DSP spec](specs/dsp.md#sub-frequency-roll-off--out-of-guess-range))
- **Q direction** — 🔒 locked (owner decision, June 2026): Q **ascends** with level
  (0.5 → 5.0, wide→narrow), as the prototype built it — paired with the falling gain,
  the cue gets smaller and fainter as the player climbs.
  ([DSP spec](specs/dsp.md#level--q-gain-mapping))
- **UI stack** — 🔒 locked (June 2026): **JUCE + an embedded WebView** (WKWebView /
  WebView2) rendering the **same HTML/Canvas/JS front-end as the free
  [browser build](specs/web.md)** — one UI codebase for web and plugin. JUCE keeps the
  plugin shell + audio; the WebView UI loads bundled assets from a local origin and runs
  **offline**. No third-party UI-runtime license to clear. ([App spec](specs/app.md))
- **Online leaderboard + accounts** — 🔄 **now in build (June 2026), promoted from post-pitch.**
  The [backend](specs/server-database.md) is a working reference service (Node/TS + Postgres):
  passwordless **magic-link** accounts, **daily-seed** Speed Run board, and a new **`survival-v1`**
  ranked run. **GAME OVER is the conversion moment** — the run is claimed/ranked with an
  email + handle, then a **"Get the plugin"** CTA. Ranked play is **server-replayed**: a run
  begins with a server-signed token pinning the **server-verified start profile** (so a client
  can't inflate its start level), and the board ranks by the **in-game survival score** at GAME
  OVER (health is simulated server-side only to validate where the run ends — never the ranking
  metric). Two profiles per account: **verified** (advances only from accepted recomputed runs,
  gates ranked start) and **display** (local-first continuity, never feeds ranked trust).
  Identity is unified with purchase but **entitlement stays separate** ([licensing](specs/licensing.md)).
  ([Server & database](specs/server-database.md), [Web](specs/web.md))

**❓ Open**

- None at the headline level. Remaining open items are per-spec tuning questions
  (curve easing/endpoints, target-RNG bounds/weighting, gain-staging numbers, SFX mix,
  **health pool/damage values**, sub roll-off slope),
  tracked in each spec's own open-questions section.

## Related specs

- [Gameplay](specs/gameplay.md) (detailed mechanics) · [DSP](specs/dsp.md) · [App / plugin shell](specs/app.md) · [UX](specs/ux.md)
- [Design system](design/design-system.md) · [Wireframes](design/wireframes/README.md)
- [Web](specs/web.md) · [Server & database](specs/server-database.md) · [Monetization](specs/monetization.md) (business model — web-free / plugin-paid) · [Licensing](specs/licensing.md) (entitlement via JUCE-native product unlocking) · [Testing](specs/testing.md)
