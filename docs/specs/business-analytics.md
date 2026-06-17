# Business Analytics Dashboard

**Status:** 📋 Post-launch milestone (Phase 1–3, weeks 1–6+ after plugin launch).

## Overview

Two-dashboard analytics suite for real-time monitoring of product adoption, player engagement, revenue, and customer lifetime value. **Internal + investor-facing**, powered by Supabase telemetry ingestion and Stripe webhook integration.

**Dashboards:**
1. **Metrics Dashboard** — usage, adoption, retention signals, difficulty tuning insights
2. **Revenue Dashboard** — sales, conversion funnels, customer cohorts, churn signals

**Audience:** Internal team + potential investors / stakeholders.

---

## Data Architecture

### Telemetry Collection Points

**Plugin (JUCE WebView):**
- `sessionStart` — plugin load; anonymous UUID, version, DAW, OS
- `roundResult` — per-level gameplay metrics (per [telemetry.md](telemetry.md) spec)
- `sessionEnd` — session duration, final level, round count
- `licenseActivation` — license key bind on first use → links to Stripe customer

**Web (Browser build):**
- Same event schema as plugin (`sessionStart`, `roundResult`, `sessionEnd`) with `source: "web"`
- `conversionMoment` — survival-run end → signup attempt (funnel signal)

**Backend (Server):**
- Stripe `payment_intent.succeeded` webhook → new customer + license issuance
- Leaderboard submission → engagement signal
- Daily seed check → player activity

### New Supabase Tables (Analytics Schema)

```sql
-- Core telemetry: anonymous, session-keyed (no account linkage per privacy)
CREATE TABLE telemetry_events (
  id BIGSERIAL PRIMARY KEY,
  created_at TIMESTAMP DEFAULT NOW() PARTITION BY MONTH,
  session_id UUID NOT NULL,  -- ephemeral, never PII
  event_type TEXT (roundResult | sessionStart | sessionEnd | conversionMoment),
  level INT, tier TEXT, time_to_commit_ms INT, octave_error NUMERIC,
  source TEXT (plugin | web),
  plugin_version TEXT, daw TEXT, os TEXT, browser_ua TEXT
);

-- Customer master (links Stripe purchases to accounts)
CREATE TABLE customers (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  stripe_customer_id TEXT UNIQUE,
  email TEXT,
  first_web_play_date DATE,
  first_plugin_purchase_date DATE,
  owns_plugin BOOLEAN DEFAULT FALSE,
  created_at TIMESTAMP DEFAULT NOW(),
  updated_at TIMESTAMP DEFAULT NOW()
);

-- License activation tracking (machine binding for offline verification)
CREATE TABLE license_activations (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  license_key_hash TEXT UNIQUE NOT NULL,  -- RSA-signed, hashed for security
  stripe_customer_id TEXT REFERENCES customers(stripe_customer_id),
  machine_ids JSONB,  -- array of hardware hashes
  activated_at TIMESTAMP DEFAULT NOW(),
  last_seen_at TIMESTAMP DEFAULT NOW()
);

-- Pre-computed daily aggregates (fast queries for dashboard trends)
CREATE TABLE daily_metrics (
  id BIGSERIAL PRIMARY KEY,
  date DATE NOT NULL,
  metric_name TEXT,  -- dau | plugin_activations | web_plays | avg_session_duration
  dimension TEXT,  -- daw | os | country | level | null for aggregate
  value BIGINT,
  UNIQUE(date, metric_name, dimension)
);

-- Revenue snapshot (computed nightly from Stripe)
CREATE TABLE daily_revenue (
  id BIGSERIAL PRIMARY KEY,
  date DATE NOT NULL UNIQUE,
  revenue_cents BIGINT,  -- USD cents
  transactions INT,
  mrr_cents BIGINT,  -- estimated monthly recurring (rolling 30-day)
  new_customers INT,
  churn_count INT,
  updated_at TIMESTAMP DEFAULT NOW()
);
```

