# Business Planning

Operations, go-to-market, and sustainability decisions for FreqHunter v1 and beyond.

This document tracks **non-technical business/operational decisions** that sit alongside
the product and engineering specs: customer relations, branding, distribution, legal, and
post-launch operations. **Monetization/payment flow** is owned by a separate thread
and not covered here.

---

## 1. Branding & Domain Strategy

### Company structure & product naming

**Status:** ❓ OPEN

**Decision needed:**
- Is FreqHunter a standalone brand, or the flagship product under a broader company/label?
- If broader company: what's the name, and how does FreqHunter sit within it?
- Does the product eventually expand to other audio domains (reverb ear-training, compression, etc.)?

**Impact:**
- Domain registration, social handles, email domain, legal entity structure
- Marketing positioning and website home

**Current:** User is "thinking of 'freq hunter' as a product in a wider company"

### Domain & web properties

**Status:** 🔒 **TO DECIDE** (pre-ship blocker)

**Decisions:**
- [ ] Primary domain name (e.g., `freqhunter.audio` or parent company domain + product path)
- [ ] SSL certificate (auto via Let's Encrypt or Certbot)
- [ ] DNS hosting (e.g., Route 53, Cloudflare, Nameserver)
- [ ] Email domain (corporate email if wider company, or product-level alias)
- [ ] Social handles (Instagram, Twitter/X, YouTube, TikTok — reserve even if not active yet)

**Action:** Register domain + buy 2–3 year-horizon of renewals; set up DNS + email forwarding ASAP.

---

## 2. Website Hosting & Infrastructure

### Hosting platform

**Status:** ❓ OPEN

**Candidate approaches:**
1. **Static host (Netlify, Vercel, GitHub Pages)** — Free tier often sufficient; scales to millions with CDN. Best if `site/` + `web/` are fully static (they are).
2. **Traditional VPS (DigitalOcean, Linode, Hetzner)** — More control, pay per month, cold-start latency.
3. **Managed PaaS (Railway, Render, Heroku)** — Middle ground; good for leaderboard API + database.

**Recommendation:** 
- `site/` (marketing) + `web/` (free playable game) → **Netlify/Vercel** (static, global CDN, free tier, instant redeploy).
- `server/` (leaderboard API) → **Railway or Render** (Node/Postgres, built-in database, auto-scaling).

**Decisions:**
- [ ] Hosting platform for site + web
- [ ] Hosting platform for leaderboard API
- [ ] DNS CNAME records to point domain at hosts
- [ ] Uptime monitoring (e.g., Uptime Robot, free tier)
- [ ] Error tracking & logging (e.g., Sentry, free tier)

### Analytics & monitoring

**Status:** 🔒 **v1 minimal, post-launch** (not a ship blocker)

**v1 minimum:**
- [ ] Site analytics (e.g., Plausible, Fathom, or open-source alternative — track sessions, referrers, geographic split)
- [ ] Leaderboard API uptime monitoring (alerts if down)

**Post-launch:**
- [ ] Plugin telemetry (usage patterns, crash reports — see [Telemetry spec](specs/telemetry.md))
- [ ] Funnel tracking (free game → plugin purchase conversion)

---

## 3. Customer Relations & Support

### Support channels

**Status:** ❓ OPEN

**Decisions:**
- Primary support email (e.g., `support@freqhunter.audio` or `help@`)
- Ticketing system (Zendesk, Freshdesk, or simple email archive?)
- Community forum / Discord? (Post-launch, if community emerges)
- FAQ page (start on marketing site; move to wiki if it grows)
- Bug reporting (GitHub Issues? Separate form?)

**Recommendation for v1:**
- [ ] Support email + forwarding to team
- [ ] FAQ page on marketing site (HTML, hand-maintained initially)
- [ ] GitHub Issues for public bug reports (if appropriate for a commercial plugin)

### Community & feedback loops

**Status:** 🔒 **post-launch** (not v1)

**Deferred decisions:**
- Discord server or subreddit (launch after 100 active users)
- Feature request voting / roadmap feedback portal (post-launch)
- User testing & beta program structure
- Content creator program / early access for reviewers

---

## 4. Marketing Plans

### Video & content assets

**Status:** 🔒 **v1 blocker** (marketing site has placeholder YouTube link)

**Decisions:**
- [ ] Main product video (30–60 sec demo) — YouTube, embedded on site
- [ ] Tutorial video (how to use the plugin) — linked in plugin UX
- [ ] Behind-the-scenes / design talk (optional, content marketing)
- [ ] Screenshots & GIFs for social media posts

**Current:** YouTube video is a placeholder.

**Recommendation:**
- [ ] Create main product video (in-house or hire freelancer)
- [ ] Host on YouTube (free, linked from site)
- [ ] Embed on marketing site `site/index.html`
- [ ] Prepare social clips (Instagram Reels, TikTok cuts from main video)

### Social media & press

**Status:** ❓ OPEN

**Decisions:**
- Social media launch (Twitter, Instagram, TikTok, LinkedIn — which channels?)
- Press kit & outreach (audio plugin journalists, YouTube reviewers, podcasts)
- Influencer/reviewer early access strategy
- Launch press release (optional, sent to music tech press)
- Blog / content roadmap (post-launch)

**Recommendation for v1:**
- [ ] Twitter/X, Instagram, YouTube accounts (active at launch)
- [ ] Press kit (one-pager: concept, screens, specs, review copy link)
- [ ] Reviewer list (compile 20–30 audio plugin YouTubers, send early copy 1 week before launch)
- [ ] Launch day social plan (stagger posts across platforms)

### Content marketing (post-launch)

**Status:** 🔒 **post-launch**

- Blog posts (EQ ear-training tips, plugin updates, playtest stories)
- Podcast appearances
- Audio education community partnerships

---

## 5. Legal Protection & Compliance

### Terms of Service & Privacy Policy

**Status:** 🔒 **v1 blocker** (required to sell plugin and handle user auth)

**Decisions:**
- [ ] Terms of Service (plugin license, acceptable use, liability)
- [ ] Privacy Policy (data collection, storage, leaderboard account handling)
- [ ] Cookie consent banner (if using analytics cookies)
- [ ] Refund policy (if selling direct, or reliance on store policy)

**Recommendation:**
- Use legal template service (Termly, iubenda, or similar) to generate ToS + Privacy based on:
  - Plugin sold via [licensed, not trial](specs/licensing.md)
  - Leaderboard requires email auth (magic-link sign-in)
  - Analytics collected (telemetry spec)
  - No user audio recording/storage (confirm with DSP team)
- Have lawyer review before launch (or at least during beta)

### Intellectual property

**Status:** ❓ OPEN

**Decisions:**
- [ ] Copyright registration (U.S. Copyright Office, optional but recommended for commercial software)
- [ ] Trademark registration for "FreqHunter" (USPTO, optional; use ™ on marketing materials immediately)
- [ ] End-user license agreement (EULA) — often bundled with plugin installer
- [ ] Source code licensing (GPL, MIT, proprietary? if open-sourcing components)

**Recommendation:**
- [ ] Use ™ on FreqHunter name on all marketing (costs nothing)
- [ ] File copyright registration (low cost, good for disputes)
- [ ] Trademark search before domain registration (ensure no conflicts)

### GDPR & international compliance

**Status:** ❓ OPEN (if leaderboard handles EU users)

**Decisions:**
- [ ] GDPR compliance (if leaderboard collects EU user emails)
  - Data processing agreement (DPA) if using third-party hosting
  - Right to deletion policy (how to purge leaderboard accounts)
  - Consent collection on sign-up
- [ ] Accessibility compliance (WCAG 2.1 AA for web/plugin UI) — see section 10 below

**Recommendation:**
- If leaderboard launches with EU users: consult GDPR guide or legal counsel
- For v1: plain-language privacy policy + email-based account deletion mechanism

### Plugin & platform compliance

**Status:** ❓ OPEN (per platform)

**Decisions per format:**
- **VST3** — Steinberg compliance checklist (free, online)
- **AU** — Apple Audio Unit validation
- **AAX** — iZotope/Avid plugin validation + signing (AAX requires Avid approval)
- **Standalone** — No special compliance

**Action:** Run all formats through validators before release; see [Testing spec](specs/testing.md).

---

## 6. Distribution

### Plugin marketplaces

**Status:** ❓ OPEN

**Candidate platforms:**
1. **Direct distribution** — Own storefront (current plan; handles payment + license key delivery)
2. **Plugin Alliance** — Curated marketplace (high bar; can coexist with direct)
3. **Splice** — Gear rental + sales; reaches music creators
4. **AudioDeluxe, Pluginboutique, Gumroad** — Middle-ground aggregators
5. **Bedroom Producers Blog, KVR** — Free plugin listings (low-friction)

**Recommendation for v1:**
- [ ] Direct sale via domain (Stripe/Paddle checkout)
- [ ] KVR Audio listing (free, high visibility in plugin community)
- [ ] Gumroad link (backup, easy distribution)
- Defer Plugin Alliance (requires 6-month track record, usually)

### App store / platform-specific stores

**Status:** 🔒 **Deferred** (plugin formats are VST/AU/AAX, not app stores)

---

## 7. Launch Readiness

### Pre-launch checklist

**Status:** 🔒 **v1 blocker**

- [ ] Plugin builds cleanly in all formats (VST3, AU, AAX, Standalone)
- [ ] All tests pass (C++, Web, Server; see [Testing spec](specs/testing.md))
- [ ] License verification works end-to-end (key generation, activation, persistence)
- [ ] Domain registered & DNS configured
- [ ] Marketing site live (domain pointing to Netlify/Vercel)
- [ ] Free playable game live on domain (embedded `web/` iframe)
- [ ] ToS + Privacy Policy live on site
- [ ] Support email set up & monitored
- [ ] Product video uploaded & embedded on site
- [ ] Plugin installers ready (signed, notarized if macOS; signed if Windows)
- [ ] First batch of review copies prepared (email + download link)

### Beta/early access

**Status:** ❓ OPEN

**Decision:** Closed beta (20–50 users) or private alpha (5–10 team)?
- **Closed beta:** longer feedback loop, public anticipation, Discord coordination
- **Private alpha:** faster iteration, smaller feedback set, lower noise

**Recommendation:**
- [ ] 2-week closed beta with 20–30 power users (audio engineers, educators, musicians)
- [ ] Feedback form (typeform or simple Google Form)
- [ ] Hotfix cycle (48h response for blockers)

### Launch day

**Status:** ❓ OPEN

**Decisions:**
- [ ] Launch date & time (e.g., Tuesday 9 AM US time)
- [ ] Embargo strategy (review copies sent 1 week prior, embargo lifts launch day)
- [ ] Launch day comms (social posts scheduled, email to interested parties)
- [ ] Monitoring (error tracking, API uptime, support queue)

---

## 8. Post-Launch Operations

### Update cadence & support SLA

**Status:** ❓ OPEN

**Decisions:**
- [ ] Bug-fix SLA (e.g., critical bug fix within 48h, minor within 2 weeks)
- [ ] Feature release cadence (monthly, quarterly, ad-hoc?)
- [ ] Patch versioning & changelog policy

**Recommendation:**
- v1.0.0 launch → v1.0.1 hotfix cycle (1–2 weeks post-launch if needed) → v1.1.0 minor release (8 weeks, with player feedback from telemetry)

### Communication & changelog

**Status:** 🔒 **post-launch** (not v1)

- [ ] Changelog format (GitHub Releases, website page)
- [ ] Update notifications (in-plugin banner, email to registered users)
- [ ] Roadmap communication (annual/quarterly review posts)

### Metrics & retention

**Status:** 🔒 **post-launch** (see [Telemetry spec](specs/telemetry.md))

- [ ] Monthly active users (MAU)
- [ ] Player drop-off curve (which level do players churn?)
- [ ] Leaderboard engagement (daily submission rate, returning players)
- [ ] Revenue & refund metrics
- [ ] Support ticket volume & category analysis

---

## 9. Analytics & Telemetry (Plugin)

### Player behavior telemetry

**Status:** 🔒 **post-launch** (not v1; see [Telemetry spec](specs/telemetry.md))

**Post-launch decisions:**
- [ ] Telemetry collection (guess error distribution, tier breakdown, time-to-commit, drop-off by level)
- [ ] Server-side storage (Postgres in leaderboard API, or separate analytics DB?)
- [ ] Privacy (opt-out mechanism? anonymized user IDs?)
- [ ] Analysis & reports (weekly dashboard for tuning the curve)

---

## 10. Accessibility & Inclusivity

### Web/UI accessibility (WCAG 2.1)

**Status:** ❓ OPEN (plugin + site)

**Decisions for v1:**
- [ ] Keyboard-only operation (plugin & game controls)
- [ ] Screen reader support (semantic HTML, ARIA labels for game HUD)
- [ ] Color contrast (text/HUD meet WCAG AA 4.5:1)
- [ ] Dyslexia-friendly fonts (option to disable arcade pixel font?)
- [ ] Audio accessibility (visual feedback for all audio cues; captions/transcripts for video)

**Recommendation:**
- v1: **Level AA compliance** (aim for, test before ship)
- Post-launch: audit with accessibility consultant

### DSP accessibility

**Status:** ❓ OPEN

**Decisions:**
- [ ] Is the game playable in mono (if player has hearing loss in one ear)?
- [ ] Hearing-aid compatibility (loudness, no subsonic content below hearing range?)
- [ ] Tutorial accessibility (visual and text-based intro flow)

---

## 11. Localization & i18n

### Language support

**Status:** ❓ OPEN

**Decisions:**
- v1 launch: **English only**?
- Post-launch localization: which languages? (Spanish, German, Japanese, Mandarin — music/gaming markets)

**Recommendation:**
- v1: English only
- Post-launch (if demand): Spanish (Latin America + Spain), German (EU plugin market)
- Use i18n library (e.g., i18next in web UI, JUCE's translation framework) so future localization doesn't require rewrite

---

## Decisions matrix: ship blockers vs. deferred

| Topic | v1 Ship? | Post-launch? | Deferred |
| --- | --- | --- | --- |
| Domain & DNS | 🔒 YES | — | — |
| Marketing site live | 🔒 YES | — | — |
| ToS + Privacy | 🔒 YES | — | — |
| Support email | 🔒 YES | — | — |
| Product video | 🔒 YES | — | — |
| Plugin builds & tests | 🔒 YES | — | — |
| Social media accounts | 🔒 YES | Active posting | — |
| Analytics (basic) | 🔒 YES | Advanced dashboards | — |
| Reviewer outreach | 🔒 YES | Ongoing | — |
| WCAG AA compliance | ❓ YES (target) | Audit + fixes | — |
| Cloud hosting | 🔒 YES | — | — |
| License verification | 🔒 YES | — | — |
| Discord / forums | — | ✅ If community | Future |
| Plugin Alliance listing | — | ✅ If 6mo track record | Future |
| Localization | — | ✅ Spanish/German | Future |
| Telemetry & curve tuning | — | ✅ Post-launch | Future |
| Content marketing | — | ✅ Blog/podcasts | Future |

---

## Next steps

1. **Immediately (this week):**
   - [ ] Decide company/domain branding
   - [ ] Register domain + set up DNS
   - [ ] Create support email + forwarding

2. **Before ship (~1 week):**
   - [ ] Generate ToS + Privacy Policy
   - [ ] Finalize product video
   - [ ] Set up hosting (Netlify for site, Railway for API)
   - [ ] Reserve social handles

3. **During beta (~2 weeks):**
   - [ ] Send review copies to 20+ reviewers
   - [ ] Monitor support queue
   - [ ] Test WCAG AA on all UIs

4. **Launch day:**
   - [ ] Deploy to all distribution channels
   - [ ] Social media blitz
   - [ ] Monitor uptime + support

5. **Post-launch (week 1–4):**
   - [ ] Hotfix critical bugs
   - [ ] Analyze early telemetry
   - [ ] Engage with early reviews + reviewers
   - [ ] Plan v1.1.0 minor release (feedback-driven)

---

## See also

- [Monetization spec](specs/monetization.md) — Business model, web-free/plugin-paid, cosmetics.
- [Licensing spec](specs/licensing.md) — License key generation, activation, entitlement.
- [Telemetry spec](specs/telemetry.md) — Player behavior measurement for curve tuning.
- [Testing spec](specs/testing.md) — Plugin validation & compliance.
