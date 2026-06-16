-- FreqHunter leaderboard backend — migration 002
-- Game Over -> Leaderboard -> Purchase flow: passwordless magic-link auth,
-- verified/display progression, and the single-use run-start token ledger.
-- (docs/specs/server-database.md -> "survival-v1 ranked run" + "Identity")
--
-- Apply with: psql "$DATABASE_URL" -f migrations/002_accounts_magic_progress.sql
-- Additive only — 001 rows keep working (password accounts unchanged).

BEGIN;

-- Magic-link is now a first-class auth path, so an account need not carry a
-- password. Existing password rows are untouched; new passwordless accounts
-- store NULL here and authenticate only via magic link.
ALTER TABLE accounts ALTER COLUMN password_hash DROP NOT NULL;

-- Passwordless login: a short-lived, single-use email link. We store the
-- HASH of the random token (never the token itself); used_at burns it.
-- username/email are the claim the link will create-or-bind on verify.
CREATE TABLE magic_links (
    token_hash  TEXT        PRIMARY KEY,        -- sha256(token), hex
    email       TEXT        NOT NULL,
    username    TEXT        NOT NULL,           -- desired handle for a new account
    return_to   TEXT,                           -- optional post-verify redirect
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now(),
    expires_at  TIMESTAMPTZ NOT NULL,
    used_at     TIMESTAMPTZ                      -- NULL = unconsumed
);
CREATE INDEX magic_links_email ON magic_links (LOWER(email));

-- Two progression snapshots per account:
--   verified_* — advances ONLY from server-recomputed accepted runs; this is
--                what gates a ranked run's start level (anti-cheat trust anchor).
--   display_*  — local-first continuity (absorbs imported web progress); shown
--                to the player, NEVER feeds ranked trust.
CREATE TABLE account_progress (
    account_id     BIGINT      PRIMARY KEY REFERENCES accounts (id) ON DELETE CASCADE,
    verified_level INTEGER     NOT NULL DEFAULT 1,
    verified_xp    INTEGER     NOT NULL DEFAULT 0,
    display_level  INTEGER     NOT NULL DEFAULT 1,
    display_xp     INTEGER     NOT NULL DEFAULT 0,
    updated_at     TIMESTAMPTZ NOT NULL DEFAULT now()
);

-- Single-use ledger for survival run-start tokens. The token itself is an
-- HMAC-signed, self-contained payload; this table only records that a given
-- jti has been spent, so a recorded run cannot be submitted twice.
CREATE TABLE run_tokens (
    jti         TEXT        PRIMARY KEY,
    consumed_at TIMESTAMPTZ NOT NULL DEFAULT now()
);

COMMIT;
