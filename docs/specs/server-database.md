# Server & Database Spec — Online Leaderboard

> 🏁 **Post-pitch milestone — NOT v1.** The local global profile (see
> [App spec](app.md)) carries the progression story for the pitch demo on its own.
> The backend is the obvious next step, sketched here so it's clearly thought through.

The global leaderboard turns the plugin into a product with a backend: players claim
usernames, submit scores, and see a ranked board.

> 💰 **Strategic role under the free-to-play model.** Per the locked
> [monetization model](monetization.md#the-locked-model-free-to-play-skill-honest), the
> core game is **free** and revenue comes from paid modes + cosmetics. That makes the
> **free** competitive board more than a post-pitch nicety — it is the **stickiness engine
> and conversion funnel**: it retains the mass free base ("come back tomorrow") and warms
> players toward the paid mode unlock and cosmetics. The board itself stays **free and is
> never monetized** (monetizing the funnel would poison it). It's still post-pitch *build*
> scope, but it's now business-critical, not optional.

## Architecture

| Layer | Role |
| --- | --- |
| **Client — Reflex Async + System** | `System::HttpConnection` (`HttpConnection::Create` → `Request(method, …)`) issues submit/fetch calls, run inside an `Async::Worker` so the network I/O stays off the UI thread; responses parse via `Data::DecodePropertySet(Data::kJSON, …)`. `Async::AttachAwait(view, …)` ties the worker's completion callback to UI lifetime, so a closed view never fires a stale callback. (There is no `CreateHttpRequest` helper — HTTP lives in `System::HttpConnection`; Async provides the worker + `AttachAwait` plumbing.) |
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
- `TODO:` define the per-run score formula (octave-error → points, level weighting).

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
  - `TODO:` pick the concrete thresholds.

So the board answers "**who had the single best run?**"; the badges answer "**who keeps
showing up sharp?**" — peak vs. consistency, one axis each. These badges overlap the
[Achievements](gameplay.md#achievements) system — build them as **one badge layer, not two**.

## Leaderboard time windows

The board isn't one list — it's the same ranking shown over **multiple time scales**, so
every player keeps a **reachable** board (you shouldn't have to beat a year-one champion to
place this week). Planned windows:

| Window | Role |
| --- | --- |
| **Daily** | The [daily-seed challenge](#daily-seed--the-natural-first-online-feature) — same targets for everyone that day; ships **first**. |
| **Weekly** | Rolling 7-day board — the main "come back this week" retention lever. |
| **Monthly** | Rolling-30-day / calendar-month board. |
| **Yearly** | Calendar-year board. |
| **All-time** | The permanent hall-of-fame board. |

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
  [natural first online feature](#daily-seed--the-natural-first-online-feature); the rolling
  weekly / monthly / yearly / all-time set arrives with the general board, not at day one.
- ❓ **OPEN:** whether windows are derived on-read from one submission store or maintained as
  **rollups**; rolling vs. calendar boundaries (rolling-7-day vs. Mon–Sun); rollover timezone
  (shared with the daily-seed rollover `TODO:`); and which window is the **default view**.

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

The **entitlement mechanism** (how a copy is licensed, via IndieKey) is owned by the
[licensing spec](licensing.md) — license state is **not progression** and is stored
separately from the global JSON profile
([app spec → persistence](app.md#persistence--progression--locked),
[licensing → where entitlement is stored](licensing.md#where-entitlement-is-stored--separate-from-progression)).
The fields below are the *leaderboard account's* record of ownership, distinct from the
local license artifact.

| Field | Note |
| --- | --- |
| Serial no. | Ties to the activation/serial scheme that's still a `TODO:` in the [app spec](app.md). |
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
| Skins | Owned cosmetic unlocks (scope/HUD themes) — already the monetization spec's [**Cosmetic unlocks** row](monetization.md) (ADOPT-optional, **earned, purchased, or both**) and a future **Explorer** idea. ⚠️ **Storage splits:** *earned* unlocks can live with progression, but **purchased entitlement is not progression** and must be stored separately so it can't be spoofed by editing the profile — the exact split the F2P spec proposes for [`app.md`](monetization.md#cross-spec-proposals--open--proposed-not-applied). Not a leaderboard-row field. |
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

`TODO:` choose hosting/runtime, database engine, API shape (REST vs. other), the
deterministic scoring-replay format (seed + guesses → score), and the auth mechanism.

## Related

- [App spec](app.md) (local global profile, persistence) · [DSP spec](dsp.md)
  (target selection, seed determinism) · [Telemetry spec](telemetry.md) (metrics, shared
  GDPR surface) · [Overview](../overview.md)
