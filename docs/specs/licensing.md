# Licensing & Entitlement Spec — How a Copy Is Unlocked

How a FreqHunter install proves it's a **paid copy** (or a demo/trial), where that
entitlement is stored, and how it's checked at load. This is the **owning spec** for
entitlement — other docs reference it rather than restating it.

> Status: spec stage. No licensing code exists yet. This doc specifies intended behavior;
> `TODO:` marks decisions still to be made. The **business model** (what's free vs. paid,
> price, channels) is a separate question owned by the [monetization spec](monetization.md);
> this spec covers the **technical entitlement mechanism**, not the pricing strategy.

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

## Provider — IndieKey 🔒 (selected)

FreqHunter uses **[IndieKey](https://indiekey.io/)** as the licensing backend
(license-key automation, activation, and verification, with a C++/JUCE SDK and a hosted
backend so there's no self-run license server).

- **Why IndieKey:** drop-in C++/JUCE SDK, hosted backend (zero server maintenance),
  online **and** offline activation, trial support, and storefront integrations
  (Paddle / FastSpring, with more e-commerce coming) so license issuance is automatic on
  purchase. Fits a solo/indie release where standing up a license server is out of scope.
- **Distinct from any runtime/framework licensing.** This is the *end-user product*
  license — whether a copy is unlocked. It is **not** a framework-distribution question:
  the UI stack (JUCE + the OS-native WebView) carries no separate UI-runtime license to
  clear, so the only license that matters here is the end-user entitlement.

> `TODO:` confirm IndieKey's exact integration surface against its current docs before
> coding: SDK API shape, offline-activation file format, machine/seat binding model,
> trial mechanism, and cryptographic verification (public-key signature so a license can
> be validated offline without trusting the client clock alone). Several details below are
> stated as *intended* behavior and must be validated against the provider.

### Provider alternatives considered (build-vs-buy)

IndieKey is a **deliberate build-vs-buy choice**, not the only option — recorded here so
the decision is legible. The landscape (validate vendor specifics against current docs —
this shifts):

| Option | Shape | Trade-off for a solo, one-time-purchase plugin |
| --- | --- | --- |
| **IndieKey** 🔒 *(selected)* | Hosted backend + C++/JUCE SDK + storefront hooks (Paddle/FastSpring) | Lowest-effort end-to-end; auto-issues a key on purchase; zero license server to run. The "buy" we picked. |
| **JUCE `juce_product_unlocking`** (native) | In-framework: RSA key-file generation + **offline signature verification**, an unlock UI form (`OnlineUnlockForm`), and a Tracktion Marketplace path | **Free and native**, but a *toolkit, not a service* — you still run/secure the server that issues & signs keys (or use Tracktion Marketplace). The "build" fallback if we want no vendor dependency. |
| **Cryptlex (LexActivator)** | Mature hosted licensing, C++ SDK, offline activation, analytics | The closest like-for-like alternative to IndieKey; more established, not audio-specific. |
| **Keygen.sh** | API-first/REST licensing; you build the integration | Flexible, developer-friendly; more glue code, no JUCE-specific SDK. |
| **Storefront-native keys** (Paddle / FastSpring / Gumroad license APIs) | The store both **sells and issues/verifies** keys — no dedicated licensing vendor | Fewest moving parts (the storefront is already in the loop); verification is a REST call, with a weaker offline-activation story than IndieKey/Cryptlex. |
| **PACE / iLok** | Industry-standard heavyweight DRM (Pro Tools world) | Robust but costly, integration-heavy, and iLok account/dongle friction — overkill for an indie arcade trainer. |

> **Why IndieKey for now:** it matches the product profile (solo dev, one-time purchase,
> wants global tax handled by a [merchant of record](#do-we-need-stripe-to-take-payments)).
> The strongest reconsider-later candidates are **Cryptlex** (similar hosted model, more
> established) or going **storefront-native** (let Paddle/Gumroad issue & verify keys
> directly — fewer parts, at the cost of IndieKey's nicer offline activation). JUCE's own
> `juce_product_unlocking` is the no-vendor fallback if we accept running a small signing
> server.

### Do we need Stripe to take payments?

**No — no direct Stripe integration is required, and the current design deliberately
avoids one.** Payment is taken by a **merchant-of-record storefront** (Paddle or
FastSpring, which IndieKey integrates with). The storefront runs the actual checkout and
card processing *and* — crucially — **remits global sales tax / VAT on our behalf**. We
integrate with the storefront, not with a card processor.

- **A raw Stripe integration would mean handling tax ourselves** (VAT registration,
  per-jurisdiction rates, remittance) — a real burden for a solo dev selling worldwide.
  That's the main reason to route through a merchant of record instead.
- **Stripe is still in the stack, just not ours to integrate** — Paddle/FastSpring use
  card processors (often Stripe) *under the hood*; that's their concern, behind the MoR
  boundary. We never touch card data, write webhooks, or store payment records.
- **The leaderboard backend takes no payments and stores no transactions** — it's free for
  everyone; entitlement lives in the IndieKey artifact, separate from the account store
  ([data-minimized schema](server-database.md#v1-schema-defined--the-data-minimized-cut)).
- **You'd only need direct Stripe** if you chose to sell direct *without* a merchant of
  record — i.e. accept handling tax yourself. Not the current plan.

See the [purchase → unlock flow](#purchase--entitlement--unlock-end-to-end-flow) below for
where the storefront sits in the sequence.

## Entitlement model

The states the **paid plugin** can be in at load. Under the
[revised model](monetization.md#the-model-web-free-plugin-paid-skill-honest), the
**free tier is the browser build** (the complete, free game); the **plugin is the paid
product**, so licensing gates the **paid capabilities** (DAW insert + modes + cosmetics), **not
the game's levels** — the full 20-level ladder is free everywhere:

| State | Meaning | Source |
| --- | --- | --- |
| **Unlicensed (plugin demo)** | Plugin installed, not yet purchased. Runs a **limited demo**: the full 20-level game on the **pink-noise carrier, BOOST only** (mirroring the free web build) — your own audio (DAW insert), the extra modes, and cosmetics stay locked. A try-in-your-DAW taster, not the full product. | Default on a fresh plugin install before purchase. |
| **Trial** | Time-limited access to the **full plugin** — your own audio (DAW insert) + all modes + cosmetics; reverts to the demo limits on expiry (never a hard crash — the demo keeps working). | IndieKey trial; carries an expiry. |
| **Licensed** | Paid; the **full plugin unlocked** — host-insert source (your own audio), all additional modes (CUT, …), and cosmetics, on top of the already-free 20-level game. One-time purchase. | Activated IndieKey license. |
| **Lapsed / Invalid** | A license now failing validation (expired trial, deactivated seat, tamper). **Falls back to the plugin demo limits — never a hard wall.** | Re-check on load. |

> **Resolved (🔄, June 2026):** what's free vs. paid is the
> [monetization free/paid boundary](monetization.md#open-business-model-questions), now the
> **web-free / plugin-paid** model — and, after the June 2026 de-cap, the **free browser build
> is the whole 20-level game**. A license unlocks the **paid capabilities** (your own audio +
> modes + cosmetics), **not levels**. The **unlicensed plugin demo** mirrors the free web build
> (full game, pink-noise, BOOST only). This spec only **enforces** the split; it does not pick
> it. *(Supersedes the prior "unlicensed = capped levels, license = full game" mapping.)*

## Purchase → entitlement → unlock (end-to-end flow)

The single trace of how money becomes an unlocked plugin — FreqHunter's analog of the
classic SaaS "checkout → webhook → DB → access" flow, **adapted to a one-time-purchase
downloadable plugin** (no subscription, no server-side access gate; the unlock happens
**locally in the plugin**). The pieces below are owned by the specs linked at each step;
this section only connects them:

```
Player (free web game, no account)
   │  decides to buy — "Get the plugin" CTA (web spec)
   ▼
Storefront  ── Paddle / FastSpring (merchant of record: handles VAT/sales-tax)
   │  payment captured → IndieKey auto-issues a license key on purchase
   ▼
License key delivered (email / post-purchase screen)
   │  player installs the downloaded plugin, opens the activation panel
   ▼
IndieKey SDK  ── activates against the hosted backend, binds a seat (3/license)
   │  writes a signed, locally-verifiable entitlement artifact
   ▼
Entitlement artifact (on disk, SEPARATE from the profile JSON — never progression)
   │  app shell queries it at load (app.md → licensing & entitlement)
   ▼
Plugin surface selected:  Licensed → DAW insert + modes + cosmetics unlocked
                          (offline: signed artifact verified locally, 30-day grace)
                          Lapsed/invalid → demo limits (full game, pink-noise, BOOST only)
```

Key contrasts with the generic SaaS template:

- **One-time purchase, not a subscription** — there is no recurring billing webhook and no
  "subscription status" column anywhere. The storefront issues a key **once**; the unlock is
  permanent.
- **Access control is client-side, in the plugin** — entitlement is verified by the SDK
  against a **locally signed artifact** (offline-capable, 30-day grace), *not* by a backend
  call gating each request. The [leaderboard server](server-database.md) never checks
  entitlement; the board is free for everyone.
- **Merchant of record, not raw Stripe** — Paddle/FastSpring (via IndieKey) remit global
  sales tax / VAT on our behalf, which a direct Stripe integration would leave to us. This is
  why the [monetization spec](monetization.md) routes purchase through a storefront rather
  than a bare payment processor.
- **Two identities stay decoupled (today)** — the storefront/license is keyed to the
  **purchase email**; the [leaderboard account](server-database.md#identity) is a separate
  email+password signup. Whether to link them is **not yet decided** (see the open question
  below).

> ❓ **Open — unify purchase identity with the leaderboard account?** A plugin buyer
> (IndieKey, purchase email) and a leaderboard ranker (server account, signup email) are
> currently **two separate identities** with no link. Options: keep them decoupled (simplest,
> current design), or link them so a purchase grants/marks a board account (e.g. a "verified
> owner" badge, or single sign-on). Not resolved — flagged so the decoupling is a **choice**,
> not an oversight.

## Activation flow

Intended behavior (numbers are our **policy targets** — validate each against IndieKey's
actual capabilities per the provider `TODO:` above before coding):

- **Online activation** — user enters a license key (or it's delivered post-purchase);
  SDK activates against the IndieKey backend and binds a seat/machine. Activation UI
  lives in the plugin (a panel off the ATTRACT screen), never a blocking dialog at load.
- **Offline activation** — for studios with no internet on the audio machine: a
  request/response file exchange or signed license file the SDK verifies locally
  (whichever IndieKey provides — verification item).
- **Re-validation cadence** — re-check **opportunistically** when online, with a
  **30-day offline grace period**: a licensed copy that can't reach the backend keeps
  the full plugin for 30 days since last successful validation, then downgrades to
  **Lapsed → demo limits** (never a hard wall — the plugin demo always works). Generous on
  purpose: studio machines are legitimately offline; the worst-case abuse is a shared
  key working offline for a month, which the seat limit already bounds.
- **Trial** — **14 days** of the full plugin (your own audio + all modes + cosmetics),
  server-anchored expiry (see clock tampering below), reverting to the demo limits.
- **Deactivation / seat moves** — **self-service** from within the plugin (deactivate
  here → activate there), no support ticket required. Seat *count* is the ❓ below.

> 🔒 **RESOLVED — seat policy: 3 simultaneous machines per license** (decided 2026-06,
> with sign-off), with **self-service** seat moves (above). The de-facto indie-plugin
> norm: covers studio + laptop + spare room without inviting casual sharing; the 30-day
> offline grace bounds the worst-case abuse.

## Where entitlement is stored 🔒 (separate from progression)

> **Hard rule:** **license entitlement is NOT progression.** It must be stored
> **separately** from the global JSON profile so it can't be granted by hand-editing the
> save file. This is the split the
> [monetization cross-spec proposal](monetization.md#cross-spec-proposals--reconciliations)
> calls for, made binding here.

- **Entitlement state** (licensed/trial/demo, key, seat binding, trial expiry) is owned by
  the **IndieKey SDK's** local store / signed license artifact — *not* the FreqHunter
  profile JSON.
- The [global progression profile](app.md#persistence--progression--locked) (XP / level /
  streak) stays **account-less and entitlement-free**. A demo player who later buys keeps
  their progression; buying unlocks *content*, it does not reset the ear.
- **Earned vs. purchased cosmetics:** *earned* unlocks may live with progression;
  **purchased** entitlement (packs, paid themes) is entitlement data and lives here — the
  same earned-vs-purchased split flagged in
  [server-database → member profile](server-database.md#member-profile--mostly-future-cosmeticsocial--overlaps-the-f2p-spec).

`TODO:` define the on-disk location and format of the IndieKey artifact per platform, and
how the app shell **queries** entitlement at load (see
[app.md → licensing & entitlement](app.md#licensing--entitlement)).

## Failure & edge cases (defined)

- **Backend unreachable at activation** — clear error + retry, with the **offline
  activation path offered immediately** as the alternative; never a hard wall on a paid
  user, and the plugin demo keeps running underneath regardless.
- **Trial expiry mid-session** — the running instance **keeps the full plugin until reload**;
  the downgrade applies at next load. Never yank audio or switch game surface
  mid-session.
- **Clock tampering** — trial/grace expiry is anchored to the **provider's server time**
  whenever a connection exists; the local clock alone is never sufficient to *extend*
  an expiry (verification item against IndieKey).
- **Tampered/invalid artifact** — silently degrade to the **plugin demo** (never crash the
  host, never nag-loop); the activation panel shows the license state for diagnosis.
- **Per-format quirks** — entitlement check must behave identically across VST3 / AU /
  AUv3 / CLAP. **Sandboxed AUv3** may not reach the shared license artifact — same
  app-group-container fallback as the profile
  ([app.md → platform-specific details](app.md#platform-specific-details)); worst case
  AUv3 requires its own activation (an accepted tier-2 quirk to verify).

## Privacy / legal

- A license key + activation ties a machine to a purchase → personal-data surface. Folds
  into the **single data-protection surface** with
  [server-database → privacy/legal](server-database.md#privacy--legal) and
  [telemetry](telemetry.md#privacy--legal--shared-surface-with-the-server-spec) — consent,
  policy, deletion, export apply across all three. `TODO:` confirm what IndieKey stores and
  for how long, and reflect it in the privacy policy.

## Scope

- **Not v1 build scope.** v1's free product is the **browser build** (the whole game), which
  needs no activation at all (no install to license) — the pitch runs on it directly. Licensing
  only becomes necessary once the **paid plugin** ships, since the plugin is the product a
  license unlocks (DAW insert + modes + cosmetics).
- Licensing lands at/just before **commercial launch**, alongside the
  [monetization](monetization.md) decisions and the
  [app.md release & distribution](app.md#release--distribution) `TODO:`s.

## Related

- [Monetization spec](monetization.md) (business model, free/paid boundary — the *what*) ·
  [App spec](app.md) (shell, persistence, load-time check, distribution) ·
  [Server & database spec](server-database.md) (account entitlement fields, privacy) ·
  [Overview](../overview.md)