### Backend API Endpoints (New)

```typescript
// Team-only endpoints (auth: Supabase JWT with team role)
GET  /v1/analytics/metrics?start_date=YYYY-MM-DD&end_date=YYYY-MM-DD
  → { dau: number, plugin_activations: number, web_plays: number, 
      avg_session_duration_sec: number, top_daws: [...] }

GET  /v1/analytics/retention-cohorts?weeks=4
  → { cohorts: [{ cohort_date, w0_retention: %, w1_retention: %, ... }] }

GET  /v1/analytics/level-dropoff
  → { levels: [{ level: 1, completion_rate: %, avg_time_to_commit_ms: number }, ...] }

GET  /v1/analytics/revenue?start_date=YYYY-MM-DD&end_date=YYYY-MM-DD
  → { revenue_usd: number, transactions: number, mrr_usd: number, 
      arpu_usd: number, conversion_rate: %, churn_signals: [...] }

// Public telemetry ingestion (anon, rate-limited)
POST /v1/telemetry
  { event: "roundResult", sessionId: UUID, level: int, tier: string, ... }
  → { ok: true } | 429 if rate limit exceeded
```

---

## Dashboard Frontend

### Tech Stack

- **Framework:** Next.js 14 (React 18, TypeScript)
- **Charts:** Recharts (lightweight, React-native) or Nivo (richer)
- **Auth:** Same Supabase JWT + magic-link as backend (role-based access)
- **Hosting:** Vercel or Railway (alongside backend)
- **Package managers:** npm or yarn

### Pages

**`/dashboard`** — Overview (real-time snapshot)
- DAU (vs. last 7 days)
- MRR + ARPU (vs. last month)
- Plugin activations vs. web plays (pie chart)
- Top retention DAWs (bar chart)
- Level drop-off heatmap (early-warning signal)

**`/dashboard/metrics`** — Adoption & Engagement
- DAU trend (line chart, last 30 days)
- Plugin activations by DAW (stacked bar)
- Avg session duration by OS (box plot or bar)
- Web plays (source: browser vs. iframe embed)
- Level completion rates (step chart or heatmap)
- Cohort retention curves (Kaplan-Meier estimator)
- Hypothesis: *Is the difficulty curve tuned for flow? Does drop-off match intent?*

**`/dashboard/revenue`** — Sales & Business
- Daily revenue trend (area chart, last 90 days)
- MRR moving average (smoothed line)
- Customer cohorts by acquisition date (retention curves, LTV estimate)
- Conversion funnel (free-web → email signup → plugin purchase)
- ARPU by customer age (scatter or line)
- Churn signals (dropped out at level N, account inactive >7 days)
- Stripe transaction log (latest 50 sales, amount, timestamp)

**`/dashboard/debug`** (optional, internal-only)
- Raw telemetry event explorer (filter by date/source/event_type)
- Customer lookup (by email or stripe_id)
- License activation audit (activation date, machine count, last seen)

### Authentication

- **Team access:** Supabase role-based (JWT claim `role = 'team'`)
- **Protected routes:** Middleware enforces role check before rendering
- **No public dashboard v1** — internal + investor demo only (consider v2 with anonymous aggregate-only view)

---

## Backend Changes

### Migrations

**`003_analytics_schema.sql`**
- Create telemetry_events, customers, license_activations, daily_metrics, daily_revenue tables
- Indexes on `created_at`, `session_id`, `event_type`, `stripe_customer_id`, `date`
- Row-Level Security: telemetry is public-read (anon), customers/revenue only team-readable

### Telemetry Ingestion Route

```typescript
// POST /v1/telemetry
// Rate limit: 100 req/min per session_id (via @fastify/rate-limit or custom Supabase RLS)
// Validation: JSON schema check (event_type, required fields per type)
// Write: Insert to telemetry_events (fire-and-forget, no response latency)
// Response: 200 OK or 429 Too Many Requests
```

