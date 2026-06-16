/*
    Magic-link tokens — opaque, single-use, DB-backed.

    Unlike the stateless bearer tokens (tokens.ts), a magic link must be
    one-use and revocable, so the token is a random secret whose SHA-256 hash is
    stored (server/migrations/002). The raw token travels only in the email
    link; the server compares hashes. (docs/specs/server-database.md -> Identity:
    "lightweight registration ... email + magic-link".)
*/

import { createHash, randomBytes } from 'node:crypto';

/** ~30 min: long enough to find the email, short enough to limit exposure. */
export const MAGIC_LINK_TTL_MS = 30 * 60 * 1000;

/** Generate a fresh URL-safe token and its storage hash. */
export function newMagicToken(): { token: string; tokenHash: string } {
  const token = randomBytes(32).toString('base64url');
  return { token, tokenHash: hashMagicToken(token) };
}

/** SHA-256 hex — the only form of the token the server ever stores. */
export function hashMagicToken(token: string): string {
  return createHash('sha256').update(token).digest('hex');
}
