# prototype/ — JUCE prototype (landing spot)

> **Status: empty stub.** This folder is reserved for the **existing JUCE prototype**,
> to be uploaded from local disk. As of now it holds only this README — there is **no
> source code here yet.** Don't reference the classes below as if they exist; they're
> spec names for the code that will land here.

## What goes here

The current JUCE prototype that the [specs](../docs/specs/) describe migrating toward a
hybrid **JUCE + Reflex++** stack. Per the
[app spec](../docs/specs/app.md) and [`CLAUDE.md`](../CLAUDE.md), JUCE keeps owning the
plugin shell and audio; the prototype is the starting point, not throwaway.

Expected components, from the prototype → target mapping in `CLAUDE.md`:

| Prototype class | Role |
| --- | --- |
| `PluginProcessor` | Peaking-EQ filter, audio I/O, parameter tree (the [DSP Core](../docs/specs/dsp.md)). |
| `SpectrumComponent` | Log-scale scope: spectrum trace + click/drag guessing. |
| `XPManager` | XP / level / streak, difficulty scaling, persistence. |
| `PluginEditor` | HUD layout, feedback, game-state coordination. |

A real JUCE project also brings a build system — expect a `CMakeLists.txt` (or a
Projucer `.jucer`) and a `Source/` tree once the upload lands.

## After the upload

Once the real code is in, update:

- [`CLAUDE.md`](../CLAUDE.md) — replace the "no source code yet" notes and the aspirational
  "When implementation begins" section with the actual build/test/run commands.
- The per-spec `> Status: spec stage. No … code exists yet.` banners that now have code behind them.
- Document the **real** classes (responsibilities, dependencies, data flow) from what's
  actually present — not from the spec template.
