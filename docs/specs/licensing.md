# Licensing & Entitlement Spec — How a Copy Is Unlocked

How a FreqHunter install proves it's a **paid copy** (or an unlicensed, locked download), where
that entitlement is stored, and how it's checked at load. This is the **owning spec** for
entitlement — other docs reference it rather than restating it.

> 🔄 **No time-limited plugin trial (June 2026).** Trying-before-buying happens on the **free
> browser build** (the whole 20-level game) — that *is* the trial. The downloadable plugin has
> just two states: **unlicensed (locked)** and **licensed (paid)**. There is no expiry-dated
> trial key.

> Status: spec stage. No licensing code exists yet. This doc specifies intended behavior;
> `TODO:` marks decisions still to be made. The **business model** (what's free vs. paid,
> price, channels) is a separate question owned by the [monetization spec](monetization.md);
> this spec covers the **technical entitlement mechanism**, not the pricing strategy.
>
> 🔄 **Mechanism changed (June 2026): IndieKey dropped → JUCE-native product unlocking.**
> The entitlement mechanism is now **JUCE's built-in [`juce_product_unlocking`](https://docs.juce.com/master/classjuce_1_1OnlineUnlockStatus.html)**
> (RSA-signed, offline-verifiable key files) plus a **storefront** (merchant of record, TBD)
> that sells the licence and a **small signing endpoint** we run to issue keys. No
> third-party licensing vendor. *(Supersedes the prior "provider = IndieKey" selection.)*

## Why this spec exists (the gap it closes)

Entitlement was previously described three incompatible ways across the docs with no
single owner:

