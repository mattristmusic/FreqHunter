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

The states the plugin can be in at load:

| State | Meaning | Source |
| --- | --- | --- |
| **Unlicensed / Demo** | No valid license; runs the free demo surface (see [monetization → freemium](monetization.md)). | Default on first run. |
| **Trial** | Time-limited full access. | IndieKey trial; carries an expiry. |
| **Licensed** | Paid; full plugin unlocked. | Activated IndieKey license. |
| **Lapsed / Invalid** | Was licensed, now failing validation (expired trial, deactivated seat, tamper). | Re-check on load. |

`TODO:` decide what the **free/demo surface actually gates** — this is the
[monetization free/paid boundary call](monetization.md#open-business-model-questions-need-a-human-decision--not-resolved-here)
(by levels, by audio source, or time-limited trial), not a separate decision. Whatever
that call is, this spec only enforces it; it does not pick it.

## Activation flow

`TODO:` specify the full flow once validated against IndieKey:

- **Online activation** — user enters a license key (or it's delivered post-purchase);
  SDK activates against the IndieKey backend and binds a seat/machine.
- **Offline activation** — for studios with no internet on the audio machine: a
  request/response file exchange, or a signed license file the SDK verifies locally.
- **Re-validation cadence** — how often a licensed copy re-checks online, and the
  **offline grace period** before an unreachable backend downgrades to Lapsed (must not
  punish a legitimately-offline studio; must not be an infinite bypass).
- **Deactivation / seat moves** — how a user frees a seat to install on a new machine;
  the per-license **machine/seat limit**.

> ❓ **OPEN — seat policy:** how many simultaneous machines per license, and is it
> self-service to move a seat? (Pro-audio buyers run multiple rooms; be generous enough
> to avoid support load, strict enough to deter sharing.)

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

## Failure & edge cases

`TODO:` define behavior for:

- **Backend unreachable at activation** — clear retry/offline path, never a hard wall on a
  paid user.
- **Trial expiry mid-session** — does the running instance keep working until reload, or
  downgrade live? (Lean: don't yank audio mid-session.)
- **Clock tampering** — trials keyed only to local clock are trivially defeated; rely on
  the provider's server-anchored expiry where possible.
- **Tampered/invalid artifact** — degrade to Demo, don't crash the host.
- **Per-format quirks** — entitlement check must behave identically across VST3 / AU /
  AUv3 / CLAP, including sandboxed AUv3 (file-system access limits — see
  [app.md → platform-specific details](app.md#platform-specific-details)).

## Privacy / legal

- A license key + activation ties a machine to a purchase → personal-data surface. Folds
  into the **single data-protection surface** with
  [server-database → privacy/legal](server-database.md#privacy--legal) and
  [telemetry](telemetry.md#privacy--legal--shared-surface-with-the-server-spec) — consent,
  policy, deletion, export apply across all three. `TODO:` confirm what IndieKey stores and
  for how long, and reflect it in the privacy policy.

## Scope

- **Not v1 build scope.** The pitch demo doesn't need activation; v1 is the game loop. A
  **demo build** (always-Demo state) could, however, aid the pitch.
- Licensing lands at/just before **commercial launch**, alongside the
  [monetization](monetization.md) decisions and the
  [app.md release & distribution](app.md#release--distribution) `TODO:`s.

## Related

- [Monetization spec](monetization.md) (business model, free/paid boundary — the *what*) ·
  [App spec](app.md) (shell, persistence, load-time check, distribution) ·
  [Server & database spec](server-database.md) (account entitlement fields, privacy) ·
  [Overview](../overview.md)
