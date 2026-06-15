# Golden Tables — Curve Reference Data (ruleset v1)

The reference values the [testing spec](testing.md)'s unit tests pin against — all 20
levels of the locked difficulty/economy curves, computed from the canonical formulas.
**The formulas are the spec; this table is their frozen evaluation.** If a spec number
changes and this table doesn't (or vice versa), CI should fail — that mismatch is the
[drift alarm](testing.md#what-to-unit-test-against-the-canonical-specs) working.

> **Retune rule:** any change to these values is a curve retune — bump this table *and*
> the server's [`rulesetVersion`/`rngVersion`](server-database.md#versioning--never-silently-rescore-old-runs)
> in lockstep, and keep the old table as a frozen reference
> ([testing → regression](testing.md#regression--the-difficulty-curve)). This file is
> **ruleset v1**.

## Formulas (canonical owners)

| Curve | Formula | Owner |
| --- | --- | --- |
| XP-to-advance | `threshold(L) = 150 × r^(L−1)`, `r = (2500/150)^(1/19) ≈ 1.1595989914`, rounded to whole XP | [gameplay → XP economy](gameplay.md#xp-economy--level-progression) |
| Q factor | `Q(L) = 0.5 + (L−1)/19 × (5.0 − 0.5)` — 🔒 ascending (wide → narrow) | [dsp → level mapping](dsp.md#level--q-gain-mapping) |
| Boost gain | `gain(L) = 18 + (L−1)/19 × (0.5 − 18)` dB | [dsp → level mapping](dsp.md#level--q-gain-mapping) |

Q/gain are linear in level index (the eased-curve question is still an open A/B —
re-derive this table if easing lands). Values below to 4 decimals; tests should compute
from the formulas and compare within an epsilon (≤ 1e-4 for Q/gain, exact for XP).

## The table (levels 1–20)

| L | XP to advance | Q | Gain (dB) |
| --- | --- | --- | --- |
| 1 | 150 | 0.5000 | 18.0000 |
| 2 | 174 | 0.7368 | 17.0789 |
| 3 | 202 | 0.9737 | 16.1579 |
| 4 | 234 | 1.2105 | 15.2368 |
| 5 | 271 | 1.4474 | 14.3158 |
| 6 | 315 | 1.6842 | 13.3947 |
| 7 | 365 | 1.9211 | 12.4737 |
| 8 | 423 | 2.1579 | 11.5526 |
| 9 | 490 | 2.3947 | 10.6316 |
| 10 | 569 | 2.6316 | 9.7105 |
| 11 | 659 | 2.8684 | 8.7895 |
| 12 | 765 | 3.1053 | 7.8684 |
| 13 | 887 | 3.3421 | 6.9474 |
| 14 | 1028 | 3.5789 | 6.0263 |
| 15 | 1192 | 3.8158 | 5.1053 |
| 16 | 1383 | 4.0526 | 4.1842 |
| 17 | 1603 | 4.2895 | 3.2632 |
| 18 | 1859 | 4.5263 | 2.3421 |
| 19 | 2156 | 4.7632 | 1.4211 |
| 20 | 2500 | 5.0000 | 0.5000 |

Cold start → level-20 cap costs **14,725 XP** across the L1–19 walls (level 20's 2500 is
the cap bar, never cleared — [gameplay → end state](gameplay.md#end-state)).

## Scoring constants (for the same test suite)

From [gameplay → scoring](gameplay.md#scoring) — boundaries **inclusive, tightest-first**:

| Tier | XP | Octave-distance band |
| --- | --- | --- |
| PERFECT | +100 | `d ≤ 1/12` |
| GOOD | +50 | `1/12 < d ≤ 1/3` |
| CLOSE | +10 | `1/3 < d ≤ 1` |
| MISS | −5 | `d > 1` |

Streak: 3 consecutive non-MISS arms flat **1.5×** from the arming round; MISS resets.
RNG bounds: **60 Hz – 14 kHz**, octave-uniform, consecutive-target de-dup at **1/3
octave** (exactly 1/3 away is allowed) — [dsp → target RNG](dsp.md#target-frequency-rng).

## Related

- [Testing spec](testing.md) (the tests that consume this) ·
  [Gameplay spec](gameplay.md) · [DSP spec](dsp.md)
