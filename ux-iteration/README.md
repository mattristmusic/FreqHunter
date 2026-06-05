# ux-iteration/ — UX Design Prototyping

This folder contains **interactive UX prototypes and design iterations** aligned with the [current design specs](../docs/specs/ux.md) and [design system](../docs/design/design-system.md).

## Purpose

Rapid prototyping and validation of the **Reflex++ UI** (game HUD, spectrum, feedback, flows) before implementation. Each iteration tests the game loop feel, visual language, player feedback, and interaction model against the arcade aesthetic and design principles.

## Contents

| File | What |
| --- | --- |
| `freqhunter-ux.html` | **Current UX prototype** — interactive/playable mockup of core gameplay loop, spectrum, HUD, and feedback against design specs (v0.1). Open in a browser. |

## How it feeds the roadmap

- **Pre-spec validation**: Verify the loop feels right before it lands in Reflex code.
- **Design-system handoff**: Confirm palette, typography, motion, and visual tokens match `docs/design/design-system.md`.
- **Player feedback**: Test juice (screen-shake, bloom, buzzer) and readability at target sizes.
- **Iteration checkpoint**: Track design decisions and open questions before implementation locks them in.

## What happens next

Once the UX is locked and signed off, the Reflex++ implementation (target-stack) will build against this prototype — geometry, layout, interaction, and feedback are the contract.

