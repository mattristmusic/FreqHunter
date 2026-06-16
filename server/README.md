# FreqHunter — Leaderboard Server (v1)

The **reference implementation of [`docs/specs/server-database.md`](../docs/specs/server-database.md)**:
the online-leaderboard backend — daily seed, run submission with **server-side
recompute** (the anti-cheat core: the submission *is* the replay), and the two
v1 board columns (**daily** + **all-time**, peak-per-account, derived on-read).

Node 20+ / TypeScript / Express / PostgreSQL. Deliberately boring, per the spec.

## Layout

| Path | What |
| --- | --- |
| `src/game/rngV1.ts` | **Frozen** rngVersion-1 seed→target port of the prototype's `GameLogic.h`. Never edited in place — a draw change is an rngVersion bump (new module + new fixture file). |
| `src/game/scoringV1.ts` | **Frozen** rulesetVersion-1 scoring/curves (octave tiers, golden-table curves, Speed Run time-attack baseline). Same never-edit rule. |
| `src/game/recompute.ts` | Pure run recompute: `(seed, guesses, shape, versions) → score`, plus the consecutive-PERFECT plausibility flag. |
| `src/daily.ts` | Daily seed (`HMAC-SHA256(secret, "daily:" + day)`, first 8 bytes BE) + 00:00 UTC day windows. |
| `src/auth/` | scrypt password hashing, HMAC bearer tokens (no JWT dep), username rules (+ placeholder profanity list). |
| `src/ratelimit.ts` | In-memory token buckets (20/day/account, 60/hour/IP — provisional caps per spec). |
| `src/repo/` | `Repository` interface; Postgres implementation; in-memory fake for tests. |
| `src/app.ts` | The Express app / routes. |
| `migrations/` | Plain ordered SQL (`psql -f`). |
| `test/fixtures/rng-v1.json` | **Frozen cross-language fixtures generated from the C++** (`GameLogic.h`). Never edit; see the rngVersion rule above. |

## API

`GET /v1/daily` · `POST /v1/auth/register|login|refresh` · `POST /v1/runs` (auth) ·
`GET /v1/board/daily?day=` · `GET /v1/board/alltime` · `GET /v1/me` (auth) · `GET /healthz`

Submission payload: `{ rulesetVersion, rngVersion, runShape: "timeattack-10",
guesses: [{ hz, tCommitMs }] × 10 }`. The server recomputes targets from **its own**
seed for the day (a client seed is never trusted), scores with the frozen versioned
modules, and stores only the recomputed score. Unknown versions are rejected;
sub-1.5 s commits are rejected; implausible PERFECT chains are **flagged**, not banned.

## Run

```sh
npm install
npm test                          # full suite — no database needed

# database (managed Postgres or local)
psql "$DATABASE_URL" -f migrations/001_init.sql

DATABASE_URL=postgres://… SERVER_SECRET=<long random string> npm run dev   # tsx
npm run build && DATABASE_URL=… SERVER_SECRET=… npm start                  # compiled
```

`SERVER_SECRET` derives every daily seed **and** signs every auth token: keep it
long, random, and stable (rotating it invalidates sessions and re-derives future
daily seeds — past stored runs are unaffected since the served seed is recorded
in `daily_seeds`).

## v1 simplifications (deliberate, flagged for pre-launch)

> 🗺️ Closing these (plus deploy/CI scaffolding, ops hardening, the `web/` client wiring, and
> the later commercial-launch **licence signing module**) is the **launch-readiness plan** in
> [`LAUNCH_READINESS.md`](LAUNCH_READINESS.md) — prioritized, phased, with the open calls collected.

- **In-memory rate limits** — correct for the spec's single-stateless-instance
  deployment; move buckets to a shared store before scaling out.
- **Placeholder profanity list** (`src/auth/username.ts`) — replace with a
  maintained deny-list + normalization before launch.
- **No email verification / password reset** yet.
- **No account deletion / data export endpoints** yet — required pre-launch by
  the spec's [privacy/legal section](../docs/specs/server-database.md#privacy--legal) (GDPR).
- **Weekly/monthly/yearly windows** not exposed yet — they're one `Window` each
  when the general board ships (the repo layer already takes arbitrary windows).
