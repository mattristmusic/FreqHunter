/*
  Assembles the static output served by Vercel from this monorepo.

  Layout produced in public/:
    /                 -> site/  (marketing site: index.html, manual.html, privacy.html)
    /web/             -> web/   (the shared browser game + leaderboard client,
                                 embedded by the marketing site via <iframe>)

  The leaderboard API (server/) is NOT copied here — it runs as the serverless
  function in api/, reached at /v1/* (see vercel.json rewrites).
*/

import { cp, mkdir, rm, readdir } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const out = join(root, 'public');

async function main() {
  // Start from a clean output directory so removed source files don't linger.
  await rm(out, { recursive: true, force: true });
  await mkdir(out, { recursive: true });

  // Marketing site at the root of the deployment.
  await cp(join(root, 'site'), out, { recursive: true });

  // Shared browser build under /web (the iframes in site/index.html point here).
  await cp(join(root, 'web'), join(out, 'web'), {
    recursive: true,
    filter: (src) => !src.endsWith('.DS_Store'),
  });

  const entries = await readdir(out);
  console.log(`[build] public/ assembled with: ${entries.join(', ')}`);
}

main().catch((err) => {
  console.error('[build] failed:', err);
  process.exit(1);
});
