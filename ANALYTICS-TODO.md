# Business Analytics Dashboard — Implementation Checklist

**Status:** 📋 Post-launch milestone. **Not yet implemented.** Detailed plan in [`docs/specs/business-analytics.md`](docs/specs/business-analytics.md).

**Audience:** Internal team + investors/stakeholders.

**Two dashboards:**
1. **Metrics Dashboard** — DAU, adoption, retention, level drop-off (tuning signal)
2. **Revenue Dashboard** — MRR, ARPU, conversion funnel, customer cohorts, churn

---

## PHASE 1: MVP (Weeks 1–3 post-launch)

**Goal:** Real-time adoption + revenue tracking. Minimal schema.

**Backend:**
- [ ] Migration `003_analytics_schema.sql` — create `telemetry_events`, `customers`, `license_activations`, `daily_metrics`, `daily_revenue` tables
  - [ ] Indexes: `created_at`, `session_id`, `event_type`, `stripe_customer_id`, `date`
  - [ ] Row-Level Security: telemetry public-read, customers/revenue team-only
- [ ] Route `POST /v1/telemetry` — ingestion with rate-limiting (100 req/min per session_id)
  - [ ] JSON schema validation per event_type
  - [ ] Insert to `telemetry_events` with fire-and-forget
- [ ] Route `GET /v1/analytics/metrics` — DAU, activations, session duration
  - [ ] Query raw `telemetry_events` with date range + GROUP BY
- [ ] Route `GET /v1/analytics/revenue` — hit Stripe API, compute MRR, ARPU
  - [ ] Integration with `server/src/webhooks/stripe.ts`
- [ ] Webhook listener `Stripe payment_intent.succeeded`
  - [ ] Upsert `customers` row (stripe_customer_id, email)
  - [ ] Create `license_activations` record (license key hash, customer link)

**Plugin/Web:**
- [ ] Module `web/src/telemetry.ts` — event schemas, batch queue, upload logic
  - [ ] `sessionStart` event structure + validation
  - [ ] `sessionEnd` event structure + validation
  - [ ] Batch queue (in-memory, local storage backup)
  - [ ] Periodic upload (POST to `/v1/telemetry`) every 5 min or on session end
- [ ] Plugin integration `app/Source/GamifiedEQAudioProcessorEditor.cpp`
  - [ ] Instantiate telemetry on WebView init
  - [ ] Hook to capture `sessionStart` on load
  - [ ] Hook to capture `sessionEnd` on bypass or window close
  - [ ] Pass license key hash to telemetry when available
- [ ] Web integration `web/index.html` game loop
  - [ ] Call `telemetry.recordSessionStart()` on page load
  - [ ] Call `telemetry.recordSessionEnd()` on unload/blur
  - [ ] Test: verify events flow to backend

**Dashboard:**
- [ ] Next.js 14 app scaffold (`dashboard/` directory)
  - [ ] `.env.local` — Supabase URL, anon key, team-only API endpoint
  - [ ] Middleware: auth check (JWT role = 'team')
  - [ ] `layout.tsx` — nav bar, branding
- [ ] Pages:
  - [ ] `/dashboard` (Overview) — DAU, MRR, plugin vs. web split (pie), top DAWs, level drop-off heatmap
  - [ ] `/dashboard/metrics` — placeholder for Phase 2
  - [ ] `/dashboard/revenue` — placeholder for Phase 2
- [ ] Components:
  - [ ] `<DauChart />` — line chart of daily active users (last 30 days)
  - [ ] `<RevenueChart />` — area chart of daily revenue (last 90 days)
  - [ ] `<DawBreakdown />` — pie chart of plugin activations by DAW
  - [ ] `<LevelDropoff />` — step chart or heatmap of completion % per level
- [ ] Data layer:
  - [ ] Supabase client setup + queries to `/v1/analytics/*` endpoints
  - [ ] 5-min polling for real-time updates (consider Supabase realtime subscriptions)
  - [ ] Error handling + loading states

**Tests:**
- [ ] Backend: POST /v1/telemetry accepts sessionStart + sessionEnd (unit test)
- [ ] Backend: rate-limit returns 429 on 101st request per session (unit test)
- [ ] Backend: GET /v1/analytics/metrics returns correct DAU count (integration test)
- [ ] Backend: Stripe webhook creates customer + license_activations record (integration test)
- [ ] Plugin: telemetry.ts exports correct event types (unit test)
- [ ] End-to-end: manually play plugin, verify sessionStart event in dashboard after 5-min poll

