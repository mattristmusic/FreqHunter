/*
    Stateless HMAC-signed bearer tokens — node:crypto, no JWT library
    (docs/specs/server-database.md -> Auth: "sessions via short-lived tokens").

    Format: base64url(payload JSON) + "." + base64url(HMAC-SHA256(secret, payload)).
    Payload: { sub: accountId, typ: "access" | "refresh", iat, exp } (epoch seconds).
    Access tokens live ~1 h; refresh tokens ~30 d.
*/

import { createHmac, timingSafeEqual } from 'node:crypto';

export type TokenType = 'access' | 'refresh';

export const ACCESS_TTL_SECONDS = 60 * 60; // ~1 hour
export const REFRESH_TTL_SECONDS = 30 * 24 * 60 * 60; // ~30 days

interface TokenPayload {
  sub: string;
  typ: TokenType;
  iat: number;
  exp: number;
}

function sign(secret: string, payloadB64: string): string {
  return createHmac('sha256', secret).update(payloadB64).digest('base64url');
}

export function issueToken(
  secret: string,
  accountId: string,
  typ: TokenType,
  now: Date,
  ttlSeconds: number = typ === 'access' ? ACCESS_TTL_SECONDS : REFRESH_TTL_SECONDS
): string {
  const iat = Math.floor(now.getTime() / 1000);
  const payload: TokenPayload = { sub: accountId, typ, iat, exp: iat + ttlSeconds };
  const payloadB64 = Buffer.from(JSON.stringify(payload)).toString('base64url');
  return `${payloadB64}.${sign(secret, payloadB64)}`;
}

/** Returns the account id, or null if invalid / wrong type / expired. */
export function verifyToken(
  secret: string,
  token: string,
  expectedType: TokenType,
  now: Date
): string | null {
  const dot = token.indexOf('.');
  if (dot < 0) return null;
  const payloadB64 = token.slice(0, dot);
  const sigB64 = token.slice(dot + 1);

  const expectedSig = Buffer.from(sign(secret, payloadB64), 'base64url');
  let actualSig: Buffer;
  try {
    actualSig = Buffer.from(sigB64, 'base64url');
  } catch {
    return null;
  }
  if (actualSig.length !== expectedSig.length || !timingSafeEqual(actualSig, expectedSig)) {
    return null;
  }

  let payload: TokenPayload;
  try {
    payload = JSON.parse(Buffer.from(payloadB64, 'base64url').toString('utf8'));
  } catch {
    return null;
  }
  if (payload.typ !== expectedType) return null;
  if (typeof payload.sub !== 'string' || payload.sub.length === 0) return null;
  if (typeof payload.exp !== 'number' || now.getTime() / 1000 >= payload.exp) return null;

  return payload.sub;
}

//==============================================================================
// Generic signed payloads — for self-contained tokens that carry more than an
// account id (the survival run-start token: seed + startProfile + jti + exp).
// Same envelope as the bearer tokens (base64url(json).base64url(hmac)), but the
// caller owns the payload shape and any expiry/single-use checks.

/** Sign an arbitrary JSON-serialisable payload. */
export function signPayload(secret: string, payload: unknown): string {
  const payloadB64 = Buffer.from(JSON.stringify(payload)).toString('base64url');
  return `${payloadB64}.${sign(secret, payloadB64)}`;
}

/**
 * Verify the signature and return the parsed payload, or null if the signature
 * is invalid or the token is malformed. Expiry / single-use are the caller's
 * responsibility (the payload shape is caller-defined).
 */
export function verifyPayload<T = unknown>(secret: string, token: string): T | null {
  const dot = token.indexOf('.');
  if (dot < 0) return null;
  const payloadB64 = token.slice(0, dot);
  const sigB64 = token.slice(dot + 1);

  const expectedSig = Buffer.from(sign(secret, payloadB64), 'base64url');
  let actualSig: Buffer;
  try {
    actualSig = Buffer.from(sigB64, 'base64url');
  } catch {
    return null;
  }
  if (actualSig.length !== expectedSig.length || !timingSafeEqual(actualSig, expectedSig)) {
    return null;
  }
  try {
    return JSON.parse(Buffer.from(payloadB64, 'base64url').toString('utf8')) as T;
  } catch {
    return null;
  }
}
