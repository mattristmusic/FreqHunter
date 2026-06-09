# Telemetry Spec — Curve-Tuning Metrics

> Status: **spec stage.** No telemetry code exists yet. The event schema and the
> collection model (uploaded · anonymous · default-on with a visible toggle) are now
> defined; implementation is post-pitch.

## Why this exists

FreqHunter's difficulty is a **fixed, hand-tuned 20-level curve** (🔒 LOCKED — see
[gameplay → XP economy & level progression](gameplay.md#xp-economy--level-progression)).
"Hand-tuned" only works if we can *see how the hand-tuning is landing*. Telemetry is the
instrument that tells us whether the curve is sitting in **flow** (challenge slightly
above skill) or whether a level is a wall / a snooze — so we can **retune the fixed
curve between releases**.

> **This is NOT runtime DDA.** Runtime dynamic difficulty adjustment was considered and
> **dropped for v1** (see
> [gameplay → fixed ladder](gameplay.md#xp-economy--level-progression) and
> [design principles → flow state](../design-principles.md#flow-state--a-tuning-goal-not-a-runtime-system)).
> Telemetry informs **offline, human-driven retuning of the fixed curve** — it never
> changes difficulty for a player mid-session. Adding a feedback loop from these metrics
> back into live difficulty would reintroduce DDA and is out of scope.

## What to instrument

To tune the curve toward flow, capture (at minimum) per **level**:

| Metric | What it tells us |
| --- | --- |
| **Guess-error distribution** | Octave-distance error per guess, distributed per level — is the level's Q/gain actually discriminable, or is everyone scattering? |
| **Tier rates** | PERFECT / GOOD / CLOSE / MISS proportions per level — the direct read on whether a level is too easy (PERFECT-heavy) or a wall (MISS-heavy). |
| **Time-to-commit** | How long players audition before locking a guess — rising sharply at a level signals frustration / difficulty spike. |
| **Round-to-round drop-off** | Where players quit (which level, which round-in-level) — the retention signal; a cliff = a tuning problem at that level. |

### Event schema (defined — v1 of the schema, regardless of transport)

One event type carries everything above — `roundResult`, emitted once per SCORE beat:

```json
{
  "event": "roundResult",
  "telemetrySchemaVersion": 1,
  "rulesetVersion": 1, "rngVersion": 1,   // bucket keys — see versioning note below
  "level": 7, "roundInLevel": 4,
  "targetHz": 1834.2, "guessHz": 2110.0,
  "octaveError": 0.202, "tier": "GOOD",
  "timeToCommitMs": 8420,
  "source": "pink",                        // pink | insert — error distributions differ
  "sessionId": "<ephemeral uuid>"          // per-session only, never persisted across sessions
}
```

- **Sampling: every round, aggregated locally.** Rounds are tiny and infrequent (one
  event per ~10 s at the fastest); aggregate per `(level, version-bucket)` locally —
  whether raw events or only aggregates ever leave the machine is the ❓ collection
  model below.
- **Drop-off** needs no extra event: it's derived from the *last* `roundResult` of a
  session (`sessionId` + per-level round counts give quit-point distributions).
- **No identifiers beyond the ephemeral `sessionId`** in the schema itself — and per the
  resolved collection model below, nothing account-linked is **ever** attached.

## Distinct from scoring & save data

- These are **analytics aggregates** for tuning, not the player's progression (that's the
  local profile — [app spec → persistence](app.md#persistence--progression--locked)).
- They are also distinct from the server's per-run **`rulesetVersion` / `rngVersion`**
  ([server spec → versioning](server-database.md#versioning--never-silently-rescore-old-runs)),
  though tuning analysis should be **bucketed by those versions** so a retune's metrics
  aren't mixed with the old curve's.

## Privacy / legal — shared surface with the server spec

> ⚠️ **GDPR overlap.** If telemetry is uploaded and **associated with an account or any
> identifier**, it is personal data under the same regime as the leaderboard —
> see [server & database spec → privacy / legal](server-database.md#privacy--legal). The
> two must be treated as **one data-protection surface**: consent, privacy policy,
> deletion, and export obligations apply across both.

> 🔒 **RESOLVED — collection model: anonymous, default-on, with a visible toggle**
> (decided 2026-06, with sign-off):
> - **Uploaded as truly anonymous aggregates** — per-level aggregates (or raw
>   `roundResult` events stripped to the schema above). **Never account-linked, no
>   stable cross-session identifier, no retained IPs.** Anonymity is the
>   **load-bearing condition** of this model: genuinely anonymous data is outside the
>   GDPR's scope, which is what makes default-on lawful at all.
> - **Default-on, with a visible settings toggle** and plain disclosure in the privacy
>   policy — transparency is a trust/brand requirement here even where the law doesn't
>   demand consent.
> - **Hard guardrails:** (1) if any future change would link telemetry to an account or
>   any identifier, default-on dies with it — that data is personal data and requires
>   its **own separate, unticked opt-in** (consent bundled into T&Cs or pre-enabled
>   defaults is invalid under GDPR Art. 7(2) / the *Planet49* ruling); (2) any such
>   change re-enters the [shared data-protection surface](#privacy--legal--shared-surface-with-the-server-spec)
>   (deletion/export). Get legal review of the implementation before launch.
> - **The v1 pitch demo collects nothing** — no pipeline exists in v1 build scope
>   (see [Scope](#scope)); this model governs the post-pitch implementation.

## Scope

- **Not v1 build scope.** The pitch demo doesn't need a telemetry pipeline; this is here
  so the curve has an evidence base **once there's a player base to measure** — adjacent
  to the post-pitch online milestone.

## Related

- [Gameplay spec](gameplay.md) (the curve being tuned) ·
  [Design principles → flow state](../design-principles.md) ·
  [DSP spec](dsp.md) (Q/gain mapping) ·
  [Server & database spec](server-database.md) (shared privacy surface, versioning) ·
  [Overview](../overview.md)
