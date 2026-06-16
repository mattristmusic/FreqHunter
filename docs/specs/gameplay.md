# Gameplay Spec — Mechanics & Systems

The detailed game-design rules: the round state machine, scoring math, streak and XP
economy, and level progression. This is the **authoritative mechanics spec**;
[overview.md](../overview.md) is the at-a-glance summary, [ux.md](ux.md) covers how it
*feels* to play, and [dsp.md](dsp.md) covers the audio implementation of difficulty.

> Status: spec stage. Tiers, thresholds, and curves come from the pitch deck; `TODO:`
> and ❓ mark the numbers/rules still to be locked.

## Round state machine

Each round runs the four-beat loop, then loops back:

```
        ┌───────────────────── survive ────────────────────┐
        ▼                                                    │
  ┌──────────┐   ┌──────────┐   ┌──────────┐   ┌──────────┐ │
  │  HIDE    │──▶│  LISTEN  │──▶│  GUESS   │──▶│  SCORE   │─┘
  │ plant    │   │ audition │   │ crosshair│   │ XP + dmg │
  │ target   │   │ A/B      │   │ + commit │   │ + reveal │
  └──────────┘   └──────────┘   └──────────┘   └────┬─────┘
                                                     │ health
                                                     │ depleted
                                                     ▼
                                               ┌──────────┐
                                               │ GAME OVER│
                                               │ ▸ ATTRACT│
                                               └──────────┘
```

