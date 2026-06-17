# Server & Database Spec — Online Leaderboard

> ✅ **Implemented (v1 reference service).** The backend is fully functional, supporting
> daily seeds, server-side anti-cheat recompute, magic-link auth, profile sync, and survival run support.

The global leaderboard turns the plugin into a product with a backend: players claim
usernames, submit scores, and see a ranked board.

> 💰 **Strategic role under the web-free / plugin-paid model.** Per the revised
> [monetization model](monetization.md#the-model-web-free-plugin-paid-skill-honest), the free
> **browser** build is the funnel and revenue comes from the **paid plugin** + cosmetics. That
> makes the **free, email-gated** competitive board more than a post-pitch nicety — it is the
> **stickiness engine and conversion funnel**: it retains the free web base ("come back
> tomorrow"), and the **email gate** (entry requires a lightweight signup) is the channel that
> warms players toward the paid plugin. The board itself stays **free and is never monetized**
> (monetizing the funnel would poison it). It's still post-pitch *build* scope, but it's now
> business-critical, not optional.

## Architecture

| Layer | Role |
| --- | --- |
| **Client — WebView UI (JS)** | The WebView UI issues submit/fetch calls with the browser **`fetch()`** API (async, off the UI thread by nature); responses parse with `JSON.parse`. Because the same front-end runs in the [free browser build](web.md), the leaderboard client is **written once** and reused — in the plugin the WebView calls the same HTTPS endpoint directly (no native bridge needed for network I/O). Tie any pending request to view lifetime with an `AbortController` so a closed/navigated view never acts on a stale response. |
| **API + Service** | Node.js / TypeScript REST service, hosted on **Railway.app** (pay-as-you-go, scales automatically). Owns username uniqueness and rate limiting. Includes the **signing endpoint** for license key generation (auth-gated, key-secured module). Handles Stripe webhooks for purchase→license issuance. |
| **Database** | **Supabase PostgreSQL** (serverless, pay-per-request) for: scores, usernames, timestamps, accounts, magic-link tokens, ranked queries, license serials/machine bindings. Migrations in `server/migrations/`. |
| **Signing endpoint** | Co-located with the API service as an isolated module holding the **RSA private key** (stored in Supabase secure config / Vercel KMS equivalent, never in code/env). Runs only on auth-gated routes; called by Stripe webhooks and manual activation requests. |

### Infrastructure — hosted stack

🔒 **LOCKED (June 2026):**

- **Database:** [**Supabase PostgreSQL**](https://supabase.com/) — managed Postgres with serverless scale, pay-as-you-go pricing (perfect for indie scale), automatic backups, and built-in connection pooling. Migrations already exist in `server/migrations/`. Built-in auth (magic links already integrated), real-time subscriptions (future), and Row-Level Security (auth boundary). **Locked choice — no alternatives considered at deploy time.**
- **Backend hosting:** [**Railway.app**](https://railway.app/) — simple, pay-as-you-go deployment for Node.js apps. One click to deploy the backend; automatic redeploys on push. No vendor lock-in (OCI-compatible).
- **Private key storage:** RSA private key lives in **Railway's managed secrets** (encrypted at rest, injected at runtime). Never in the repo, never in a plain `.env` file. Readable only by the signing endpoint route.
- **Payment processing:** **Stripe Checkout** (client-facing) + webhook verification (server-side) handle everything; we never hold card data.

## Identity

- Claimed, **unique usernames**.
- Lightweight registration + auth.
- Profanity filter on names.

> 🔄 **Email gates leaderboard entry (second playtest, June 2026).** Under the
> [revised business model](monetization.md#the-model-web-free-plugin-paid-skill-honest), the
> free **browser** build is the funnel and **leaderboard entry requires a lightweight email
> signup** — anonymous play stays open, but to *rank* you give an email. That email is both the
> board account's auth/contact field (already in the [data model](#candidate-account--profile-data-model))
> and the **launch/marketing list** that markets the paid plugin to free web players — one
> account, one [consent/privacy surface](#privacy--legal). Keep registration genuinely
> lightweight (email + magic-link or password); the gate is a soft funnel step, not a wall in
> front of *playing*.

> ✅ **This account is also the plugin-purchase identity (🔄 decided June 2026).** Per the
> [licensing spec](licensing.md#purchase--entitlement--unlock-end-to-end-flow), the two
> identities are **collapsed into one user account**: the same email account a free player
> makes to rank is the account a plugin purchase binds to — another conversion lever (already
> signed in → buying is one step; an owner gets a board identity / "verified owner" badge).
> **This does not move entitlement into this database:** the authoritative licence stays the
> locally cached, RSA-signed key file
> ([licensing → where entitlement is stored](licensing.md#where-entitlement-is-stored--separate-from-progression));
> the most this store may carry is a lightweight **`owns_plugin` flag** for display, set by the
> [signing endpoint](licensing.md#license-issuance--the-signing-endpoint) (which folds into
> this same backend as an isolated, key-secured module). Enforcement is never a board call.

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

> 🔒 **RESOLVED for v1 — ranked = pink-noise only** (decided 2026-06, shared with the
> [DSP spec](dsp.md#-cross-spec-conflict--content-aware-selection-vs-server-side-anti-cheat)):
> ranked runs **force the content-independent pink-noise carrier**, making every ranked
> round reproducible from `(seed, rngVersion)` alone. The daily seed already mandated
> pink noise; this extends that rule to **all** v1 ranked play.
>
> 📌 **Pinned (future):** competitive play over **hosted/licensed audio** — server-known
> music carriers that keep recompute working. Parked, not rejected (licensing cost +
> asset sync weight); details in the DSP spec's pin.

### Submission integrity (beyond recompute)

Recompute proves the *score* matches the *guesses*, but not that the run was humanly
plausible or that the endpoint isn't being hammered:

- **Sanity bounds** — reject physically impossible runs. Provisional bounds (set
  deliberately loose — they exist to catch scripts, not to disqualify savants; tighten
  against real [telemetry](telemetry.md) distributions once they exist):
  - **Min time-to-commit: 1.5 s** per round — hearing + localizing a boost takes real
    audition time; sub-1.5 s commits round after round is a bot signature.
  - **PERFECT-chain plausibility: flag runs with > 20 consecutive PERFECTs** for review
    rather than auto-reject (a ≤ 1/12-octave window every time, indefinitely, at
    high levels is beyond plausible — but flag-don't-ban, since the bound is a guess).
  - **Per-round envelope:** commit timestamps must be monotone, gaps ≥ the min bound
    above, and total run duration consistent with the per-round sum (±10%).
- **Submission rate limiting** — provisional: **1 submission per finished run shape**
  (the daily allows resubmits to improve — cap at **20/day per account**), and
  **60/hour per IP** to blunt scripted spam. Standard token-bucket; tune from real
  traffic.

### Versioning — never silently rescore old runs

Every submitted run carries:

- **`rulesetVersion`** — the gameplay rules in force when it was played (scoring tiers,
  streak rules, XP economy — see [gameplay spec](gameplay.md)).
- **`rngVersion`** — the target-selection / seed→target algorithm version.

When the curve or rules are retuned, old runs are **either scored under the rules they
were actually played, or quarantined** — never silently rescored under new rules (which
would corrupt the historical board).

**Per-version board policy (defined — baseline):** a **single board per window, with a
frozen scoring path per `rulesetVersion`** — each run is scored once, under its own
ruleset, and the stored score is final; boards mix runs from different rulesets rather
than fragmenting into per-version boards nobody populates. The escape hatch: if a retune
is big enough that cross-version scores aren't honestly comparable, **quarantine the old
ruleset's runs out of the *live* short windows** (daily/weekly) while leaving the
long/all-time boards annotated by version. **`rngVersion` and seed-determinism:** the
server recomputes a run with the *exact* `seed → target` algorithm version the run
declares — so old rng implementations are kept callable forever (versioned modules,
never edited in place). A submitted `rngVersion` the server doesn't know is rejected.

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
> fair, defensible board, and it doubles as retention. **Seed derivation (defined):**
> `seed = HMAC-SHA256(serverSecret, "daily:" + YYYY-MM-DD)` — server-owned secret, so
> clients can't precompute future days; the server hands the day's seed to the client at
> challenge start. **Rollover (defined): 00:00 UTC** — one global day, same board for
> everyone (per-timezone rollovers would fragment the shared-seed comparison that is the
> whole point). Display the reset countdown in local time.

> **Canonical daily format — [Speed Run](gameplay.md#speed-run-competitive-play-format).** The
> shared daily seed + a clock is a maximally comparable daily race, so the timed **Speed Run**
> format (its **time-attack** shape — fixed *N* targets, fastest accurate clear) is the
> natural format to run *on* the daily seed. It inherits the daily's pink-noise carrier (so it
> stays seed-deterministic for recompute) and leans hard on the
> [reaction-time sanity bounds](#submission-integrity-beyond-recompute) below — a timed board
> is exactly what gets scripted. Speed Run is a **free** competitive format, not a paid mode.

## Ranking metric — peak high score (per window)

How the board is **sorted**. The leaderboard is a **high-score table**: each window ranks
players by their **best single run** in that window — the **peak**, not an average or a
lifetime total. This is half of a deliberate two-axis split:

- **Leaderboard = peak.** Chase one great run; a single brilliant round can rank you.
  Classic arcade high-score chase — volatile by design.
- **[Badges = consistency](#rank-titles--consistency-badges-the-consistency-axis).** Sustained
  performance is recognised in the badge/title track instead, so the board never has to
  compromise between "rewards a lucky peak" and "rewards steady play" — each axis owns one.

What a run's **score** is:

- **Difficulty-weighted, not raw XP.** Ranking by cumulative XP would just reward whoever
  **grinded longest**; ranking a single run's **difficulty-weighted score** (octave accuracy
  × level weighting) keeps the peak **skill-honest** — you can't grind your way to a high
  peak, you have to *play* one.
- **Recompute-friendly.** The peak score must be derived **server-side** from the verified
  `(seed + guesses)` ([anti-cheat](#anti-cheat-)), never trusted from the client; the shared
  [daily seed](#daily-seed--the-natural-first-online-feature) makes peaks directly comparable.
- **Trade-off (acknowledged):** a peak board rewards a single lucky-feeling run more than an
  averaged board would. Mitigations: difficulty-weighting, the shared daily seed, and the
  anti-cheat [sanity bounds](#submission-integrity-beyond-recompute). Players who want their
  *steadiness* recognised get it through consistency badges, not the board.
- **Per-run score formula (starting point — tune before the board ships):**
  `runScore = Σ over targets of tierPoints × levelWeight`, where `tierPoints` are the
  canonical [tier XP values](gameplay.md#scoring) (100/50/10, MISS = 0 here — the board
  never goes negative) and `levelWeight = 1 + (L − 1) / 19` (×1 at level 1 → ×2 at
  level 20, linear). Simple, recompute-friendly, and rewards surviving deeper into the
  [gauntlet sweep](gameplay.md#speed-run-competitive-play-format); the time axis enters
  via the Speed Run format's accuracy-gated time bonus (now **defined as a baseline**
  there — `× (1 + speedBonus)`, up to +50% at the 1.5 s plausibility floor), not here.

## Rank titles & consistency badges (the consistency axis)

Where **sustained** performance is recognised — the counterweight to the
[peak high-score board](#ranking-metric--peak-high-score-per-window). Two things ride here,
both **displayed beside the board entry** as badges and **never affecting rank position**
(shown, not scored):

- **[Studio-rank title](gameplay.md#studio-rank-titles-career-ladder)** (Assistant Engineer
  → … → Mastering Engineer) — mapped to **level** milestones. Progression you only earn by
  playing consistently over time, and it's **sticky** (levels never fall).
- **Consistency badges** — earned from **simple, countable in-game events**, not a computed
  rating. Candidates, all built on signals the game already produces:
  - **Streak milestones** — extend the v1 [3-in-a-row streak](gameplay.md#streak--multiplier)
    into badge territory (e.g. 10 / 25 / 50 non-MISS guesses in a row).
  - **Daily-challenge attendance** — played the [daily seed](#daily-seed--the-natural-first-online-feature)
    *N days running* (pure consistency + retention).
  - **Clean rounds** — a full round / session with no MISS (or all-PERFECT).
  - **Repeat placement** — finished a window's top-N for several windows running.
  - Provisional thresholds (tune once real distributions exist): streaks **10 / 25 / 50**;
    daily attendance **7 / 30 / 100 days**; clean rounds **first no-MISS session** and
    **first all-PERFECT round**; repeat placement **top-100 weekly, 4 weeks running**.

So the board answers "**who had the single best run?**"; the badges answer "**who keeps
showing up sharp?**" — peak vs. consistency, one axis each. These badges overlap the
[Achievements](gameplay.md#achievements) system — build them as **one badge layer, not two**.

## Leaderboard time windows

The board isn't one list — it's the same ranking shown over **multiple time scales**, so
every player keeps a **reachable** board (you shouldn't have to beat a year-one champion to
place this week). Planned windows:

| Window | Role |
| --- | --- |
| **Daily** | The [daily-seed challenge](#daily-seed--the-natural-first-online-feature) — same targets for everyone that day; ships **first**, left column of the [v1 board view](#board-view-defined--daily--all-time-one-screen). |
| **Weekly** | Rolling 7-day board — the main "come back this week" retention lever. |
| **Monthly** | Rolling-30-day board. |
| **Yearly** | Calendar-year board. |
| **All-time** | The permanent hall-of-fame board — ships **with the daily** (the right column of the v1 board view). |

- **Why all of them:** short windows reset often, so lapsed and new players keep getting a
  fresh, winnable board (retention); long windows preserve prestige for the all-time best.
  The two ends serve different archetypes — Competitors chase the live weekly, Achievers the
  permanent all-time.
- **Ranking within each window = peak.** Each window ranks by your **best single run** inside
  it, per [Ranking metric](#ranking-metric--peak-high-score-per-window) — so a window needs no
  averaging/cumulative mode. (The consistency dimension is owned by
  [badges](#rank-titles--consistency-badges-the-consistency-axis), not the board.)
- **Cost / caveat:** each window is a separate ranked query/index and must still respect the
  **`rulesetVersion` / `rngVersion`** policy ([versioning](#versioning--never-silently-rescore-old-runs))
  — a "this week" board still segregates or freezes scoring per ruleset.
- **Build order:** the **daily** window (daily seed) is the
  [natural first online feature](#daily-seed--the-natural-first-online-feature), and the
  **all-time** window ships **with** it (owner direction, June 2026 — the two share one
  screen, see the board view below); the rolling weekly / monthly / yearly set arrives
  with the general board later.
- ✅ **DECIDED (June 2026):** windows are **derived on-read** from the single submission
  store, with per-window indexes — no rollup tables until real scale says otherwise
  (every window is a `WHERE submitted_at >= …` over an indexed peak query; rollups are an
  optimization, not a design). Boundaries: **rolling** for weekly/monthly (rolling-7-day /
  rolling-30-day — always a full window for every player, no dead Monday-morning boards),
  **calendar** for yearly. The rollover timezone is **00:00 UTC**, shared with the
  [daily seed](#daily-seed--the-natural-first-online-feature).

### Board view (defined — daily + all-time, one screen)

**The v1 board screen shows the DAILY and ALL-TIME windows side by side as two columns**
(owner direction, June 2026): **DAILY on the left** (today's race — the default focus,
freshest, reachable for everyone) and **ALL-TIME on the right** (the permanent
hall of fame). Columns rather than stacked rows: a plugin editor is wider than tall, and
two ~10-row score columns side by side is exactly the twin high-score-table read of an
arcade cabinet — stacking would force scrolling or cramp both lists. One `GET` per column
(`/board/daily` + `/board/alltime`); the daily column header carries the
[reset countdown](#daily-seed--the-natural-first-online-feature) in local time. When the
weekly/monthly/yearly windows land, a window selector swaps the **right** column
(all-time stays its default); the daily column is fixed — it's the come-back-tomorrow
hook and never hides. Layout sketch in the
[wireframes](../design/wireframes/README.md#leaderboard-dual-board-baseline).

## Candidate account & profile data model

> 📋 **Source: product brain-dump ("Database Fields" worksheet), captured here so it isn't
> lost — NOT a locked schema.** This is a wishlist of fields, not a commitment to collect
> any of them. It deliberately spans well past the minimal [Identity](#identity) surface
> above (a unique username + lightweight auth), so read the **data-minimization flag** at
> the end before treating anything here as planned. Most of it is **post-pitch**, and
> several groups are **future**, not even first-online-feature scope.

Grouped as the worksheet had them:

### Account & identity — ⚠️ heavy PII

| Field | Note |
| --- | --- |
| First name / surname | Real name — only collect with a reason; the board needs a *username*, not a legal name. |
| Email address | The one defensible contact/auth field; still personal data. |
| Postal address | ⚠️ A leaderboard game has **no obvious need** for this — see data-minimization flag. |
| Gender · Age | ⚠️ Marketing/demographic fields, not gameplay. Age may instead be needed as an **age-gate / minor-consent** signal (GDPR-K / COPPA), which is a *different* requirement from storing a birthdate. |
| Date of account registration | Cohort/retention analytics; low-risk. |

### Product ownership & entitlement

The **entitlement mechanism** (how a copy is licensed — JUCE-native product unlocking) is
owned by the [licensing spec](licensing.md) — license state is **not progression** and is stored
separately from the global JSON profile
([app spec → persistence](app.md#persistence--progression--locked),
[licensing → where entitlement is stored](licensing.md#where-entitlement-is-stored--separate-from-progression)).
The fields below are the *leaderboard account's* record of ownership, distinct from the
local license artifact.

| Field | Note |
| --- | --- |
| Serial no. | Ties to the activation/key scheme owned by the [licensing spec](licensing.md) (JUCE-native product unlocking). |
| Date purchased (per product) | Implies a **multi-product** catalog — only meaningful if FreqHunter becomes one SKU among several. |
| Date upgraded | Free→paid / version upgrade timestamp. |
| Time before first use | Activation-funnel metric (purchase → first launch). |

### Usage — ⚠️ overlaps the telemetry spec

> These are **product analytics**, the same data-protection surface as
> [telemetry](telemetry.md). Don't build a second, parallel usage pipeline — fold these
> into that spec's open **collection model** (local-only vs. uploaded, anonymous vs.
> account-linked, opt-in vs. opt-out) rather than deciding it here.

| Field | Note |
| --- | --- |
| Total minutes spent | Engagement headline. |
| Per-feature stats · features accessed | "Feature" is generic-CRM language; FreqHunter is one game loop. Maps better to **mode / screen usage** if/when there are multiple modes. |
| Daily / annual logins | Frequency & retention; overlaps telemetry's drop-off signal. |

### Social

| Field | Note |
| --- | --- |
| Number of leaderboard shares | Implies a **share** action that isn't specced yet (a viral/retention hook). Capture the field only once sharing exists as a feature. |

### Leaderboard — time windows

Promoted out of the worksheet into its own decided section — see
**[Leaderboard time windows](#leaderboard-time-windows)**
(daily · weekly · monthly · yearly · all-time). The worksheet's rolling-window wishlist is
now the planned set there.

### Member profile — mostly future, cosmetic/social — overlaps the F2P spec

> ⚠️ **This group is also a monetization surface, not just a data surface.** Skins are a
> revenue/ethos question owned by the [monetization spec](monetization.md), and the
> self-expression profile fields are exactly the on-ethos
> *"sell self-expression / status"* lane that spec calls out. Don't decide *what's sold,
> earned, or free* here — that's the F2P call. This section only records **where the
> resulting state would be stored.**

| Field | Note |
| --- | --- |
| Skins | Owned cosmetic unlocks (scope/HUD themes) — already the monetization spec's [**Cosmetic unlocks** row](monetization.md) (ADOPT-optional, **earned, purchased, or both**) and a future **Explorer** idea. ⚠️ **Storage splits:** *earned* unlocks can live with progression, but **purchased entitlement is not progression** and must be stored separately so it can't be spoofed by editing the profile — the exact split the F2P spec proposes for [`app.md`](monetization.md#cross-spec-proposals--reconciliations). Not a leaderboard-row field. |
| Artist name · bio · genre · external links | A **public profile** surface (think a creator card next to a board entry). Net-new feature, **future**; doubles as the self-expression/status lane the [monetization ethos](monetization.md#the-ethos-filter-the-lens-this-whole-doc-is-judged-against) flags as on-brand to sell. Every free-text field needs the same **profanity/moderation** pass as usernames. |

### ⚠️ Data-minimization & scope flags (read before planning the schema)

- **Collect only what a feature needs.** GDPR data-minimization (and plain risk hygiene)
  argue against storing postal address / gender / real name for a leaderboard game. Each
  field added here **enlarges the breach/consent/deletion/export surface** already flagged
  in [Privacy / legal](#privacy--legal). Tie every field to a concrete feature before it
  enters a real schema.
- **Don't quietly turn the anonymous profile into an account.** v1's progression is a
  **local, account-less, anonymous JSON profile** by design
  ([app spec](app.md#persistence--progression--locked)). This data model is an **opt-in
  online account**, a separate store — not an expansion of the local profile.
- **Single data-protection surface.** Identity, usage, and any account-linked telemetry
  are governed together (see [Privacy / legal](#privacy--legal) and
  [telemetry → GDPR overlap](telemetry.md#privacy--legal--shared-surface-with-the-server-spec)).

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

## v1 schema (defined — the data-minimized cut)

The [candidate data model above](#candidate-account--profile-data-model) is the wishlist;
this is what v1 actually stores — every field tied to a shipping feature, per the
[data-minimization flag](#-data-minimization--scope-flags-read-before-planning-the-schema).
Real name, postal address, gender/age, purchase history, and usage analytics are **all
excluded** (telemetry stays [anonymous and separate](telemetry.md); entitlement stays with
[licensing](licensing.md)).

| Table | Fields | Why |
| --- | --- | --- |
| `accounts` | `id`, `username` (unique, profanity-filtered), `email` (unique), `password_hash` (nullable), `created_at` | [Identity](#identity): claimed unique name + auth. `password_hash` is nullable to support passwordless magic-link accounts. |
| `magic_links` | `token_hash` (PK, SHA-256), `email`, `username`, `return_to` (nullable), `created_at`, `expires_at`, `used_at` (nullable) | Passwordless login link tracker. Atomically consumed to prevent re-use. |
| `account_progress` | `account_id` (PK), `verified_level`, `verified_xp`, `display_level`, `display_xp`, `updated_at` | Tracks both **verified** (recomputed-run validated) and **display** (display-only local sync) progression. |
| `run_tokens` | `jti` (PK), `consumed_at` | Single-use ledger tracking spent survival run start tokens (idempotency guard). |
| `runs` | `id`, `account_id`, `submitted_at`, `ruleset_version`, `rng_version`, `seed`, `run_shape`, `guesses` (JSONB: `[{hz, tCommitMs}]`), `server_score`, `flagged` | One row per verified submission — the submission *is* the replay ([scoring replay](#scope-flag)); `server_score` is the recomputed value, never client-reported; `flagged` carries the [plausibility review mark](#submission-integrity-beyond-recompute). |
| `daily_seeds` | `day` (date, PK), `seed` | Audit copy of the [HMAC-derived seed](#daily-seed--the-natural-first-online-feature) actually served each day (derivable, stored for forensics). |

Boards are **derived on-read**: peak (`MAX(server_score)`) per account per window over
`runs`, with indexes on `(submitted_at, server_score)` — per the
[windows decision](#leaderboard-time-windows). Badges/titles read the same store; no
separate badge tables until badges ship.

**Stack (defined — baseline; boring on purpose, decided properly at build time):**

- **Database: managed PostgreSQL.** Relational, one ranked index per
  [window](#leaderboard-time-windows), and the versioning policy is just columns.
  Nothing here needs anything more exotic.
- **API: REST + JSON** over HTTPS — matches the client's `fetch()` + `JSON.parse`
  plumbing exactly. Endpoints list:
  - `GET /v1/daily` — seed + run shape + versions for today.
  - `POST /v1/auth/register` · `POST /v1/auth/login` · `POST /v1/auth/refresh` — standard credentials auth.
  - `POST /v1/auth/magic/start` · `POST /v1/auth/magic/verify` — magic link passwordless path.
  - `POST /v1/runs/start` — mints a token to start a verified survival run.
  - `POST /v1/runs` — submits daily or survival guesses for recomputing and ranking.
  - `POST /v1/profile/sync` — pushes display profile levels/XP.
  - `GET /v1/board/daily` · `GET /v1/board/alltime` — windowed boards.
  - `GET /v1/me` — account info + daily/all-time bests + verified/display progress.
- **Hosting/runtime:** any small managed app platform (Fly.io / Railway-class) running
  one stateless service in front of the managed Postgres — pick by ops convenience when
  built; the spec only requires "stateless service + Postgres."
- **Scoring replay:** the submission *is* the replay —
  `{ rulesetVersion, rngVersion, seed, runShape, guesses: [{hz, tCommitMs}] }`; the
  server recomputes targets from the seed (versioned rng module) and scores with the
  frozen ruleset path. The same pure functions as the client
  (including survival step checks).
- **Auth: email + password (or magic-link), opt-in account** — the lightweight
  registration [Identity](#identity) calls for; no social-login dependency at v1 of the
  backend. Sessions via short-lived tokens; the plugin stores a refresh token in the
  same per-user app-support area as the profile (it's account data, not progression).

> 🛠️ **Reference implementation:** [`server/`](../../server/) — the v1 service (daily
> seed, run submission + server-side recompute, daily/all-time boards, the
> [v1 schema](#v1-schema-defined--the-data-minimized-cut) as migrations). Its recompute
> module is pinned against the prototype's `GameLogic.h` via shared fixtures
> ([testing spec](testing.md)). Includes `002_accounts_magic_progress.sql` migration.

## Related

- [App spec](app.md) (local global profile, persistence) · [DSP spec](dsp.md)
  (target selection, seed determinism) · [Telemetry spec](telemetry.md) (metrics, shared
  GDPR surface) · [Affiliate-links spec](affiliate-links.md) (referral tracking, Stripe metadata) · [Overview](../overview.md)
