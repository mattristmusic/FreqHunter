/*
    The round engine — the shared, UI-agnostic game loop both surfaces run (the
    browser build and the plugin WebView). It owns the round state machine, the
    XP bank, the streak, and the locked second-pass survival layer; it draws the
    target with the frozen seeded RNG and hands (targetHz, Q, gain, source,
    boost) DOWN to a transport (Web Audio in the browser, the JUCE DSP bridge in
    the plugin). All scoring/flow lives here, never in the transport — so both
    surfaces play identically (app.md -> game<->DSP control contract).

    Emits events; the UI (scope + HUD) subscribes. No DOM here.
*/

import { SeededTargetSequence, makeRunSeed } from './rng.mjs';
import {
  octaveDistance,
  tierForDistance,
  qForLevel,
  gainDbForLevel,
  xpThresholdForLevel,
} from './scoring.mjs';
import { XpBank, Streak, awardedXp } from './progression.mjs';

// Round states (gameplay.md -> round state machine). LISTEN/GUESS are one
// interactive phase here (one-click guess, locked); SCORE auto-advances.
export const State = Object.freeze({
  ATTRACT: 'attract',
  LISTEN: 'listen',
  SCORE: 'score',
  GAME_OVER: 'game_over',
});

// Survival layer (playtests, second pass — LOCKED mechanic, PROVISIONAL values
// to confirm: docs/specs/gameplay.md -> health & survival). Distance-scaled
// damage on every commit; refill on level-up only; GAME OVER at zero.
const HEALTH_MAX = 100;
const DAMAGE_AT_MISS = 34; // a clean miss (>= 1 octave) is a big bite
const DAMAGE_FLOOR = 2; // even a PERFECT nicks a sliver, so runs are finite
const REVEAL_DWELL_MS = 1400; // SCORE hold before auto-advance (motion.banner-ish)

// distance (octaves) -> damage. 0 oct ~ floor; >= 1 oct ~ full miss bite.
function damageForDistance(octaves) {
  const t = Math.min(1, octaves); // clamp at one octave (miss band)
  return Math.round(DAMAGE_FLOOR + t * (DAMAGE_AT_MISS - DAMAGE_FLOOR));
}

export class RoundEngine {
  #transport;
  #bank = new XpBank();
  #streak = new Streak();
  #seq;
  #seed;
  #targetHz = 1000;
  #state = State.ATTRACT;
  #health = HEALTH_MAX;
  #listeners = new Map();
  #advanceTimer = null;
  #levelCap = null;   // free-tier ceiling (browser build); null = uncapped (plugin)
  #capped = false;

  /**
   * @param transport   audio/DSP backend (see transport/index.mjs)
   * @param opts.seed   optional fixed run seed (ranked); omit for casual play
   * @param opts.profile  restored profile JSON (app.md schema) or null
   * @param opts.levelCap  free-tier level ceiling (monetization.md FREE_LEVEL_CAP).
   *                       Omit/null = uncapped (the paid plugin's full ladder).
   */
  constructor(transport, opts = {}) {
    this.#transport = transport;
    this.#seed = opts.seed ?? makeRunSeed();
    this.#seq = new SeededTargetSequence(this.#seed);
    this.#levelCap = opts.levelCap ?? null;
    if (opts.profile) this.#restore(opts.profile);
    if (this.#levelCap && this.#bank.level >= this.#levelCap) this.#applyCap();
  }

  // Free-tier ceiling: hold at the cap with the bar full. The paid plugin runs
  // uncapped (no levelCap), so this is a no-op there.
  #applyCap() {
    this.#bank.level = this.#levelCap;
    this.#bank.xpIntoLevel = xpThresholdForLevel(this.#levelCap);
  }

  // --- events ---------------------------------------------------------------
  on(type, fn) {
    if (!this.#listeners.has(type)) this.#listeners.set(type, new Set());
    this.#listeners.get(type).add(fn);
    return () => this.#listeners.get(type)?.delete(fn);
  }
  #emit(type, payload) {
    this.#listeners.get(type)?.forEach((fn) => fn(payload));
  }

