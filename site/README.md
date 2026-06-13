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
| `index.html` | The landing page: hero with **▶ PLAY FREE / GET THE PLUGIN** CTAs, the **embedded `web/` build** (an `<iframe>` to `../web/`), the four-beat loop, the pitch, the **Get the plugin** conversion section, and the single **email-to-compete** capture (launch list + leaderboard). Fully static — no inline game any more. |
| `privacy.html` | Privacy policy (required — the email capture is personal data; the free game itself runs client-side and sends nothing). Contains marked TODO sections for the list provider and future telemetry/leaderboard. |

## The embedded free build

`index.html` **embeds the shared [`web/`](../web/) front-end** (`<iframe src="../web/">`) —
the same HTML/Canvas/JS the plugin's WebView runs. There is no separate game copy here; a
curve or rule change happens once, in `web/` (whose `src/logic` is parity-pinned to the
C++/server fixtures — see [`web/README.md`](../web/README.md)).

The **free-tier level cap** lives in [`web/src/main.mjs`](../web/src/main.mjs)
(`FREE_LEVEL_CAP`): the browser build (no plugin host detected) caps the ladder and shows a
conversion nudge; the paid plugin runs uncapped. The cap number is **provisional** —
[monetization](../docs/specs/monetization.md) locks "free = capped levels" but leaves the
exact cap open (baseline ≈ first half of 20); `FREE_LEVEL_CAP = 10` is that baseline,
tunable in one place.

## Deploying

It's static — but the landing page now **embeds `web/`**, so deploy **both `site/` and
`web/`** with the same relative layout (the iframe points at `../web/`). Copy the repo's
`site/` and `web/` directories to any static host (GitHub Pages / Cloudflare Pages /
Netlify) so that `/web/` sits beside the landing page. No build step, no server-side
anything. The only external dependency is Google Fonts.

## Placeholders to resolve before going live

- **Mailing-list form action** — the email form in `index.html` (the `#compete`
  section) posts to `https://buttondown.com/api/emails/embed-subscribe/REPLACE-ME`.
  Pick a hosted provider (Buttondown/Mailchimp-class per the spec), replace the form
  action, and fill in the provider TODO in `privacy.html`.
- **Plugin buy link** — the *Get the plugin* CTA currently routes to the email capture
  ("notify me at launch") because the plugin isn't purchasable yet. At launch, point it
  at the real store/checkout, and set the price (the `Price: TBD` line).
- **Contact email** — `hello@example.com` appears in the `index.html` footer and in
  `privacy.html`; replace with the real address.
- **Social links** — none yet; placeholder comments mark the spot in the `index.html`
  footer.
- **Free-tier cap** — confirm `FREE_LEVEL_CAP` once monetization settles the exact cap.

## CTA phasing

The landing page is on the **launch layout** (per the web spec): the primary action is
**▶ PLAY FREE** (the game is right there on the page) with a secondary **GET THE PLUGIN**,
and a single email capture that serves both the launch list and the (future) email-gated
leaderboard. The pre-release "mailing-list signup only" phase has been retired now that the
free build is embedded.
