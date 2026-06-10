# CLAUDE.md

Guidance for AI assistants (Claude Code and others) working in this repository.

## What this repository is

**FreqHunter** is a planned **gamified EQ ear-training audio plugin** — an arcade-styled
game where the plugin hides an EQ boost at a secret frequency and the player hunts it down
on a spectrum display, banking XP across 20 levels of increasing difficulty.

> ⚠️ **Current state: early JUCE prototype + spec.** The repository contains a working
> **JUCE prototype** under [`prototype/`](prototype/) — incremental phase snapshots
> (Phase 0 → Phase 3) of the EQ-game C++: `GamifiedEQAudioProcessor`, `XPManager`,
> `SpectrumComponent`, `GamifiedEQAudioProcessorEditor`. It is **source-only**: no build
> system (`.jucer` / `CMakeLists.txt`) is committed, so it does **not** build as-is — the
> `Source/` files have to be dropped into a JUCE project to compile. The **hybrid
> JUCE + Reflex++ target stack and most documented systems are still spec-only**; the
> prototype is the migration starting point, not the shipping app. Before referencing a
> class as "present," check whether it actually exists in `prototype/` or is still a spec name.

### Repository contents

| Path | Purpose |
| --- | --- |
| `README.md` | Entry point: pitch, status, and links into the docs. |
| `CLAUDE.md` | This file. |
| `Reflex++.pdf` | **Vendor API reference for Reflex++** (the target-stack UI framework). The authority for verifying any `Reflex::`/`GLX::`/`Data::`/`Async::`/`System::` symbol a spec cites. Open in a PDF viewer, or `pdftotext -layout` it for searching. |
| `prototype/` | **JUCE prototype (source-only).** Phase snapshots 0 → 3 of the EQ-game C++ (`GamifiedEQAudioProcessor`, `XPManager`, `SpectrumComponent`, `GamifiedEQAudioProcessorEditor`). No build system committed. See [`prototype/README.md`](prototype/README.md). |
| `docs/README.md` | Docs index / table of contents. |
| `docs/overview.md` | **The design source of truth** (Markdown): concept, game loop, scoring, difficulty, decisions. |
| `docs/design-principles.md` | The **decision lens**: design hierarchy, player journey, retention loops, archetypes, the "one more round?" test. |
| `docs/roadmap.md` | Build plan: 7-day workshop sprint to pitch + post-pitch milestones + future expansion. |
| `docs/specs/gameplay.md` | **Authoritative mechanics:** round state machine, scoring math, streak/XP economy, level progression. |
| `docs/specs/dsp.md` | DSP Core: filter, target RNG, level→(Q,gain), audio source, real-time safety. |
| `docs/specs/app.md` | Plugin shell & architecture: JUCE host, formats, Reflex++ embed, persistence. |
| `docs/specs/ux.md` | Interaction model, HUD, controls, feedback, player flows. |
| `docs/specs/web.md` | Marketing / landing site. |
| `docs/specs/server-database.md` | Online leaderboard backend (post-pitch milestone). |
| `docs/specs/monetization.md` | Business model (🔒 **free-to-play**, locked): the full core BOOST game is free; revenue is a one-time unlock for **additional modes** (flagship **CUT**) + optional cosmetics, with a **free leaderboard** for stickiness. Rejected mechanics + remaining open questions. Not v1. |
| `docs/specs/licensing.md` | Entitlement mechanism: how a copy is unlocked (free core / trial / **modes-unlocked**) via **IndieKey**; license state stored separately from progression. Owns the entitlement contract other specs link to. |
| `docs/specs/testing.md` | Verification strategy: unit tests (scoring/curve math), DSP correctness, real-time-safety checks, plugin validators, regression. |
| `docs/specs/telemetry.md` | Curve-tuning metrics (guess-error/tier/time-to-commit/drop-off) to retune the fixed curve toward flow — explicitly **not** runtime DDA. Spec stage. |
| `docs/design/design-system.md` | Palette, typography, motion, visual language. Design tooling is **Figma**; these tokens are the canonical Figma↔Reflex hand-off contract. |
| `docs/design/wireframes/README.md` | Screen layouts (ASCII sketch + TODO for images). |
| `docs/pitch/freq_hunter_spec.html` | The original self-contained styled HTML pitch deck (v0.2). Kept as the presentation artifact. |
| `docs/playtests/` | **Interactive browser playtest harnesses** (Web Audio + canvas, no build) for the spec's "feel" questions — guess input, reveal verbosity, miss penalty, round timing, streak rule — **all five signed off June 2026** and locked into the specs; the toggle panel was removed after sign-off, so the harness plays the locked rules only. Decision-driving probes, **not** the shipping app. The main rig (`freqhunter-ux.html`) moved here from `prototype/`. |

