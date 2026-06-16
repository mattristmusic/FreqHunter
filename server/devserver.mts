// Throwaway: memory-backed API for local front-end E2E (no Postgres).
import { appendFileSync, writeFileSync } from 'node:fs';
import { createApp } from './src/app.js';
import { MemoryRepository } from './src/repo/memory.js';

writeFileSync('/tmp/fh_magic.txt', '');
const app = createApp(new MemoryRepository(), {
  serverSecret: 'dev-secret-32-chars-long-enough!!',
  mailer: {
    async sendMagicLink(email, link) {
      appendFileSync('/tmp/fh_magic.txt', email + ' ' + link + '\n');
      console.log('[magic]', email, link);
    },
  },
  magicLinkBaseUrl: 'http://localhost:8099/web/index.html',
  corsOrigin: '*',
});
app.listen(8090, () => console.log('dev server on 8090'));