### Aggregation Strategy

- **Real-time queries:** Dashboard queries raw `telemetry_events` with date range filter + GROUP BY aggregation
- **Nightly rollup:** Cron job (0 UTC) computes `daily_metrics` and `daily_revenue` aggregates
- **Stripe sync:** Webhook listener on `charge.succeeded` → upsert `customers` + create `license_activations`
- **Cohort snapshot:** Weekly compute (Sundays 1 UTC) snapshots cohort retention curves into a materialized view for fast dashboard queries

### Customer Linkage

Plugin sends license key hash on `sessionStart` → optional server-side join:
```sql
SELECT * FROM telemetry_events t
LEFT JOIN license_activations la ON hash_match(t.license_hash, la.license_key_hash)
LEFT JOIN customers c ON la.stripe_customer_id = c.stripe_customer_id
WHERE t.created_at > NOW() - INTERVAL '7 days'
```

This allows dashboard to filter/segment by customer without storing PII in telemetry table.

---

## Plugin Telemetry Implementation

### Events to Send

**`sessionStart`** (on plugin load)
```json
{
  "event": "sessionStart",
  "sessionId": "550e8400-e29b-41d4-a716-446655440000",
  "source": "plugin",
  "pluginVersion": "1.0.0",
  "daw": "Logic Pro",
  "os": "macOS 14.2",
  "licenseKeyHash": "sha256:abc123..." // optional
}
```

**`roundResult`** (after each SCORE beat, per [telemetry.md](telemetry.md))
```json
{
  "event": "roundResult",
  "sessionId": "...",
  "level": 5,
  "tier": "GOOD",
  "octaveError": 0.12,
  "timeToCommitMs": 3200,
  "source": "plugin"
}
```

**`sessionEnd`** (on plugin close or bypass toggle)
```json
{
  "event": "sessionEnd",
  "sessionId": "...",
  "durationSeconds": 1800,
  "finalLevel": 8,
  "roundCount": 42,
  "source": "plugin"
}
```

### Privacy / GDPR Compliance

- **No account linkage in telemetry:** Session ID is ephemeral UUID; no names, emails, or account IDs
- **License hash only:** Plugin can send a hash of its license key (non-PII); server joins server-side for analytics
- **Default-on toggle:** Checkbox in plugin settings, shipped with privacy policy disclosure
- **Batch locally:** Rounds happen ~10 sec apart; plugin batches per-level aggregates before upload (e.g., "in level 5, avg octave error = 0.14 over 12 rounds") → reduces traffic + raises privacy (aggregates are harder to deanonymize than individual guesses)
- **Retention:** Telemetry events are deleted after 12 months; aggregates retained longer for trending

### Code Locations

**Plugin (JUCE WebView):**
- `/web/src/telemetry.ts` — event schemas, batch queue, upload logic
- `GamifiedEQAudioProcessorEditor.cpp` — instantiate telemetry on init, hook game-state updates
- Batch POST to `/v1/telemetry` every 5 min or on session end
- License key passed from C++ via JS bridge when available

**Web (Browser build):**
- Same `/web/src/telemetry.ts` module (shared codebase)
- `web/index.html` game loop calls `telemetry.recordRound(level, tier, error, timeMs)` after each SCORE beat
- Automatic `sessionStart` on page load, `sessionEnd` on unload (or blur after 10 min)

---

## Implementation Roadmap

### PHASE 1: MVP (Weeks 1–3 post-launch)

**Goal:** See real-time adoption + revenue. Minimal schema, no fancy analysis.

