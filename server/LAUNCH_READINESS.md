# Leaderboard Backend — Launch-Readiness Scope

> 🗺️ **Planning doc, not a spec.** The design source of truth is
> [`docs/specs/server-database.md`](../docs/specs/server-database.md); this is the
> engineering punch-list that turns the **green v1 reference implementation** into a
> service that can actually take public traffic. It expands the
> [README's "v1 simplifications"](README.md#v1-simplifications-deliberate-flagged-for-pre-launch)
> note into a prioritized, phased plan. No design decisions are made here — where a call
> is needed it's flagged **❓ NEEDS A CALL**.

## Where we are (verified June 2026)

The `server/` tree is **not a stub** — it's a working v1 reference implementation:

- **31/31 tests green** (`npm test`), **`tsc --noEmit` clean**.
- Full API: `GET /v1/daily`, `POST /v1/auth/{register,login,refresh}`, `POST /v1/runs`
  (auth), `GET /v1/board/{daily,alltime}`, `GET /v1/me`, `GET /healthz`.
- Anti-cheat core works as specced: server owns the daily seed (a client seed is never
  trusted), recomputes the score from `(seed + guesses)` via the **frozen** `rngV1` /
  `scoringV1` modules pinned to the C++ `GameLogic.h` fixtures; sub-1.5 s commits
  rejected, implausible PERFECT chains flagged (not banned).
- Identity/auth: scrypt hashing, HMAC bearer tokens (no JWT dep), case-insensitive
  unique username/email.
- Storage: Postgres repo + in-memory fake behind one `Repository` interface;
  `001_init.sql` matches the data-minimized v1 schema; boards derived on-read
  (peak-per-account, windowed indexes).
- Rate limits: in-memory token buckets (20/day/account, 60/hour/IP).

So "getting it ready" is **not** a rebuild — it's closing the gap between *green tests*
and *safe public traffic*: the spec-mandated pre-launch blockers, the operational
scaffolding that doesn't exist yet (no deploy config, no CI), resilience hardening, and
the client wiring that makes the board visible to players.

## Effort key

**S** ≈ ½–1 day · **M** ≈ 1–3 days · **L** ≈ 3–5+ days. Estimates are for a single
engineer and assume the existing test harness is the safety net.

---

## Phase 0 — Platform: CI + deploy scaffolding (do first)

Everything else rides on being able to run the checks automatically and ship the service.
None of this exists yet.

| # | Item | Size | Notes |
| --- | --- | --- | --- |
| 0.1 | **GitHub Actions CI** | S | The repo has **zero** `.github/workflows`. Add one that runs `npm ci`, `tsc --noEmit`, and `vitest run` on PRs touching `server/`. CLAUDE.md flags "no CI workflow — run checks locally"; this is the fix. Add the web parity gate (`node web/test/parity.test.mjs`) and the C++/web/server **synchrony gate** to the same workflow so an rngVersion/ruleset drift can't merge. |
| 0.2 | **Dockerfile** | S | Multi-stage (build → `npm run build` → slim runtime running `node dist/index.js`). The service is already a single stateless process; this just packages it. |
| 0.3 | **`.env.example`** | S | Document the required env: `DATABASE_URL`, `SERVER_SECRET` (≥16 chars — `index.ts` already enforces), `PORT`. Add the new vars from later phases (SMTP, `ALLOWED_ORIGINS`, `TRUST_PROXY`) as they land. |
| 0.4 | **Host config** | S | One small managed platform per the spec (Fly.io / Railway-class): `fly.toml` *or* a Railway/Render manifest + a health check pointing at `/healthz`. ❓ **NEEDS A CALL:** which host. |
| 0.5 | **Migration step** | S | Migrations are hand-run `psql -f` today. Wire `001_init.sql` (and successors) into the deploy as a release/pre-deploy step so a fresh environment self-provisions. Keep them plain ordered SQL — no ORM, per the spec. |
| 0.6 | **Managed Postgres + backups** | S | Provision the managed instance and confirm automated backups/PITR are on before any real account data lands. |

---

## Phase 1 — Backend pre-launch blockers (spec-mandated)

These are the items the spec and README call **required before launch**. The board cannot
go public without them.

| # | Item | Size | Notes |
| --- | --- | --- | --- |
| 1.1 | **GDPR: account deletion** | M | `DELETE /v1/me` (auth) — erase the account and its runs (or anonymize runs if a board needs the row to survive — ❓ **NEEDS A CALL:** hard-delete vs. anonymize). The spec's [privacy/legal](../docs/specs/server-database.md#privacy--legal) section lists this as required pre-launch. *(When [Phase 4](#phase-4--licensing-signing-module-commercial-launch) lands, deletion also clears the account's `serials` rows — see 4.8.)* |
| 1.2 | **GDPR: data export** | S | `GET /v1/me/export` (auth) — the account row + its runs as JSON. Same privacy requirement. *(Phase 4 extends this to licence/`serials` data — see 4.8.)* |
| 1.3 | **Real profanity filter** | M | `src/auth/username.ts` ships a **5-word placeholder**. Replace with a maintained deny-list + normalization (leetspeak/substring/homoglyph) and a review path. The [Identity](../docs/specs/server-database.md#identity) section requires a real filter. |
| 1.4 | **Email verification + the email gate** | M | The [revised model](../docs/specs/server-database.md#identity) makes **leaderboard entry require a verified email** (anonymous *play* stays open; *ranking* needs the email). Today `register` stores an unverified email and immediately issues tokens. Add a verify step (magic-link or code) and **gate `POST /v1/runs` on a verified account**. Doubles as the launch/marketing-list opt-in — one [consent surface](../docs/specs/server-database.md#privacy--legal). |
| 1.5 | **Password reset** | M | No reset flow exists. Token-to-email reset (reuses 1.4's mail path). |
| 1.6 | **Privacy policy alignment** | S | `site/privacy.html` exists; reconcile it with what the schema actually stores (accounts: username/email/password_hash/created_at; runs; daily_seeds) and with the export/delete endpoints above. Doc work, but a launch gate. |

**Mail dependency:** 1.4 + 1.5 both need a transactional-email path. ❓ **NEEDS A CALL:**
provider (Postmark/SES/Resend-class) and `SMTP_*` / API-key env.

---

## Phase 2 — Ops hardening (before real traffic)

Resilience the reference implementation deliberately skipped. Not blockers for a private
beta, but needed before the board is load-bearing.

| # | Item | Size | Notes |
| --- | --- | --- | --- |
| 2.1 | **CORS** | S | `app.ts` sets **no CORS** — the `web/` browser build is a *different origin* from the API, so cross-origin `fetch()` is blocked today. Add an allow-list (`ALLOWED_ORIGINS`) scoped to the marketing/site origins. **Hard blocker for client wiring (Phase 3).** |
| 2.2 | **`trust proxy`** | S | IP rate-limiting reads `req.ip`; behind a platform load balancer that's the proxy's IP unless `app.set('trust proxy', …)` is configured. Without it the 60/hour/IP bucket is effectively global. Set it (env-driven) when deploying behind a proxy. |
| 2.3 | **Security headers** | S | No `helmet`/equivalent. Add standard headers (HSTS via the platform's TLS, `X-Content-Type-Options`, etc.). TLS termination itself is the host's job. |
| 2.4 | **Error-handling middleware** | S | Routes `throw` on the unexpected path (e.g. non-conflict DB errors) with no central handler — that leaks stack traces and 500s as HTML. Add a final error middleware returning the same `{ error }` JSON shape and logging server-side. |
| 2.5 | **Structured logging** | S | No request/error logging today. Add structured logs (request id, status, latency) — also the substrate for spotting `flagged` runs and abuse. |
| 2.6 | **Graceful shutdown** | S | `index.ts` never handles `SIGTERM`; a deploy can drop in-flight requests and not drain the `pg` pool. Add signal handling: stop accepting, finish in-flight, `pool.end()`. |
| 2.7 | **Health check depth** | S | `/healthz` returns `{ok:true}` without touching the DB, so it passes while Postgres is down. Add a DB-ping variant (or a separate `/readyz`) for the platform's health probe. |
| 2.8 | **Rate-limit store** | M → **defer** | In-memory buckets are **correct for the spec's single stateless instance**. Only needed if/when we scale horizontally — move to Postgres/Redis then. Documented constraint, not a v1 blocker. |
| 2.9 | **Dev-dep audit** | S | `npm audit` flags vitest/esbuild (dev-only, not shipped). Bump on a maintenance pass; no runtime exposure. |

---

## Phase 3 — Client wiring (web/) — the board only ships when players see it

The backend is invisible until the shared front-end calls it. This work lives in the
**`web/`** tree (and surfaces in `site/`), not `server/`, but it's part of "getting the
leaderboard ready." Depends on **2.1 (CORS)**.

| # | Item | Size | Notes |
| --- | --- | --- | --- |
| 3.1 | **API client module** | M | One reusable client in `web/src` (used by both the browser build and the plugin WebView, per the spec — "written once"). `fetch()` + token storage + token refresh; tie every request to view lifetime with an `AbortController` so a closed/navigated view never acts on a stale response. |
| 3.2 | **Auth + email-gate UX** | M | Lightweight register/verify/login surface; anonymous play stays open, ranking prompts for the email gate (1.4). |
| 3.3 | **Submit-run integration** | M | After a daily Speed Run, POST `{ rulesetVersion, rngVersion, runShape, guesses:[{hz,tCommitMs}] }`; the server recomputes — the client never reports a score. Use the server's `/v1/daily` seed, not a locally-rolled one. |
| 3.4 | **Board view (DAILY │ ALL-TIME)** | M | The locked [two-column board screen](../docs/specs/server-database.md#board-view-defined--daily--all-time-one-screen): DAILY left (default focus + reset countdown in local time), ALL-TIME right. One `GET` per column. Wireframe: [`leaderboard-dual-board-baseline`](../docs/design/wireframes/README.md). |
| 3.5 | **Site launch-list reconciliation** | S | `site/` currently has **email-to-compete copy only** (CLAUDE.md: "backend unbuilt — launch-list only"). Point it at the real register/verify endpoint once 1.4 lands. |

---

## Phase 4 — Licensing signing module (commercial launch)

> 🔌 **Later milestone, not a board blocker.** The free leaderboard is **post-pitch**;
> licensing lands **at/just before commercial launch** (when the paid plugin ships). It's
> phased here because the [licensing spec](../docs/specs/licensing.md) **folds the signing
> endpoint into this service** (June 2026 decision) as an **isolated, key-secured module** —
> the ops win of one service for a solo dev. It depends on Phase 1's account/auth (activation
> is login-bound to the unified account). Build it after the board is live, not before.

| # | Item | Size | Notes |
| --- | --- | --- | --- |
| 4.1 | **RSA keypair + secret storage** | S | Generate the licence keypair. **Private key in a managed secret store / KMS** (new env, e.g. `LICENSE_SIGNING_KEY` read only by the signing route) — never in the repo or a plain env dump. Public key is embedded in the plugin build. ⚠️ Compromise needs a new plugin build to rotate — protect accordingly. |
| 4.2 | **`serials` table** | S | Separate from `accounts`/`runs`: `serial → { account_id, machine_ids, expiry, status }`. Purchase-adjacent data kept out of the board tables. |
| 4.3 | **Activation route** | M | Auth-gated (login-bound): `POST /v1/license/activate` takes `{ serial, machineId }`, validates the serial, enforces the **3-seat** limit, binds it to the account, and returns a JUCE `juce_product_unlocking` **machine-bound, RSA-signed key file**. Dedicated route, ideally a separate process from the public board paths. |
| 4.4 | **Offline activation** | M | Request/response file exchange for air-gapped studio machines (key files are offline-verifiable by design — no live connection needed on the audio machine). |
| 4.5 | **Seat self-service** | M | `POST /v1/license/deactivate` frees a machine slot. **No trial issuance** — the endpoint issues only **perpetual** key files (the free browser build + the locked plugin download are the trial; no expiry-dated keys). |
| 4.6 | **Storefront serial intake** | M | The chosen storefront (❓ **NEEDS A CALL:** Paddle / FastSpring / Gumroad — store-agnostic mechanism) marks serials valid on purchase (webhook or import). |
| 4.7 | **`owns_plugin` display flag** | S | Set on the account at first activation so the board can show a "verified owner" badge. **Display/convenience only — never the enforcement path** (enforcement is the local key file). |
| 4.8 | **GDPR coverage for licence data** | S | Extend `DELETE /v1/me` (1.1) and `GET /v1/me/export` (1.2) to include the `serials` rows for the account. Fold into the same [data-protection surface](../docs/specs/server-database.md#privacy--legal). |

> **Isolation discipline (from the licensing decision):** the signing module shares the
> deployment but not the trust boundary — KMS-held key, dedicated auth-gated route, separate
> table. If licensing ever grows, the module boundary keeps **extracting it into its own
> service** cheap.

---

## Explicitly OUT of scope (don't pull these in)

Per the spec's scope discipline — flagged here so they're not mistaken for gaps:

- **Weekly / monthly / yearly windows.** The repo layer already takes arbitrary windows;
  exposing them is a *later* board expansion, not v1. v1 ships **daily + all-time only**.
- **Badges / titles / consistency axis.** One badge layer, built when badges ship — no
  separate tables until then.
- **Hosted/licensed-audio competitive play.** Pinned future; v1 ranked is pink-noise-only
  (the seed-determinism constraint).
- **Account-linked telemetry / usage analytics.** Stays [anonymous and separate](../docs/specs/telemetry.md);
  do not build a second usage pipeline in the account store.
- **Heavy PII** (real name, address, gender/age) and **payment/transaction records.** Excluded
  by the data-minimized v1 schema; payments run through the storefront (merchant of record),
  never this backend.
- **Authoritative entitlement / licence enforcement.** Stays the locally cached, RSA-signed
  key file ([licensing](../docs/specs/licensing.md)) — the board never gates on a licence. ⚠️
  **But note (changed June 2026):** the **licence *signing endpoint* now folds into this
  service** as an isolated module, and the account may carry an `owns_plugin` *display* flag —
  see [Phase 4](#phase-4--licensing-signing-module-commercial-launch). That's a *later
  commercial-launch* phase, not a board-launch blocker; it's listed so it isn't mistaken for a
  separate service.

---

## Recommended sequencing

```
Phase 0 (CI + deploy)  ──►  private beta possible
        │
        ▼
Phase 1 (GDPR, profanity, email-gate, reset)  ──►  public-launch-legal
        │
        ├──► Phase 2 (ops hardening) ── 2.1 CORS unblocks ──┐
        │                                                   ▼
        └─────────────────────────────────►  Phase 3 (client wiring) ──► board visible
                                                            │
                                                            ▼
                          Phase 4 (licensing signing module) ──► paid plugin / COMMERCIAL launch
                          (later milestone — needs Phase 1 auth; build after the board is live)
```

- **Phase 0** can land in parallel with anything; do it first so every later change is
  CI-gated and deployable.
- **Phase 1** is the hard gate for a *public* launch (legal + identity). A *private* beta
  can run on Phase 0 alone.
- **Phase 2.1 (CORS)** is the one ops item that blocks Phase 3 — pull it forward if client
  work starts early.
- **Phase 3** turns the green backend into a feature players can see.
- **Phase 4** is the **commercial-launch** addition (the paid plugin's licence signing),
  sequenced *after* the board is live and gated on Phase 1's account/auth — not a board blocker.

## Open calls to make (collected)

1. **Host** — Fly.io vs. Railway/Render-class (0.4).
2. **Mail provider** — for email verification + password reset (1.4/1.5).
3. **Deletion semantics** — hard-delete account+runs vs. anonymize runs to preserve board
   history (1.1).
4. **Storefront / merchant of record** — Paddle vs. FastSpring vs. Gumroad, for the plugin
   sale + serial intake (4.6). Store-agnostic mechanism; decide at commercial launch.
5. **Signing-key secret store** — which KMS / secret manager holds the RSA private key (4.1).
