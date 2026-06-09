# Web Spec — Marketing / Landing Site

The public-facing website for FreqHunter: the pitch, the aesthetic, and (eventually) a
download / mailing-list call to action.

> Status: spec stage — structure, tech, and CTA are defined (baseline); no site is
> built yet. The current [HTML pitch deck](../pitch/freq_hunter_spec.html) is
> effectively a single-page site already and is the natural seed for it.

## Goals

- Communicate the concept in seconds: *gamified EQ ear-training, arcade-styled.*
- Carry the **arcade coin-op aesthetic** to the web (it's a core part of the product
  identity — see [design system](../design/design-system.md)).
- Drive a primary action — **defined, phased:** pre-release the CTA is a
  **mailing-list signup** ("get it on launch"); at launch it flips to the **free
  download** (the free core *is* the acquisition engine under the
  [locked F2P model](monetization.md#the-locked-model-free-to-play-skill-honest), so the
  site's job is installs, not sales — the paid mode unlock is sold to players the free
  game has already converted).

## Existing asset

The repository ships a self-contained, styled HTML spec at
[`docs/pitch/freq_hunter_spec.html`](../pitch/freq_hunter_spec.html): hero, concept,
aesthetic, gameplay, architecture, roadmap, and open questions, with the full arcade
visual language (CRT scanlines, phosphor glow, pixel type) already implemented in
inline CSS. This is the obvious starting point — extract its hero + concept sections
into a public landing page.

## Structure (defined — single page)

One page, in order:

- **Hero** — title, one-line pitch ("Hunt the frequency. Train your ear."-class),
  "insert coin" energy, primary CTA (phased — see [Goals](#goals)).
- **How it works** — the four-beat loop (HIDE / LISTEN / GUESS / SCORE).
- **The pitch** — why ear training as a game; the transfer to real mixing.
- **Visuals** — scope/HUD screenshots or a short loop video (workshop build output).
- **Signup / download CTA repeated** — same phased CTA as the hero.
- **Footer** — contact, privacy policy (required once the mailing list exists),
  social links.

## Tech & hosting (defined — baseline)

- **Static site, no framework.** The [pitch deck](../pitch/freq_hunter_spec.html) proves
  the whole aesthetic works as one hand-written HTML file with inline CSS — the landing
  page is the same pattern (extract hero + concept from the deck). No build step until
  the site earns one.
- **Hosting:** any static host (GitHub Pages / Cloudflare Pages / Netlify — pick
  whichever the domain DNS makes easiest; nothing about the site cares).
- **Mailing list:** a hosted form provider (e.g. Buttondown/Mailchimp-class) — don't
  build list infrastructure. Signups are personal data → the site joins the
  [single data-protection surface](server-database.md#privacy--legal) (privacy policy in
  the footer from day one).
- **Analytics:** privacy-light, cookieless (Plausible-class) or none at launch — the
  conversion metric that matters is signups, which the list provider already counts.

## Future

- **Public leaderboard view** — a read-only web view of the ranked board once the
  [server](server-database.md) exists; the natural "share my rank" landing surface.
  Post-pitch, with the backend.

## Related

- [Design system](../design/design-system.md) · [Pitch deck](../pitch/freq_hunter_spec.html) · [Overview](../overview.md)
