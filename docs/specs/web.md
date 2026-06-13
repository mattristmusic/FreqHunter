# Web Spec — Marketing / Landing Site

The public-facing website for FreqHunter: the pitch, the aesthetic, and the **free
playable game itself** — the page *is* the game.

> Status: **v1 built** — implemented in [`site/`](../../site/) (see
> [`site/README.md`](../../site/README.md)). The landing page embeds the playable free
> browser build (promoted from the June 2026 [UX harness](../playtests/README.md)) as its
> centerpiece and runs the **launch-layout CTAs** (PLAY FREE / GET THE PLUGIN + one
> email-to-compete capture). Remaining work is placeholders, not structure: mailing-list
> provider, plugin buy link, contact/social, and confirming the free-tier level cap.

## Goals

- Communicate the concept in seconds: *gamified EQ ear-training, arcade-styled.*
- Carry the **arcade coin-op aesthetic** to the web (it's a core part of the product
  identity — see [design system](../design/design-system.md)).
- **Host the free, playable game (🔄 — second playtest, June 2026).** Under the
  [revised model](monetization.md#the-model-web-free-plugin-paid-skill-honest) the **free tier
  *is* a browser build of the game**, and the site is where it lives — "try it right here, in
  your browser." The site's job grows from pitch + signup to **pitch → play free → email-to-compete
  → buy the plugin.** (The June 2026 [UX harness](../playtests/README.md) proved the whole loop
  runs as one self-contained Web-Audio page; the shipping free build — now embedded in
  [`site/index.html`](../../site/index.html) — is its hardened descendant.)
- Drive the primary actions — **defined, phased:**
  - **Play free** — launch the browser build (the limited free tier: pink-noise carrier, capped
    levels — see [monetization](monetization.md#the-model-in-detail-revised)). The headline CTA at
    and after launch.
  - **Email-to-compete** — a lightweight **email signup unlocks [leaderboard](server-database.md)
    entry** for the free web player (anonymous play stays open; email to rank). This is also the
    launch/marketing list — one consent, one [privacy surface](server-database.md#privacy--legal).
  - **Buy the plugin** — the conversion CTA: the paid VST3/AU/AUv3/CLAP plugin (full game + DAW
    insert + modes). Sold to players the free browser game has already converted.
  - The earlier **pre-release** phase (mailing-list signup alone, "get it on launch") has been
    retired now that the free build is embedded — the page ships on the launch layout above.
    The plugin's **buy** button stays a pre-launch placeholder (routes to the email capture)
    until there's a store link.

## Lineage

The landing page draws its hero + concept from the self-contained
[`docs/pitch/freq_hunter_spec.html`](../pitch/freq_hunter_spec.html) deck (the same arcade
visual language — CRT scanlines, phosphor glow, pixel type — in inline CSS), and its
playable centerpiece from the June 2026 [UX harness](../playtests/README.md). Both were
folded into the one hand-written [`site/index.html`](../../site/index.html).

## Structure (built — single page)

One page, in order (as implemented in [`site/index.html`](../../site/index.html)):

- **Hero** — title, one-line pitch ("Hunt the frequency. Train your ear."), "insert coin"
  energy, primary CTA **▶ PLAY FREE** (anchors to the in-page build) + secondary
  **GET THE PLUGIN**.
- **Play (the free build)** — the **embedded browser game** itself (the limited free tier:
  pink-noise carrier, capped levels). The site's centerpiece — the player is hunting
  frequencies within seconds, no install. In-game nudges point at conversion: hitting the
  free level cap flashes *Get the plugin*; a GAME OVER offers *put it on the board*
  ([leaderboard](server-database.md)).
- **How it works** — the four-beat loop (HIDE / LISTEN / GUESS / SCORE) + the
  [health/survival](gameplay.md#health--survival-lives) stakes.
- **The pitch** — why ear training as a game; the transfer to real mixing.
- **Get the plugin** — the conversion section: what the **paid plugin** adds over the free
  browser build (**your own audio in your DAW**, the full level ladder, the **CUT** and other
  [modes](gameplay.md#game-modes-the-filter-type-ladder)), price, buy button (pre-launch the
  button routes to the email capture).
- **Enter the leaderboard** — the single **email-to-compete** capture; doubles as the launch
  list (one consent, one [privacy surface](server-database.md#privacy--legal)).
- **Footer** — contact, privacy policy, social links.

The live embedded game *is* the product visual, so the earlier placeholder "Visuals"
section (a CSS scope mock) is retired; marketing screenshots/a loop video can still be added
later if wanted.

## Tech & hosting (built — baseline)

- **Static site, no framework.** The landing page is one hand-written HTML file with inline
  CSS + JS — same pattern as the [pitch deck](../pitch/freq_hunter_spec.html). No build step
  until the site earns one.
- **The free game build is the shared [`web/`](../../web/) front-end** (Web Audio for the
  pink-noise + filter, canvas for the scope) — **the same UI codebase the plugin runs**, just
  with the Web Audio transport instead of the JUCE DSP bridge. The landing page **embeds it
  via `<iframe src="../web/">`** rather than carrying its own copy, so there's one game, not a
  fork that drifts (`web/` is canonical). It hardened the June 2026
  [UX harness](../playtests/README.md) (health bar, GAME OVER, auto-advance, sub roll-off)
  plus the free-tier level cap (`web/src/main.mjs` `FREE_LEVEL_CAP`, applied in the browser;
  the plugin runs uncapped); the email/leaderboard `fetch()` calls are wired when the
  [backend](server-database.md) exists.
- **Hosting:** any static host (GitHub Pages / Cloudflare Pages / Netlify) — deploy **`site/`
  and `web/` together** with their relative layout intact (the iframe points at `../web/`),
  so `/web/` sits beside the landing page.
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
