-- FreqHunter leaderboard backend — v1 schema
-- (docs/specs/server-database.md -> "v1 schema (defined — the data-minimized cut)")
--
-- Apply with: psql "$DATABASE_URL" -f migrations/001_init.sql
-- Migrations are plain ordered SQL files; no ORM, no migration framework.

BEGIN;

-- Identity: claimed unique name + lightweight auth. Nothing else
-- (data-minimization: no real name, address, gender/age, purchase history).
CREATE TABLE accounts (
    id            BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    username      TEXT        NOT NULL,
    email         TEXT        NOT NULL,
    password_hash TEXT        NOT NULL,
    created_at    TIMESTAMPTZ NOT NULL DEFAULT now()
);

-- Uniqueness is case-insensitive for both username and email.
CREATE UNIQUE INDEX accounts_username_unique ON accounts (LOWER(username));
CREATE UNIQUE INDEX accounts_email_unique    ON accounts (LOWER(email));

-- One row per verified submission — the submission IS the replay.
-- server_score is the server-recomputed value, never client-reported.
-- flagged carries the plausibility review mark (flag, don't reject).
CREATE TABLE runs (
    id              BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    account_id      BIGINT      NOT NULL REFERENCES accounts (id),
    submitted_at    TIMESTAMPTZ NOT NULL DEFAULT now(),
    ruleset_version INTEGER     NOT NULL,
    rng_version     INTEGER     NOT NULL,
    seed            TEXT        NOT NULL, -- 16-char hex, the server's seed
    run_shape       TEXT        NOT NULL, -- e.g. 'timeattack-10'
    guesses         JSONB       NOT NULL, -- [{ "hz": number, "tCommitMs": number }]
    server_score    DOUBLE PRECISION NOT NULL,
    flagged         BOOLEAN     NOT NULL DEFAULT FALSE
);

-- Boards are derived on-read: peak (MAX(server_score)) per account per window.
-- These two indexes serve the windowed peak reads (spec -> v1 schema).
CREATE INDEX runs_window_peak  ON runs (submitted_at, server_score);
CREATE INDEX runs_account_peak ON runs (account_id, server_score);

-- Audit copy of the HMAC-derived seed actually served each day
-- (derivable from the secret, stored for forensics).
CREATE TABLE daily_seeds (
    day  DATE PRIMARY KEY,
    seed TEXT NOT NULL
);

COMMIT;