**Deployment:**
- [ ] Supabase: run migration 003 on production database
- [ ] Railway: add `/v1/telemetry` route + Stripe webhook to backend, redeploy
- [ ] Vercel (or Railway): deploy dashboard app with team JWT secret env var
- [ ] Plugin/Web: commit telemetry.ts + integration code, merge to main

**Review/Sign-off:**
- [ ] DAU + MRR data live on dashboard by day 3 post-launch
- [ ] Stripe revenue synced in realtime (test: make test purchase, verify in dashboard within 5 min)
- [ ] All three backends + plugin/web tests passing

---

## PHASE 2: Advanced Metrics (Weeks 4–6)

**Goal:** Understand retention + difficulty tuning. Level drop-off is the tuning signal.

**Backend:**
- [ ] Migration (if needed) — extend `telemetry_events` schema for `roundResult` validation
- [ ] Route `GET /v1/analytics/level-dropoff` — per-level completion rates
  - [ ] Query: `SELECT level, COUNT(*) as total_rounds, COUNT(CASE WHEN tier != 'MISS') as non_miss FROM telemetry_events WHERE event_type = 'roundResult' GROUP BY level`
  - [ ] Return: `[{ level: 1, completion_rate: 0.92, avg_time_to_commit_ms: 2100 }, ...]`
- [ ] Route `GET /v1/analytics/retention-cohorts` — weekly cohort curves
  - [ ] Query: per cohort (week-of-first-play), calculate % returning in week 1, 2, 3, 4
  - [ ] Return: Kaplan-Meier style: `[{ cohort_date, w0_retention: 1.0, w1_retention: 0.68, ... }]`
- [ ] Cron job `server/src/jobs/aggregateMetrics.ts` (scheduled daily at 0 UTC)
  - [ ] Compute `daily_metrics` rows for dau, plugin_activations, avg_session_duration
  - [ ] Separate by dimension (daw, os, level)
  - [ ] INSERT on conflict IGNORE (no duplicates)
- [ ] Cron job `server/src/jobs/aggregateRevenue.ts` (scheduled daily at 0 UTC)
  - [ ] Compute `daily_revenue` row (via Stripe API) for previous day
  - [ ] Calculate MRR (rolling 30-day revenue / 30)

**Plugin/Web:**
- [ ] `web/src/telemetry.ts` — extend for `roundResult` batching
  - [ ] `recordRound(level, tier, octaveError, timeToCommitMs)` function
  - [ ] Per-level aggregate (sum, count, avg octave error)
  - [ ] Flush aggregates every 5 min
- [ ] Plugin integration — call `telemetry.recordRound()` after SCORE beat
  - [ ] Location: in the game state update after scoring (e.g., `web/src/game.js` or equivalent)
- [ ] Web integration — same as plugin, call from game loop after reveal

**Dashboard:**
- [ ] Page `/dashboard/metrics` — deep-dive into adoption + retention
  - [ ] Component `<LevelDropoffHeatmap />` — 2D grid (x=level, y=metric: completion_rate | avg_time_to_commit)
  - [ ] Component `<CohortRetention />` — line chart (x=week, y=retention %, one line per cohort)
  - [ ] Component `<DauByDaw />` — stacked bar chart (x=date, y=DAU, stacked by DAW)
  - [ ] Component `<SessionDuration />` — box plot or bar (OS or DAW dimension)
  - [ ] Filters: date range, DAW, OS
- [ ] Page `/dashboard/revenue` — customer + revenue deep-dive
  - [ ] Component `<RevenueTrend />` — area chart with MRR overlay (x=date, y=revenue $)
  - [ ] Component `<ConversionFunnel />` — flow diagram (web plays → email signup → purchase)
  - [ ] Component `<CustomerCohorts />` — retention curves (similar to LevelDropoffHeatmap)
  - [ ] Component `<ChurnSignals />` — table (account_id, last_play_date, level_dropped_at, risk_flag)
- [ ] Update Overview (`/dashboard`) to include level drop-off heatmap

**Tests:**
- [ ] Backend: aggregateMetrics.ts computes correct daily_metrics rows (unit test)
- [ ] Backend: GET /v1/analytics/level-dropoff returns correct completion rates (integration test)
- [ ] Backend: retention-cohorts query handles empty cohorts gracefully (unit test)
- [ ] End-to-end: manually play plugin for 3 rounds, verify roundResult events + aggregates by next day

**Deployment:**
- [ ] Railway: add cron jobs (aggregateMetrics, aggregateRevenue) scheduled for 0 UTC
- [ ] Vercel: deploy new dashboard pages (/metrics, /revenue)
- [ ] Plugin/Web: merge telemetry roundResult integration