When the product design is in question, **read `docs/overview.md`** (and the relevant
per-area spec) — the Markdown docs are the maintained, authoritative copy. The HTML deck
at `docs/pitch/freq_hunter_spec.html` is the rendered presentation; when it and the
Markdown disagree, the Markdown wins. (The HTML is a standalone file with inline CSS —
GitHub shows it as raw markup, so download and open it in a browser to view it styled.)

## Product concept (from the spec)

The core gameplay is a four-beat loop, repeated each round:

1. **HIDE** — a peaking filter boosts one random frequency; Q and gain are set by the current level; the target stays secret.
2. **LISTEN** — player auditions the colored signal (optional A/B against bypass) on a log-scale spectrum.
3. **GUESS** — player clicks/drags on the spectrum; a crosshair snaps to a frequency; commit to lock in.
4. **SCORE** — scoring is by **octave distance** from the target (pitch-fair across the spectrum), feeding XP.

Scoring tiers: PERFECT (+100, within 1/12 octave) · GOOD (+50, within 1/3 octave) ·
CLOSE (+10, within 1 octave) · MISS (−5, beyond 1 octave). A 3-in-a-row streak arms a
1.5× XP multiplier until the next miss.

Difficulty (20 levels) cranks two knobs: filter **Q** narrows→widens (5.0 → 0.5 — a
narrow high-Q boost rings as a clear pitch that's *easier* to localize, so widening it is
what makes higher levels harder) and **boost gain** drops (18 dB → 0.5 dB), while the
XP-to-advance wall rises exponentially (~150 → ~2500). Q and gain should be
**interpolated per-level** (linear or eased), not stepped.

Aesthetic: late-'80s arcade coin-op — phosphor glow on near-black, CRT scanlines, pixel
HUD font, vector-scope spectrum, juice (screen-shake/bloom on hits, buzzer on miss).

## Planned architecture (target stack)

The spec defines an incremental migration from an existing **JUCE prototype** to a hybrid
**JUCE + Reflex++** stack. Nothing is thrown away — JUCE keeps owning the plugin shell and
audio; Reflex++ takes over the GPU-native UI.

Layered design:

- **JUCE — Plugin Host Shell**: VST3/AU/AUv3/CLAP wrapper, parameter tree, DAW lifecycle. Owns the window initially. Existing `PluginProcessor` DSP lives here.
- **DSP Core (C++)**: peaking EQ filter, target-frequency RNG, level→(Q,gain) mapping. Real-time-safe, decoupled from UI, portable between JUCE and a future pure-Reflex build.
- **Reflex++ GLX — Game UI**: spectrum scope, HUD, arcade feedback. GPU-rendered (no webview), embedded via `Reflex::System::Window` inside the JUCE component. Reflex links as `ReflexTargetLibrary` since JUCE owns `main`.
- **Reflex++ Data — Game State**: XP/level/streak/thresholds as introspectable `PropertySet`s, serialized to JSON for save/restore.

Prototype → target component mapping:

| Prototype (JUCE) | Target stack | Role |
| --- | --- | --- |
| `PluginProcessor` | Keep in JUCE + DSP Core | Filter, audio I/O, parameter tree |
| `SpectrumComponent` | Reflex GLX canvas widget | Log-scale scope, click/drag guessing, glow trace |
| `XPManager` | Reflex Data `PropertySet` | XP/level/streak, thresholds, difficulty scaling |
| `PluginEditor` | Reflex GLX root view | HUD layout, feedback, game-state coordination |

Other locked design decisions:

