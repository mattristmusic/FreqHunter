# Web Spec — Marketing / Landing Site

The public-facing website for FreqHunter: the pitch, the aesthetic, and (eventually) a
download / mailing-list call to action.

> Status: spec stage. The current [HTML pitch deck](../pitch/freq_hunter_spec.html) is
> effectively a single-page site already and is the natural seed for this. Most of this
> doc is `TODO:`.

## Goals

- Communicate the concept in seconds: *gamified EQ ear-training, arcade-styled.*
- Carry the **arcade coin-op aesthetic** to the web (it's a core part of the product
  identity — see [design system](../design/design-system.md)).
- Drive a primary action — `TODO:` decide what (mailing-list signup? beta interest?
  eventual purchase/download?).

## Existing asset

The repository ships a self-contained, styled HTML spec at
[`docs/pitch/freq_hunter_spec.html`](../pitch/freq_hunter_spec.html): hero, concept,
aesthetic, gameplay, architecture, roadmap, and open questions, with the full arcade
visual language (CRT scanlines, phosphor glow, pixel type) already implemented in
inline CSS. This is the obvious starting point — extract its hero + concept sections
into a public landing page.

## Proposed structure (TODO)

`TODO:` flesh out, but a likely shape:

- **Hero** — title, one-line pitch, "insert coin" energy, primary CTA.
- **How it works** — the four-beat loop (HIDE / LISTEN / GUESS / SCORE).
- **The pitch** — why ear training as a game; the transfer to real mixing.
- **Visuals** — scope/HUD screenshots or a short loop video.
- **Signup / download CTA** — `TODO:` define.
- **Footer** — links, contact.

## Open / undecided

- `TODO:` hosting + tech (static site? framework?).
- `TODO:` primary conversion goal and analytics.
- `TODO:` relationship to the leaderboard ([server & database](server-database.md)) —
  e.g. a public web view of the ranked board.

## Related

- [Design system](../design/design-system.md) · [Pitch deck](../pitch/freq_hunter_spec.html) · [Overview](../overview.md)
