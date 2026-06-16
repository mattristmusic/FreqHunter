# FreqHunter — Marketing Landing Site

The v1 public landing page for FreqHunter, implementing
[`docs/specs/web.md`](../docs/specs/web.md): a single hand-written HTML page with
inline CSS/JS — **no framework, no build step** — carrying the arcade visual
language from the [design system](../docs/design/design-system.md) and the
[pitch deck](../docs/pitch/freq_hunter_spec.html).

**The page hosts the game.** Under the
[web-free / plugin-paid model](../docs/specs/monetization.md#the-model-web-free-plugin-paid-skill-honest)
the free tier is a browser build of the game, and the site is where it lives — so the
landing page **embeds the playable build** as its centerpiece, wrapped in the marketing
copy. The build is the **shared [`web/`](../web/) front-end** (the same UI codebase the
plugin runs), embedded via `<iframe>` so there is **one game, not a copy that drifts** —
`web/` is canonical and this page is the wrapper. The site's job is **play →
email-to-compete → buy the plugin**, not signups alone.

## Contents

| File | What it is |
| --- | --- |
| `index.html` | The landing page — **minimal layout (June 2026 site feedback):** a stripped-back hero (logo + tagline only), then the **embedded `web/` build** flush right below (an `<iframe>` to `../web/`, auto-sized to its content height so there's **no inner scrollbar**), then the **Get the plugin** conversion section (CTA — a ship-ready pricing card), then the **Leaderboard** email-to-compete capture (⚠️ backend not built — launch-list only). The old hero lede + PLAY FREE/GET THE PLUGIN buttons and the "How it works"/"The pitch" sections were removed from here — the latter two moved to `manual.html`. Fully static. |
| `manual.html` | The **user manual / how-to-play** page (relocated off the home page): the four-beat **HIDE / LISTEN / GUESS / SCORE** loop, octave-distance scoring + the streak/health rules, and **The Pitch** (why ear-training as a game). Links back to the game. Same inline-CSS arcade styling, no build step. |
| `privacy.html` | Privacy policy (required — the email capture is personal data; the free game itself runs client-side and sends nothing). Contains marked TODO sections for the list provider and future telemetry/leaderboard. |

## The embedded free build

`index.html` **embeds the shared [`web/`](../web/) front-end** (`<iframe src="../web/">`) —
the same HTML/Canvas/JS the plugin's WebView runs. There is no separate game copy here; a
curve or rule change happens once, in `web/` (whose `src/logic` is parity-pinned to the
C++/server fixtures — see [`web/README.md`](../web/README.md)).

**Flush, no inner scrollbar.** The embedded build reports its content height to the host page
(a tiny `postMessage` handshake: `web/index.html` posts `{type:'fh:height'}`, `index.html`
sizes the `#gameFrame` iframe to it), so the game fits its frame exactly instead of scrolling
inside a fixed-aspect box. The handshake is a no-op when `web/index.html` is opened directly.

**No free-tier level cap (June 2026 de-cap).** The browser build is the **complete 20-level
game** — [monetization](../docs/specs/monetization.md) dropped the "free = capped levels"
funnel; the free/paid line is now purely **capability + content + identity** (your own audio in
the DAW, extra modes, cosmetics — all in the paid plugin), never level count. Clearing all 20
levels flashes the *Get the plugin* conversion nudge.

## Deploying

It's static — but the landing page now **embeds `web/`**, so deploy **both `site/` and
`web/`** with the same relative layout (the iframe points at `../web/`). Copy the repo's
`site/` and `web/` directories to any static host (GitHub Pages / Cloudflare Pages /
Netlify) so that `/web/` sits beside the landing page. No build step, no server-side
anything. The only external dependency is Google Fonts.

## Placeholders to resolve before going live

- **⚠️ Leaderboard backend — NOT BUILT.** The `#compete` "Leaderboard" section is wired to
  *nothing*: there is no ranking service yet ([`docs/specs/server-database.md`](../docs/specs/server-database.md)
  is a post-pitch milestone, unimplemented). The section currently only collects emails (the
  launch list) — it does **not** submit, store, rank, or display any score, and shows a visible
  "coming soon" caveat saying so. When the backend ships: stand up the service, wire run
  submission from the embedded `web/` build (`fetch()` to the API), and replace the caveat with
  a real read-only board view. See the loud `TODO` block on that section in `index.html`.
- **Mailing-list form action** — the email form in `index.html` (the `#compete`
  section) posts to `https://buttondown.com/api/emails/embed-subscribe/REPLACE-ME`.
  Pick a hosted provider (Buttondown/Mailchimp-class per the spec), replace the form
  action, and fill in the provider TODO in `privacy.html`.
- **Plugin buy link + price** — the *Plugin — take the hunt to your DAW* CTA is a **minimal buy box**
  (one-time price, three value pillars, and a **Buy** + a free **Download** button — formats and
  licence detail live in the accordions, not the card) with **collapsible product-detail sections**
  below it (native `<details>`: *System Requirements*, *Authorization*, *Try Before You Buy*) —
  modelled on real plugin storefronts (Kazrog, oeksound). There is **no time-limited plugin trial**
  — the **free browser build is the trial**, and **Download** grabs the plugin in its **locked**
  state (full game on pink noise, BOOST only; your own audio + extra modes + cosmetics stay locked
  until purchase). But the plugin isn't purchasable yet: the **price (`£35`) is a representative
  placeholder** shown in GBP (price + currency are illustrative — the storefront localises; pricing
  is open — [monetization Q10](../docs/specs/monetization.md#open-business-model-questions)), and
  **both buttons route to the email capture** (`#compete`) until a storefront + locked installer
  exist. There's deliberately **no fabricated star-rating** (a commented hook marks where a real one
  goes post-launch). At launch, point Buy at the real store/checkout and Download at the locked
  installer ([licensing](../docs/specs/licensing.md)), and set the real price.
- **Contact email** — `hello@example.com` appears in the `index.html` footer and in
  `privacy.html`; replace with the real address.
- **Social links** — none yet; placeholder comments mark the spot in the `index.html`
  footer.

## CTA phasing

The landing page is on the **launch layout** (per the web spec), trimmed to a **minimal layout
(June 2026 site feedback):** the **game itself is the hero** — it sits flush right under the
logo, so the explicit **▶ PLAY FREE** button is gone (you're already looking at it). The order
is **logo → game → get the plugin (CTA) → leaderboard (email-to-compete)** (June 2026 reorder:
lead with the conversion offer, then the community hook); the single email capture serves both the
launch list and the (future, unbuilt) email-gated leaderboard. The pre-release "mailing-list signup
only" phase was retired when the free build was embedded.
