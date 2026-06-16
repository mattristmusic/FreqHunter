# Web Spec — Marketing / Landing Site

The public-facing website for FreqHunter: the pitch, the aesthetic, and the **free
playable game itself** — the page *is* the game.

> Status: **v1 built** — implemented in [`site/`](../../site/) (see
> [`site/README.md`](../../site/README.md)). The landing page embeds the playable free
> browser build (promoted from the June 2026 [UX harness](../playtests/README.md)) as its
> centerpiece. **Minimal layout (June 2026 site feedback):** logo → embedded game (flush, the
> hero) → get the plugin (CTA) → leaderboard email-to-compete; "how it works" + the pitch moved
> to a [manual page](../../site/manual.html). Remaining work is placeholders, not structure:
> mailing-list provider, plugin buy link, contact/social, and the **unbuilt
> [leaderboard backend](server-database.md)** (the leaderboard section is a launch-list signup
> only until it ships).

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
  - **Play free** — launch the browser build (the free tier: the **whole 20-level game** on the
    pink-noise carrier — see [monetization](monetization.md#the-model-in-detail-revised)). The
    headline CTA at and after launch.
  - **Email-to-compete** — a lightweight **email signup unlocks [leaderboard](server-database.md)
    entry** for the free web player (anonymous play stays open; email to rank). This is also the
    launch/marketing list — one consent, one [privacy surface](server-database.md#privacy--legal).
  - **Buy the plugin** — the conversion CTA: the paid VST3/AU/AAX/AUv3/CLAP plugin (DAW insert +
    modes + cosmetics). Sold to players the free browser game has already converted.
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

## Structure (built — minimal layout, June 2026 site feedback)

The home page was trimmed to a **minimal layout** so the game is the hero — front and centre,
immediately. Order, as implemented in [`site/index.html`](../../site/index.html):

- **Hero** — **logo + one-line tagline only** ("Hunt the frequency. Train your ear.") with the
  "insert coin" energy. The old lede paragraph and the **PLAY FREE / GET THE PLUGIN** button row
  were removed: the game is right below, so the explicit *play* button is redundant, and *get
  the plugin* has its own section.
- **The game (the free build)** — the **embedded browser game** itself, flush straight under the
  logo (no section heading/paragraph — logo → game). The free tier is the whole 20-level game on
  the pink-noise carrier; the player is hunting within seconds, no install. The iframe is
  **auto-sized to the build's reported content height** (a `postMessage` handshake — see
  [Tech & hosting](#tech--hosting-built--baseline)) so it sits flush with **no inner scrollbar**.
  The embedded game stays focused on play — it shows **no in-game conversion pop-ups**; the
  conversion CTAs (**email-to-compete** and **Get the plugin**) live in the site's own sections
  below the game, not as in-game nudges. A small link under the game points to the **manual**.
  Progress is **session-only** for now (a page reload restarts the climb); a persisted free-tier
  profile rides with the [leaderboard / account work](server-database.md), post-pitch.
- **Get the plugin (CTA)** — the conversion section, **directly under the game** (June 2026
  reorder: lead with the offer, then the community hook). **Streamlined to a minimal buy box**
  headed **"Plugin — take the hunt to your DAW"**. A **product video** sits
  to the left of the box in a two-column row (a placeholder embed until the real trailer/demo
  exists; `youtube-nocookie` to limit tracking — note it in `privacy.html` before launch). The
  **pricing card** itself holds just the one-time price, the three value pillars (**your own audio**
  as a DAW insert · every **mode** · cosmetics), and a **stacked Buy + Download** button
  pair — nothing else in the box. **There is no time-limited plugin trial** — the **free browser
  build is the trial**, and **Download** grabs the plugin in its **locked** state (full game on pink
  noise, BOOST only; your own audio + extra modes + cosmetics stay locked until purchase). All the
  reference detail (**formats/platforms, locked-vs-unlocked, licence**) lives in
  **collapsible product-detail sections** below (native `<details>`, no JS) — *System
  Requirements*, *Authorization*, *Try Before You Buy* — mirroring a real plugin storefront, each
  grounded in the [app](app.md)/[licensing](licensing.md) specs. ⚠️ Pre-launch the price is a representative placeholder shown in GBP (price **and**
  currency are illustrative — the merchant-of-record storefront localises; pricing is open,
  monetization Q10), the Buy/Download buttons route to the email capture below until a storefront +
  locked installer exist, and there's deliberately **no star-rating/review count** (it would be
  fabricated for an unreleased product). The visible copy is intentionally ship-ready; the wiring
  is the placeholder.
- **Leaderboard** — the single **email-to-compete** capture; doubles as the launch list (one
  consent, one [privacy surface](server-database.md#privacy--legal)). **⚠️ The
  [leaderboard backend](server-database.md) is not built** (post-pitch milestone), so this is a
  launch-list signup only — it submits/stores/ranks no score, and carries a visible "coming
  soon" caveat plus a loud `TODO` block in the markup until the backend ships.
- **Footer** — manual link, contact, privacy policy, social links.

**Off the home page → the manual.** "How it works" (the four-beat HIDE / LISTEN / GUESS / SCORE
loop + the [health/survival](gameplay.md#health--survival-lives) stakes) and "The pitch" (why ear
training as a game; transfer to real mixing) were moved to a separate **user-manual page**
([`site/manual.html`](../../site/manual.html)), linked from under the game and the footer — keeping
the home page minimal.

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
  [UX harness](../playtests/README.md) (health bar, GAME OVER, auto-advance, sub roll-off); the
  browser build runs the **whole 20-level ladder** (no level cap — the June 2026 de-cap), and
  the email/leaderboard `fetch()` calls are wired when the [backend](server-database.md) exists.
  The iframe is **flush-fitted** with a tiny same-codebase `postMessage` handshake: the build
  posts its content height (`{type:'fh:height'}`) and the host sizes the frame to it, so the
  game fits exactly with **no inner scrollbar** (a no-op when `web/` is opened directly).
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