**Review/Sign-off:**
- [ ] Level drop-off heatmap identifies intended difficulty curve (e.g., minimal drop-off until level 12–15)
- [ ] Cohort retention curves show healthy 30-day retention or identify drop-off cohorts
- [ ] Team can review level tuning data weekly (recommend Monday morning 9 AM dashboard check-in)

---

## PHASE 3: Predictive + Public (Weeks 6+)

**Goal:** ML-driven churn signals, A/B testing capability, optional public transparency.

**Backend:**
- [ ] Churn detection model `server/src/analysis/churnPrediction.ts`
  - [ ] Input: session count, level reached, days since last play, avg tier achieved
  - [ ] Output: churn risk score (0–1) for each customer
  - [ ] Training: fit on historical data (if available) or rule-based heuristics
  - [ ] Endpoint: `GET /v1/analytics/churn-signals` → top-10 at-risk customers
- [ ] A/B test framework
  - [ ] Extend `telemetry_events` schema with `experiment_variant` field
  - [ ] Plugin: allow randomized variant assignment (e.g., "reveal speed: fast vs. slow")
  - [ ] Endpoint: `GET /v1/analytics/ab-test/:variant` → metrics by variant
- [ ] Attribution pipeline `server/src/analysis/attribution.ts`
  - [ ] Funnel: free-web plays → email signup → plugin purchase
  - [ ] Query: per customer, trace from first web session → conversion date
  - [ ] Time-to-conversion analysis (median days from web to purchase)
- [ ] Seasonal trends analysis
  - [ ] Endpoint: `GET /v1/analytics/trends?granularity=month` → MoM growth, DAW release correlation
  - [ ] Optional: integrate with release calendar (Pro Tools version bumps, etc.)

**Dashboard:**
- [ ] Page `/dashboard/churn` — at-risk customer analysis
  - [ ] Component `<ChurnRiskTable />` — table of customers, risk score, recommended action
  - [ ] Component `<ChurnDistribution />` — histogram of churn risk scores
- [ ] Page `/dashboard/experiments` (optional) — A/B test results
  - [ ] Component `<VariantComparison />` — side-by-side metrics (DAU, retention, MRR by variant)
  - [ ] Component `<VariantTimeseries />` — chart of metrics over time per variant
- [ ] Page `/public/stats` (optional, unauthenticated)
  - [ ] Component `<PublicMetrics />` — aggregate-only (e.g., "1.2M games played", "98K active this week")
  - [ ] No customer names, no breakdown by individual DAW or OS
  - [ ] Use case: marketing (blog, press kit, credibility)

**Plugin/Web:**
- [ ] Experiment framework `web/src/experiments.ts`
  - [ ] Variant assignment (persistent across sessions)
  - [ ] Send `experiment_variant` field in telemetry events
  - [ ] Optional: UI flags (e.g., faster vs. slower reveal animation)

**Tests:**
- [ ] Backend: churnPrediction.ts scores historical cohorts correctly (unit test)
- [ ] Backend: attribution funnel traces customer journey correctly (integration test)
- [ ] Dashboard: churn table is sorted by risk descending (unit test)

**Deployment:**
- [ ] Railway: add churn, attribution, trends pipelines
- [ ] Vercel: deploy churn + experiments + public stats pages

**Review/Sign-off:**
- [ ] Team can identify and contact at-risk customers (use case: win-back email campaign)
- [ ] A/B experiments show statistically significant differences in retention/MRR between variants
- [ ] Public stats page is credible (compare against known launch metrics)

---

## Reference Docs

- **Full spec:** [`docs/specs/business-analytics.md`](docs/specs/business-analytics.md)
- **Telemetry schema:** [`docs/specs/telemetry.md`](docs/specs/telemetry.md)
- **Monetization model:** [`docs/specs/monetization.md`](docs/specs/monetization.md)
- **Server & database:** [`docs/specs/server-database.md`](docs/specs/server-database.md)
- **Roadmap:** [`docs/roadmap.md`](docs/roadmap.md) (post-pitch milestones section)

---

## Notes

- **Dashboard branch:** `claude/business-plans-dashboard-mez7ud` (feature branch for implementation)
- **Backend tests:** `npm test` in `server/` must pass before merging (current: 49 tests)
- **No CI yet:** Run tests locally before merging to main
- **Privacy:** Telemetry is GDPR-safe (anonymous, session-keyed; license hash optional server-side join)
- **Stripe handling:** Webhook integration already in place for license issuance; dashboard just pulls data for display
