# Monetization Spec — Business Model

> 🏁 **Status: business model is currently UNDECIDED.** The rest of the docs are silent
> on how FreqHunter makes money; this spec **opens** that question deliberately. Nothing
> here is locked yet, and **none of it changes v1 build scope** — v1 is the fixed-loop
> game with the hand-tuned 20-level curve. This doc evaluates the free-to-play (F2P)
> design space, recommends a subset, and lists the calls the user still has to make.

> **This is product/business strategy, not rules of play.** The *engagement* mechanics
> people associate with F2P (XP, levels, streaks, achievements, unlocks, themes,
> seasons, leaderboards, ranked) are **game mechanics** and live in
> [gameplay → future systems](gameplay.md#future-systems-post-v1),
> [roadmap](../roadmap.md#future-expansion-modular-optional), and
> [server & database](server-database.md). This spec covers **only how money is made**,
> and how that interacts with those mechanics.

## The ethos filter (the lens this whole doc is judged against)

FreqHunter is a **paid professional audio tool whose core promise is honest ear
training** — not a mobile arcade optimizing for whales. Every monetization candidate is
run through the [design hierarchy](../design-principles.md#design-hierarchy)
(**Fun > Replayability > Progression > Skill > Education**) and the
[guiding question](../design-principles.md#the-guiding-question) ("does this make the
player want one more round?"), with one hard rule layered on top:

> **A mechanic that obstructs, gates, or *fakes* the skill the user paid to build fails
> the hierarchy no matter how well it monetizes.** You cannot buy an ear. Anything that
> lets a player pay (or grind) *past* the training — buy XP, skip difficulty, unlock
> exercises from a slot machine, or pay to remove practice friction — hollows out the
> "transfer to real mixing" that is the actual product value. It is rejected on principle,
> not on taste.

The corollary is the opportunity: mechanics that sell **self-expression, status, fresh
content, or convenience that never touches training integrity** are fully on-ethos and
are where the money should come from.

## Player segments (for sizing, not for targeting the vulnerable)

Standard F2P segmentation — **whales / dolphins / minnows / non-payers** — is useful for
*modeling* revenue, but FreqHunter is a paid pro tool, not a whale-extraction funnel.
We use it descriptively:

- **Non-payers** still add value as leaderboard liquidity, social proof, word-of-mouth,
  and demo-tier conversion candidates.
- The viable model only works if **LTV > CAC**; the recommended model below leans on a
  **one-time purchase** (high, predictable ARPPU; no reliance on a tiny whale tail) rather
  than open-ended spend. Metrics to watch if/when commercialized: conversion rate
  (demo→paid), ARPU/ARPPU, LTV, CAC, and D1/D7/D30 retention (the engagement systems, not
  monetization, move retention).

## Evaluation table

Verdict column applies the ethos filter above. "Scope" is the **earliest** milestone the
mechanic could appear — it is **never v1** (v1 ships the game, not a store).

| Mechanic | F2P archetype | Verdict vs. lens + honest-training | Scope | Recommendation |
| --- | --- | --- | --- | --- |
| **Freemium: free lite/demo → paid full** | Software freemium | ✅ Most honest fit for a paid plugin. The demo *shows* the training works, then sells the full curve/sources. Doesn't fake or gate skill — it gates **quantity of content**, which is fair. | Commercial launch (a *demo build* could even aid the **pitch**) | **ADOPT — headline model.** |
| **One-time paid full version** | Premium purchase | ✅ The base. High predictable ARPPU, no whale dependence, no manipulation surface. Aligns buyer and product: you pay once for a tool. | Commercial launch | **ADOPT — the default base model.** |
| **Cosmetic unlocks — scope+HUD themes** | Cosmetic / identity (Dota 2, Valorant) | ✅ Sells self-expression/status, never power or training access. Already a future **Explorer** idea ([unlock paths](gameplay.md#meta-progression)); can be **earned, purchased, or both**. | Post-pitch / future | **ADOPT (optional).** Earned-first; selling them is fine. |
| **Paid content packs / DLC** (new audio sources, modes, level expansions) | Expansion / DLC | ✅ Sells *more game*, not an advantage. Honest as long as the **base training is complete** without them and packs don't trivialize the curve. | Future | **ADOPT (optional, later).** |
| **Battle-pass-style season (paid premium track)** | Battle Pass (the dominant recent model) | ⚠️ Conditional. The **earn-by-playing** track is on-ethos and lives in [gameplay](gameplay.md#seasons--challenge-ladders-battle-pass-style). A *paid* premium track is acceptable **only if rewards are cosmetic/recognition-only** and it never gates training. Smooths revenue; risks FOMO if mishandled. | Future (needs ethos sign-off) | **ADOPT WITH CARE** — cosmetic-only, no reset-FOMO dark patterns. |
| **Achievements / leaderboards / ranked** | Engagement (not monetization) | ✅ Not a money mechanic — it's retention that lifts LTV. Already specced ([achievements](gameplay.md#achievements), [leaderboard](server-database.md)). | Post-pitch / future | **RECONCILE, don't monetize.** Keep free; it sells the *product*, not items. |
| **Ad-driven / rewarded video** | Hypercasual (Subway Surfers) | ❌ Off-brand for a paid pro tool; trains users to expect free; rewarded-video loops pull toward exactly the friction we reject. | — | **REJECT** (even for a free tier). |
| **Gacha / randomized pulls for progression or training content** | Gacha (Genshin) | ❌ Randomizing **access to the exercises** behind a slot machine is user-hostile and breaks honest training. Fails Skill/Education outright. | — | **REJECT.** |
| **Loot boxes (in a premium product)** | Loot boxes (EA FC UT) | ❌ Same as gacha **plus** real regulatory exposure (EU restrictions, odds-disclosure mandates). Indefensible in a pro tool. | — | **REJECT.** |
| **Energy / lives / friction gating** | Energy (Candy Crush) | ❌ Blocking someone from **practicing a skill they paid to learn** opposes both the educational mission and the guiding question — it literally *stops* the round. | — | **REJECT.** |
| **Pay-to-win** | P2W | ❌ Meaningless in skill training — **you can't buy an ear.** Nothing to sell. | — | **REJECT.** |
| **Buy-XP / pay-to-skip-difficulty** | Time-skip / convenience (Clash of Clans) | ❌ Lets players skip the actual training, hollowing out the "transfer to real mixing" intent. The one convenience archetype that **does** touch training integrity here. | — | **REJECT.** |
| **Manipulative FOMO / dark-pattern scarcity** | Scarcity/FOMO levers | ❌ Clashes with honest training and the trust a paid pro tool depends on. (Note: this is the failure mode to avoid in the *season* row above.) | — | **REJECT.** |

## Recommended subset

**Headline recommendation — Freemium (free lite/demo → one-time paid full).** This is the
most natural, honest F2P-adjacent model for a paid plugin and the decision the specs most
need:

1. **A free lite/demo tier** that proves the training loop works, gated by **content
   quantity**, not by faking or blocking skill. Candidate gating lines (see open
   questions — this is a real decision, not settled):
   - **By levels** — e.g. levels 1–5 free, full 20-level curve paid; or
   - **By audio source** — pink-noise bed free, the player's own insert-signal carrier
     paid (the "pro" use case); or
   - **Time-limited trial** of the full plugin.
2. **A one-time paid full version** as the base purchase. No subscription gating practice,
   no recurring paywall on the core loop.
3. **Optional, later, cosmetic-only:** purchasable (or earned) scope+HUD themes, and paid
   content packs (new sources/modes/expansions). These add ARPPU **without** touching
   training integrity.
4. **Engagement stays free.** Achievements, leaderboards, ranked, and the **earn-by-playing
   season track** are retention/LTV drivers, not paywalls. Any *paid* season track is a
   far-future, cosmetic-only, sign-off-gated maybe.

This keeps the model honest (LTV from a fair one-time purchase + optional cosmetics, not a
whale tail), and every reward a player can buy is something they could also just *play
for*.

## Explicitly rejected (each tied to the hierarchy / honest training)

- **Gacha / randomized pulls for progression or training** — slot-machine access to
  exercises; fails Skill/Education.
- **Loot boxes** — same, plus regulatory exposure; indefensible in a pro tool.
- **Energy / lives / friction gating** — paywalls *practicing the skill you paid to
  learn*; the anti-"one more round."
- **Pay-to-win** — you can't buy an ear; nothing to sell.
- **Buy-XP / pay-to-skip-difficulty** — skips the training, hollows out real-mixing
  transfer.
- **Ad-driven / rewarded video** — off-brand for a paid pro tool; normalizes the friction
  we reject.
- **Manipulative FOMO / dark-pattern scarcity** — corrodes the trust a paid pro tool
  depends on.

## Cross-spec proposals (❓ OPEN — proposed, not applied)

These touch other specs and are **proposals for the user to accept**, not edits made
silently:

- **`dsp.md` audio-source list** — add a **free-tier carrier flag**: e.g. pink-noise
  available in the free tier, the player's insert signal gated to paid (or vice versa).
  This intersects the **🔒 LOCKED** audio-source decision, so it must not change *what*
  the sources are or how detection works — only *entitlement* to them. Needs sign-off
  precisely because it brushes a locked decision.
- **Entitlement mechanism → now owned by the [licensing spec](licensing.md)** (provider:
  IndieKey). The earlier proposal to add an entitlement note to `app.md` is **applied**:
  the [app shell checks entitlement at load](app.md#licensing--entitlement) and the
  [licensing spec](licensing.md#where-entitlement-is-stored--separate-from-progression)
  owns the rule that **license entitlement is not progression** and is stored separately
  from the [profile JSON](app.md#persistence--progression--locked) so it can't be spoofed
  by editing the save file. *Earned* cosmetics may live with progression; *purchased*
  entitlement does not. (This spec still owns **what's sold vs. free** — licensing only
  enforces it.) Also: **distribution channel**
  (direct vs. plugin marketplace such as Plugin Alliance / Splice) drives revenue share
  and interacts with the existing ❓ **Reflex licensing** open question — they should be
  decided together.
- **`gameplay.md`** — if the free tier gates **by level**, the free/paid line lands on the
  20-level curve; flag there that the curve is one continuous design even if the first N
  levels ship free. (No mechanic change — only an entitlement boundary.)
- **`server-database.md` member-profile fields** — the
  [candidate account & profile data model](server-database.md#member-profile--mostly-future-cosmeticsocial--overlaps-the-f2p-spec)
  records **skins** and the self-expression profile (artist name / bio / genre / links) as
  *storage* questions, but **what's sold, earned, or free is this spec's call**, judged
  against the ethos filter. Keep the earned-vs-purchased split honest there: *earned*
  cosmetics may sit with progression, **purchased entitlement must be stored separately**
  (the `app.md` proposal above) so it can't be spoofed by editing the profile.
- **`overview.md` → Decisions at a glance** — add an ❓ OPEN entry: *"Business model —
  undecided; see [monetization spec](specs/monetization.md)."* Proposed, since it edits
  the source-of-truth summary.

## Open business-model questions (need a human decision — not resolved here)

1. **Overall model:** free-lite → paid-full (recommended), paid-only (no free tier), or
   subscription? (Recommend **against** subscription gating the core practice loop.)
2. **Free/paid boundary:** gate the free tier by **levels**, by **audio source**, or by a
   **time-limited trial**? (This is the cross-spec call into `dsp.md`/`gameplay.md`.)
3. **Purchase shape:** one-time purchase, subscription, or a hybrid (one-time + optional
   cosmetic/pack purchases)?
4. **Cosmetics:** sell scope+HUD themes, make them earn-only, or both?
5. **Paid season track:** allow one at all? If yes, confirm **cosmetic-only** and **no
   reset-FOMO** as binding constraints.
6. **Ads:** confirm rejected even for a free tier? (Recommended: yes, reject.)
7. **Distribution channel & pricing:** direct sale vs. marketplace (revenue share), and
   price anchoring/tiers — decide alongside **Reflex licensing terms** ([app spec](app.md)).
8. **Regulatory posture:** confirm we stay clear of randomized-reward regulation by
   rejecting gacha/loot boxes (the table already does — this is a sign-off, not a design).

## Related

- [Design principles](../design-principles.md) (the lens) ·
  [Licensing spec](licensing.md) (the entitlement mechanism — IndieKey) ·
  [Gameplay → future systems](gameplay.md#future-systems-post-v1) (the engagement layer:
  seasons, combos, achievements, unlocks) ·
  [App spec](app.md) (shell, persistence, distribution, Reflex licensing) ·
  [DSP spec](dsp.md) (audio sources) ·
  [Server & database](server-database.md) (leaderboard, daily seed) ·
  [Roadmap](../roadmap.md) · [Overview](../overview.md)
</content>
</invoke>