  // --- public state ---------------------------------------------------------
  get state() { return this.#state; }
  get level() { return this.#bank.level; }
  get health() { return this.#health; }
  get seedHex() { return this.#seed.toString(16).padStart(16, '0'); }

  // --- lifecycle ------------------------------------------------------------
  async start() {
    await this.#transport.init();
    this.#emitHud();
    this.#nextRound();
  }

  /** A/B audition: momentarily bypass the hidden boost (game state, not DAW bypass). */
  audition(boostOn) {
    this.#transport.setBoostActive(boostOn);
  }

  /** Source select: pink-noise bed (browser-only carrier) vs host insert. */
  setSource(pink) {
    this.#transport.setSource(pink ? 'pink' : 'insert');
  }

  /** Commit a guess (one-click). Drives SCORE -> auto-advance, or GAME OVER. */
  commit(guessHz) {
    if (this.#state !== State.LISTEN) return;

    const dist = octaveDistance(guessHz, this.#targetHz);
    const tier = tierForDistance(dist);

    // Scoring / XP / streak (exactly the GameLogic.h order: streak updates first
    // so the arming round is multiplied; a MISS resets before the −5).
    this.#streak.update(tier);
    const xp = awardedXp(tier, this.#streak);
    const prevLevel = this.#bank.level;
    this.#bank.add(xp);

    // Free-tier cap: clamp at the ceiling (bar held full). Uncapped in the plugin.
    let hitCap = false;
    if (this.#levelCap && this.#bank.level >= this.#levelCap) {
      this.#applyCap();
      hitCap = !this.#capped;
      this.#capped = true;
    }
    const levelled = this.#bank.level > prevLevel;

    // Survival damage (post-scoring; independent of XP math).
    this.#health = Math.max(0, this.#health - damageForDistance(dist));
    if (levelled) this.#health = HEALTH_MAX; // refill on level-up only

    this.#state = State.SCORE;
    this.#emit('score', {
      tier,
      octaveError: dist,
      guessHz,
      targetHz: this.#targetHz, // reveal (vague marker in UI; full value here)
      xp,
      multiplier: this.#streak.multiplier,
      streak: this.#streak.count,
      levelled,
    });
    this.#emitHud();
    this.#emit('profile', this.snapshotProfile());

    if (this.#health <= 0) {
      this.#state = State.GAME_OVER;
      this.#emit('gameover', { level: this.#bank.level, seedHex: this.seedHex });
      return;
    }
    if (levelled) this.#emit('levelup', { level: this.#bank.level });
    if (hitCap) this.#emit('capped', { cap: this.#levelCap }); // free-tier ceiling reached

    // Auto-advance (locked: no NEXT ROUND button).
    clearTimeout(this.#advanceTimer);
    this.#advanceTimer = setTimeout(() => this.#nextRound(), REVEAL_DWELL_MS);
  }

  /** Restart a depleted run with a fresh coin (free; never a paid continue). */
  restart() {
    this.#health = HEALTH_MAX;
    this.#streak = new Streak();
    this.#seed = makeRunSeed();
    this.#seq = new SeededTargetSequence(this.#seed);
    this.#emitHud();
    this.#nextRound();
  }

  // --- internals ------------------------------------------------------------
  #nextRound() {
    this.#targetHz = this.#seq.next();
    const q = qForLevel(this.#bank.level);
    const gainDb = gainDbForLevel(this.#bank.level);

    // Hand the hidden boost DOWN to the transport (it sets the filter; it does
    // not score). Boost starts ON so the player can audition the colored signal.
    this.#transport.setBoost(this.#targetHz, q, gainDb);
    this.#transport.setBoostActive(true);

    this.#state = State.LISTEN;
    this.#emit('round', { level: this.#bank.level, q, gainDb });
    this.#emit('state', this.#state);
  }

  #emitHud() {
    this.#emit('hud', {
      state: this.#state,
      level: this.#bank.level,
      xpIntoLevel: this.#bank.xpIntoLevel,
      progress: this.#bank.progress,
      streak: this.#streak.count,
      armed: this.#streak.armed,
      health: this.#health,
      healthMax: HEALTH_MAX,
    });
  }

  // --- profile (app.md schema; the C++ shell / browser storage does the I/O) -
  snapshotProfile() {
    return {
      schemaVersion: 1,
      level: this.#bank.level,
      xpIntoLevel: this.#bank.xpIntoLevel,
      updatedAtUtc: new Date().toISOString(),
    };
  }
  #restore(profile) {
    if (!profile) return;
    this.#bank.level = profile.level ?? 1;
    this.#bank.xpIntoLevel = profile.xpIntoLevel ?? 0;
  }
}
