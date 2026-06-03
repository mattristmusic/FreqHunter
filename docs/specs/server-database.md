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

## Privacy / legal

- Usernames are stored user data → privacy policy + **GDPR** considerations.
- Account deletion / data export should be planned alongside the schema.

## Scope flag

- **Not v1** — roadmap item.
- The local profile carries the pitch demo.
- The backend is the obvious next step after pitch.

`TODO:` choose hosting/runtime, database engine, API shape (REST vs. other), the
deterministic scoring-replay format (seed + guesses → score), and the auth mechanism.

## Related

- [App spec](app.md) (local global profile, persistence) · [Overview](../overview.md)
