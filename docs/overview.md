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
narrower and subtler targets. The skills transfer directly to real mixing decisions:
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
tightens Q and drops gain) and **TRANSFER** (the skill maps to real mixing — the
actual product value).

## Scoring

Scoring is by **octave distance** from the target, so it's **pitch-fair** across the
spectrum — being 100 Hz off at 200 Hz is a disaster, but trivial at 10 kHz. Distance
bands map to four tiers:

| Tier | XP | Condition |
| --- | --- | --- |
| **PERFECT** | **+100** | within 1/12 octave (a semitone) |
| **GOOD** | **+50** | within 1/3 octave |
| **CLOSE** | **+10** | within 1 octave |
| **MISS** | **−5** | beyond 1 octave |

**Streak bonus:** three correct guesses in a row arm a **1.5× multiplier** on all
subsequent XP until the next miss. The combo counter is front-and-center HUD candy —
it's what keeps "one more round" going.

> ❓ **OPEN — Negative XP:** keep the −5 miss penalty, or does losing XP feel
> punishing enough to kill the loop? Worth play-testing both.

## Difficulty progression

Twenty levels. Two knobs get cranked as the player climbs — the filter gets
**narrower** (harder to localize) and **quieter** (harder to even hear) — while the XP
wall rises exponentially.

| Parameter | Level 1 | Level 20 | Effect on player |
| --- | --- | --- | --- |
| Q factor | 0.5 (wide) | 5.0 (narrow) | Boost localizes to a tighter band — harder to pinpoint |
| Boost gain | 18 dB | 0.5 dB | Coloration gets subtle — harder to detect at all |
| XP to advance | ~300 | ~4000 | Exponential wall — mastery takes real reps |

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

**❓ Open**

- **Guess input** — single click-to-commit, or drag-to-confirm with a hold?
- **Reveal feedback** — show exact target frequency + distance in cents, or stay vague?
- **Negative XP** — keep the −5 miss penalty?
- **Reflex licensing** — confirm terms for plugin distribution before committing the stack.

## Related specs

- [Gameplay](specs/gameplay.md) (detailed mechanics) · [DSP](specs/dsp.md) · [App / plugin shell](specs/app.md) · [UX](specs/ux.md)
- [Design system](design/design-system.md) · [Wireframes](design/wireframes/README.md)
- [Web](specs/web.md) · [Server & database](specs/server-database.md)