- [monetization.md](monetization.md#cross-spec-proposals--reconciliations)
  proposed a **separate** entitlement store, explicitly *not* the progression profile.
- [server-database.md](server-database.md#product-ownership--entitlement) lists
  `Serial no.` / `Date purchased` as **per-account leaderboard** fields.
- [app.md](app.md) — which owns persistence and load-time checks — said **nothing** about
  entitlement at all.

This spec is the resolution: **licensing/entitlement lives here**; the app shell, the
leaderboard, and monetization link to it.

## Mechanism — JUCE product unlocking 🔒 (selected)

FreqHunter uses **JUCE's `juce_product_unlocking` module** as the licensing mechanism — no
third-party licensing vendor. The plugin is already a JUCE app, so this is in-framework and
free.

What the module provides:

- **`OnlineUnlockStatus`** — the base entitlement object: applies a key file, verifies its
  signature against an embedded public key, exposes unlocked state + expiry, and persists the
  unlocked status locally.
- **`KeyFileGeneration`** — generates an **RSA-signed key file** bound to a machine (and,
  optionally, an expiry). Runs with the **private key**, so it lives on our **signing
  endpoint**, never in the shipped plugin.
- **`OnlineUnlockForm`** / `RSAKey` — a ready-made activation UI and the key types.

The trust model:

- We own one **RSA keypair**. The **private key stays secret** (only the signing endpoint
  holds it); the **public key is embedded in the plugin binary**.
- A **licence is an RSA-signed key file**. The plugin verifies it **offline** against the
  embedded public key — no per-launch server call. A valid signature + machine match = unlocked.
- A key file can carry the registered email and the bound **machine IDs** (seat binding). The
  format also supports an optional **expiry**, but FreqHunter issues only **perpetual** keys —
  there is no time-limited plugin trial (the free browser build is the trial).

> `TODO:` validate the exact `juce_product_unlocking` API surface against the current JUCE
> docs before coding: key-file fields/limits, machine-ID derivation
> (`OnlineUnlockStatus::getLocalMachineIDs`), expiry support in `KeyFileGeneration`, and how
> the unlocked blob is persisted per platform. Details below are *intended* behavior to be
> validated against the framework.

### Alternatives considered (why native, not a vendor)

Going JUCE-native is a **deliberate build-vs-buy choice** (decided June 2026). The landscape
weighed — validate vendor specifics against current docs, this shifts:

| Option | Shape | Why not (for us, now) |
| --- | --- | --- |
| **JUCE `juce_product_unlocking`** ✅ | In-framework RSA key files, offline verification, unlock UI | **Selected.** Free, native, fully offline-capable, no vendor lock-in or recurring fee, total control. Cost: we run a **small signing endpoint** (below). |
| **IndieKey** *(dropped)* | Hosted backend + JUCE SDK + storefront hooks | Was selected; **dropped June 2026** — a third-party dependency + cost for what the framework already does. |
| **Cryptlex (LexActivator)** | Mature hosted licensing, C++ SDK, offline activation | A paid licensing vendor; the native module covers our needs without one. |
| **Keygen.sh** | API-first/REST licensing, self-integrated | More glue than native, no JUCE-specific SDK. |
| **Storefront-native keys** (Paddle/FastSpring/Gumroad licence API) | Store sells AND verifies keys | Verification leans on a REST call (weaker offline story for studio machines); native key files verify offline. *(We still use a storefront for the **sale** — see below.)* |
| **PACE / iLok** | Industry-standard heavyweight DRM | Costly, integration-heavy, iLok account/dongle friction — overkill for an indie arcade trainer. |

The one cost of native is that **we must run the signing endpoint** that issues key files
(holds the private key, validates storefront serials, binds seats). That's a small, isolated
service — see [License issuance](#license-issuance--the-signing-endpoint).

### Payment processing — Stripe

✅ **DECIDED (June 2026) — Stripe for payment processing.** The signing endpoint integrates
directly with **Stripe Checkout** for the plugin purchase flow:

- **Stripe Checkout** runs the payment & VAT collection, returning a **session ID** that we
  store mapped to the buyer's account.
- On **payment success**, a webhook from Stripe triggers the [signing endpoint](#license-issuance--the-signing-endpoint)
  to generate and deliver the **machine-bound key file**.
- We **never handle card data** (PCI-DSS compliance delegated to Stripe); we handle the
  **session ID → serial → key file** chain.
- **Webhook signature validation** ensures the webhook comes from Stripe (using the shared
  webhook secret); the webhook atomically marks the serial as valid and issues the key file.

The [leaderboard backend](server-database.md) **takes no payments and stores no
transactions** — it's free for everyone; entitlement lives in the key-file store, separate
from the account DB. The signing endpoint folds into the same backend service as an
**isolated, auth-gated, key-secured module** (see [License issuance](#license-issuance--the-signing-endpoint)).

## Entitlement model

The states the **paid plugin** can be in at load. Under the
[revised model](monetization.md#the-model-web-free-plugin-paid-skill-honest), the
**free tier is the browser build** (the complete, free game); the **plugin is the paid
product**, so licensing gates the **paid capabilities** (DAW insert + modes + cosmetics), **not
the game's levels** — the full 20-level ladder is free everywhere:

| State | Meaning | Source |
| --- | --- | --- |
| **Unlicensed (locked plugin)** | Plugin downloaded + installed, no valid key file. Runs **locked**: the full 20-level game on the **pink-noise carrier, BOOST only** (mirroring the free web build) — your own audio (DAW insert), the extra modes, and cosmetics stay locked until purchase. A try-in-your-DAW taster, not the full product; the **free browser build is the trial**. | No key file applied. |
| **Licensed** | Paid; the **full plugin unlocked** — host-insert source, all additional modes (CUT, …), and cosmetics, on top of the already-free 20-level game. One-time purchase. | A valid **perpetual** signed key file. |
| **Lapsed / Invalid** | A key file failing validation (deactivated seat, machine mismatch, tampered/forged signature). **Falls back to the locked-plugin limits — never a hard wall.** | Signature/machine check fails at load. |

> **Resolved (🔄, June 2026):** what's free vs. paid is the
> [monetization free/paid boundary](monetization.md#open-business-model-questions) — the
> **web-free / plugin-paid** model — and the **free browser build is the whole 20-level game**.
> A licence unlocks the **paid capabilities** (your own audio + modes + cosmetics), **not
> levels**. The **unlicensed (locked) plugin** mirrors the free web build (full game, pink-noise,
> BOOST only), which is also the trial. This spec only **enforces** the split; it does not pick it.

## License issuance & the signing endpoint

This is the part the native mechanism makes ours to run — the equivalent of what IndieKey's
hosted backend used to do. It is **small and isolated**:

**What it does**

- Holds the **RSA private key** (never shipped in the plugin).
- Keeps a tiny store of **serial → { account, bound machine IDs, expiry, status }** so it can
  enforce the **seat limit**, bind the serial to the buyer's
  [account](server-database.md#identity), and offer self-service deactivation.
- On activation, validates the storefront-issued **serial**, then calls `KeyFileGeneration` to
  produce a **machine-bound, perpetual signed key file** (no expiry — there is no plugin trial)
  and returns it. The plugin applies + caches it; **all later verification is offline**.

**Why a server is needed at all (and why it's minimal):** machine-bound key files must be
**signed with the private key**, which can't ship in the plugin — so issuance has to happen
server-side. But it only runs **at activation / seat-move**, not per launch; a perpetual key
file is then valid offline indefinitely.

> ✅ **DECIDED (June 2026) — fold the signing endpoint into the existing
> [`server/`](../../server/) backend**, as a **separate, auth-gated module** rather than its
> own service. The ops win (one service, one Postgres, one deploy — it matters for a solo dev)
> outweighs the coupling at this scale. **Required guardrails, because the private key is the
> master secret** (a leak lets anyone forge licences, and since the public key is embedded in
> every shipped plugin it can't be silently rotated — only a new build can):
> - the **RSA private key lives in a managed secret store / KMS**, never in the repo or a
>   plain env dump, and is readable only by the signing route;
> - signing runs on a **dedicated, authenticated route** (ideally a separate process), not the
>   public board paths;
> - the serial→machine store is a separate table from the board's `accounts`/`runs`.
>
> **Disadvantage accepted:** co-locating the master key with the most internet-exposed service
> raises blast radius, and licensing now shares the board's deploys. If licensing grows, the
> stricter posture is to **extract it into its own minimal service** — the module boundary
> above keeps that cheap. ❓ **[Storefront](#do-we-need-stripe-to-take-payments) (Paddle /
> FastSpring / Gumroad) stays a documented TBD** — decided at licensing build time; the
> mechanism is store-agnostic.

**Simpler model rejected:** non-machine-bound key files the store delivers directly (no
runtime signing) would drop the server — but also drop **seat binding**, making a single key
trivially shareable. The [3-seat policy](#activation-flow) wants machine binding, so the
activation exchange (and thus the endpoint) stays.

## Purchase → entitlement → unlock (end-to-end flow)

The single trace of how money becomes an unlocked plugin — a **one-time-purchase**
downloadable plugin (no subscription, no server-side access gate; the unlock is verified
**locally**):

```
Player (free web game, no account)
   │  decides to buy — "Get the plugin" CTA (web spec)
   ▼
Storefront (TBD: Paddle / FastSpring / Gumroad) ── merchant of record: runs checkout, remits VAT/tax
   │  payment captured → delivers a SERIAL to the buyer (email / post-purchase screen)
   ▼
Player installs the downloaded plugin, opens the activation panel, enters email + serial
   │
   ▼
Our SIGNING ENDPOINT  ── validates the serial, binds this machine (seat ≤ 3), signs a key file
   │  returns an RSA-signed, machine-bound, PERPETUAL key file (no trial expiry)
   ▼
Plugin applies the key file → OnlineUnlockStatus verifies signature against the EMBEDDED PUBLIC KEY
   │  unlocked state cached locally, SEPARATE from the profile JSON (never progression)
   ▼
App shell reads entitlement at load (app.md → licensing & entitlement) and selects the surface:
     Licensed  → DAW insert + modes + cosmetics unlocked  (verified OFFLINE thereafter, no phone-home)
     Unlicensed/invalid → locked limits (full game, pink-noise, BOOST only)
```

Key contrasts with the generic SaaS template:

- **One-time purchase, not a subscription** — the storefront issues a serial **once**; the
  key file is **perpetual**. No recurring billing webhook, no "subscription status" column.
- **Access control is client-side and offline** — the plugin verifies a **locally cached,
  RSA-signed key file** against an embedded public key. After activation it **doesn't phone
  home**; the [leaderboard server](server-database.md) never checks entitlement.
- **Merchant of record, not raw Stripe** — the storefront remits global tax; we write no
  payment code (see [above](#do-we-need-stripe-to-take-payments)).
- **One identity — the [user account](server-database.md#identity) is the purchase identity
  too** (🔄 decided June 2026, below). The same account a free player makes to compete on the
  leaderboard is the account a purchase is bound to; there is no separate "licence login."

> ✅ **DECIDED (June 2026) — collapse the two identities into ONE user account.** A plugin
> buyer and a leaderboard ranker are the **same account** (the email-gated
> [leaderboard signup](server-database.md#identity)). Rationale: it's **another conversion
> lever** — a free player already has the account, so buying is one logged-in step, and an
> owner already has a board identity. The funnel runs both ways (play free → rank → buy; buy →
> rank as a verified owner).
>
> **The hard rule survives intact.** Unifying the *identity* does **not** move *entitlement*
> into the board database:
> - the **authoritative entitlement stays the locally cached, RSA-signed key file**
>   ([where entitlement is stored](#where-entitlement-is-stored--separate-from-progression)) —
>   the plugin still verifies offline against the embedded public key, never a board call;
> - the account may carry a lightweight **`owns_plugin` flag** for display (a "verified owner"
>   badge) and to bind serials at issuance — a *convenience/marketing* record, **not** the
>   enforcement mechanism and **not** progression;
> - the [signing endpoint](#license-issuance--the-signing-endpoint) maps **serial → account**
>   so activation can require login, but it still issues the same machine-bound key file.
>
> One account = **one consent / [privacy surface](server-database.md#privacy--legal)** (the
> email is already the leaderboard auth + marketing list). Reconciled in the
> [server spec](server-database.md#identity).

## Activation & Verification Flow

🔒 **DECIDED (June 2026) — always-online verification model.** No offline activation; every
plugin launch verifies the license with the server. This eliminates the risk of leaked keys
being used indefinitely and allows instant revocation. The free browser build (fully playable,
complete 20-level game) remains available for offline use.

**Activation (first-time setup):**

1. Player opens plugin → **Activation Panel** (off the ATTRACT screen).
2. User signs in to their **[account](server-database.md#identity)** (same account as leaderboard signup).
3. User enters the **license serial** from the purchase confirmation email.
4. Plugin sends to signing endpoint:
   ```javascript
   POST /licensing/activate
   {
     account_id: "...",
     serial: "...",
     machine_id: getLocalMachineID()
   }
   ```
5. Signing endpoint validates serial, checks seat count (<3), generates RSA-signed key file (machine-bound, perpetual).
6. Plugin applies key file → `OnlineUnlockStatus` verifies signature against embedded public key.
7. If valid → key cached locally; at next launch, verification will check it online.

**Verification (every launch):**

1. Plugin loads cached key file.
2. Verifies RSA signature locally (instant, offline-capable).
3. If signature valid, sends to verification endpoint:
   ```javascript
   POST /licensing/verify
   {
     account_id: "...",
     machine_id: "...",
     key_hash: SHA256(keyFile)  // tamper detection
   }
   ```
4. Server responds: `{ valid: true/false, reason: "..." }`
5. **If valid** → UNLOCKED for this session (DAW insert + modes + cosmetics).
6. **If invalid** → LOCKED (pink-noise, BOOST only). Reasons: `"revoked"`, `"seat_deactivated"`, `"machine_mismatch"`, `"not_found"`.

**Network unreachable:**
- Show error: "License verification requires internet. Please connect and try again."
- User can click "Continue in locked mode" to use the plugin in locked state temporarily.
- On next successful online check, the appropriate state (locked or unlocked) applies.

**No plugin trial** — trying-before-buying happens on the **free browser build** (the full 20-level game) plus the **locked plugin download** (full game on pink noise, BOOST only) — neither expires. The plugin itself requires an online verification check at each launch after activation.

**Deactivation / seat moves** — **self-service** from within the plugin (deactivate this machine → next launch fails verification; activate on a new machine → signing endpoint assigns a free seat). No support ticket.

> 🔒 **RESOLVED — seat policy: 3 simultaneous machines per licence** (decided 2026-06, with
> sign-off), with **self-service** seat moves. The de-facto indie-plugin norm: covers studio +
> laptop + spare room without inviting casual sharing. The endpoint enforces the count at
> activation; verification checks seat status on each launch.

> **Clock tampering — a non-issue here.** FreqHunter issues only **perpetual** key files, so
> there is **no expiry for a rolled-back clock to attack**. (This is a direct benefit of dropping
> the time-limited trial: trying-before-buying lives in the never-expiring browser build and locked
> download instead.)

## Where entitlement is stored 🔒 (separate from progression)

> **Hard rule:** **licence entitlement is NOT progression.** It must be stored **separately**
> from the global JSON profile so it can't be granted by hand-editing the save file.

- **Entitlement state** (the applied key file + the unlocked status JUCE derives from it) is
  owned by **`OnlineUnlockStatus`'s** own persisted store — *not* the FreqHunter profile JSON.
  Because the key file is RSA-signed, editing or forging it fails the signature check.
- The [global progression profile](app.md#persistence--progression--locked) (XP / level /
  streak) stays **account-less and entitlement-free**. A locked-plugin player who later buys keeps
  their progression; buying unlocks *content*, it does not reset the ear.
- **Earned vs. purchased cosmetics:** *earned* unlocks may live with progression; **purchased**
  entitlement (packs, paid themes) is entitlement data and lives with the key-file store — the
  same earned-vs-purchased split flagged in
  [server-database → member profile](server-database.md#member-profile--mostly-future-cosmeticsocial--overlaps-the-f2p-spec).

`TODO:` define the on-disk location/format of the `OnlineUnlockStatus` store per platform, and
how the app shell **queries** entitlement at load (see
[app.md → licensing & entitlement](app.md#licensing--entitlement)).

## Failure & edge cases (defined)

- **Signing endpoint unreachable at activation** — show error, offer retry. The user **must
  connect online** to activate; if they can't, they can use the **free browser build instead**
  (the full 20-level game, offline-capable). Never fall back to an unlocked plugin state.
- **Verification endpoint unreachable at launch** — show error, offer retry. User can click
  "Continue in locked mode" to use the plugin in locked state (pink-noise, BOOST only); at the
  next successful online check, the correct state applies. Never crash or hard-block the host.
- **Seat limit reached (3 machines)** — at activation, signing endpoint rejects with "seat
  limit exceeded." User must deactivate an existing machine first (self-service in plugin
  settings) or contact support for a reset.
- **Seat deactivated remotely mid-session** — the running instance keeps the current unlock
  state until reload. At the next launch, verification fails → downgrades to locked. Never yank
  audio or switch game surface mid-session.
- **Tampered / forged key file** — fails the RSA signature check → silently degrades to the
  **locked plugin** (never crash the host, never nag-loop); the activation panel shows the
  licence state for diagnosis.
- **Machine mismatch** (key file copied to an unbound machine) — RSA signature includes machine
  binding; mismatch fails verification → locked plugin. User re-activates on the new machine
  (using a free seat).
- **Per-format quirks** — the entitlement check must behave identically across VST3 / AU /
  AAX / AUv3 / CLAP. **AAX** needs Pro Tools-specific validation around signed bundles and
  install paths. **Sandboxed AUv3** may not reach the shared unlock store — same
  app-group-container fallback as the profile
  ([app.md → platform-specific details](app.md#platform-specific-details)); worst case AUv3
  requires its own activation (an accepted tier-2 quirk to verify).

## Privacy / legal

- A serial + email + bound machine IDs tie a machine to a purchase → personal-data surface.
  Folds into the **single data-protection surface** with
  [server-database → privacy/legal](server-database.md#privacy--legal) and
  [telemetry](telemetry.md#privacy--legal--shared-surface-with-the-server-spec) — consent,
  policy, deletion, export apply across all three. `TODO:` document what the signing endpoint
  stores (serial, machine IDs, email, timestamps) and for how long, and reflect it in the
  privacy policy.

## Scope

- **Not v1 build scope.** v1's free product is the **browser build** (the whole game), which
  needs no activation at all (no install to license) — the pitch runs on it directly.
- Licensing lands at/just before **commercial launch**, alongside the
  [monetization](monetization.md) decisions and the
  [app.md release & distribution](app.md#release--distribution) `TODO:`s. The build work is now
  **(a)** integrating `juce_product_unlocking` + the activation panel in the plugin, and
  **(b)** standing up the **small signing endpoint** + storefront serial hookup — modest, and
  ours to own end-to-end (no vendor integration to clear).

## Related

- [Monetization spec](monetization.md) (business model, free/paid boundary — the *what*) ·
  [App spec](app.md) (shell, persistence, load-time check, distribution) ·
  [Server & database spec](server-database.md) (account entitlement fields, privacy) ·
  [JUCE `OnlineUnlockStatus`](https://docs.juce.com/master/classjuce_1_1OnlineUnlockStatus.html)
  (the framework module) · [Overview](../overview.md)
</content>
</invoke>
