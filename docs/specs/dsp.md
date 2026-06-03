# DSP Spec — DSP Core

The **DSP Core** is the real-time audio engine: the peaking EQ filter, the
target-frequency RNG, and the level→(Q, gain) difficulty mapping. It is **decoupled
from the UI** and portable between the JUCE shell and a future pure-Reflex build.

> Status: spec stage. No DSP code exists yet. This document specifies intended
> behavior; `TODO:` marks details still to be decided.

## Responsibilities

- **Peaking EQ filter** — boosts a single target frequency by the level's gain at the
  level's Q. This is the signal coloration the player hunts.
- **Target-frequency RNG** — picks the secret frequency each round.
- **Level → (Q, gain) mapping** — turns the current level (1–20) into filter parameters.
- **Source mixing** — routes either the host insert signal or the internal pink-noise
  generator through the same filter path.
- **Spectrum data** — produces analysis frames for the UI scope (off the audio thread).

The game's detection/scoring logic is **source-agnostic**: both audio paths hit one
filter, so it doesn't matter where the audio came from.

## Peaking EQ filter

- A standard **peaking / bell filter** (biquad). One band.
- Center frequency = the round's secret target.
- Gain and Q come from the level mapping (below).
- Parameter changes should be **smoothed** to avoid zipper noise / clicks, especially
  on round transitions and source switches.

`TODO:` specify filter topology and coefficient formulas (e.g. RBJ cookbook biquad),
sample-rate handling, and stereo/mono channel strategy.

## Target-frequency RNG

- Picks one random frequency per round as the hidden target.
- Should be drawn on a **logarithmic / octave-uniform** distribution so targets are
  pitch-fair (consistent with octave-based scoring), not linearly biased toward highs.
- Bounded to a sensible audible range.

`TODO:` define the frequency range (e.g. ~20 Hz–20 kHz, or a tighter musical range),
the exact distribution, and whether near-duplicate consecutive targets are rejected.

## Level → (Q, gain) mapping

Difficulty cranks two knobs across 20 levels:

| Parameter | Level 1 | Level 20 |
| --- | --- | --- |
| Q factor | 0.5 (wide) | 5.0 (narrow) |
| Boost gain | 18 dB | 0.5 dB |

- **Interpolate per-level** (linear or eased), **not stepped**, so the ramp feels smooth.
- Easing curve is worth A/B-testing during the workshop.

`TODO:` lock the interpolation function(s). Candidate: linear in level index for a
first pass; revisit with eased curves (e.g. ease-in on gain so early levels stay
forgiving). Document the exact formula once chosen.

## Audio source 🔒 LOCKED

The plugin is an insert, so the **player's own signal is the primary carrier**. An
internal **pink-noise generator** is a selectable source.

- **Replace mode:** when the noise source is active, it **replaces** the host signal
  entirely (host signal muted while active) — a clean, repeatable training bed.
- **Why pink:** flat energy per octave matches octave-based scoring; a boost reads
  ~equally at 200 Hz or 8 kHz. Repeatable, with no dependence on program material.
- **Own trim:** the noise source has its own level trim so monitoring stays sane.
- **Click-free:** start/stop and source switching must be click-free (smoothed).
- White noise is a possible later "easy mode" (brighter = high-freq targets easier).

## Spectrum analysis → UI

- The scope needs a **log-frequency spectrum** trace.
- Analysis (FFT, etc.) runs **off the audio thread** — push results to the UI via a
  property/buffer the GLX scope reads on redraw. See [App spec](app.md) for the
  Reflex data plumbing.

`TODO:` specify FFT size, window, smoothing/averaging, and the audio→UI hand-off
mechanism (lock-free ring buffer or double-buffered snapshot).

## Real-time safety (non-negotiable)

The DSP Core runs on the audio thread. On that thread:

- **No allocations**, no locks, no logging, no blocking calls, no file/network I/O.
- Pre-allocate all buffers; size them on `prepareToPlay`-equivalent.
- Move spectrum analysis and any I/O to **async workers** off the audio thread.
- Keep the core **UI-decoupled** so it stays portable between JUCE and Reflex.

## Open questions

- ❓ Interpolation easing for Q/gain (linear vs. eased) — A/B-test.
- ❓ Target frequency range and distribution bounds.

## Related

- [Overview](../overview.md) · [App spec](app.md) · [UX spec](ux.md)
