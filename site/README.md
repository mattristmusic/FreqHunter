# FreqHunter — Marketing Landing Site

The v1 public landing page for FreqHunter, implementing
[`docs/specs/web.md`](../docs/specs/web.md): a single hand-written HTML page with
inline CSS — **no framework, no build step, no JS** — carrying the arcade visual
language from the [design system](../docs/design/design-system.md) and the
[pitch deck](../docs/pitch/freq_hunter_spec.html).

## Contents

| File | What it is |
| --- | --- |
| `index.html` | The landing page: hero + signup CTA, the four-beat loop, the pitch, a placeholder visuals section, repeated CTA, footer. |
| `privacy.html` | Privacy policy (required from day one — mailing-list signups are personal data). Contains marked TODO sections for the list provider and future telemetry/leaderboard. |

## Deploying

It's a static directory — copy it to any static host (GitHub Pages, Cloudflare
Pages, Netlify; pick whichever the domain DNS makes easiest). No build step, no
server-side anything. The only external dependency is Google Fonts.

## Placeholders to resolve before going live

- **Mailing-list form action** — both forms in `index.html` post to
  `https://buttondown.com/api/emails/embed-subscribe/REPLACE-ME`. Pick a hosted
  provider (Buttondown/Mailchimp-class per the spec), replace **both** form
  actions, and fill in the provider TODO in `privacy.html`.
- **Visuals section** — currently a CSS-drawn scope mock (marked with a TODO
  comment). Replace with real scope/HUD screenshots or a short gameplay loop
  video from the workshop build.
- **Contact email** — `hello@example.com` appears in the `index.html` footer and
  in `privacy.html`; replace with the real address.
- **Social links** — none yet; placeholder comments mark the spot in the
  `index.html` footer.

## CTA phase flip (per the web spec)

The CTA is **phased**. This is the **pre-release** phase: the primary action is
the mailing-list signup ("get it on launch"). **At launch, the CTA flips to the
phased PLAY FREE / GET THE PLUGIN set** — under the revised
[web-free / plugin-paid model](../docs/specs/monetization.md#the-model-web-free-plugin-paid-skill-honest)
the site hosts the **free, limited browser build** (the acquisition funnel) and
converts players to the **paid plugin** (full game + DAW insert + modes), with an
email-to-compete prompt for the free leaderboard. So the site's job becomes
**play → email-to-compete → buy the plugin**, not signups alone. Both CTA blocks
in `index.html` are marked with comments for the swap.