| Task | Owner | Files |
|------|-------|-------|
| Add telemetry_events, customers, license_activations tables | Backend | `server/migrations/003_analytics_schema.sql` |
| Implement POST /v1/telemetry ingestion (rate-limit, validate) | Backend | `server/src/routes/analytics.ts` |
| Implement GET /v1/analytics/metrics (DAU, activations, duration) | Backend | `server/src/routes/analytics.ts` |
| Implement GET /v1/analytics/revenue (Stripe API + compute MRR) | Backend | `server/src/routes/analytics.ts`, `server/src/webhooks/stripe.ts` |
| Stripe webhook listener → customer + license_activations sync | Backend | `server/src/webhooks/stripe.ts` |
| Implement sessionStart + sessionEnd telemetry (no roundResult yet) | Plugin/Web | `web/src/telemetry.ts`, `app/Source/GamifiedEQAudioProcessorEditor.cpp` |
| Next.js dashboard scaffold (pages: /, /metrics, /revenue) | Dashboard | `dashboard/` (new Next.js app) |
| Charts: DAU trend, revenue trend, top DAWs | Dashboard | `dashboard/app/dashboard/page.tsx`, `dashboard/components/charts/` |

**Deliverables:**
- [ ] Migration 003 + new tables verified in Supabase
- [ ] `/v1/telemetry` endpoint live, accepting sessionStart/End events
- [ ] `/v1/analytics/metrics` and `/v1/analytics/revenue` endpoints live
- [ ] Stripe webhook listener deployed (license issuance + customer sync)
- [ ] Plugin telemetry: sessionStart/End events flowing to backend
- [ ] Dashboard: home page shows DAU + MRR, live data updating via 5-min polls
- [ ] Tests: 49 backend tests + integration test for telemetry → dashboard flow

**Open questions resolved:**
- Stripe customer deduplication: new `stripe_customer_id` per purchase or reuse leaderboard account?
- DAW detection: rely on JUCE `PluginHostType::getHostDescription()` or let user select?
- Timezone for daily metrics: UTC for consistency?

### PHASE 2: Advanced Metrics (Weeks 4–6)

**Goal:** Understand difficulty tuning + retention patterns for curve refinement.

| Task | Owner | Files |
|------|-------|-------|
| Schema: add roundResult ingestion + validation | Backend | `server/migrations/` (if schema update needed) |
| Implement GET /v1/analytics/level-dropoff (per-level completion %) | Backend | `server/src/routes/analytics.ts` |
| Implement GET /v1/analytics/retention-cohorts (weekly cohorts) | Backend | `server/src/routes/analytics.ts` |
| Nightly rollup: compute daily_metrics aggregates via cron | Backend | `server/src/jobs/aggregateMetrics.ts` (scheduled task or Railway cron) |
| Nightly rollup: compute daily_revenue snapshot | Backend | `server/src/jobs/aggregateRevenue.ts` |
| Plugin telemetry: roundResult batching + periodic upload | Plugin/Web | `web/src/telemetry.ts`, game loop integration |
| Dashboard /metrics page: level drop-off heatmap + cohort curves | Dashboard | `dashboard/app/dashboard/metrics/page.tsx` |
| Dashboard /revenue page: conversion funnel + cohort LTV | Dashboard | `dashboard/app/dashboard/revenue/page.tsx` |

**Deliverables:**
- [ ] `roundResult` events flowing from plugin/web to backend
- [ ] Daily aggregates computed nightly (manual test trigger)
- [ ] Dashboard /metrics page renders level drop-off heatmap (tuning signal)
- [ ] Dashboard /revenue page shows cohort retention curves
- [ ] Test: manual play 3 rounds on plugin, verify roundResult events appear in analytics

### PHASE 3: Predictive + Public (Weeks 6+)

**Goal:** ML-driven insights, optional public analytics page for credibility.

