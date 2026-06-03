# Server & Database Spec — Online Leaderboard

> 🏁 **Post-pitch milestone — NOT v1.** The local global profile (see
> [App spec](app.md)) carries the progression story for the pitch demo on its own.
> The backend is the obvious next step, sketched here so it's clearly thought through.

The global leaderboard turns the plugin into a product with a backend: players claim
usernames, submit scores, and see a ranked board.

## Architecture

| Layer | Role |
| --- | --- |
| **Client — Reflex Async** | `CreateHttpRequest` → JSON for submit + fetch. `AttachAwait` ties requests to UI lifetime, so a closed view never fires a stale callback. |
| **API + Service** | Hosted endpoint for score submission and ranked reads. Owns username uniqueness and rate limiting. |
| **Database** | Scores, usernames, timestamps. Ranked queries for the board. |

## Identity

- Claimed, **unique usernames**.
- Lightweight registration + auth.
- Profanity filter on names.

## Anti-cheat ⚠️

- XP is computed **client-side → spoofable**.
- **Robust path:** submit the round **seed + the player's guesses**, and **recompute
  the score server-side** rather than trusting a client-reported XP number.
- **Decide this BEFORE designing the submit payload** — it shapes the whole API contract.

### ⚠️ Cross-spec conflict — recompute requires a seed-reproducible round

Server-side recompute from `(seed + guesses)` only works if the round is **fully
reproducible from the seed alone**. The DSP spec's experimental target-selection
strategies (B / C / D / E — see
[DSP spec → selection strategy](dsp.md#-cross-spec-conflict--content-aware-selection-vs-server-side-anti-cheat))
make the target depend on the **spectral content of the player's insert signal**, which
the server never receives. Those strategies are therefore **incompatible with
server-verified ranked play**.

> **Constraint (hard):** **target selection for ranked/leaderboard play must be
> seed-deterministic.** The locked pink-noise bed already satisfies this; an arbitrary
> player insert signal does not.

> ❓ **OPEN — how ranked runs satisfy seed-determinism** (shared decision with the DSP
> selection strategy; do not resolve here):
> - **(a) Ranked = pink-noise only** — force the content-independent carrier for ranked.
> - **(b) Ranked uses a fixed, server-known carrier** — a reference signal the server
>   also holds, so a content-aware selector stays reproducible server-side.

### Submission integrity (beyond recompute)

Recompute proves the *score* matches the *guesses*, but not that the run was humanly
plausible or that the endpoint isn't being hammered:

- **Sanity bounds** — reject physically impossible runs: superhuman reaction /
  time-to-commit, implausibly long perfect-chains, commit timestamps that violate the
  round pacing. `TODO:` define the concrete bounds (min plausible reaction time, max
  believable streak length, per-round timing envelope).
- **Submission rate limiting** — cap submissions per account / IP / time window to blunt
  scripted spam and brute-force score farming. `TODO:` pick the limits and the window.

### Versioning — never silently rescore old runs

Every submitted run carries:

- **`rulesetVersion`** — the gameplay rules in force when it was played (scoring tiers,
  streak rules, XP economy — see [gameplay spec](gameplay.md)).
- **`rngVersion`** — the target-selection / seed→target algorithm version.

When the curve or rules are retuned, old runs are **either scored under the rules they
were actually played, or quarantined** — never silently rescored under new rules (which
would corrupt the historical board). `TODO:` decide per-version board policy (segregated
boards per ruleset vs. a single board with a frozen scoring path per `rulesetVersion`),
and how `rngVersion` interacts with the seed-determinism constraint above.

## Daily seed — the natural first online feature

The roadmap already plans a **shared daily seed** (a daily challenge with identical
targets for all players — see [roadmap → future expansion](../roadmap.md#future-expansion-modular-optional)).
That single mechanic **unifies three goals at once**:

1. **Fair leaderboards** — every player hunts the *same* targets that day, so scores are
   directly comparable (no luck-of-the-draw advantage).
2. **Retention** — a fresh daily challenge is a proven "come back tomorrow" hook.
3. **Trivial anti-cheat** — the **server owns the seed**, so it already knows the exact
   target sequence and can recompute / bound-check submissions without trusting any
   client-supplied seed.

Because the server controls the seed (and can mandate the pink-noise carrier for it),
the daily challenge **sidesteps the seed-determinism conflict above entirely** — there's
no arbitrary insert signal in the loop.

> **Flag:** the daily-seed board is the **natural first online feature**, ahead of a
> general free-play / all-time leaderboard. It's the smallest surface that delivers a
> fair, defensible board, and it doubles as retention. `TODO:` decide seed derivation
> (date → seed) and rollover timezone.

## Privacy / legal

- Usernames are stored user data → privacy policy + **GDPR** considerations.
- Account deletion / data export should be planned alongside the schema.
- **Telemetry overlap:** the [telemetry spec](telemetry.md) proposes collecting gameplay
  metrics to tune the curve; if any of that is associated with an account it falls under
  the same GDPR / deletion / export obligations. Treat the two as one data-protection
  surface, not separate ones.

## Scope flag

- **Not v1** — roadmap item.
- The local profile carries the pitch demo.
- The backend is the obvious next step after pitch.

`TODO:` choose hosting/runtime, database engine, API shape (REST vs. other), the
deterministic scoring-replay format (seed + guesses → score), and the auth mechanism.

## Related

- [App spec](app.md) (local global profile, persistence) · [DSP spec](dsp.md)
  (target selection, seed determinism) · [Telemetry spec](telemetry.md) (metrics, shared
  GDPR surface) · [Overview](../overview.md)