| State | Enter condition | What's true | Exit |
| --- | --- | --- | --- |
| **HIDE** | New round begins | Target frequency drawn (secret); filter set to level's (Q, gain). Audio runs but target is hidden. | Auto → LISTEN |
| **LISTEN** | — | Player auditions colored signal; may A/B against bypass freely. **Untimed** (🔒 locked — see the per-round timer note below). | Player starts guessing |
| **GUESS** | Player interacts with scope | Crosshair tracks a frequency; not yet locked. Player may keep auditioning. | Player **commits** |
| **SCORE** | Commit | Octave distance computed → tier → XP applied; streak updated; **health damaged** by the guess (see [Health & survival](#health--survival-lives)); target revealed for a brief dwell. | Health intact → **auto → HIDE** (next round, no button); health depleted → **GAME OVER** |
| **GAME OVER** | Health hits 0 | The run ends, arcade-style. **Level and lifetime XP persist** (the climb is never erased); only the run's volatile state (health, streak, run score) resets. | "Insert coin" → ATTRACT, then a fresh run |

**Auto-advance (🔄 playtest refinement, June 2026):** the SCORE beat **auto-advances** to
the next HIDE after a short reveal dwell — there is **no NEXT ROUND button**. A click during
the dwell skips straight to the next round. This keeps the coin-op "one more round" reflex
unbroken; the old manual *next-round* step (prototype + early harness) is removed. See
[ux.md → reveal & auto-advance](ux.md#reveal--auto-advance-defined).

**LISTEN and GUESS are one combined "play" state in implementation** (resolved, as
built): the player auditions, A/Bs, and moves the crosshair interchangeably until
commit — there is no mode switch between listening and guessing. The four-beat naming
is kept for presentation and for the distinct *commit* edge; the state machine an
implementation needs is `PLAY → SCORE → (HIDE) → PLAY`. Both the prototype and the
[playtest harness](../playtests/README.md) already work this way.

**Per-round timer (🔒 locked — playtest sign-off, June 2026):** the core loop is
**untimed**. The [playtest harness](../playtests/README.md)'s **Round timing** toggle
settled it: clock pressure only makes sense as a gameplay **challenge format** — the
opt-in [Speed Run](#speed-run-competitive-play-format) — never forced on core rounds.

## Scoring

Scoring is by **octave distance** from the target, so it's **pitch-fair** across the
spectrum (being 100 Hz off matters far more at 200 Hz than at 10 kHz).

### Octave-distance formula

```
distance_octaves = | log2(guess_hz / target_hz) |
```

The absolute value means over- and under-guessing by the same musical interval score
identically. Tier is then the band the distance falls into:

> **Canonical source for the scoring tiers.** The tier/XP table below is maintained
> here; [overview.md](../overview.md) links back rather than restating it.

| Tier | XP | Condition (octave distance) |
| --- | --- | --- |
| **PERFECT** | **+100** | ≤ 1/12 octave (a semitone) |
| **GOOD** | **+50** | ≤ 1/3 octave |
| **CLOSE** | **+10** | ≤ 1 octave |
| **MISS** | **−5** | > 1 octave |

- **Boundary handling (resolved):** bands are **inclusive at the boundary** and checked
  tightest-first (a guess exactly 1/12 octave away is PERFECT, not GOOD). In code:
  `d ≤ 1/12 → PERFECT; else d ≤ 1/3 → GOOD; else d ≤ 1 → CLOSE; else MISS`. This is the
  contract the [testing spec's boundary unit tests](testing.md#what-to-unit-test-against-the-canonical-specs) pin.
- The multiplier (below) applies to the **awarded XP** of the round.

> 🔒 **Negative XP — locked (playtest sign-off, June 2026):** the **−5 MISS penalty
> stays.** Both variants were playtested via the harness's **Miss penalty** toggle;
> losing a little XP read as motivating, not punishing, with the 0-floor below taking
> the sting out of the worst case.
>
> 🔄 **Updated (second playtest, June 2026): the −5 is no longer the *only* cost of a
> miss.** A follow-up playtest found the XP nick alone too soft and added a
> [health bar](#health--survival-lives) on top — a miss now also lands a heavy **health
> hit** (toward a GAME OVER), while a CLOSE chips a little. The −5 XP economy here is
> **unchanged**; the punishment lives in the *separate* survival layer, so the scoring
> tiers, XP values, and the frozen [golden tables](golden-tables.md) stay exactly as-is.

**Clamp behavior (resolved):** within-level XP is **floored at 0** — a MISS can never
drive the bar negative, and (per [XP economy](#xp-economy--level-progression)) the level
counter never decreases.

> **Prototype baseline (as built):** v1 keeps the flat **−5** MISS. A **dynamic,
> performance-scaled** penalty was actually built in one prototype iteration (penalty =
> 5 / 10 / 15 % of the level's XP threshold, chosen from rolling 20-guess accuracy) and
> then **reverted to the flat −5** in the latest build — evidence the flat penalty is the
> intended baseline (a performance-scaled penalty drifts toward the adaptive difficulty
> the project [dropped](#xp-economy--level-progression)). On clamp: the prototype
> **floors XP at 0** — a MISS never drives the bar negative, and the level is never lost.

## Streak & multiplier

- **Arming:** three correct guesses **in a row** arm a **1.5× XP multiplier**.
- **Duration:** the multiplier stays active on all subsequent XP **until the next miss**.
- **"Correct" definition (🔒 locked — playtest sign-off, June 2026):** any non-MISS
  tier (**PERFECT / GOOD / CLOSE**) counts toward the streak; only a MISS breaks it.
  Settled via the harness's **Streak rule** toggle — CLOSE counting is what keeps the
  streak (and the "one more round" pull) alive at the levels where CLOSE is an honest
  result.
- **Breaking:** a MISS resets the streak counter to 0 and disarms the multiplier.
- The combo counter is front-and-center HUD candy — it's the "one more round" hook
  (see [ux.md](ux.md)).

**Multiplier shape (resolved):** flat **1.5×** once armed — it does **not** stack or
grow on longer streaks in v1 (growth belongs to the post-v1
[combo expansion](#combo-expansion)). **Arming round (🔒 locked with the streak rule):**
the 1.5× applies **from the arming round onward** (the 3rd correct guess is itself
multiplied) — the rule as played in the signed-off harness.

> **Prototype baseline (as built):** any non-MISS tier (PERFECT / GOOD / CLOSE) counts
> toward the streak; a MISS resets it to 0. The 1.5× applies **from the arming round
> onward** — the 3rd-in-a-row correct guess is itself multiplied. Flat 1.5×, no growth.

## Health & survival (lives)

> 🔄 **Added — playtest refinement (June 2026, second pass).** A follow-up playtest of the
> browser harness asked for **more punishment for an inaccurate guess** than the small −5 XP
> nick alone, and a **Street-Fighter-style health bar** was the recommended vehicle. The bar
> is a **fail-state / stakes layer** on top of the loop; it does **not** alter the XP/scoring
> math (tiers, XP values, streak, the curve) — those stay exactly as locked above. Health is
> **run/session state**, never written to the [global progression profile](app.md#persistence--progression--locked).

A **health bar** rides the HUD and **only ever falls within a level** (it does not refill
between rounds). A bad guess **damages** it; run it to zero and the run ends in a **GAME
OVER**. This adds genuine stakes — a streak of misses can cost you the run — without ever
erasing the player's accumulated level/XP climb.

### Damage — distance-scaled (🔒 baseline)

Damage scales with **how far off the guess was** (the same octave distance that picks the
[scoring tier](#scoring)): a clean result is safe, a near-miss chips, a true miss lands a
heavy hit. Quantized to the scoring tiers as the baseline:

| Tier (octave distance) | Health damage | Rationale |
| --- | --- | --- |
| **PERFECT** / **GOOD** | **0** | A genuinely good read is never punished. |
| **CLOSE** (≤ 1 oct) | **−10** | A small chip — CLOSE still keeps a [streak](#streak--multiplier) alive, but it's no longer free. |
| **MISS** (> 1 oct) | **−34** | The heavy hit — three misses from full is a K.O. |

- **Pool — 100 HP** (provisional). With the table above, **three misses from full = GAME
  OVER**; a CLOSE-heavy run survives ~10 chips. Numbers are **tunable** — concrete so the
  build/harness can start; confirm by playtest.
- The damage may later be made a **continuous** function of octave distance rather than
  tier-stepped (worse miss ⇒ worse hit); the tier quantization is the v1 baseline.
- **Orthogonal to XP.** Damage and the **−5 MISS XP penalty** are separate axes: a MISS now
  costs **both** −5 XP (floored at 0 within the level, unchanged) **and** a health chunk.
  This is the "more punishment" the playtest asked for — layered on, not a rewrite of the
  scoring economy.

### Healing — level-up refill only (🔒 baseline)

Health **refills to full on each level-up**, and **only** then — there is **no** per-round
or per-tier healing. Each level is therefore its own **survival gauntlet**: race the level's
[XP wall](#xp-economy--level-progression) before your health runs out. Because the loop stays
[untimed](#round-state-machine), the bar punishes **inaccuracy**, not slowness — an accurate
player clears the wall and refills long before health bites; only sloppy play (a run of
misses) ends in a K.O.

> 🔄 **Ranked survival is server-replayed (June 2026 — `survival-v1`).** When a run is submitted
> to the [leaderboard](server-database.md), the server replays the recorded guesses from the
> run's seed and **re-simulates this exact health/level-up loop** — but **only** to validate
> that the run legitimately reached GAME OVER at the last guess (rejecting padded or
> never-died runs). Health stays **orthogonal to scoring**: the board ranks by the **in-game
> survival score** at GAME OVER (tier XP with the 1.5× streak, floored at 0), never by health.
> The replay starts from the account's **server-verified** start profile, so the per-level
> refill timing can't be inflated by a spoofed start level.

> ⚠️ **Tuning tension (flag, not a blocker).** The XP wall rises (150 → 2500) while the
> health pool is fixed, so late levels demand many correct guesses on one health bar against
> ever-fainter targets. Watch this in playtest — the pool size and damage values are the
> knobs (a bigger pool, gentler chips, or a per-level pool that scales with the wall). Any
> fix must **not** drift into runtime [adaptive difficulty](#xp-economy--level-progression),
> which is dropped for v1.

### GAME OVER — keep the climb (🔒)

When health hits 0 the run ends with an arcade **GAME OVER → "insert coin"** beat (full juice
— see [ux.md → feedback](ux.md#feedback--juice)):

- **Persists (the climb):** the **level counter** and **lifetime XP** are untouched — they
  live in the [global profile](app.md#persistence--progression--locked) and the
  [level never decreases](#xp-economy--level-progression). A GAME OVER never costs you a level
  or your banked XP.
- **Resets (the run):** **health** (back to full), the **streak** counter + multiplier, and
  the **run score** (the per-run arcade score; lifetime XP is separate). Inserting a coin
  starts a fresh run at your current level.
- The **cost** of a K.O. is therefore real but honest: you lose your *momentum* — the armed
  multiplier, the run score, the flow — never your training progress. This keeps the
  [honest-training](../design-principles.md) and global-progression locks intact while giving
  the loop the stakes the playtest wanted.

> 🔒 **Supersedes the old "no fail state" reading.** The core loop was previously framed as
> having no way to lose. The health bar is a deliberate, signed-off addition of an
> arcade fail-state — but a *soft* one (progress-preserving), chosen specifically so it
> doesn't violate "never block the next round" (you're one coin away) or honest training
> (the ear you've trained is never reset). The loop remains **untimed**; health is the new
> pressure axis, not a clock.

## XP economy & level progression

- XP earned per round = `tier_xp × (1.5 if multiplier active else 1.0)`.
- XP **banks toward the next level**. Reaching the level's XP-to-advance threshold
  triggers a **level-up** (full-screen banner — see [ux.md](ux.md)).
- There are **20 levels**. Each level raises difficulty (filter narrows + quiets) and
  the XP wall.

The two difficulty knobs (Q and gain) are owned by the [DSP spec → level mapping](dsp.md#level--q-gain-mapping)
(Q 0.5→5.0, gain 18→0.5 dB, interpolated per-level — wide+loud at L1 is the easiest to
spot, narrow+quiet at L20 the hardest). The **XP-to-advance** curve is
canonical here:

| Parameter | Level 1 | Level 20 | Notes |
| --- | --- | --- | --- |
| XP to advance | 150 | 2500 | **Exponential** wall (formula + per-level table below) |

### XP-to-advance curve

The threshold to clear level `L` (1-indexed) is a pure geometric ramp from 150 XP at
level 1 to 2500 XP at level 20:

```
threshold(L) = 150 × r^(L − 1),   r = (2500 / 150)^(1/19) ≈ 1.15960
```

Each level's bar is **that level's** threshold (not a running total). Rounded to whole
XP, the per-level walls are:

| L | XP | L | XP | L | XP | L | XP |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 150 | 6 | 315 | 11 | 659 | 16 | 1383 |
| 2 | 174 | 7 | 365 | 12 | 765 | 17 | 1603 |
| 3 | 202 | 8 | 423 | 13 | 887 | 18 | 1859 |
| 4 | 234 | 9 | 490 | 14 | 1028 | 19 | 2156 |
| 5 | 271 | 10 | 569 | 15 | 1192 | 20 | 2500 |

Clearing levels 1→20 from a cold start therefore costs **~14,700 XP** banked across the
nineteen walls (levels 1–19); level 20's 2500 is the cap — see [End state](#end-state).
Implementations should compute from the formula rather than hard-coding the table, so the
endpoints stay tunable; the rounded column is for reference and HUD display.

> **Pacing revision (playtest feedback).** This curve was scaled **down** from the
> prototype's original 300 → 4000 ramp (≈25,300 XP across L1–19) after initial playtests
> reported levels advancing too slowly. The endpoints were roughly **halved** (300→150,
> 4000→2500) — same geometric shape, ~40% less XP to climb the ladder. The fixed-curve
> model is unchanged (see the LOCKED note below); only the endpoints moved. Pacing was
> *felt* during playtests but wasn't one of the harness's isolated OPEN toggles, so treat
> these endpoints as a first retune to be confirmed by a follow-up playtest, not frozen.

**Carry-over:** surplus XP **rolls over** into the next level — overflow past a threshold
seeds the next level's bar rather than being discarded (as built). **De-leveling:**
**none** — within-level XP can drop on a MISS (floored at 0, per [Scoring](#scoring)), but
the level counter only ever increases.

> **Prototype baseline (as built):** the roll-over and no-de-leveling above *are* the
> prototype implementation. The **curve endpoints** were revised down from the as-built
> 300 → 4000 per the pacing note above; the canonical logic (`app/Source/GameLogic.h`, which
> replaced the prototype's `XPManager`) and the browser build (`web/`, formerly the playtest
> harness) use the new 150 → 2500 endpoints to match. Early prototype builds also exposed a **manual Easy /
> Medium / Hard difficulty selector**; this was dropped in favor of the automatic
> XP-driven 20-level progression.

> 🔒 **LOCKED — fixed ladder, no runtime DDA:** difficulty is the **hand-tuned fixed
> 20-level curve**, not runtime dynamic difficulty adjustment. Adaptive difficulty was
> considered and dropped for v1 (see [design principles → flow state](../design-principles.md#flow-state--a-tuning-goal-not-a-runtime-system)).
> The fixed curve should be *tuned toward* flow (challenge slightly above skill);
> voluntary difficulty lives in the future risk/reward modifiers above.

## End state

- **v1 (defined): clamp at level 20.** Reaching level 20's threshold is the cap — the
  level counter holds at 20, the XP bar holds full, and play continues at maximum
  difficulty (the L20 Q/gain). No reset, no de-level. This is exactly the as-built
  prototype behavior, kept for v1 because the cap is ~14,700 XP away from a cold start
  and a richer end state shouldn't gate the pitch/v1 ship.
  - **Health at the cap (❓ tuning).** At L20 there are no more level-ups, so the
    [health refill](#healing--level-up-refill-only--baseline) trigger stops firing — a clamped
    L20 player plays one health bar until a GAME OVER, then re-coins back into L20. That's a
    coherent "endless needle at max difficulty" survival mode by accident, but confirm the
    feel (a periodic refill, or a generous L20 pool, may be wanted) once players reach the
    cap — it ties into the post-v1 end-game ❓ below.
- ❓ **OPEN — post-v1 end game:** what *celebrates and extends* the cap — an endless
  score-chase mode at max difficulty, a "victory" state, or prestige/reset. Interacts
  with the [Speed Run](#speed-run-competitive-play-format) endless shape (its
  past-L20 behaviour `TODO:` points here) and the
  [studio-rank titles](#studio-rank-titles-career-ladder) post-L20 prestige idea.
  Decide when the first players actually approach the cap.

## Transfer (design intent)

The mechanics exist to train real critical-listening skill: octave-fair scoring,
ever-narrower Q, and ever-subtler gain (a smaller, fainter cue each level) push the ear
to localize boosts faster and more
precisely — the actual product value, not just a score.

## Future systems (post-v1)

These extend the mechanics above and are explicitly **out of v1/pitch scope** —
captured so the architecture stays ready for them. All are evaluated against the
[design principles](../design-principles.md) (does it serve a loop/archetype? does it
make the player want one more round?). v1 ships the fixed-level loop, octave scoring,
the 3-in-a-row 1.5× streak, and XP/levels — nothing below.

### Combo expansion

Beyond the v1 3-in-a-row streak: accuracy multipliers, speed multipliers, perfect-chain
bonuses. **Combos should feel valuable but never mandatory** — a player ignoring them
must still progress.

- **Loop / archetype:** sharpens the **immediate** loop; serves **Masters** (precision,
  perfect-chains) and **Competitors** (squeezing a high score out of a run).
- **Guiding question:** yes — a richer combo system gives a skilled player a reason to
  push for the *clean* run instead of the merely *correct* one, which is the engine of
  "one more round." The guardrail is the hierarchy: combos must reward **skill already
  demonstrated**, never substitute for it.
- `TODO:` define the expanded multiplier stack (accuracy × speed × chain), its caps, and
  how it interacts with the v1 1.5× streak multiplier. ❓ whether expanded combos feed
  **challenge-ladder objectives** (see Seasons below).

### Risk vs. reward modifiers

Voluntary, player-chosen ways to **increase difficulty for greater rewards** (this is
the opt-in counterpart to the *fixed* difficulty ladder — not runtime DDA). Examples:
smaller boosts, narrower Q (a finer needle to find), wider frequency range, faster timers, multi-band targets.
**Higher risk → higher reward.**

### Meta-progression

- **Skill trees** (future): branch practice by competency — e.g. *Frequency Detection,
  Harmonic Recognition, Speed Challenges, Multi-Band Challenges.*
- **Unlock paths**: new game modes, new challenge types, new visual themes, new audio
  content — feeding the Explorer archetype and the session loop.

### Game modes (the filter-type ladder)

The unlock path's headline content is a **ladder of game modes, one per EQ filter type**.
Each mode hides a *different kind* of EQ move and trains the ear to recognize it, so the
catalog is simultaneously **more game** (sellable content) and **more training** (a real
mixing skill per mode). The free core ships one mode (**BOOST**); the rest are the paid
unlock.

> 💰 **This ladder is the paid plugin's content.** Under the revised
> [web-free / plugin-paid model](monetization.md#the-model-web-free-plugin-paid-skill-honest)
> the free **browser** build is the **whole 20-level BOOST game**; the **paid plugin** adds the
> DAW insert (your own audio) **and** all the additional modes below — bundled into the one
> purchase (level count is *not* the paywall). **CUT** is the flagship / first paid mode and a **near-term** deliverable (it
> anchors the plugin's "more game" value), not a "maybe someday." These modes are still
> **post-v1** — v1 ships the BOOST core — but they are part of the business model, not a wishlist.
> What's sold vs. free is the [monetization spec](monetization.md)'s call; the mechanics are
> owned here.

**Single-point hunt modes** — these **reuse the v1 loop almost verbatim**: the player is
still locating *one* frequency (just hidden by a different filter shape), so click-to-commit,
octave-distance [scoring](#scoring), and the 20-level [Q/gain curve](#xp-economy--level-progression)
idea all carry over. Only the hidden filter and what "the frequency" *means* changes:

| Mode | Hidden filter | The frequency to find | Ear skill trained |
| --- | --- | --- | --- |
| **BOOST** (free core) | Peaking bell **boost** | Center frequency | Localizing a resonant boost — the base skill. |
| **CUT** (flagship paid) | Peaking bell **cut** / notch | Center frequency | Hearing a *dip* rather than a bump — the inverse ear. |
| **LOW SHELF** | Low shelf | Shelf **corner** frequency | Where a broad low-end tilt pivots. |
| **HIGH SHELF** | High shelf | Shelf **corner** frequency | Where a broad top-end tilt pivots. |
| **HIGH-PASS (HPF)** | High-pass | **Cutoff** frequency | Where low end starts rolling off. |
| **LOW-PASS (LPF)** | Low-pass | **Cutoff** frequency | Where top end starts rolling off. |

> `TODO:` per-mode difficulty knob. The single-point modes inherit the 20-level curve, but
> the *relevant* parameter differs — shelf **slope/gain** and filter **order/Q** (for passes)
> replace bell gain/Q as the thing that gets subtler with level. Define the per-mode curve
> when the mode is built.

**COMBO — "Match the Compound Curve" (the final boss).** A **distinct** mode, not a
single-point hunt: a hidden **multi-band** curve (several of the filters above stacked) that
the player must **reconstruct**. It's the capstone that demands every skill the other modes
teach — hence "final boss."

- **Interaction — a Duolingo-style tile bank (🔒).** The round hands the player a **bank of
  filter tiles** — and the bank is **exactly the filters in the hidden curve, no decoys**
  (e.g. "a CUT, a HIGH SHELF, and an LPF are in play"). The puzzle is **placement, not blind
  search**: you already know *which* filters and *how many*; you reconstruct *where* and *how
  much*. This is what makes a multi-band curve tractable instead of overwhelming, and it
  doubles as scaffolding — naming the filters in play is itself ear-training.
- **Per-tile control — frequency + gain (🔒).** The player drags each tile onto the spectrum
  to set its **frequency**, and dials its **boost/cut amount** to match that band's strength.
  Matching the curve means matching both position *and* shape, not just center frequencies.
  (Q/slope stays fixed per tile — full per-band Q control is out, to keep the degrees of
  freedom sane even for a boss.)
- **Difficulty knob — band count** (number of tiles), on top of each band's own Q/gain
  subtlety. Decoys are **not** the difficulty lever (the bank is always exact); the count and
  per-band subtlety carry the ramp. `TODO:` define the band-count progression.
- **Scoring — per-tile, two axes, summed.** Every tile is a placed filter with a
  **frequency** *and* a **gain**, so it's scored on **both**:
  - **Frequency axis** — reuse the canonical [octave-distance bands](#scoring) verbatim
    (≤1/12 oct PERFECT, ≤1/3 GOOD, ≤1 CLOSE, else MISS). Pitch-fair, already the v1 model.
  - **Gain axis** — a parallel set of **dB-error** bands. `TODO:` tune the thresholds
    (starting point: ≤1 dB PERFECT, ≤3 dB GOOD, ≤6 dB CLOSE, else MISS).
  - **Round composite (🔒) — sum per-tile XP.** Each tile awards its tier's XP and the round
    pays the **sum**, so a bigger curve is both harder *and* worth proportionally more (a
    4-band round tops out at +400) — the "final boss pays out big" feel. COMBO XP therefore
    scales with band count by design.
  - ❓ **OPEN — per-tile combine rule (left to playtest).** How a tile's frequency tier and
    gain tier fold into one tile result is **deliberately unresolved** — to be tested in
    gameplay. Candidates: **worse-of-the-two** (a band is only as good as its weaker axis;
    strict, transparent), **average** (partial credit across axes; gentler), or
    **frequency-primary with gain as a ±1-step modifier** (keeps frequency dominant). Pick
    after play-testing feel.
  - `TODO:` COMBO ↔ economy. Does summed COMBO XP feed the BOOST
    [20-level walls](#xp-economy--level-progression) or a **separate COMBO progression**
    (presumably band-count tiers)? And does a clean COMBO round arm/extend the
    [3-in-a-row streak](#streak--multiplier)? Decide when COMBO is built — it **must not**
    perturb the locked BOOST curve.
  - `TODO:` SCORE-beat reveal — overlay the **target curve** on the player's placed curve
    with per-band accuracy markers (the COMBO analog of the single-point target reveal).

> **DSP dependency:** every paid mode needs a filter type the v1 DSP core doesn't have yet
> (peaking cut, low/high shelf, HPF/LPF, and a multi-band chain for COMBO). Recorded in the
> [DSP spec → filter-type expansion](dsp.md#filter-type-expansion-paid-modes--post-v1).

### Two axes of "mode" — filter-type × play-format

"Mode" gets overloaded, so the offering is best understood as **two independent axes**, and
the onboarding / mode picker should present them as two axes rather than one flat list:

- **Filter-type** — *what* you hunt: **BOOST** (free core), then the paid
  [filter-type ladder](#game-modes-the-filter-type-ladder) (CUT, shelves, passes, COMBO).
  Each is a distinct ear skill, and that is what makes it sellable "more game."
- **Play-format** — *how* you play a given hunt: the **standard** untimed XP progression
  (the v1 loop), or the timed **Speed Run** competitive format below. A format changes the
  *pressure and goal*, not the filter being hidden.

A player chooses *what* to hunt and *how* to play it. Not every cell of the grid needs to
ship, but keeping the axes explicit is what lets onboarding, the mode picker, and the
[board](server-database.md) stay coherent as modes and formats are added. The free/paid line
sits on the **filter-type** axis (BOOST free, other filters paid); **formats are free**
(see [monetization](monetization.md#the-model-web-free-plugin-paid-skill-honest)).

### Speed Run (competitive play-format)

A timed **score-attack format** layered on the single-point hunt — same click-to-commit, same
[octave-distance scoring](#scoring); the **clock** is the new pressure. It is a **free**
competitive surface (a *format* on the free BOOST core, not a paid filter-mode), and it feeds
the **[board](server-database.md) + [badges](server-database.md#rank-titles--consistency-badges-the-consistency-axis)**,
**not** the locked BOOST 20-level progression — the same "must not perturb the curve"
guardrail the COMBO mode carries.

- **Loop / archetype:** sharpens the **immediate** loop and (via the daily) drives the
  **session / long-term** loops; serves **Competitors** (the board) and **Masters** (fast
  recognition), and lands the **Optimization** stage of the [player journey](../design-principles.md#player-journey)
  (*"chases higher scores, faster completion"*).
- **Guiding question:** yes — short, restartable, clock-tensioned runs are the most coin-op
  "one more round" reflex there is.

**Difficulty — escalating sweep (gauntlet).** A run ramps through the locked 20-level
[Q/gain curve](#xp-economy--level-progression) — starts wide/loud, narrows and quiets as it
climbs — so it **reuses the hand-tuned curve as content** (no new difficulty tuning) and the
[difficulty-weighted run score](server-database.md#ranking-metric--peak-high-score-per-window)
naturally rewards reaching the harder, later targets. It borrows the **DSP difficulty knobs,
not the XP economy**: no XP walls or level-ups inside a timed run, and it never touches the
global level counter. The difficulty is **run-fixed and identical for every competitor**
(driven by the seed), **not** the player's current level — a player-relative difficulty would
make board scores incomparable. **Ramp pacing (defined — baseline, provisional):** the
run's *N* targets sweep the curve evenly by index —
`level(i) = 1 + round((i − 1) × 19 / (N − 1))` for target `i` of `N` (1-indexed). At the
baseline N = 10 that plays levels **1 · 3 · 5 · 7 · 9 · 12 · 14 · 16 · 18 · 20** — one
target per stop, always ending on the L20 needle.

**Run shapes — both (time-attack ranked, endless solo).**

- **Time-attack** — fixed *N* targets on a shared seed, score = fastest **accurate** clear.
  Finite, directly comparable, server-recompute-friendly → the **ranked / daily** shape.
  **Run length (defined — baseline, provisional): N = 10** — with the locked untimed-feel
  pacing that's a ~2–4 minute daily race: short enough to retry on a coffee break, long
  enough that one lucky PERFECT can't carry a run. Tune against real daily-completion
  telemetry before calling it final.
- **Endless / survival** — difficulty keeps ramping (past L20) until the run ends; score =
  how far/high you got. The always-on **solo score-chase** — stickier, but less
  board-comparable, so it rides the personal-best / consistency surface rather than the
  headline peak board. `TODO:` end-condition (timer-out, miss budget, or both) and behaviour
  past level 20 (ties into the [End state](#end-state) post-v1 ❓).

**Scoring — accuracy-gated speed (keeps it skill-honest).** Time must only advance the score
on **non-MISS** guesses (or score = accuracy × speed), so the format rewards **fast
recognition**, not fast *clicking* — speed is a genuine Mastery-tier ear skill, not a
luck-mash. **Time→points curve (defined — baseline, provisional; numbers concrete so the
build can start, tune before the board ships):**

```
targetScore = tierPoints × levelWeight × (1 + speedBonus)
speedBonus  = isMiss ? 0 : 0.5 × clamp((10000 − tCommitMs) / 8500, 0, 1)
```

`tierPoints` (100/50/10, MISS = 0) and `levelWeight = 1 + (L − 1)/19` are the board's
[per-run score formula](server-database.md#ranking-metric--peak-high-score-per-window);
the bonus tops out at **+50% at ≤ 1.5 s** (the server's
[minimum-plausible commit time](server-database.md#submission-integrity-beyond-recompute) —
faster never pays more) and fades to **zero at ≥ 10 s** — a slow-but-accurate run still
banks the full accuracy score. MISS pays nothing regardless of speed, so the gate is
structural. **Streak (settled with this baseline):** the v1
[streak multiplier](#streak--multiplier) does **not** apply inside Speed Run — the speed
bonus *is* its replacement in this format (one multiplier axis, and run scores stay exactly
the board formula); the streak counter still ticks for HUD candy and
[consistency badges](server-database.md#rank-titles--consistency-badges-the-consistency-axis).
These pure functions live in the prototype's `GameLogic.h` and are mirrored by the
[server recompute](server-database.md#anti-cheat-).

**Reveal in-format (recorded direction, June 2026 sign-off):** competitive runs may use
the **hidden-target** reveal variant — no target marker, just a higher/lower nudge —
instead of the core loop's locked **vague** reveal ([ux.md](ux.md#open-questions)), so
the SCORE beat can't tutor later rounds inside a scored run. Not hard-locked; decide
with the rest of the format details.

**Daily home + carrier.** Speed Run's natural debut is the
[shared daily seed](server-database.md#daily-seed--the-natural-first-online-feature): same
targets + a clock = a maximally comparable daily race and a proven "come back tomorrow" hook.
It inherits the daily's mandated **pink-noise carrier**, so it stays
[seed-deterministic / server-reproducible](server-database.md#-cross-spec-conflict--recompute-requires-a-seed-reproducible-round)
for anti-cheat, and it leans hard on the
[superhuman-reaction-time sanity bounds](server-database.md#submission-integrity-beyond-recompute)
— a timed board is exactly what gets scripted.

**Relationship to risk/reward.** "Faster timers" also appears as a
[risk/reward modifier](#risk-vs-reward-modifiers); Speed Run is the **standalone competitive
format** version of that pressure (vs. a modifier toggled onto an ordinary progression run).
Both can coexist.

> **Locking note (updated June 2026 — the competitive layer is now in build).** The
> **time-attack** shape's parameters are set above as **provisional baselines** (N = 10,
> the even level ramp, the time→points curve, no streak multiplier in-format) so the
> [daily board](server-database.md#daily-seed--the-natural-first-online-feature) can be
> built — they are deliberately *not* 🔒-locked; confirm them against the first weeks of
> real daily runs. Ranked daily runs adopt the **hidden-target reveal** (the recorded
> competitive direction — no marker, higher/lower nudge only) as their baseline. The
> **endless/survival** shape stays deferred (solo, unranked — its end-condition and
> past-L20 `TODO:`s stand), and how the format surfaces in onboarding / the mode picker is
> still settled with the broader mode-picker work.

### Studio-rank titles (career ladder)

A cosmetic **title ladder themed on the recording-studio career path**, mapped to the
player's **level milestones** — a visible "where am I in my craft" badge riding the existing
20-level progression. No new rating math: the title is a *display* over the level you've
reached. Titles are **recognition only** — they never gate content or grant an advantage
(the same [ethos guardrail](#seasons--challenge-ladders-battle-pass-style) that keeps
progression honest), and because the [level counter never decreases](#xp-economy--level-progression),
a title once earned is **sticky**.

**Proposed mapping** — 5 tiers over 20 levels (`TODO:` finalize names/bands; consider a
pre-L1 "Runner/Intern" entry tier and a post-L20 prestige rank):

| Levels | Title |
| --- | --- |
| 1–4 | **Assistant Engineer** |
| 5–8 | **Engineer** |
| 9–12 | **Mix Engineer** |
| 13–16 | **Producer** |
| 17–20 | **Mastering Engineer** |

- **Loop / archetype:** serves **Achievers** (a named milestone ladder) and **Competitors**
  (a badge to wear on the [board](server-database.md)). It's the single-player **career**
  identity, and the **consistency** half of the recognition split below.
- **Where it shows:** in-HUD as the player's current rank, and beside their name on the
  [leaderboard](server-database.md#rank-titles--consistency-badges-the-consistency-axis) once online.
- **Two axes — peak vs. consistency (by design).** Recognition is split so the two player
  satisfactions don't fight over one board:
  - **Leaderboard = peak.** The [board](server-database.md#ranking-metric--peak-high-score-per-window)
    ranks by your **best single run** (high score) — volatile, one great round can rank you.
  - **Badges = consistency.** This title ladder + **consistency badges** reward *sustained*
    performance, not a spike. Titles come from accumulated **levels** (climbed only by
    playing consistently over time; sticky, never lost); **consistency badges** come from
    simple countable events — extended **streaks**, daily-challenge **attendance**, clean
    (no-MISS) rounds, repeat board placement. `TODO:` concrete criteria (owned by the
    [server spec](server-database.md#rank-titles--consistency-badges-the-consistency-axis)).
  A top **board entry** means "had the single sharpest run"; a top **badge** means "is
  reliably sharp, round after round." Same player can own one without the other.

### Achievements

Recognition for the Achiever/Master archetypes. Candidate categories:

| Category | Examples |
| --- | --- |
| **Accuracy** | Perfect Ear · 100% Accuracy · Frequency Sniper |
| **Consistency** | 10 Streak · 50 Streak · 100 Streak |
| **Progression** | level milestones |
| **Exploration** | unlock all challenge types |

> Daily/weekly challenges and additional game modes that build on these live in the
> [roadmap](../roadmap.md#post-pitch-milestones).

### Seasons & challenge ladders (battle-pass-style)

A seasonal, **earn-by-playing** track: a ladder of tiers unlocked by accumulating
season XP from ordinary play plus rotating objectives (e.g. *land 20 PERFECTs above
5 kHz*, *clear a daily-seed run with a 10-streak*). It sits on top of the existing
live-ops challenges ([daily seed](server-database.md#daily-seed--the-natural-first-online-feature),
weekly objectives) and unlock paths (themes, modes), bundling them into a single
timed progression with a visible "next reward" carrot.

- **Loop / archetype:** drives the **session** and **long-term** loops; serves
  **Achievers** (track completion), **Competitors** (ladder placement), and **Explorers**
  (themed/unlockable tier rewards). The objectives reuse the **combo expansion** and
  **risk/reward** mechanics above as their challenge content.
- **Guiding question:** yes — a fresh, finite "play to reach the next tier" track is the
  single most proven "come back tomorrow / one more round" engine in modern games,
  *because the reward is always one round closer*. It earns its place **only** under the
  ethos guardrail below.
- **❓ Ethos guardrail (proposed, pending sign-off):** season rewards should be
  **cosmetic / recognition only** — scope+HUD themes, titles, badges, score-chase
  prestige. The argument: a season track that gated levels, audio sources, training
  content, or handed out XP/skill shortcuts would let a player *buy or grind past* the ear
  training they came for, working against the design hierarchy (Skill/Education) and the
  product's honest-training promise. Recorded as the recommended constraint, **not yet
  locked**. Earn-by-playing is a **mechanic**; whether a *paid* premium season track ever
  exists is a **business-model question** — see [monetization spec](monetization.md), not
  here.
- ❓ **OPEN:** does the track ever expire-and-reset (FOMO pressure) or stay
  catch-up-friendly? Reset cadence and timezone tie into the daily-seed rollover
  (`TODO:` in [server & database spec](server-database.md#daily-seed--the-natural-first-online-feature)).
  `TODO:` define season length, the tier→reward table, and how season XP relates to the
  global profile XP (separate counter, presumably — it must not perturb the locked
  difficulty curve).

## Open questions (gameplay-specific)

- 🔒 Negative XP / MISS penalty — **locked (playtest sign-off, June 2026):** keep the
  flat **−5**, floored at 0 within the level. (Second playtest layered a separate
  [health hit](#health--survival-lives) on top for "more punishment"; the −5 XP economy
  is unchanged.)
- 🔄 Health / survival bar — **added (second playtest, June 2026):** distance-scaled damage
  (PERFECT/GOOD safe, CLOSE −10, MISS −34 of a 100 pool), **refill on level-up only**,
  **GAME OVER** at 0 that keeps level/XP but resets the run. Pool/damage numbers are
  **provisional — tune by playtest** (see the [tuning tension](#healing--level-up-refill-only--baseline)).
- 🔄 Auto-advance — **added (second playtest, June 2026):** the SCORE beat auto-advances
  after a short reveal dwell; the manual **NEXT ROUND** step is removed
  ([ux.md](ux.md#reveal--auto-advance-defined)).
- 🔒 Streak definition — **locked (playtest sign-off, June 2026):** any non-MISS tier
  (PERFECT/GOOD/**CLOSE**) counts; MISS breaks it; 1.5× from the arming round onward.
- 🔒 Round timing — **locked (playtest sign-off, June 2026):** the core loop is
  **untimed**; clock pressure belongs only to a gameplay challenge format
  ([Speed Run](#speed-run-competitive-play-format)). The health bar adds *stakes*, not a
  *clock* — it punishes inaccuracy, never slowness.
- ❓ Post-v1 end game past level 20 (v1 clamps — see [End state](#end-state)).
- 🔒 Guess input model — **locked (prototype call, confirmed by the June 2026
  playtest):** hover-preview + **one-click** commit on desktop, drag-and-drop on touch
  ([ux.md](ux.md)).
- 🔒 Reveal verbosity — **locked (playtest sign-off, June 2026):** **vague** for the
  casual core loop (target marker, no cents readout); the **hidden-target** variant is
  a recorded direction for the competitive format ([ux.md](ux.md)).

All five of the harness's original playtestable feel questions were **signed off (June
2026)** — guess input, round timing, streak rule, miss penalty, reveal verbosity. A
**second playtest pass (June 2026)** of the same harness then drove three further
refinements now folded into this spec: the **health/survival bar** (above), **auto-advance**
between rounds, and (audio-side) a **sub-frequency roll-off** below the guessable range
([dsp.md](dsp.md#sub-frequency-roll-off--out-of-guess-range)). The
[playtest harness](../playtests/README.md) plays all of these. The first playtest also
flagged one juice finding: result **SFX were inaudible over the pink-noise bed** — see the
[UX spec's SFX mixing note](ux.md#feedback--juice).

## Related

- [Overview](../overview.md) (summary) · [UX spec](ux.md) (feel/interaction) ·
  [DSP spec](dsp.md) (filter, difficulty mapping) · [Roadmap](../roadmap.md)
