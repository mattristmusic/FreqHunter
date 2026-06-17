# Monetization Spec — Business Model

> 🔄 **Status: model REVISED (playtest feedback, 2026-06).** The free/paid boundary moved —
> **and then the free-tier level cap was dropped (June 2026):** the **free browser build is now
> the COMPLETE 20-level BOOST game**, not a capped slice. The **downloadable plugin is the paid
> product** — a one-time purchase whose value is **capability + content + identity**, not level
> count: the **DAW insert** (hunt your own audio), the **additional modes** (flagship **CUT**),
> and cosmetics. The **competitive leaderboard stays free** but is **gated behind a lightweight
> email signup** (which doubles as the launch/marketing list). This **does not change v1 build
> scope** — v1 is still the fixed-loop BOOST game with the hand-tuned 20-level curve; what
> changed is *where the money line sits*. This doc records the revised model, the design space
> it was chosen from, and the calls still open.

> ⏪ **Supersedes the prior lock.** An earlier pass (also 2026-06) locked a *different* shape:
> a **free full BOOST plugin**, with revenue only from paid modes on top. A second playtest
> reframed it — the **plugin is now the paid SKU** and the **free tier is the browser build**.
> A follow-up (June 2026) then **dropped the free level cap** entirely: the browser build is the
> **whole 20-level game**, free, and the plugin sells **your-own-audio + modes + cosmetics**,
> never level count. The old "free core *plugin* forever" language below has been updated to the
> web-free / plugin-paid model; the **ethos rules** (you can't buy an ear; no gacha/energy/p2w)
> carry over intact — and are now *trivially* honest, since the entire trainer is free.

> **This is product/business strategy, not rules of play.** The *engagement* mechanics
> people associate with F2P (XP, levels, streaks, achievements, unlocks, themes,
> seasons, leaderboards, ranked) are **game mechanics** and live in
> [gameplay → future systems](gameplay.md#future-systems-post-v1),
> [roadmap](../roadmap.md#future-expansion-modular-optional), and
> [server & database](server-database.md). This spec covers **only how money is made**,
> and how that interacts with those mechanics.

## The model (web-free, plugin-paid, skill-honest)

- **Free web build = the funnel (the whole game).** A **playable browser build** of the BOOST
  game is **free** and is the customer-acquisition vehicle. It is the **complete game, not a
  crippled slice** — the full 20-level ladder, a genuine trainer that stands on its own:
  - **Full 20-level ladder, free.** No level cap — the browser build runs the whole BOOST
    curve (levels 1→20). The "more game" reason to buy isn't *more levels*, it's **capability +
    content** (your own audio, extra modes) — see the paid plugin below.
  - **Pink-noise carrier only.** A browser page can't be a DAW insert, so the web build hunts
    the internal [pink-noise bed](dsp.md#audio-source--locked) — repeatable, honest training,
    but *not* your own audio. This is the one structural free/paid line, and it's a *capability*
    boundary, not a content gate.
  - **Email-gated leaderboard.** Submitting to / appearing on the [free
    leaderboard](server-database.md) needs a **lightweight email signup** — which is also the
    launch/marketing list. Play anonymously for free; give an email to compete.
    - 🔄 **Now wired (June 2026): GAME OVER is the conversion moment.** When a survival run ends,
      the browser build claims/ranks it with a passwordless **magic-link** account (email +
      handle), shows the player their **rank**, then surfaces a **"Get the plugin"** CTA — the
      funnel runs both ways (play free → rank → buy; buy → rank as a verified owner). The
      signup is the soft funnel step; it never gates *playing*. ([server spec](server-database.md), [web spec](web.md))
- **Paid plugin = the product (one-time purchase).** The downloadable **VST3/AU/AAX/AUv3/CLAP
  plugin** is the paid SKU. The 20-level game itself is already free in the browser; a single
  one-time purchase adds **capability + content + identity**:
  - the **DAW insert source** — hunt frequencies in *your own* mixes, the headline capability
    the browser fundamentally can't offer (the anchor reason to buy);
  - the **additional modes** — flagship **CUT** (hunt a *notch* instead of a boost), plus the
    [filter-type ladder](gameplay.md#game-modes-the-filter-type-ladder) (shelves, passes, COMBO);
  - **cosmetics** (scope/HUD skins — optional upside, **earned, purchased, or both**, split ❓ below).
- **Free competitive leaderboard + ranking = stickiness.** The board stays **free** (email to
  enter) and is the retention engine *and* the conversion funnel: it keeps free web players
  returning and warms them toward the paid plugin. ([server & database](server-database.md))

> **Why this shape.** It keeps the ethos rule below intact while giving the paid product a
> **strong, honest value proposition the free tier can't fake**: running the trainer **on your
> own audio inside your DAW**, plus the extra modes. The skill is still not for sale — the free
> web build trains a real ear on the *whole* 20-level ladder — and every rejected mechanic
> (energy gating, buy-XP, pay-to-skip, gacha) still has nothing to attach to. Revenue rides on
> **capability + content** (DAW insert, extra modes) and **self-expression** (cosmetics).

> **Positioning note.** This reframes FreqHunter as a **free browser game that converts to a
> paid pro plugin** — "try it free in the browser, buy the plugin to use it on your tracks."
> It is closer to a *freemium demo → full product* funnel than the previous "free-to-play game
> with paid modes" framing, but stays **skill-honest** in substance: the free build is real
> training (not a time-limited tease), and the trained ear — the thing of value — is exactly
> what you can't buy and don't have to.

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
> not on taste. **The web-free tier keeps this rule honest:** the *entire* trainer is always
> free (the whole 20-level browser BOOST build on pink noise) — the paywall sits on **DAW
> integration, extra modes, and cosmetics**, never on a manipulation mechanic, never on locked
> levels, and never on a *crippled* free experience.

> ⚖️ **The tension that used to live here — resolved.** An interim model put the **full ladder**
> behind the purchase, which created a real "is the free slice a genuine trainer?" tension. The
> June 2026 de-cap removes it: the **entire** 20-level trainer is free again, so this rule is
> **trivially honest** — only **your-own-audio**, the **extra modes**, and **cosmetics** sit
> behind the purchase (capability + content + identity, never the skill, never a locked level).
> The remaining discipline is simply to keep selling *capability/content*, never a manipulation
> mechanic, and never to re-introduce a level gate.

The corollary is the opportunity: mechanics that sell **capability, fresh content,
self-expression, or convenience that never touches training integrity** are fully on-ethos.
Here that is the **paid plugin** (DAW insert + extra modes — more game and your-own-audio)
and **cosmetics** (identity).

## Player segments (for sizing, not for targeting the vulnerable)

Standard F2P segmentation — **whales / dolphins / minnows / non-payers** — is useful for
*modeling* revenue, but FreqHunter monetizes content and identity, not a whale tail. We use
it descriptively, and the free-core model leans hard on the non-payer tier:

- **Non-payers are the engine, not the leftover.** The free web build is the
  customer-acquisition vehicle; non-payers supply leaderboard liquidity, social proof,
  word-of-mouth, and the conversion pool for the paid plugin/cosmetics. A healthy free base is a
  *requirement* of this model, not a nice-to-have.
- **Conversion targets are content + capability + identity.** Revenue is the **one-time plugin purchase**
  (predictable ARPPU, no recurring practice paywall) plus **cosmetic** spend — no
  subscription gating the loop, no open-ended whale extraction. Metrics to watch if/when
  commercialized: install→active, web→plugin-purchase conversion, cosmetic attach rate,
  ARPU/ARPPU, CAC, and D1/D7/D30 retention (the **free** engagement systems — board,
  ranking, streaks — move retention; monetization rides on top of it).

## Evaluation table

Verdict column applies the ethos filter above. "Scope" is the **earliest** milestone the
mechanic could appear — a free tier always exists (the web build), so monetization mechanics
are **never v1** (v1 ships the game, not a store).

| Mechanic | F2P archetype | Verdict vs. lens + honest-training | Scope | Status |
| --- | --- | --- | --- | --- |
| **Free web build = the whole game** (browser BOOST, pink-noise, all 20 levels) | Freemium funnel | ✅ The funnel. The *complete* trainer given away → adoption + a try-before-buy, with no manipulation mechanic, no locked levels, no *crippled* experience. Revenue comes from *around* it (the paid plugin), never from faking the skill. | Pre/at launch; a free web build aids the **pitch** | **🔄 REVISED — de-capped funnel.** |
| **Paid plugin — one-time purchase** (DAW insert + modes + cosmetics) | Premium product | ✅ **The revenue product.** Sells **capability** (hunt your own audio in a DAW — the browser can't), **content** (extra modes: CUT, shelves, passes, COMBO) and **identity** (cosmetics), never an advantage, never a locked level, never the skill itself. The 20-level game is already free; the plugin is bought for your-own-audio + modes. One predictable ARPPU charge, no whale dependence, no manipulation surface. | Commercial launch | **🔄 REVISED — headline revenue.** |
| **One-time purchase (for the plugin)** | Premium purchase | ✅ The purchase *shape*: pay once, own the plugin and everything it unlocks. No subscription gating practice, no recurring paywall on any loop. | Commercial launch | **🔒 LOCKED — purchase shape.** |
| **Email-gated free leaderboard** | Lead-gen / funnel | ✅ The board is free but **requires an email** to enter — try-free, compete-with-email. The email *is* the marketing list and the conversion channel to the paid plugin. Personal data → privacy surface ([server](server-database.md#privacy--legal)). | Post-pitch / launch | **🔄 ADD — the email funnel.** |
| **Cosmetic unlocks — scope+HUD themes** | Cosmetic / identity (Dota 2, Valorant, Fortnite) | ✅ Sells self-expression/status, never power or training access. Also a future **Explorer** idea ([unlock paths](gameplay.md#meta-progression)); **earned, purchased, or both.** | Post-launch / future | **ADOPT — upside.** Earn/purchase split ❓ open. |
| **Battle-pass-style season (paid premium track)** | Battle Pass | ⚠️ Conditional. The **earn-by-playing** track is on-ethos and lives in [gameplay](gameplay.md#seasons--challenge-ladders-battle-pass-style). A *paid* premium track is acceptable **only if rewards are cosmetic/recognition-only** and it never gates training or modes. Smooths revenue; risks FOMO if mishandled. | Future (needs ethos sign-off) | **ADOPT WITH CARE** — cosmetic-only, no reset-FOMO dark patterns. |
| **Achievements / leaderboards / ranked** | Engagement (not monetization) | ✅ **Strategically central in this model** — the free board/ranking is the stickiness engine *and* the conversion funnel for the free base. It sells the *product*, not items. Specced in [achievements](gameplay.md#achievements) + [leaderboard](server-database.md). | Post-pitch / future | **KEEP FREE — the funnel.** Never monetize. |
| **Ad-driven / rewarded video** | Hypercasual (Subway Surfers) | ❌ Off-brand for an honest-training tool; rewarded-video loops pull toward exactly the friction we reject. The free web build is funded by the *paid plugin*, not by selling the free player's attention. | — | **REJECT** (confirm via sign-off, Q below). |
| **Gacha / randomized pulls for progression or training content** | Gacha (Genshin) | ❌ Randomizing **access to the exercises** behind a slot machine is user-hostile and breaks honest training. Fails Skill/Education outright. | — | **REJECT.** |
| **Loot boxes (in a premium product)** | Loot boxes (EA FC UT) | ❌ Same as gacha **plus** real regulatory exposure (EU restrictions, odds-disclosure mandates). Indefensible. | — | **REJECT.** |
| **Energy / lives / friction gating** | Energy (Candy Crush) | ❌ Blocking someone from **practicing** opposes both the educational mission and the guiding question — and there's nothing to gate anyway, a free web tier exists. | — | **REJECT.** |
| **Pay-to-win** | P2W | ❌ Meaningless in skill training — **you can't buy an ear.** Nothing to sell. | — | **REJECT.** |
| **Buy-XP / pay-to-skip-difficulty** | Time-skip / convenience (Clash of Clans) | ❌ Lets players skip the actual training, hollowing out "transfer to real mixing." The one convenience archetype that **does** touch training integrity here. | — | **REJECT.** |
| **Manipulative FOMO / dark-pattern scarcity** | Scarcity/FOMO levers | ❌ Clashes with honest training and the trust the product depends on. (The failure mode to avoid in the *season* row above.) | — | **REJECT.** |

## The model in detail (revised)

1. **Free web build (the funnel — the whole game).** A playable **browser** build of the
   **BOOST** loop is free, and it's the **complete 20-level game** (no level cap). Its only
   structural limit is **capability, not content**: the **pink-noise carrier only** (a web page
   can't insert into a DAW), plus an **email gate on leaderboard entry** (anonymous free play;
   email to compete). It is the real, full trainer, not a time-limited demo. (See
   [web spec](web.md) — the site now *hosts the playable free game*, not just marketing.)
2. **Paid plugin — one-time purchase (the product & revenue).** The downloadable
   VST3/AU/AAX/AUv3/CLAP plugin is the paid SKU. The 20-level game is already free in the browser;
   a **single one-time purchase** adds, bundled:
   - the **DAW insert source** — the player's own audio through the same hunt
     ([audio source](dsp.md#audio-source--locked)), the capability the browser can't offer (the
     anchor reason to buy);
   - the **additional modes** — the **filter-type ladder** (one mode per EQ move, each a
     sellable chunk of content *and* a distinct ear skill, owned in
     [gameplay → game modes](gameplay.md#game-modes-the-filter-type-ladder)): **CUT** (notch,
     the flagship / near-term mode), **LOW/HIGH SHELF**, **HIGH-PASS/LOW-PASS**, and the
     **COMBO "match-the-curve" final boss**;
   - **cosmetics** (below).

   Modes are **bundled with the purchase**, not sold piecemeal (🔒 packaging). A standalone /
   AUv3 mobile build can ride the same paid entitlement. Entitlement is enforced by the
   [licensing spec](licensing.md), stored **separately** from progression.
3. **Cosmetics — optional, upside.** Purchasable (and/or earnable) scope+HUD themes in the
   plugin. Add ARPPU **without** touching training integrity. **Earned-vs-purchased** split ❓ (Q4).
4. **Engagement stays free — and is the funnel.** Achievements, leaderboards, ranked, and the
   **earn-by-playing season track** are free retention/LTV drivers; the **email-gated free
   board** is the primary engine that turns free web adoption into plugin conversions. Any
   *paid* season track is a far-future, cosmetic-only, sign-off-gated maybe. **Competitive
   play-*formats* are free too** — a timed **[Speed Run](gameplay.md#speed-run-competitive-play-format)**
   on the BOOST core is free **engagement** that feeds the board/funnel, never a paid SKU.

This keeps the model honest (a real trained ear is available free in the browser and is never
*for sale*; revenue is **capability + content + identity**, not a whale tail) and every reward a
player can buy is either content/capability they keep or something they could also just *play for*.

## Explicitly rejected (each tied to the hierarchy / honest training)

- **Gacha / randomized pulls for progression or training** — slot-machine access to
  exercises; fails Skill/Education.
- **Loot boxes** — same, plus regulatory exposure; indefensible.
- **Energy / lives / friction gating** — paywalls *practicing the skill*; the anti-"one
  more round" (and moot — a free web tier exists; and the new health/lives GAME OVER is free
  gameplay, never a paid continue — see the dedicated rejection below).
- **Pay-to-win** — you can't buy an ear; nothing to sell.
- **Buy-XP / pay-to-skip-difficulty** — skips the training, hollows out real-mixing transfer.
- **Ad-driven / rewarded video** — off-brand; the free web build is funded by the paid plugin, not by
  selling the free player's attention.
- **Manipulative FOMO / dark-pattern scarcity** — corrodes the trust the product depends on.
- **Paid "continues" on the health-bar GAME OVER** — explicitly off the table. The new
  [health/lives system](gameplay.md#health--survival-lives) is **free gameplay stakes**, not a
  monetization hook: there is **no purchasable continue, no buy-a-refill, no pay-to-revive**.
  Selling your way past a GAME OVER would be energy-gating by another name (and a pay-to-skip on
  the training) — rejected. A K.O. costs only run momentum, and a fresh coin is always free.
- **A *crippled* free web tier (demo nag).** The free browser build must stay a **genuine
  trainer** — and it now *is* the **whole 20-level game** on pink noise, not a teaser that nags
  to buy. The paywall is on **DAW integration + extra modes + cosmetics** — capability, content,
  and identity — never a locked level and never a manipulation mechanic. (The June 2026 de-cap
  restored the original "the whole 20-level core is free" promise: only your-own-audio, modes,
  and cosmetics are paid.)

## Cross-spec proposals & reconciliations

These touch other specs. Items marked **applied** are reconciled in this pass; the second
playtest's web-free / plugin-paid pivot re-opens two that the prior free-core model had closed.

- **`dsp.md` audio-source tier — RE-OPENED & APPLIED.** Under the new boundary the two
  [audio sources](dsp.md#audio-source--locked) **do** split across the free/paid line — but by
  **delivery**, not by a paywall flag inside one build: the free **browser** build can only run
  the **pink-noise** carrier (a web page isn't a DAW insert), and the **host-insert** source is
  the paid **plugin's** headline capability. The DSP audio-source decision itself is unchanged
  (both sources exist, replace-style, detection source-agnostic); what changed is *which build
  exposes which source*. The DSP spec's [sub-frequency roll-off](dsp.md#sub-frequency-roll-off--out-of-guess-range)
  applies to both.
- **`gameplay.md` modes = paid content — APPLIED (re-housed).** The modes ladder is still the
  paid content, now **bundled into the paid plugin** rather than sold on top of a free plugin.
  The [gameplay → unlock paths](gameplay.md#meta-progression) cross-reference (additional modes,
  flagship CUT) still holds; only the packaging (plugin-bundled) changed.
- **Entitlement mechanism → owned by the [licensing spec](licensing.md)** (JUCE-native
  product unlocking — RSA key files + a storefront/signing endpoint; IndieKey dropped June
  2026). **Applied (re-mapped):** the entitlement states now key off **plugin purchase** —
  *unlicensed plugin* = a **locked** surface (full game on pink noise, BOOST only — or pushes to
  buy), *licensed plugin* = **your own audio (insert) + modes + cosmetics**; the free **web** build
  is unlicensed by construction (no install to license) and **is the trial** — there is no
  time-limited plugin trial. The [app shell checks entitlement at load](app.md#licensing--entitlement) to
  select the surface, and the
  [licensing spec](licensing.md#where-entitlement-is-stored--separate-from-progression)
  owns the rule that **entitlement is not progression** and is stored separately from the
  [profile JSON](app.md#persistence--progression--locked) so it can't be spoofed by editing
  the save file. *Earned* cosmetics may live with progression; *purchased* entitlement does not.
  **Distribution channel** (direct vs. marketplace) drives revenue share and is still open (Q10);
  the **UI stack carries no third-party runtime-distribution license** to clear (JUCE + OS-native
  WebView — see [app spec](app.md)).
- **`server-database.md` leaderboard role — elevated + email-gated.** **Applied:** the free
  competitive board is the **stickiness engine and conversion funnel**, and entry now **requires
  an email account** ([Identity](server-database.md#identity)) — the email is the marketing list
  and the channel that markets the paid plugin to free web players. Member-profile **skins**
  storage is unchanged: *earned* cosmetics may sit with progression; **purchased** entitlement
  must be stored separately so it can't be spoofed.
- **`web.md` → the site now hosts the playable free game — APPLIED.** The free browser build is
  served *by the marketing site*, so the site's job grows from "pitch + signup" to "pitch +
  **play free** + email-to-compete + **buy the plugin**." Reflected in [web.md](web.md).
- **`overview.md` → Decisions at a glance — APPLIED.** The business-model entry is rewritten to
  the **web-free / plugin-paid** model (see [overview.md](../overview.md)).

## Open business-model questions

**Resolved this pass (🔄 REVISED — second playtest, 2026-06):**

1. **Overall model** — **web-free → plugin-paid funnel**: the free browser BOOST build is the
   funnel (the **whole 20-level game**); the downloadable plugin is the paid product (**DAW
   insert + modes + cosmetics** — capability/content/identity, not level count); the competitive
   board is free but **email-gated**. (Not subscription; not a crippled demo.) *Supersedes* the
   prior "free full plugin, sell modes on top" lock.
2. **Free/paid boundary** — the boundary is the **delivery + capability tier**: free =
   **browser**, pink-noise, the **whole 20-level game**, email-to-compete; paid = **plugin**,
   **DAW insert** (your own audio) + **modes** + **cosmetics**. There is **no level gate** — the
   modes ladder is bundled *into* the paid plugin, and level count is not a free/paid lever.
3. **Purchase shape** — **one-time** purchase for the plugin (everything bundled), plus
   **optional** cosmetic purchases. No subscription gating any loop.

**Still open (need a human decision — not resolved here):**

4. ✅ **Web free cap — RESOLVED (de-capped, June 2026):** there is **no level cap**. The free
   browser build is the **complete 20-level game**; the email gate is **only** for leaderboard
   entry (anonymous free play stays fully open). The free/paid line is purely capability +
   content + identity (your-own-audio, modes, cosmetics), never level count.
5. **Email gate scope:** confirm email is required **only to enter the leaderboard** (anonymous
   free play stays open), and that it doubles as the marketing list under one consent
   ([privacy surface](server-database.md#privacy--legal)).
6. **Modes packaging (revisit):** modes are bundled into the one plugin purchase for now —
   confirm they never fragment into a piecemeal upsell later (or, if they do, that it's "more
   game," never a gate on the base plugin's training).
7. **Cosmetics:** sell scope+HUD themes, make them earn-only, or **both**? (Lean: both —
   earn-first, purchasable too.)
8. **Paid season track:** allow one at all? If yes, confirm **cosmetic-only** and **no
   reset-FOMO** as binding constraints.
9. **Ads:** confirm rejected even as a free-tier funding source? (Recommended: yes, reject —
   funded by the paid plugin instead.)
10. **Distribution channel & pricing:** direct sale vs. marketplace (revenue share), and the
    **plugin price** (and any cosmetic price points) — with **no third-party UI-runtime
    license** in the way (JUCE + OS-native WebView — [app spec](app.md)).
11. **Regulatory posture:** confirm we stay clear of randomized-reward regulation by
    rejecting gacha/loot boxes (the table already does — this is a sign-off, not a design).

## Related

- [Design principles](../design-principles.md) (the lens) ·
  [Licensing spec](licensing.md) (the entitlement mechanism — JUCE-native product unlocking; unlicensed vs.
  plugin-unlocked) ·
  [Gameplay → future systems](gameplay.md#future-systems-post-v1) (the engagement layer:
  modes, seasons, combos, achievements, unlocks) ·
  [App spec](app.md) (shell, persistence, distribution, WebView UI) ·
  [DSP spec](dsp.md) (audio sources — pink-noise = free web, insert = paid plugin) ·
  [Web spec](web.md) (the site that hosts the free build) ·
  [Server & database](server-database.md) (free, email-gated leaderboard — the stickiness engine) ·
  [Affiliate links spec](affiliate-links.md) (partner referral program) ·
  [Roadmap](../roadmap.md) · [Overview](../overview.md)
