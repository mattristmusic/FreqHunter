# FreqHunter — Marketing Landing Site

The v1 public landing page for FreqHunter, implementing
[`docs/specs/web.md`](../docs/specs/web.md): a single hand-written HTML page with
inline CSS/JS — **no framework, no build step** — carrying the arcade visual
language from the [design system](../docs/design/design-system.md) and the
[pitch deck](../docs/pitch/freq_hunter_spec.html).

**The page *is* the game.** Under the
[web-free / plugin-paid model](../docs/specs/monetization.md#the-model-web-free-plugin-paid-skill-honest)
the free tier is a browser build of the game, and the site is where it lives — so the
landing page embeds the playable build itself (promoted from the June 2026
[UX playtest harness](../docs/playtests/README.md)) as its centerpiece, wrapped in the
marketing copy. The site's job is **play → email-to-compete → buy the plugin**, not signups
alone.

## Contents

| File | What it is |
| --- | --- |
| `index.html` | The landing page **and the free browser game**: hero with **▶ PLAY FREE / GET THE PLUGIN** CTAs, the embedded playable build (Web Audio + canvas, locked ruleset + health/auto-advance/sub-roll-off), the four-beat loop, the pitch, the **Get the plugin** conversion section, and the single **email-to-compete** capture (launch list + leaderboard). |
| `privacy.html` | Privacy policy (required — the email capture is personal data; the free game itself runs client-side and sends nothing). Contains marked TODO sections for the list provider and future telemetry/leaderboard. |

## The embedded free build

`index.html` carries the playable game inline (the `<script>` at the bottom). It is the
hardened descendant of the [UX harness](../docs/playtests/README.md) and **plays the locked
ruleset** — one-click commit, vague reveal, −5 miss, untimed, CLOSE keeps a streak — plus the
second-pass refinements (health bar + GAME OVER, auto-advance, sub roll-off). `levelQ` /
`levelGain` / `xpToAdvance` and the tier table **mirror the locked curve** in
[`gameplay.md`](../docs/specs/gameplay.md) and [`dsp.md`](../docs/specs/dsp.md) — don't fork
them here; a curve change is a spec change.

The only web-build additions over the harness are the **free-tier level cap**
(`FREE_LEVEL_CAP`) and its conversion nudge to the *Get the plugin* section. The cap number is
**provisional** — [monetization](../docs/specs/monetization.md) locks "free = capped levels"
but leaves the exact cap open (baseline ≈ first half of 20); `FREE_LEVEL_CAP = 10` is that
baseline, tunable in one place.

## Deploying

It's a static directory — copy it to any static host (GitHub Pages, Cloudflare
Pages, Netlify; pick whichever the domain DNS makes easiest). No build step, no
server-side anything. The only external dependency is Google Fonts.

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
