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
- **Host the free, playable game (🔄 — second playtest, June 2026).** Under the
  [revised model](monetization.md#the-model-web-free-plugin-paid-skill-honest) the **free tier
  *is* a browser build of the game**, and the site is where it lives — "try it right here, in
  your browser." The site's job grows from pitch + signup to **pitch → play free → email-to-compete
  → buy the plugin.** (The current [UX harness](../playtests/freqhunter-ux.html) is the proof the
  whole loop runs as one self-contained Web-Audio page; the shipping free build is its hardened
  descendant.)
- Drive the primary actions — **defined, phased:**
  - **Play free** — launch the browser build (the limited free tier: pink-noise carrier, capped
    levels — see [monetization](monetization.md#the-model-in-detail-revised)). The headline CTA at
    and after launch.
  - **Email-to-compete** — a lightweight **email signup unlocks [leaderboard](server-database.md)
    entry** for the free web player (anonymous play stays open; email to rank). This is also the
    launch/marketing list — one consent, one [privacy surface](server-database.md#privacy--legal).
  - **Buy the plugin** — the conversion CTA: the paid VST3/AU/AUv3/CLAP plugin (full game + DAW
    insert + modes). Sold to players the free browser game has already converted.
  - **Pre-release**, before the build exists, the CTA is the **mailing-list signup** alone
    ("get it on launch"); it then expands to the play/compete/buy set above.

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
  "insert coin" energy, primary CTA: **▶ PLAY FREE** (launches the in-page build), with a
  secondary **GET THE PLUGIN**.
- **Play (the free build)** — the **embedded browser game** itself (the limited free tier:
  pink-noise, capped levels). The site's centerpiece post-launch — the player is hunting
  frequencies within seconds, no install. An **email-to-compete** prompt surfaces the
  [leaderboard](server-database.md) once they've played a round or two.
- **How it works** — the four-beat loop (HIDE / LISTEN / GUESS / SCORE) + the new
  [health/survival](gameplay.md#health--survival-lives) stakes.
- **The pitch** — why ear training as a game; the transfer to real mixing.
- **Get the plugin** — the conversion section: what the **paid plugin** adds over the free
  browser build (**your own audio in your DAW**, the full 20-level ladder, the **CUT** and other
  [modes](gameplay.md#game-modes-the-filter-type-ladder)), price, buy button.
- **Visuals** — scope/HUD screenshots or a short loop video (workshop build output).
- **Footer** — contact, privacy policy (required once email signup / leaderboard exist),
  social links.

## Tech & hosting (defined — baseline)

- **Static site, no framework.** The [pitch deck](../pitch/freq_hunter_spec.html) proves
  the whole aesthetic works as one hand-written HTML file with inline CSS — the landing
  page is the same pattern (extract hero + concept from the deck). No build step until
  the site earns one.
- **The free game build is a self-contained Web-Audio + canvas app**, the same dependency-free
  pattern as the [UX harness](../playtests/freqhunter-ux.html) (Web Audio for the pink-noise +
  filter, canvas for the scope) — embeddable straight into the static page, still no framework
  or build step. The harness is the working seed; the shipping free build hardens it (real
  health bar, GAME OVER, auto-advance, sub roll-off — all already in the harness) and wires the
  email/leaderboard calls.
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