- **Audio source** — the player's own insert signal is primary; an internal **pink-noise generator** is a selectable source that **replaces** the host signal (same filter path, click-free switching, own trim). Detection logic is source-agnostic.
- **Persistence** — progression is **global across instances**, not per-session: a single user-level JSON profile read/written by every instance, with **max-XP merge on save** so two open instances can't lose progress. An online leaderboard (API + DB, via Reflex Async) is a **post-pitch** milestone, not v1.

<<<<<<< HEAD
Open questions still flagged in the spec (don't assume answers): only **Reflex licensing
terms for plugin distribution** remains. The June 2026 playtest locked the five former
feel questions: **one-click** guess input; an **untimed** core loop (timing belongs only
to a challenge format like Speed Run); the streak rule (any non-MISS tier counts, so
**CLOSE keeps a streak alive**); **keep the −5** miss penalty; and a **vague** reveal for
the casual core loop (target marker, no ±cents readout — hidden-target is a recorded
direction for the competitive format).
=======
Open questions still flagged in the spec (don't assume answers): reveal feedback
verbosity, whether to keep the −5 miss penalty, timed vs. untimed rounds, the streak
definition (which tiers count; whether the arming round gets the multiplier), and Reflex
licensing terms for plugin distribution. Guess input is ✅ **resolved** (hover-preview +
click-to-commit on desktop, drag-and-drop on touch) — see `docs/overview.md` → "Decisions
at a glance" for the maintained locked/open list.
>>>>>>> origin/main

## Development workflow

### Git conventions

- The default branch is `main`. Do **not** commit directly to `main`; work on a feature branch and push there.
- Commit only when the user asks. Write clear, descriptive commit messages.
- Push with `git push -u origin <branch-name>`.
- Do **not** open a pull request unless the user explicitly requests one.

### Building the prototype / when the full project lands

A JUCE prototype lives under `prototype/` but is **source-only** — no `CMakeLists.txt` /
`.jucer` is committed, so there are **no build/test/run commands yet**. To compile a phase,
drop its `Source/` files into a JUCE project (Projucer or CMake) that links the JUCE modules
the code `#include`s (`juce_dsp`, etc.). The phases are incremental snapshots, not a single
buildable tree — treat **Phase 3** as the latest. When a real build system is committed,
document the actual build/test/run commands here, replacing this note.

- Keep the **DSP Core real-time-safe**: no allocations, locks, logging, or blocking calls
  on the audio thread. Move spectrum analysis and any I/O to async workers off the audio thread.
- Keep DSP **decoupled from the UI** so it stays portable between JUCE and Reflex.
- Persisted state goes through the JSON profile contract (global, max-XP merge) — don't bake
  progression into per-instance plugin state.

## Conventions for AI assistants

- **Treat the `docs/` Markdown as the design source of truth** (`docs/overview.md` plus the
  per-area specs). The HTML deck is the presentation; the Markdown is canonical. If a request
  conflicts with the specs, surface the conflict rather than silently diverging.
- **Apply the design lens.** FreqHunter is an arcade/progression game first, educational tool
  second. Judge features by the hierarchy in `docs/design-principles.md` (Fun > Replayability >
  Progression > Skill > Education) and the guiding question: *"Does this make the player want
  to play one more round?"* Don't add educational features that fail that test.
- **Guard v1 scope.** Most documented systems (achievements, skill trees, daily/weekly, extra
  modes, risk/reward) are **future**, not v1. The v1 spine is the fixed-loop game with a
  **fixed, hand-tuned 20-level difficulty curve** — runtime adaptive difficulty (DDA) was
  considered and dropped. Don't reintroduce it or pull future systems into v1 without asking.
- **Don't invent project structure.** A JUCE prototype exists under `prototype/` (source-only
  phase snapshots), but the hybrid JUCE + Reflex++ target tree does **not** exist yet. Verify
  what's actually in `prototype/` before referencing a class — the prototype's real names are
  `GamifiedEQAudioProcessor` / `GamifiedEQAudioProcessorEditor` / `XPManager` / `SpectrumComponent`
  (the spec's `PluginProcessor` / `PluginEditor` are the conceptual roles, and the file names).
- **Respect "locked" vs. "open" decisions** in the spec. Don't resolve open questions
  unilaterally — ask the user.
- **Keep this file current.** When code, a build system, or tooling is added, update the
  "Repository contents" and "Development workflow" sections to match reality.
