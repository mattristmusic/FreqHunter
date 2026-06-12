/*
    Daily seed + UTC day window utilities
    (docs/specs/server-database.md -> "Daily seed — the natural first online
    feature").

    seed = first 8 bytes (big-endian) of HMAC-SHA256(serverSecret,
    "daily:" + YYYY-MM-DD), as a uint64. Server-owned secret, so clients can't
    precompute future days. Rollover: 00:00 UTC — one global day.
*/

import { createHmac } from 'node:crypto';
import { seedToHex } from './game/rngV1.js';

/** The UTC calendar day ("YYYY-MM-DD") containing `at`. */
export function utcDay(at: Date): string {
  return at.toISOString().slice(0, 10);
}

const DAY_RE = /^\d{4}-\d{2}-\d{2}$/;

export function isValidDay(day: string): boolean {
  return DAY_RE.test(day) && !Number.isNaN(Date.parse(day + 'T00:00:00Z'));
}

/** Start of the given UTC day. */
export function dayStartUtc(day: string): Date {
  return new Date(day + 'T00:00:00.000Z');
}

/** The next 00:00 UTC after `at` — when the daily board resets. */
export function resetsAtUtc(at: Date): Date {
  const next = new Date(at);
  next.setUTCHours(0, 0, 0, 0);
  next.setUTCDate(next.getUTCDate() + 1);
  return next;
}

/** Daily seed as a 64-bit BigInt. */
export function dailySeed(serverSecret: string, day: string): bigint {
  const mac = createHmac('sha256', serverSecret).update(`daily:${day}`).digest();
  return mac.readBigUInt64BE(0); // first 8 bytes, big-endian
}

/** Daily seed as the 16-char lowercase hex string the API serves. */
export function dailySeedHex(serverSecret: string, day: string): string {
  return seedToHex(dailySeed(serverSecret, day));
}
