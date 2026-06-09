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

- [monetization.md](monetization.md#cross-spec-proposals--open--proposed-not-applied)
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
- **Distinct from Reflex licensing.** This is the *end-user product* license. It is **not**
  the open ❓ [Reflex++ distribution-licensing question](app.md) (our right to ship the
  Reflex runtime) — that's a vendor-terms question and stays separate.

> `TODO:` confirm IndieKey's exact integration surface against its current docs before
> coding: SDK API shape, offline-activation file format, machine/seat binding model,
> trial mechanism, and cryptographic verification (public-key signature so a license can
> be validated offline without trusting the client clock alone). Several details below are
> stated as *intended* behavior and must be validated against the provider.

## Entitlement model

The states the plugin can be in at load. Under the
[locked free-to-play model](monetization.md#the-locked-model-free-to-play-skill-honest),
the unlicensed state is the **full free game**, not a crippled demo — licensing gates
**additional modes**, never the core training:

| State | Meaning | Source |
| --- | --- | --- |
| **Unlicensed (free core)** | No paid license; runs the **complete free BOOST game** — all 20 levels, both audio sources. Additional modes (CUT, …) are locked. | Default on first run; the normal state for most players. |
| **Trial** | Time-limited access to the **paid additional modes**; reverts to the free core on expiry (audio is never yanked — the core game keeps working). | IndieKey trial; carries an expiry. |
| **Licensed** | Paid; **additional modes unlocked** (one-time purchase). The free core is unchanged. | Activated IndieKey license. |
| **Lapsed / Invalid** | A modes license now failing validation (expired trial, deactivated seat, tamper). **Falls back to the free core — never a hard wall.** | Re-check on load. |

> **Resolved (🔒):** what the free surface includes vs. what a license unlocks is the
> [monetization free/paid boundary](monetization.md#open-business-model-questions), now
> **locked**: the free surface is the **entire BOOST core**; a license unlocks **additional
> modes**. There is no demo build to gate and no part of the core curve to lock. This spec
> only **enforces** that split; it does not pick it.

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
  its modes for 30 days since last successful validation, then downgrades to
  **Lapsed → free core** (never a hard wall — the free game always works). Generous on
  purpose: studio machines are legitimately offline; the worst-case abuse is a shared
  key working offline for a month, which the seat limit already bounds.
- **Trial** — **14 days** of the full mode catalog, server-anchored expiry (see clock
  tampering below), reverting to the free core.
- **Deactivation / seat moves** — **self-service** from within the plugin (deactivate
  here → activate there), no support ticket required. Seat *count* is the ❓ below.

> ❓ **OPEN — seat policy:** how many simultaneous machines per license? Self-service
> moves are decided (yes, above); the count is the open call. (Pro-audio buyers run
> multiple rooms; be generous enough to avoid support load, strict enough to deter
> sharing. **Recommendation: 3 machines** — the de-facto indie-plugin norm.)

## Where entitlement is stored 🔒 (separate from progression)

> **Hard rule:** **license entitlement is NOT progression.** It must be stored
> **separately** from the global JSON profile so it can't be granted by hand-editing the
> save file. This is the split the
> [monetization cross-spec proposal](monetization.md#cross-spec-proposals--open--proposed-not-applied)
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
  user, and the free core keeps running underneath regardless.
- **Trial expiry mid-session** — the running instance **keeps its modes until reload**;
  the downgrade applies at next load. Never yank audio or switch game surface
  mid-session.
- **Clock tampering** — trial/grace expiry is anchored to the **provider's server time**
  whenever a connection exists; the local clock alone is never sufficient to *extend*
  an expiry (verification item against IndieKey).
- **Tampered/invalid artifact** — silently degrade to the **free core** (never crash the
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

- **Not v1 build scope.** v1 *is* the free core game and needs no activation — under the
  [free-to-play model](monetization.md) the free build is the product, not a crippled demo,
  so it ships unlicensed by default and the pitch runs on it directly. Licensing only
  becomes necessary once there are **paid modes to unlock**.
- Licensing lands at/just before **commercial launch**, alongside the
  [monetization](monetization.md) decisions and the
  [app.md release & distribution](app.md#release--distribution) `TODO:`s.

## Related

- [Monetization spec](monetization.md) (business model, free/paid boundary — the *what*) ·
  [App spec](app.md) (shell, persistence, load-time check, distribution) ·
  [Server & database spec](server-database.md) (account entitlement fields, privacy) ·
  [Overview](../overview.md)
