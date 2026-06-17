# Affiliate Links Spec — Partner Marketing & Referral Program

> **Status: Spec-stage.** Infrastructure to support an affiliate / referral partner program: tracking, commission calculation, and payout. Ties into the [monetization](monetization.md#open-business-model-questions) and [web](web.md) specs and rides on the existing [Stripe integration](server-database.md#infrastructure--hosted-stack).

## Goals

- **Drive paid plugin sales through referral partners** — music educators, YouTubers, streamers, Discord communities, and other trusted voices in audio/music production.
- **Track attribution cleanly** — each referrer gets a unique tracking code; conversion is tied back to them at purchase time.
- **Calculate & distribute commissions fairly** — a percentage of each referred sale goes to the affiliate, computed server-side from verified Stripe transactions.
- **Keep the funnel honest** — affiliate incentives never touch training integrity (no fake reviews, no pay-for-placement of the free game, no commission for faking accounts).

## Strategic fit

Per the [monetization model](monetization.md#the-model-web-free-plugin-paid-skill-honest), the **free browser build is the funnel** and the **paid plugin is the revenue product**. Affiliate links extend that funnel: they're a customer-acquisition channel that runs parallel to the organic website, email signups, and word-of-mouth. They don't compromise the ethos (the free tier stays full, unencumbered; affiliates market the paid product's real value — DAW insert + modes + cosmetics — not a crippled demo).

## How it works

1. **Affiliate signup** — a partner gives their email, real name, and a public handle (for the leaderboard "verified partner" badge if they want it). They receive a unique **referral code** (e.g., `MUSICTUTOR_abc123`).
2. **Referral link** — the affiliate embeds a link on their site, stream description, or video — e.g., `freqhunter.com/?ref=MUSICTUTOR_abc123` or `freqhunter.com/plugin?aff=MUSICTUTOR_abc123`.
3. **Attribution** — when a user clicks a referral link, the code is stored **locally in `sessionStorage`** (survives a reload, clears on new tab). If the user buys the plugin within a **30-day window**, that code is passed to Stripe Checkout as **metadata**.
4. **Verification** — Stripe's webhook includes the affiliate code. The [signing endpoint](server-database.md#infrastructure--hosted-stack) (which processes purchase webhooks) extracts it, logs the affiliate, and records the commission.
5. **Commission & payout** — the affiliate's balance grows with each verified purchase. Payouts are **batch-processed monthly** via Stripe Connect (a direct bank deposit to the affiliate's account).

## Database schema

Add to Supabase (migration in `server/migrations/`):

```sql
-- Affiliate accounts
CREATE TABLE affiliates (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  email TEXT UNIQUE NOT NULL,
  handle TEXT UNIQUE NOT NULL,  -- public referrer name (e.g., "MUSICTUTOR")
  status TEXT DEFAULT 'pending',  -- pending, active, suspended, inactive
  commission_rate NUMERIC(5, 2) DEFAULT 5.00,  -- % of sale (default 5%, configurable per tier)
  created_at TIMESTAMP DEFAULT now(),
  updated_at TIMESTAMP DEFAULT now()
);

-- Tracking codes (1:1 with affiliates; immutable for audit)
CREATE TABLE affiliate_codes (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  affiliate_id UUID NOT NULL REFERENCES affiliates(id) ON DELETE CASCADE,
  code TEXT UNIQUE NOT NULL,  -- e.g., "MUSICTUTOR_abc123"
  created_at TIMESTAMP DEFAULT now()
);

-- Commission ledger (one row per conversion)
CREATE TABLE affiliate_commissions (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  affiliate_id UUID NOT NULL REFERENCES affiliates(id) ON DELETE CASCADE,
  stripe_customer_id TEXT NOT NULL,  -- tie to Stripe customer for audit
  stripe_charge_id TEXT UNIQUE NOT NULL,  -- idempotency key (prevents double-counting)
  sale_amount NUMERIC(10, 2) NOT NULL,  -- USD, the plugin purchase price
  commission_amount NUMERIC(10, 2) NOT NULL,  -- calculated: sale_amount * commission_rate / 100
  status TEXT DEFAULT 'pending',  -- pending, paid, reversed
  paid_at TIMESTAMP,  -- when the payout was sent
  created_at TIMESTAMP DEFAULT now()
);

-- Payout batches (for tracking aggregate payouts)
CREATE TABLE affiliate_payouts (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  affiliate_id UUID NOT NULL REFERENCES affiliates(id) ON DELETE CASCADE,
  payout_period_start DATE NOT NULL,
  payout_period_end DATE NOT NULL,
  total_amount NUMERIC(10, 2) NOT NULL,
  stripe_payout_id TEXT,  -- Stripe Payout object ID (once sent)
  status TEXT DEFAULT 'pending',  -- pending, processing, paid, failed
  created_at TIMESTAMP DEFAULT now(),
  updated_at TIMESTAMP DEFAULT now()
);

-- Indexes for performance
CREATE INDEX ON affiliate_codes(code);
CREATE INDEX ON affiliate_commissions(affiliate_id);
CREATE INDEX ON affiliate_commissions(stripe_charge_id);
```

## API endpoints

All endpoints live in `server/` (Node.js + TypeScript REST service).

### Public endpoints (no auth required)

**`POST /v1/affiliates/register`** — affiliate signup

```
Request:
{
  "email": "musictutor@example.com",
  "name": "Music Tutor",
  "handle": "MUSICTUTOR",  -- public identifier, unique, alphanumeric + dash
  "website": "https://musictutor.example.com",  -- optional
}

Response (201):
{
  "id": "<uuid>",
  "email": "musictutor@example.com",
  "handle": "MUSICTUTOR",
  "code": "MUSICTUTOR_abc123",
  "status": "pending",  -- requires manual approval
  "dashboard": "/affiliates/dashboard?token=<temporary-access-token>"
}
```

Rate limit: **1 per IP per hour** (prevent spam signup).

**`GET /v1/affiliates/code/{code}`** — resolve a referral code (for redirect, analytics)

```
Response (200):
{
  "code": "MUSICTUTOR_abc123",
  "exists": true,
  "active": true  -- affiliate is active, code is valid
}
```

Returns `active: false` if the affiliate is suspended. Used by the landing page to validate on redirect.

### Auth-protected endpoints (affiliate dashboard)

Affiliate access is gated via **session token** (minted at signup, stored client-side in `localStorage`). Token is short-lived (1 hour) with refresh capability.

**`GET /v1/affiliates/me`** — affiliate profile + stats

```
Response (200):
{
  "id": "<uuid>",
  "email": "musictutor@example.com",
  "handle": "MUSICTUTOR",
  "code": "MUSICTUTOR_abc123",
  "status": "active",
  "commission_rate": 5.00,
  "dashboard_url": "https://freqhunter.com/affiliates/dashboard?token=...",
  "stats": {
    "total_commissions": 450.00,  -- USD
    "paid_out": 300.00,
    "pending": 150.00,
    "conversion_count": 9,  -- total conversions (sales attributed)
    "created_at": "2026-06-01T00:00:00Z"
  }
}
```

**`GET /v1/affiliates/conversions?limit=50&offset=0`** — conversion history (with pagination)

```
Response (200):
{
  "conversions": [
    {
      "id": "<uuid>",
      "stripe_customer_id": "cus_...",
      "sale_amount": 49.99,
      "commission_amount": 2.50,
      "status": "paid",
      "paid_at": "2026-06-15T12:34:56Z",
      "created_at": "2026-06-01T10:00:00Z"
    },
    ...
  ],
  "total_count": 9,
  "offset": 0
}
```

**`POST /v1/affiliates/logout`** — clear session

```
Response (200):
{ "logged_out": true }
```

### Admin endpoints (internal, auth-gated by API key)

Used by the admin panel to manage affiliate accounts and payouts.

**`GET /v1/admin/affiliates`** — list all affiliates with stats

```
Response (200):
{
  "affiliates": [
    {
      "id": "<uuid>",
      "email": "...",
      "handle": "...",
      "status": "active",
      "commission_rate": 5.00,
      "total_commissions": 450.00,
      "total_paid": 300.00,
      "conversion_count": 9,
      "created_at": "..."
    }
  ]
}
```

**`PATCH /v1/admin/affiliates/{id}`** — update status / commission rate

```
Request:
{
  "status": "active" | "suspended",
  "commission_rate": 5.00
}

Response (200):
{ "updated": true, "id": "<uuid>" }
```

**`POST /v1/admin/payouts/process`** — batch-process monthly payouts

```
Request:
{
  "month": "2026-06"  -- YYYY-MM
}

Response (200):
{
  "processed": true,
  "payout_count": 3,
  "total_amount": 450.00,
  "affiliate_ids": ["<uuid>", "<uuid>", "<uuid>"]
}
```

## Stripe integration

The affiliate code flows through Stripe Checkout as **metadata**.

### 1. Checkout Session (frontend — `web/` or `site/`)

When a user clicks **"Buy the plugin"** with an affiliate code in `sessionStorage`:

```javascript
const affiliateCode = sessionStorage.getItem('affiliateCode');

const checkoutSession = {
  // ... existing fields ...
  metadata: {
    affiliate_code: affiliateCode || null,
    source: 'web' | 'plugin'
  }
};

// POST to your backend or Stripe Checkout directly
```

### 2. Webhook handler (backend — `server/`)

When Stripe sends a `charge.succeeded` event:

```typescript
app.post('/webhooks/stripe', async (req, res) => {
  const event = req.body;

  if (event.type === 'charge.succeeded') {
    const charge = event.data.object;
    const affiliateCode = charge.metadata?.affiliate_code;

    if (affiliateCode) {
      // Look up the affiliate
      const affiliate = await db.query(
        'SELECT id FROM affiliate_codes WHERE code = $1',
        [affiliateCode]
      );

      if (affiliate) {
        const commissionAmount = charge.amount * (affiliateCommissionRate / 100);

        // Record the commission
        await db.query(
          `INSERT INTO affiliate_commissions
           (affiliate_id, stripe_customer_id, stripe_charge_id, sale_amount, commission_amount, status)
           VALUES ($1, $2, $3, $4, $5, 'pending')`,
          [
            affiliate.id,
            charge.customer,
            charge.id,
            charge.amount / 100,  // Stripe returns cents
            commissionAmount
          ]
        );
      }
    }
  }

  res.json({ received: true });
});
```

### 3. Payout processing

Monthly batch job (e.g., via `node-cron`):

```typescript
// Run on the 1st of each month
cron.schedule('0 0 1 * *', async () => {
  const lastMonth = new Date();
  lastMonth.setMonth(lastMonth.getMonth() - 1);

  const affiliates = await db.query(
    `SELECT DISTINCT affiliate_id
     FROM affiliate_commissions
     WHERE status = 'pending'
     AND created_at >= $1
     AND created_at < $2`,
    [
      startOfMonth(lastMonth),
      endOfMonth(lastMonth)
    ]
  );

  for (const { affiliate_id } of affiliates) {
    const total = await db.query(
      `SELECT SUM(commission_amount) as total
       FROM affiliate_commissions
       WHERE affiliate_id = $1
       AND status = 'pending'
       AND created_at >= $2
       AND created_at < $3`,
      [affiliate_id, startOfMonth, endOfMonth]
    );

    if (total.rows[0].total > 0) {
      // Create Stripe Payout or connect to affiliate's bank account
      // (details depend on your payout mechanism)
      
      const payout = await stripe.payouts.create({
        amount: Math.floor(total.rows[0].total * 100),  // cents
        currency: 'usd',
        destination: affiliate.stripe_account_id  // affiliate's connected account
      });

      // Mark commissions as paid
      await db.query(
        `UPDATE affiliate_commissions
         SET status = 'paid', paid_at = NOW()
         WHERE affiliate_id = $1 AND status = 'pending'`,
        [affiliate_id]
      );

      // Record the payout batch
      await db.query(
        `INSERT INTO affiliate_payouts
         (affiliate_id, payout_period_start, payout_period_end, total_amount, stripe_payout_id)
         VALUES ($1, $2, $3, $4, $5)`,
        [affiliate_id, startOfMonth, endOfMonth, total.rows[0].total, payout.id]
      );
    }
  }
});
```

## Frontend (web & site)

### Referral link handling

In both `web/index.html` and `site/index.html`, capture the `?ref=` or `?aff=` query parameter:

```javascript
// On page load
const urlParams = new URLSearchParams(window.location.search);
const affiliateCode = urlParams.get('ref') || urlParams.get('aff');

if (affiliateCode) {
  // Store for later use at checkout
  sessionStorage.setItem('affiliateCode', affiliateCode);
  
  // Optionally track impression (analytics)
  // fetch('/api/affiliates/impression', { method: 'POST', body: JSON.stringify({ code: affiliateCode }) })
}
```

### Buy button integration

When the user clicks **"Buy the plugin"** (in the `site/` CTA or in-game conversion panel):

```javascript
document.getElementById('buyButton').addEventListener('click', async () => {
  const affiliateCode = sessionStorage.getItem('affiliateCode') || null;

  // Redirect to Stripe Checkout or storefront, passing affiliate code
  const response = await fetch('/create-checkout-session', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({
      affiliate_code: affiliateCode
    })
  });

  const { sessionId } = await response.json();
  stripe.redirectToCheckout({ sessionId });
});
```

### Affiliate dashboard (post-launch)

A separate page (`site/affiliates/dashboard.html`) where partners log in and see:
- Their referral code & link
- Commission rate
- Total earnings (paid + pending)
- Recent conversions (table with dates, amounts, status)
- Payout history

The page is gated by session token (minted at signup, stored in `localStorage`).

## Commission rates & tiers (configurable)

Default commission is **5%** of the plugin sale price. Future expansion allows **tiered rates** based on affiliate performance or partnership level:

| Tier | Conversion count | Commission rate | Notes |
| --- | --- | --- | --- |
| Standard | 0+ | 5.00% | Default for all new affiliates. |
| Silver | 50+ | 7.50% | Unlock at 50 verified conversions. |
| Gold | 200+ | 10.00% | Unlock at 200 verified conversions. |
| Partner | Negotiated | Custom | Exclusive / strategic partnerships. |

Tiers are **set manually in the admin panel** and updated via the `PATCH /v1/admin/affiliates/{id}` endpoint.

## Ethos & safeguards

- **No incentive misalignment** — affiliates are paid for plugin sales only, not for volume of free-tier signups or fake reviews. The funnel is honest: they market the real product value.
- **No QA gaming** — the commission is tied to **verified Stripe transactions**, not to client-reported account creations or self-attribution. Server-side recompute (see [server spec → anti-cheat](server-database.md#anti-cheat-)) already guards the leaderboard; affiliate attribution rides on the same verified payment event.
- **No fake partners** — affiliate signup requires manual approval (`status: 'pending'` until an admin sets it to `'active'`). This gate keeps the channel clean and prevents bulk bot signup.
- **No pay-for-placement of the free game** — the free browser build is never sold, hidden, or made conditional on affiliate codes. Referral links go to the **plugin purchase page** (the CTA after the free game), not to a crippled demo.
- **Transparent payout** — affiliates see their balance and history in their dashboard; payouts are batch-processed on a fixed monthly schedule, not ad-hoc or withheld.

## Analytics & reporting

Via the affiliate API, partners can track:

- **Conversion count** — how many plugin sales were attributed to their code.
- **Total revenue generated** — sum of sale amounts for those conversions.
- **Commission earned** — their cut of each sale.
- **Conversion rate** — impressions (if tracked) → conversions.

Optional: a **payout report** (CSV) for tax/accounting purposes, showing all conversions and payouts in a given period.

## Related

- [Monetization spec](monetization.md) (the business model context)
- [Web spec](web.md) (landing page, checkout integration)
- [Server & database spec](server-database.md) (Stripe, payment infrastructure)
- [Licensing spec](licensing.md) (how purchases are entitlements)
