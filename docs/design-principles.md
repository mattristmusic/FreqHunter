# Design Principles

The lens for **every** design decision on FreqHunter. This is not a feature spec — it's
the set of priorities and player-psychology models we evaluate features against. It is
**v1 scope** in the sense that it governs how v1 is built; the concrete *systems* it
inspires are mostly **future** (linked at the end).

> Inspiration is highly replayable **arcade / progression games**, not traditional
> educational software. Ear training is the skill being exercised, but **player
> engagement is the primary design concern.** A mechanic that improves retention and
> engagement while preserving meaningful skill acquisition is generally preferred over
> a purely educational one.

## The guiding question

> ### "Does this make the player want to play one more round?"
>
> Ask it of every proposed feature. If the answer is no, reconsider the feature —
> **regardless of its educational value.**

## Design hierarchy

When design choices compete, prioritize in this order:

1. **Fun**
2. **Replayability**
3. **Sense of progression**
4. **Skill development**
5. **Educational value**

Higher beats lower. Education is the *outcome* we engineer toward, not the lever we pull.

## Player journey

The arc we design the whole experience to carry a player along:

| Stage | The player… |
| --- | --- |
| **Discovery** | learns the basic mechanics. |
| **Competence** | develops frequency-recognition skill. |
| **Mastery** | starts predicting frequencies with increasing accuracy. |
| **Optimization** | chases higher scores, faster completion, greater precision. |
| **Prestige** | seeks achievements, unlocks, rankings, recognition. |

The v1 loop must nail **Discovery → Competence**; later stages are served by future
meta-progression (see links below).

## Core retention loops

Three nested loops, each with a target duration. v1 must deliver the **immediate loop**
convincingly; the others are increasingly future-facing.

| Loop | Shape | Target duration | v1 status |
| --- | --- | --- | --- |
| **Immediate** | Listen → Guess → Reveal → Reward → Retry | **5–20 s** | **v1 — core.** This is the round (see [gameplay](specs/gameplay.md)). |
| **Session** | Play challenge → Earn rewards → Unlock content → Continue | **5–30 min** | Partial in v1 (XP/levels); unlocks are future. |
| **Long-term** | Practice → Improve → Level up → Unlock harder content → Demonstrate mastery | **Weeks–months** | Future (skill trees, achievements, leaderboard). |

## Player motivation archetypes

Design should support multiple archetypes — different players play for different reasons:

| Archetype | Motivated by | Served by (mostly future) |
| --- | --- | --- |
| **Achievers** | XP, levels, completion, achievements | XP/levels (v1) + achievements |
| **Competitors** | high scores, rankings, challenge modes | leaderboard, ranked/challenge modes |
| **Explorers** | new mechanics, unlockable content, hidden systems | unlock paths, new modes/themes |
| **Masters** | skill, precision, expertise | difficulty depth, precision feedback |

## Flow state — a tuning goal, not a runtime system

The aim is to keep the player in the **flow channel**: challenge slightly exceeding
current skill, avoiding boredom (too easy), repetition, and frustration (too hard).

> 🔒 **LOCKED (v1):** we achieve this with the **hand-tuned fixed 20-level curve**
> (Q/gain interpolation + exponential XP wall — see [gameplay](specs/gameplay.md) and
> [dsp](specs/dsp.md)), **not** runtime dynamic difficulty adjustment. Adaptive/DDA was
> considered and **dropped for v1**: the fixed ladder is more predictable to tune,
> demo, and reason about for the pitch. Flow is a goal we tune *toward*, not a system
> that re-tunes itself at runtime. (Voluntary, player-chosen difficulty via risk/reward
> modifiers is a separate future idea — see gameplay.)

## How to use this doc

- Treat it as the **tie-breaker** when specs or features conflict.
- New features should name which **archetype(s)** and **loop(s)** they serve, and pass
  the guiding question.
- Keep v1 lean: most systems below are **future**. Adding scope must clear the hierarchy
  *and* the guiding question, not just "it'd be educational."

## Future systems these principles point to

Captured as **future / vision** (out of v1 scope), each detailed where it belongs:

- **Risk vs. reward** modifiers, **combo** expansion, **meta-progression** (skill trees,
  unlock paths), and **achievements** → [gameplay spec → Future systems](specs/gameplay.md#future-systems-post-v1).
- **Daily / weekly / limited-time events** and **future game modes** (campaign,
  challenge, endless, competitive, ranked, multiplayer, community, educational) →
  [roadmap → post-pitch & future](roadmap.md#post-pitch-milestones).
- **Online leaderboard** (Competitors/Prestige) → [server & database spec](specs/server-database.md).

## Related

- [Overview](overview.md) · [Gameplay spec](specs/gameplay.md) · [Roadmap](roadmap.md)