| Task | Owner | Files |
|------|-------|-------|
| Churn detection: logistic regression on level drop-off + days since last play | ML Pipeline | `server/src/analysis/churnPrediction.ts` |
| A/B framework: version experiments in plugin settings + telemetry segment | Backend | `server/src/routes/analytics.ts` (new fields in telemetry_events) |
| Attribution analysis: free-web → email signup → plugin purchase funnel | Dashboard | `dashboard/app/dashboard/funnel/page.tsx` |
| Seasonal trends: month-over-month, DAW release correlation | Dashboard | `dashboard/app/dashboard/trends/page.tsx` |
| Public dashboard: aggregate-only view (no customer-specific data) | Dashboard | `dashboard/app/public/stats.tsx` (no auth required) |
| Marketing integration: dashboard → blog/press (weekly snapshot export) | Operations | `server/src/exports/weeklySnapshot.ts` |

**Hypothesis:** *If churn prediction flags a cohort dropping out at level 7, retune Q+gain for level 6–8 based on median time-to-commit data.*

---

## Data Lifecycle & Retention

| Table | Retention | Purpose |
|-------|-----------|---------|
| `telemetry_events` | 12 months | Raw event history for post-hoc analysis |
| `daily_metrics` | Indefinite | Trends, historic performance |
| `daily_revenue` | Indefinite | Business metrics, annual reports |
| `customers` | Indefinite | Customer master (compliance requirement) |
| `license_activations` | Indefinite | License audit trail (compliance + anti-fraud) |

Cleanup job (monthly): `DELETE FROM telemetry_events WHERE created_at < NOW() - INTERVAL '12 months'`.

---

## Trade-offs & Decisions

| Decision | Trade-off | Choice | Rationale |
|----------|-----------|--------|-----------|
| Real-time vs. rollup queries | Real-time = slow + expensive; rollup = 24h lag but cheap | Hybrid: real-time for live session, nightly rollups for trends | Fast dashboard response, cost-efficient Supabase queries |
| Event batching | Individual events = detailed analysis, high volume; batch = less data, faster | Batch locally (5-min aggregates) | Reduces telemetry volume 10–50×, improves privacy, faster upload |
| Stripe integration | Direct API calls (latency) vs. webhooks (eventual consistency) | Webhooks for issuance, API for dashboard queries | Webhooks are real-time + reliable; API queries are cached/rolled-up |
| Dashboard auth | User signup (friction) vs. team-only (limited distribution) | Team-only v1, consider public metrics page v2 | Reduces operational burden, suitable for pitch/investor demo |
| Telemetry PII | Link telemetry to account (detailed) vs. anonymous (privacy) | Anonymous session-keyed telemetry, optional license hash join | GDPR-safe, user trust, still enables customer segmentation server-side |
| Cohort definition | Fixed window (Monday–Sunday) vs. rolling (7-day) | Rolling 7-day cohorts | Responsiveness, no weekend edge artifacts |

---

## Open Questions

1. **Stripe data model:** Do we deduplicate purchases by `stripe_customer_id` across plugin + leaderboard signups? How do we link a license key to an account after the fact?
   → *Decide in Phase 1 implementation*

2. **DAW detection accuracy:** Does JUCE reliably detect all major DAWs (Logic, Ableton, Pro Tools, Studio One, etc.)? Fallback if detection fails?
   → *Test with Phase 1 on real DAWs; log unknowns for manual categorization*

3. **Level tuning cadence:** When does the team review level drop-off data and retune Q/gain? Weekly? Post-launch post-mortem?
   → *Owner decision; dashboard should support weekly review meetings*

4. **Public metrics transparency:** Should we publish an anonymous public dashboard for marketing credibility ("1.2M games played this week")? If yes, when (v1 or v2)?
   → *Defer to Phase 3; Phase 1 is internal + investor-only*

---

## Related Specs

- [telemetry.md](telemetry.md) — Event schema + curve-tuning methodology
- [monetization.md](monetization.md) — Revenue model (web-free / plugin-paid)
- [server-database.md](server-database.md) — Backend architecture + API contract
- [testing.md](testing.md) — Verification strategy (includes telemetry test fixtures)
