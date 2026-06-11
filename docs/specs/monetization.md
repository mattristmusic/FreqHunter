# Monetization Spec — Business Model

> 🏁 **Status: model LOCKED (2026-06).** FreqHunter is **free-to-play**. The full core
> **BOOST** game — all 20 levels — ships **free** to drive adoption; revenue comes from
> **paid additional game modes** (a one-time unlock, the **revenue spine**) plus **optional
> cosmetics**, with a **free competitive leaderboard / ranking** as the stickiness engine.
> This **does not change v1 build scope** — v1 is still the fixed-loop BOOST game with the
> hand-tuned 20-level curve; the monetization machinery (mode unlocks, cosmetics, store)
> lands at/after commercial launch. This doc records the locked model, the F2P design space
> it was chosen from, and the calls still open.

> **This is product/business strategy, not rules of play.** The *engagement* mechanics
> people associate with F2P (XP, levels, streaks, achievements, unlocks, themes,
> seasons, leaderboards, ranked) are **game mechanics** and live in
> [gameplay → future systems](gameplay.md#future-systems-post-v1),
> [roadmap](../roadmap.md#future-expansion-modular-optional), and
> [server & database](server-database.md). This spec covers **only how money is made**,
> and how that interacts with those mechanics.

## The locked model (free-to-play, skill-honest) 🔒

- **Free core, forever.** The entire **BOOST** game — all 20 levels, both
  [audio sources](dsp.md) — is **free**. The ear-training itself is **never** paywalled.
  This is a deliberate **mass-adoption / customer-acquisition** play: get the widest
  possible base hunting frequencies, then convert a slice of it.
- **Paid additional modes = the revenue spine.** A **one-time purchase** unlocks
  **expansion game modes** — flagship **CUT** (hunt a *notch/cut* instead of a boost),
  plus future modes. This sells **more game**, never an advantage, and never touches the
  free core training. Because cosmetics alone can't carry a niche-audience economy, the
  **paid modes carry the revenue** and cosmetics are upside.
- **Cosmetics (optional, upside).** Scope/HUD skins, Fortnite-style — **earned, purchased,
  or both** (the earn/purchase split is still ❓ open below). Sells self-expression and
  status, never power or training access.
- **Free competitive leaderboard + ranking = stickiness.** The board stays **free** and is
  the retention engine *and* the conversion funnel: it keeps the free base returning and
  warms them toward the paid modes and cosmetics. ([server & database](server-database.md))

> **Why this shape.** It **maximizes** the ethos rule below. There is no paywall on the
> skill at all, so every rejected mechanic (energy gating, buy-XP, pay-to-skip) has nothing
> to attach to. Revenue rides only on **"more game"** (modes) and **"self-expression"**
> (cosmetics) — the two lanes the ethos filter blesses. The trade is that this is a
> **volume model**: a free base monetized this way needs reach, so the **free leaderboard**
> manufactures the reach, the **paid mode unlock** is the backbone, and cosmetics ride on
> top.

> **Positioning note.** This is a deliberate reposition. FreqHunter is now framed as a
> **free-to-play game with paid expansions + cosmetics**, not a "paid professional tool with
> a demo." It is Fortnite-adjacent in *structure* (free game, sell modes + skins, free
> ranked board) but **skill-honest** in substance: the thing of value — the trained ear —
> is exactly what you can't buy and never have to.

## The ethos filter (the lens this whole doc is judged against)

FreqHunter is a **free-to-play game whose core promise is honest ear training** — given
away to drive adoption and monetized by selling *more game* and *self-expression*, never by
gating or faking the skill. Every monetization candidate is run through the
[design hierarchy](../design-principles.md#design-hierarchy)
(**Fun > Replayability > Progression > Skill > Education**) and the
[guiding question](../design-principles.md#the-guiding-question) ("does this make the
player want one more round?"), with one hard rule layered on top:

> **A mechanic that obstructs, gates, or *fakes* the skill the user came to build fails
> the hierarchy no matter how well it monetizes.** You cannot buy an ear. Anything that
> lets a player pay (or grind) *past* the training — buy XP, skip difficulty, unlock
> exercises from a slot machine, or pay to remove practice friction — hollows out the
> "transfer to real mixing" that is the actual product value. It is rejected on principle,
> not on taste. **The free-core model makes this rule effortless to keep:** the training is
> free, so there is no skill paywall to erect in the first place.

The corollary is the opportunity — and in this model it is *all* of the revenue:
mechanics that sell **self-expression, status, fresh content, or convenience that never
touches training integrity** are fully on-ethos. Here that is paid **modes** (more game)
and **cosmetics** (identity).

## Player segments (for sizing, not for targeting the vulnerable)

Standard F2P segmentation — **whales / dolphins / minnows / non-payers** — is useful for
*modeling* revenue, but FreqHunter monetizes content and identity, not a whale tail. We use
it descriptively, and the free-core model leans hard on the non-payer tier:

- **Non-payers are the engine, not the leftover.** The free full game is the
  customer-acquisition vehicle; non-payers supply leaderboard liquidity, social proof,
  word-of-mouth, and the conversion pool for paid modes/cosmetics. A healthy free base is a
  *requirement* of this model, not a nice-to-have.
- **Conversion targets are content + identity.** Revenue is **one-time mode unlocks**
  (predictable ARPPU, no recurring practice paywall) plus **cosmetic** spend — no
  subscription gating the loop, no open-ended whale extraction. Metrics to watch if/when
  commercialized: install→active, active→paid-mode conversion, cosmetic attach rate,
  ARPU/ARPPU, CAC, and D1/D7/D30 retention (the **free** engagement systems — board,
  ranking, streaks — move retention; monetization rides on top of it).

## Evaluation table

Verdict column applies the ethos filter above. "Scope" is the **earliest** milestone the
mechanic could appear — the core game is free, so monetization mechanics are **never v1**
(v1 ships the free game, not a store).

| Mechanic | F2P archetype | Verdict vs. lens + honest-training | Scope | Status |
| --- | --- | --- | --- | --- |
| **Free full core game (all 20 BOOST levels)** | Free-to-play base | ✅ The foundation. Gives the training away entirely → maximum adoption, zero skill paywall, every rejected mechanic defanged. Revenue must therefore come from *around* the core, never *inside* it. | v1 ships it free; a free build aids the **pitch** | **🔒 LOCKED — the base.** |
| **Paid additional modes — one-time unlock** (CUT, future modes) | Expansion / DLC | ✅ **The revenue spine.** Sells *more game* (a new way to hunt — notches, multi-band, etc.), never an advantage, and the free BOOST core is complete without it. High predictable ARPPU, no whale dependence, no manipulation surface. | Commercial launch | **🔒 LOCKED — headline revenue.** |
| **One-time purchase (for the mode unlock)** | Premium purchase | ✅ The purchase *shape* for modes: pay once, own the modes. No subscription gating practice, no recurring paywall on any loop. | Commercial launch | **🔒 LOCKED — purchase shape.** |
| **Cosmetic unlocks — scope+HUD themes** | Cosmetic / identity (Dota 2, Valorant, Fortnite) | ✅ Sells self-expression/status, never power or training access. Also a future **Explorer** idea ([unlock paths](gameplay.md#meta-progression)); **earned, purchased, or both.** | Post-launch / future | **ADOPT — upside.** Earn/purchase split ❓ open. |
| **Battle-pass-style season (paid premium track)** | Battle Pass | ⚠️ Conditional. The **earn-by-playing** track is on-ethos and lives in [gameplay](gameplay.md#seasons--challenge-ladders-battle-pass-style). A *paid* premium track is acceptable **only if rewards are cosmetic/recognition-only** and it never gates training or modes. Smooths revenue; risks FOMO if mishandled. | Future (needs ethos sign-off) | **ADOPT WITH CARE** — cosmetic-only, no reset-FOMO dark patterns. |
| **Achievements / leaderboards / ranked** | Engagement (not monetization) | ✅ **Strategically central in this model** — the free board/ranking is the stickiness engine *and* the conversion funnel for the free base. It sells the *product*, not items. Specced in [achievements](gameplay.md#achievements) + [leaderboard](server-database.md). | Post-pitch / future | **KEEP FREE — the funnel.** Never monetize. |
| **Ad-driven / rewarded video** | Hypercasual (Subway Surfers) | ❌ Off-brand for an honest-training tool; rewarded-video loops pull toward exactly the friction we reject. The free core is funded by *paid modes*, not by selling the free player's attention. | — | **REJECT** (confirm via sign-off, Q below). |
| **Gacha / randomized pulls for progression or training content** | Gacha (Genshin) | ❌ Randomizing **access to the exercises** behind a slot machine is user-hostile and breaks honest training. Fails Skill/Education outright. | — | **REJECT.** |
| **Loot boxes (in a premium product)** | Loot boxes (EA FC UT) | ❌ Same as gacha **plus** real regulatory exposure (EU restrictions, odds-disclosure mandates). Indefensible. | — | **REJECT.** |
| **Energy / lives / friction gating** | Energy (Candy Crush) | ❌ Blocking someone from **practicing** opposes both the educational mission and the guiding question — and there's nothing to gate anyway, the core is free. | — | **REJECT.** |
| **Pay-to-win** | P2W | ❌ Meaningless in skill training — **you can't buy an ear.** Nothing to sell. | — | **REJECT.** |
| **Buy-XP / pay-to-skip-difficulty** | Time-skip / convenience (Clash of Clans) | ❌ Lets players skip the actual training, hollowing out "transfer to real mixing." The one convenience archetype that **does** touch training integrity here. | — | **REJECT.** |
| **Manipulative FOMO / dark-pattern scarcity** | Scarcity/FOMO levers | ❌ Clashes with honest training and the trust the product depends on. (The failure mode to avoid in the *season* row above.) | — | **REJECT.** |

## The model in detail (locked)

1. **Free full core game.** The complete **BOOST** loop — all 20 levels of the hand-tuned
   curve, both [audio sources](dsp.md) — is free. Nothing about the core training is gated,
   timed, or quantity-limited. The free/paid boundary sits **entirely outside** the core
   loop. (No "by-level" or "by-source" gating — see withdrawn proposals below.)
2. **Paid additional modes — one-time unlock (revenue spine).** The paid catalog is a
   **filter-type ladder** — one game mode per EQ move, each a sellable chunk of content *and*
   a distinct ear skill (owned in
   [gameplay → game modes](gameplay.md#game-modes-the-filter-type-ladder)): **CUT** (notch),
   **LOW/HIGH SHELF**, **HIGH-PASS/LOW-PASS**, and the **COMBO "match-the-curve" final boss**.
   A **single one-time purchase unlocks all of them** (🔒 packaging — not sold piecemeal).
   **CUT** is the flagship / first paid mode and a **near-term deliverable** (it carries the
   revenue), not a far-future maybe; the rest follow as more content to sell. Entitlement to
   modes is enforced by the [licensing spec](licensing.md), stored **separately** from
   progression.
3. **Cosmetics — optional, upside.** Purchasable (and/or earnable) scope+HUD themes. They
   add ARPPU **without** touching training integrity. The **earned-vs-purchased** split is
   still open (Q4).
4. **Engagement stays free — and is the funnel.** Achievements, leaderboards, ranked, and
   the **earn-by-playing season track** are free retention/LTV drivers; in this model the
   free competitive board is the primary engine that turns mass adoption into mode/cosmetic
   conversions. Any *paid* season track is a far-future, cosmetic-only, sign-off-gated maybe.
   **Competitive play-*formats* are free too.** The free/paid line is the **filter-type** axis
   (BOOST free, other filters paid — see [gameplay → two axes of mode](gameplay.md#two-axes-of-mode--filter-type--play-format)),
   **not** the play-format axis: a timed **[Speed Run](gameplay.md#speed-run-competitive-play-format)**
   on the free BOOST core is free **engagement** that feeds the board/funnel, never a paid
   SKU. Paywalling a *format* on the free core would put a gate back inside the free game —
   off-ethos.

This keeps the model honest (the trained ear is free and unbuyable; revenue is *more game* +
*identity*, not a whale tail) and every reward a player can buy is either content they get
to keep or something they could also just *play for*.

## Explicitly rejected (each tied to the hierarchy / honest training)

- **Gacha / randomized pulls for progression or training** — slot-machine access to
  exercises; fails Skill/Education.
- **Loot boxes** — same, plus regulatory exposure; indefensible.
- **Energy / lives / friction gating** — paywalls *practicing the skill*; the anti-"one
  more round" (and moot — the core is free).
- **Pay-to-win** — you can't buy an ear; nothing to sell.
- **Buy-XP / pay-to-skip-difficulty** — skips the training, hollows out real-mixing transfer.
- **Ad-driven / rewarded video** — off-brand; the free core is funded by paid modes, not by
  selling the free player's attention.
- **Manipulative FOMO / dark-pattern scarcity** — corrodes the trust the product depends on.
- **Paywalling any part of the core BOOST curve** — explicitly off the table: the whole
  20-level core is free (this is the resolution of the old "gate by levels / by source"
  boundary question).

## Cross-spec proposals & reconciliations

These touch other specs. Items marked **applied** are reconciled in this pass; **withdrawn**
items were proposals under the old (demo-freemium) model that the locked free-core model
makes moot.

- **`dsp.md` audio-source free-tier flag — WITHDRAWN.** The old proposal to gate one audio
  source to the paid tier is **dropped**: the free/paid boundary is **modes**, not the core
  loop, so **both** sources stay free. The **🔒 LOCKED** audio-source decision is therefore
  left fully intact and untouched by monetization. *No edit to `dsp.md` is needed.*
- **`gameplay.md` "gate by level" note — WITHDRAWN.** The free/paid line does **not** land on
  the 20-level curve; the whole curve is free. **Applied instead:** a cross-reference in
  [gameplay → future systems / unlock paths](gameplay.md#meta-progression) flagging that
  **additional modes (flagship CUT) are the paid revenue spine** per this spec.
- **Entitlement mechanism → owned by the [licensing spec](licensing.md)** (provider:
  IndieKey). **Applied:** under the free-core model the entitlement states re-map — *no
  license* = the **full free BOOST game** (not a crippled demo), *licensed* = **additional
  modes unlocked**. The [app shell checks entitlement at load](app.md#licensing--entitlement)
  to select the **free-core vs. modes-unlocked** surface, and the
  [licensing spec](licensing.md#where-entitlement-is-stored--separate-from-progression)
  owns the rule that **entitlement is not progression** and is stored separately from the
  [profile JSON](app.md#persistence--progression--locked) so it can't be spoofed by editing
  the save file. *Earned* cosmetics may live with progression; *purchased* mode/cosmetic
  entitlement does not. (This spec owns **what's sold vs. free**; licensing only enforces it.)
  **Distribution channel** (direct vs. marketplace) drives revenue share and is still to
  be decided (Q7); the **Reflex licensing** terms it interacted with are ✅ resolved
  (June 2026, confirmed directly with the Reflex team — see [app spec](app.md)).
- **`server-database.md` leaderboard role — elevated.** **Applied:** the free competitive
  board is no longer just a post-pitch nicety — in the free-to-play model it is the
  **stickiness engine and conversion funnel** for the free base. Flagged in
  [server & database](server-database.md). Member-profile **skins** storage is unchanged:
  *earned* cosmetics may sit with progression; **purchased** entitlement must be stored
  separately so it can't be spoofed.
- **`overview.md` → Decisions at a glance — APPLIED.** The business model moves from ❓ OPEN
  to a **🔒 Locked** entry: *"free-to-play — full BOOST game free; one-time unlock for
  additional modes (CUT, …); optional cosmetics; free competitive leaderboard."*

## Open business-model questions

**Resolved this pass (🔒 LOCKED):**

1. **Overall model** — **free-to-play**: full core game free, monetized by paid modes +
   cosmetics + a free competitive board. (Not paid-only, not subscription.)
2. **Free/paid boundary** — the boundary is **additional modes**, *not* the core loop. The
   whole 20-level BOOST curve (and both audio sources) is free; the old "by levels / by
   source / by trial" options are superseded.
3. **Purchase shape** — **one-time** purchase for the mode unlock, plus **optional**
   cosmetic purchases. No subscription gating any loop.

**Still open (need a human decision — not resolved here):**

4. **Cosmetics:** sell scope+HUD themes, make them earn-only, or **both**? (Lean: both —
   earn-first, purchasable too.)
5. **Paid season track:** allow one at all? If yes, confirm **cosmetic-only** and **no
   reset-FOMO** as binding constraints.
6. **Ads:** confirm rejected even as a free-core funding source? (Recommended: yes, reject —
   funded by paid modes instead.)
7. **Distribution channel & pricing:** direct sale vs. marketplace (revenue share), and the
   **mode-unlock price** (and any cosmetic price points) — the **Reflex licensing terms**
   this once waited on are ✅ resolved ([app spec](app.md)).
8. **Regulatory posture:** confirm we stay clear of randomized-reward regulation by
   rejecting gacha/loot boxes (the table already does — this is a sign-off, not a design).

## Related

- [Design principles](../design-principles.md) (the lens) ·
  [Licensing spec](licensing.md) (the entitlement mechanism — IndieKey; free-core vs.
  modes-unlocked) ·
  [Gameplay → future systems](gameplay.md#future-systems-post-v1) (the engagement layer:
  modes, seasons, combos, achievements, unlocks) ·
  [App spec](app.md) (shell, persistence, distribution, Reflex licensing) ·
  [DSP spec](dsp.md) (audio sources — both free) ·
  [Server & database](server-database.md) (free leaderboard — the stickiness engine) ·
  [Roadmap](../roadmap.md) · [Overview](../overview.md)
