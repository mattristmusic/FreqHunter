# UX Spec — User Experience

How the game feels to play: the moment-to-moment interaction model, the HUD, the
controls, and the feedback that makes the loop addictive. Visual styling lives in the
[design system](../design/design-system.md); screen layouts in the
[wireframes](../design/wireframes/README.md).

> Status: spec stage. The interaction "feel" questions that were open here are now
> **locked by playtest sign-off (June 2026)** — see [Open questions](#open-questions)
> for the calls and their rationale. A **second playtest pass (June 2026)** added three
> refinements folded in throughout: a **health/survival bar** + **GAME OVER**, **auto-advance**
> between rounds (no NEXT ROUND button), and shading the **out-of-guess-range** sub region to
> match the new [DSP roll-off](dsp.md#sub-frequency-roll-off--out-of-guess-range).

## Design principles

- **Cabinet-style, read-at-a-glance.** Everything important is visible at once — no
  nested menus mid-round. The spectrum display *is* the game screen.
- **Juice sells it.** Every action gets immediate, satisfying audio-visual feedback.
- **Honest training.** The fun serves the goal: faster, more precise critical listening.

## The round, from the player's side

1. **HIDE** — the round starts; a target is planted silently. The player sees the
   scope and HUD; no hint where the boost is.
2. **LISTEN** — the player auditions the colored signal. Optional **A/B against
   bypass** lets them compare colored vs. clean.
3. **GUESS** — the player interacts with the spectrum to place a guess; a crosshair
   snaps to a frequency; they **commit** to lock it in.
4. **SCORE** — the result tier (PERFECT/GOOD/CLOSE/MISS) fires with feedback, XP
   updates, the **health bar takes its damage**, the target is revealed for a brief dwell,
   and the next round **loads automatically** (no button to press). If the hit empties the
   health bar, the run ends in a **GAME OVER** instead — see below.

See the [gameplay spec](gameplay.md) for the round state machine, scoring tiers, the
[health/survival](gameplay.md#health--survival-lives) rules, and the streak multiplier;
[overview.md](../overview.md) for the summary.

## Screen / navigation state machine

The [gameplay spec](gameplay.md#round-state-machine) owns the **round** loop
(HIDE → LISTEN → GUESS → SCORE). That's the *inner* loop. This section owns the **outer**
loop — the screens the plugin moves between and how the player gets in and out of a round.
No doc owned this before; the [wireframes](../design/wireframes/README.md)
list the screens, but not the flow between them.

The cabinet screens and their transitions (baseline defined below; lock after the
workshop build proves the flow):

```
  boot ─▶ ATTRACT / TITLE ──play──▶ IN-ROUND ⇄ (round loop)
            ("insert coin")            │  │  │
              ▲   ▲   ▲                 │  │  └─level-up─▶ LEVEL-UP BANNER ─▶ IN-ROUND
              │   │   └────back─────────┤  └─health 0──▶ GAME OVER ─insert coin─┐
              │   └────────────────────────────────────────────────────────────┘
              │                         └─pause/gear─▶ SETTINGS / SOURCE-SELECT ─▶ IN-ROUND
              └──────────────────────── (later) ─────▶ LEADERBOARD (post-pitch)
```

Baselines (defined):

- **Entry — always boot into ATTRACT.** The editor opens on the title/attract screen
  every time ("insert coin" energy is the brand; it's also where audio source sanity
  lives before play starts). One click/keypress starts a round. **First run** layers the
  [guided first round](#onboarding--help-defined) on top; returning players just hit play.
- **Pause / settings access — a gear corner.** A small persistent **gear icon in a
  corner** of the cabinet face opens the [source & input drawer](#source--input-drawer);
  no nested menus. While the drawer is open the round simply **waits** — the core loop is
  untimed (🔒 locked; see the gameplay [round state machine](gameplay.md#round-state-machine)),
  so there is nothing to pause; the hidden target and streak are untouched. (If the timed
  Speed Run format lands, the clock freezes while the drawer is open — revisit then.)
- **Where source-select & trim live** — ✅ resolved: a **left-edge source/input drawer**
  (source select + input trim + green-zone meter + noise trim), opened between rounds. See
  [Source & input drawer](#source--input-drawer). This screen owns it.
- **LEVEL-UP banner — auto-return, skippable.** Full-screen takeover for ~2 s, then
  auto-returns to IN-ROUND; any click/keypress skips it immediately. Never block "one
  more round" behind a mandatory click. (Level-up also **refills the
  [health bar](gameplay.md#healing--level-up-refill-only--baseline)**.)
- **GAME OVER — arcade death, one coin back in (🔄 added, second playtest June 2026).**
  When the [health bar](gameplay.md#health--survival-lives) empties, a full-screen
  **GAME OVER / "insert coin"** takeover fires with full juice (buzzer, red glitch — see
  [feedback](#feedback--juice)), then returns to **ATTRACT**. One click/keypress ("insert
  coin") starts a **fresh run** at the player's **current level** — the level and lifetime
  XP are preserved; only the run's health, streak, and run score reset
  ([gameplay → GAME OVER](gameplay.md#game-over--keep-the-climb-)). It is *not* a hard wall:
  the player is always exactly one coin from playing again.
- **LEADERBOARD** — post-pitch screen; reachable from ATTRACT
  (see [server & database spec](server-database.md)).

This is the home for the [first-run / onboarding flow](#onboarding--help-defined) —
a state in *this* machine, not the round machine.

## Reveal & auto-advance (defined)

> 🔄 **Changed — second playtest (June 2026): no more NEXT ROUND button.** The harness's
> manual *next-round* step broke the coin-op rhythm — players wanted the loop to keep itself
> going. The SCORE beat now **auto-advances**.

- **Auto-advance.** On commit, the result fires and the target reveal holds for a **short
  dwell (~1.5–2 s baseline)**, then the next round's HIDE loads **automatically** — there is
  **no button to press** between rounds.
- **Skippable.** A click (or any commit-equivalent keypress) **during the dwell** skips
  straight to the next round, so an impatient player is never made to wait — the same
  "never block one more round" rule the [LEVEL-UP banner](#screen--navigation-state-machine)
  follows. (A click on the scope during the dwell skips *and* does not count as the next
  round's guess — the next round must HIDE first.)
- **GAME-OVER exception.** If the scored guess emptied the
  [health bar](gameplay.md#health--survival-lives), the dwell hands off to the **GAME OVER**
  takeover instead of auto-loading the next round.
- The dwell length is tunable; it must be long enough to *read* the reveal (the locked
  [vague reveal](#open-questions): target marker + tier + XP) but short enough to keep the
  loop tight.

## HUD layout

The whole game reads as **one coin-op cabinet** — a single bezel framing the scope and a stat
deck, not separately-boxed widgets. Three zones:

- **The header strip (transport), atop the cabinet:** the **BYPASS A/B** pill (labels
  **ACTIVE / BYPASSED**) and, next to it, **MUTE** (silences the whole machine — bed + SFX).
  Shown only while a round is live; the strip collapses to nothing (no empty bar) when idle /
  game-over.
- **The scope (the playfield + its chrome).** Log-frequency axis, glowing carrier trace,
  click/drag crosshair — and everything transient is **overlaid on it**: the **readouts**
  across the top — LEVEL · **BOOST** (this level's boost gain, dB) · **Q** (this level's
  filter Q) on the left, **SCORE · STREAK** to the right (the boost/Q pair is the per-level
  **difficulty readout** — the [difficulty knobs](dsp.md), not the hidden target — so it tells
  the player how big/narrow the boost is without spoiling *where* it is; the locked vague
  reveal still holds); the **INSERT COIN / GAME OVER** prompt (click the scope to start /
  restart — there is no separate start button); and the **result banner** (two rows: tier +
  XP/HP). The crosshair frequency labels read along the **bottom** of the plot (clear of the
  top readouts). Out-of-guess-range regions are shown by **shading**, not text.
- **The stat deck (HUD), below the scope:** XP BAR · **HEALTH BAR** (the two progress/resource bars).

There is **no COMMIT button** (guessing is [one-click](#open-questions) on the scope) and **no
NEXT ROUND button** (the SCORE beat [auto-advances](#reveal--auto-advance-defined)). The
transport is just **BYPASS A/B + MUTE** in the header (no volume/audition controls — audio
plays continuously).

> **As built — embedded web build (June 2026 HUD pass).** The shared front-end settled the
> chrome above: the **volume control was removed**, the **INSERT COIN / GAME OVER** prompt moved
> **onto the scope**, the result moved to a **two-row banner on the scope** (the separate
> hint/readout strip was removed), and the standalone **FREQ / SRC / OUT-OF-RANGE** scope labels
> were dropped (range is shown by shading). The **readouts** — LEVEL · BOOST · Q (left) and
> SCORE · STREAK (right) — **overlay the top of the scope**, while the **transport (BYPASS A/B
> + MUTE) lives in the header bar** (they traded places); the bottom deck is just the XP +
> HEALTH bars. The plugin runs this same front-end; the source/input drawer below is the
> insert-only path the browser build doesn't show.

**Health bar (🔄 added — second playtest, June 2026).** A **Street-Fighter-style health bar**
sits in the top bar beside the XP bar. It is the [survival/fail-state
layer](gameplay.md#health--survival-lives): a bad guess drains it (CLOSE chips, MISS takes a
heavy chunk; PERFECT/GOOD are safe), it **refills only on level-up**, and emptying it triggers
**GAME OVER**. Read-at-a-glance like the rest of the HUD, and visually distinct from the XP bar
(XP = progress *up*; health = the resource you're spending *down*) — e.g. a draining
green→amber→red bar with a low-health pulse, never confusable with the XP fill. The exact
styling is owned by the [design system](../design/design-system.md).

See [wireframes](../design/wireframes/README.md) for the layout sketch.

## Controls

| Control | Action |
| --- | --- |
| **Bypass (A/B)** | A compact pill labelled **ACTIVE / BYPASSED**, in the **header transport bar** (visible only while a round is live). Toggles the EQ boost off to hear the **unfiltered version of the active source** (colored vs. clean); it does **not** switch sources, so in pink-noise mode it A/Bs clean vs. boosted pink noise, not the host signal (see [DSP spec → audio source](dsp.md#audio-source--locked)). |
| **Mute** | Next to Bypass in the header transport bar (**MUTE / MUTED**). Silences the whole machine at the master output — both the noise/insert bed **and** the result SFX — click-free; the state persists across rounds. Does not affect scoring or the A/B. |
| **Spectrum hover / drag** | Preview the guess: a bell curve tracks the cursor (desktop hover; touch drag). |
| **Commit** | Lock in the current frequency — a **click** (desktop) or **lift / drop** (touch). |
| **Source select** | Choose host insert signal vs. internal pink noise (see [DSP spec](dsp.md)). Lives in the source/input drawer below. |
| **Input trim** | Set the insert level into the safe **green zone** so the worst-case boost has headroom (see [DSP spec → gain staging](dsp.md#input-gain-staging--headroom)). Lives in the drawer. |

There is **no separate Audition control** — audio plays continuously the moment a round is
live, so "audition" is just listening (the BYPASS A/B above is the only transport). **Source
select** and **input trim** are the **insert/plugin path** (the source drawer); the free
browser build is pink-noise-only and doesn't show them.

### Keyboard map (defined — baseline)

Keyboard play must be **complete** — every round-loop action reachable without a mouse
(this is also the motor-accessibility path below). Subject to host keystroke-forwarding
quirks per DAW (a known plugin pain — test in the host matrix):

| Key | Action |
| --- | --- |
| **B** (hold or toggle — playtest) | Bypass A/B |
| **← / →** | Nudge the crosshair by 1/24 octave (with **Shift**: 1/3 octave coarse) |
| **Enter / Space** | Commit the current crosshair frequency |
| **N** | Toggle source (host insert ⇄ pink noise) |
| **Esc** | Close drawer / skip banner / back to ATTRACT |

(No "audition" key: audio plays continuously in the combined play state — there's no
discrete audition action to bind.) **MIDI CC mapping is post-v1** — if added, it's a
simple CC-learn over the same five actions, not a new surface.

## Source & input drawer

Source select and level trim are **setup**, not moment-to-moment play, so they don't belong
on the always-visible cabinet face (the [read-at-a-glance principle](#design-principles)
forbids mid-round menu clutter). They live in a **left-edge drawer** that slides out over
the playfield and is meant to be set **between rounds**, then tucked away:

- **Source select** — host **Insert** ⇄ **Pink noise** (replace-style; see
  [DSP spec → audio source](dsp.md#audio-source--locked)).
- **Input trim + green-zone meter** — a **"God Particle"-style headroom meter** with a
  green target band: below = too quiet, **in green = safe headroom** for the worst-case
  (+18 dB) boost, above = clipping / safety net engaging. The player drags the trim until
  the meter sits in green. This is the UI for the DSP
  [gain-staging](dsp.md#input-gain-staging--headroom) system, and it's why the game can drop
  the prototype's always-on limiter (which would squash the very boost being hunted).
  Optional **auto-gain** "set it for me" button.
- **Noise trim** — level for the pink-noise bed (its own trim; see DSP audio source).

This drawer is the screen the [navigation machine](#screen--navigation-state-machine)
calls SETTINGS / SOURCE-SELECT. On the **insert** path the green-zone is the main event; on
the **pink-noise** path headroom is handled internally, so the drawer is mostly source +
noise trim.

## Feedback & juice

- **Perfect hit:** screen-shake + flash + bloom; a satisfying chime.
- **Combo:** counter ticks up with sound; the 1.5× streak multiplier is HUD candy.
- **XP gain:** the XP bar fills with a charging hum.
- **Level-up:** full-screen takeover banner; the **health bar refills** with its own
  satisfying recharge cue.
- **Miss:** red glitch + buzzer; the **health bar takes its hit** — a visible chunk drains
  with an impact flash (the Street-Fighter "you got hit" read). A CLOSE chips a smaller piece.
- **Low health:** when the bar is near empty it **pulses / warns** (visual throb + a quiet
  recurring tone), so the stakes are felt before the K.O., not just at it.
- **Game over:** when the bar empties, a **full-screen GAME OVER / "insert coin"** takeover
  fires (heavy buzzer + red glitch), then drops to ATTRACT — the arcade death beat
  ([navigation](#screen--navigation-state-machine)).

> **Prototype baseline (as built):** the result flashes the guess bell by tier —
> **PERFECT green · GOOD blue · CLOSE orange · MISS red** — for ~300 ms. (Hue-dependent;
> see the [accessibility requirements](#accessibility-requirements--audit-before-release) below.)

> ⚠️ **SFX mixing (playtest finding, June 2026):** the result SFX must read clearly
> **over the program material**. In the browser harness the chimes/buzzer were liked but
> **inaudible under the pink-noise bed**. Requirement for any implementation: mix the SFX
> bus well above the hunt signal and/or **duck the game audio during the SCORE beat**
> (the harness now does both — bed ducks briefly while the result SFX plays). The hunt
> signal must never mask the feedback — and per the accessibility rule below, every cue
> keeps its visual twin regardless.

Styling/timing of these effects: [design system](../design/design-system.md).

## Open questions

> 🔒 **Guess input — locked (prototype call, confirmed by the June 2026 playtest):**
> **one click wins.** The player **hovers** the scope to preview a bell curve that tracks
> the cursor, then a single **click locks** the frequency — no separate COMMIT step (the
> harness's click→COMMIT variant lost the playtest). On a touchscreen (iOS / AUv3) the
> equivalent is **drag-and-drop** — drag to move the bell, lift to commit. *Note:* the
> current prototype also (incorrectly) re-submits a guess on every mouse-drag event; the
> intended model is **one commit per click / drop**, so the drag-fires-continuously
> behavior is a bug to fix, not the design.

> 🔒 **Reveal feedback — locked (playtest sign-off, June 2026): vague, for the casual
> core loop.** The SCORE beat reveals **where the target was** — the target marker (with
> its rounded Hz) over the boost bell — but **not** the precision readout (the exact
> ±cents distance). The harness's "exact Hz + ¢" variant lost the playtest.
> **Competitive-format idea (recorded direction, not locked):** the competitive
> [Speed Run](gameplay.md#speed-run-competitive-play-format) format may go further and
> use the **hidden-target** variant (no marker at all — just a higher/lower nudge), so
> reveals can't tutor later rounds inside a scored run. Decide when the competitive
> layer is built.
> **Prototype note (as built):** the JUCE prototype reveals a white bell for ~1 s on
> GOOD / CLOSE / MISS but not on PERFECT — align it with the vague rule above when the
> reveal is next touched.

> 🔒 **Negative XP — locked (playtest sign-off, June 2026): keep the −5.** The miss
> penalty read as motivating, not punishing (the within-level 0-floor takes the sting
> out — see the [gameplay spec → scoring](gameplay.md#scoring)). A miss is presented as
> a real cost: red glitch, buzzer, −5.

## Onboarding & help (defined)

- **First run — a guided first round.** The first-ever round runs with **step overlay
  hints** on the real loop ("this signal has a hidden boost → A/B with **B** → hover the
  scope → click to lock it in"), then a one-time pointer at the drawer ("insert signal?
  set your level in the green zone — or switch to pink noise"). No separate tutorial
  mode, no video, no wall of text — the loop *is* the tutorial; the overlay just names
  the verbs once. Tracked by a `firstRunComplete` flag in the
  [profile](app.md#profile-schema-defined--v1-field-set).
- **Help after that** — a **?** next to the gear reopens the same hint overlay on demand.
  Anything longer (manual, FAQ) lives on the [site](web.md), not in the cabinet.

## Accessibility (requirements — audit before release)

- **Never hue-only.** The tier colors (green/blue/orange/red) are always paired with the
  **tier word** (PERFECT/GOOD/CLOSE/MISS) and distinct motion (bloom vs. glitch) — the
  result must read with zero color perception. **Luminance check: done, fails** (June
  2026 — green↔cyan land at 1.07:1, and deuteranopia collapses PERFECT↔CLOSE; full
  numbers in the [design-system palette audit](../design/design-system.md#palette-audit-done--june-2026-computed)).
  Resolution of record: the **always-on tier word + distinct motion** is the mitigation —
  color is never the signal — so a discrete colorblind palette mode is **deferred**
  unless playtests surface a gap the pairing doesn't cover.
- **Keyboard-only gameplay** — fully covered by the [keyboard map](#keyboard-map-defined--baseline)
  (nudge + commit replaces hover + click).
- **Deaf/HoH players:** every audio cue already has a visual twin (chime↔bloom,
  buzzer↔red glitch, hum↔bar fill) — keep that pairing a hard rule for any new feedback.
  (The *game itself* is ear training, but its **feedback** must never be audio-only.)
  The **health** cues honor this: the damage hit, the low-health warning, and the
  refill each carry a **visual twin** (bar chunk + impact flash, throb, recharge fill), so a
  player who can't hear the warning tone still sees the bar bleeding out.
- **Motor precision:** the arrow-key **nudge + commit** path is the precision-friendly
  input (no fine mousing required); commit targets (buttons) sized ≥ 44 px.
- **Contrast/readability:** WCAG 2.1 AA audit on the HUD (phosphor-on-black is
  high-contrast by nature, but verify the dimmer secondary text) — pre-release checklist
  item, owned by the [design system](../design/design-system.md) tokens.

## Guess visualization (defined — as built)

The hovering guess shows as a **bell curve** at the cursor (a synthetic shape, *not* the
live filter response). On commit, the guess bell **freezes in place** through the SCORE
beat while the target reveal (the locked vague reveal above) overlays it; both clear on the next
round's HIDE. **No persistent memory aid** of past guesses in v1 — keep each round's read
on the ear, not on screen history (a trail of past targets is a future training-mode
idea, not the arcade loop).

**Out-of-guess-range shading (🔄 added, second playtest June 2026).** The scope's
**sub region below the lowest guessable target** is visibly **shaded / dimmed out** to read as
"not in play," matching the carrier's [sub-frequency roll-off](dsp.md#sub-frequency-roll-off--out-of-guess-range)
(where there's no energy, there should be no target and no guess). Guesses **clamp** to the
in-range axis so a click in the dead sub region can't commit an un-huntable frequency. The
shaded edge tracks the (playtest-tunable) low draw bound.

## Related

- [Overview](../overview.md) · [Design system](../design/design-system.md) · [Wireframes](../design/wireframes/README.md)
