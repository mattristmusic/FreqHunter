/*
  GenerativeBed — seeded three-layer ambient synthesis for FreqHunter.

  The generative bed sits in the carrier slot of the DSP chain. Connect
  getOutputNode() to the HP filter node, which then feeds the analyser tap
  and the peaking EQ — same chain as pink noise.

  Three synthesis layers mixed into one output:
    Drone  — two detuned sine oscillators + slow amplitude LFO.
    FM     — frequency-modulated carrier/modulator pair + LFO on mod depth.
    Pings  — Karplus-Strong strikes at seeded rhythmic intervals.

  Level 1 → 20: sparse warm drones → dense complex FM texture.
  Same seed → same harmonic world for an entire run; level scales density.

  Usage:
    const bed = new GenerativeBed(audioCtx);
    bed.getOutputNode().connect(hpFilterNode);
    bed.setParams(runSeedAsBigInt, level);    // call before start()
    bed.start();
    bed.setGain(0.5);                         // ramp up when game begins
    // on level-up:
    bed.setParams(runSeedAsBigInt, newLevel); // smoothly re-parameterizes
    // on game-over or source switch away:
    bed.setGain(0);                           // oscillators keep running silently

  NOTE: serve over http:// (not file://) — ES module imports require a server.
  Dev: python3 -m http.server 8080  from the web/ directory, then open
  http://localhost:8080/test/ambient-audition.html
*/

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

const _M = (1n << 64n) - 1n;

// splitmix64 — mirrors rng.mjs / GameLogic.h exactly.
function _sm(s) {
  const n = (s + 0x9e3779b97f4a7c15n) & _M;
  let z = n;
  z = ((z ^ (z >> 30n)) * 0xbf58476d1ce4e5b9n) & _M;
  z = ((z ^ (z >> 27n)) * 0x94d049bb133111ebn) & _M;
  z = (z ^ (z >> 31n)) & _M;
  return { val: Number(z >> 11n) * 2 ** -53, s: n };
}

const _lerp = (a, b, t) => a + (b - a) * Math.max(0, Math.min(1, t));

// Salt keeps ambient draws from colliding with the target-frequency stream
// even if both start from the same run seed.
const AMBIENT_SALT = 0xab1e5eedn;

// Derive all synthesis parameters from a 64-bit seed and a level 1–20.
// Returns a plain object — pure function, no side effects.
export function deriveParams(seed, level) {
  const t = (level - 1) / 19;
  let s = (BigInt.asUintN(64, seed) ^ AMBIENT_SALT) & _M;
  if (s === 0n) s = 1n;
  const draw = () => { const r = _sm(s); s = r.s; return r.val; };

  // Seeded per-run variation (drawn once, stable across levels)
  const drootM = 0.80 + draw() * 0.40; // drone root frequency multiplier
  const dratio = 1.50 + draw() * 0.60; // drone voice-2 ratio above root
  const fcM    = 0.70 + draw() * 0.60; // FM carrier frequency multiplier
  const frOff  = (draw() - 0.5) * 0.60; // FM mod ratio offset
  const fiOff  = (draw() - 0.5) * 1.00; // FM index offset
  const pfM    = 0.60 + draw() * 0.80; // ping frequency multiplier
  const piM    = 0.75 + draw() * 0.50; // ping interval multiplier
  const dLFOhz = 0.03 + draw() * 0.12; // drone LFO rate (Hz)
  const fLFOhz = 0.05 + draw() * 0.15; // FM depth LFO rate (Hz)

  // Level-interpolated base values, seeded multipliers layered on top
  const droneRoot = 65 * (2 ** t) * drootM;          // 65–130 Hz × jitter
  const droneV2   = droneRoot * Math.max(1.02, dratio);
  const dLFOdepth = _lerp(0.04, 0.14, t);             // LFO modulation depth

  const fcHz    = _lerp(100, 250, t) * fcM;
  const fmRatio = Math.max(0.25, _lerp(1.0, 3.7, t) + frOff);
  const fmIndex = Math.max(0.10, _lerp(0.4, 5.5, t) + fiOff);
  const fmdHz   = fcHz * fmIndex;                     // FM deviation in Hz
  const fLFOdep = fcHz * _lerp(0.15, 0.40, t);        // depth LFO amplitude

  const pingHz    = _lerp(280, 900, t) * pfM;
  const pingMs    = _lerp(10000, 1200, t) * piM;
  const pingDecay = _lerp(0.925, 0.780, t);
  const pingDur   = _lerp(2.0, 0.8, t);               // seconds

  return {
    level,
    droneRoot, droneV2, dLFOhz, dLFOdepth,
    fcHz, fmRatio, fmdHz, fLFOhz, fLFOdep,
    pingHz, pingMs, pingDecay, pingDur,
  };
}

// Pre-render a Karplus-Strong plucked-string buffer.
function _makeKS(ctx, freq, decay, durSec) {
  const sr  = ctx.sampleRate;
  const N   = Math.max(2, Math.round(sr / freq));
  const len = Math.round(durSec * sr);
  const buf = ctx.createBuffer(1, len, sr);
  const d   = buf.getChannelData(0);
  const dl  = new Float32Array(N);
  for (let i = 0; i < N; i++) dl[i] = (Math.random() * 2 - 1) * 0.7;
  let pos = 0;
  for (let n = 0; n < len; n++) {
    const out = 0.5 * (dl[pos] + dl[(pos + N - 1) % N]) * decay;
    d[n] = out; dl[pos] = out; pos = (pos + 1) % N;
  }
  return buf;
}

// ---------------------------------------------------------------------------
// GenerativeBed
// ---------------------------------------------------------------------------

export class GenerativeBed {
  constructor(actx) {
    this._a       = actx;
    this._started = false;
    this._pingBuf = null;
    this._pingMs  = 5000;
    this._pingTimer = null;

    // Main output — caller connects to HP filter (or anywhere in chain)
    this._out = actx.createGain();
    this._out.gain.value = 0;

    // Per-layer mix gains
    this._dMix = actx.createGain(); this._dMix.gain.value = 0.22; // drone
    this._fMix = actx.createGain(); this._fMix.gain.value = 0.20; // FM
    this._pMix = actx.createGain(); this._pMix.gain.value = 0.14; // pings
    this._dMix.connect(this._out);
    this._fMix.connect(this._out);
    this._pMix.connect(this._out);

    // --- Drone: two detuned sines ---
    this._d1  = actx.createOscillator(); this._d1.type = 'sine';
    this._d2  = actx.createOscillator(); this._d2.type = 'sine';
    this._d1a = actx.createGain(); this._d1a.gain.value = 0.55;
    this._d2a = actx.createGain(); this._d2a.gain.value = 0.45;
    this._d1.connect(this._d1a); this._d1a.connect(this._dMix);
    this._d2.connect(this._d2a); this._d2a.connect(this._dMix);
    // Amplitude LFO — connects as modulation source to dMix.gain
    this._dLFO  = actx.createOscillator(); this._dLFO.type = 'sine';
    this._dLFOD = actx.createGain();
    this._dLFO.connect(this._dLFOD); this._dLFOD.connect(this._dMix.gain);
    // Initial defaults (overwritten by setParams before audible)
    this._d1.frequency.value   = 80;
    this._d2.frequency.value   = 120;
    this._dLFO.frequency.value = 0.06;
    this._dLFOD.gain.value     = 0.04;

    // --- FM: carrier frequency-modulated by modulator ---
    this._fc   = actx.createOscillator(); this._fc.type = 'sine';
    this._fmod = actx.createOscillator(); this._fmod.type = 'sine';
    this._fmdD = actx.createGain(); // FM depth (Hz)
    this._fmod.connect(this._fmdD); this._fmdD.connect(this._fc.frequency);
    this._fcA  = actx.createGain(); this._fcA.gain.value = 0.5;
    this._fc.connect(this._fcA); this._fcA.connect(this._fMix);
    this._fc.frequency.value   = 120;
    this._fmod.frequency.value = 120;
    this._fmdD.gain.value      = 50;
    // FM depth LFO
    this._fLFO  = actx.createOscillator(); this._fLFO.type = 'sine';
    this._fLFOD = actx.createGain();
    this._fLFO.connect(this._fLFOD); this._fLFOD.connect(this._fmdD.gain);
    this._fLFO.frequency.value = 0.08;
    this._fLFOD.gain.value     = 20;
  }

  /** The output AudioNode to connect to the HP filter. */
  getOutputNode() { return this._out; }

  /**
   * Apply synthesis parameters for a given seed and level.
   * Safe to call mid-play — all changes ramp smoothly (no clicks).
   * seed: BigInt  level: integer 1–20
   */
  setParams(seed, level) {
    const p   = deriveParams(seed, level);
    const a   = this._a;
    const now = a.currentTime;
    const R   = 0.10; // ramp time-constant (s) for smooth level transitions

    this._d1.frequency.setTargetAtTime(p.droneRoot, now, R);
    this._d2.frequency.setTargetAtTime(p.droneV2,   now, R);
    this._dLFO.frequency.setTargetAtTime(p.dLFOhz,  now, R);
    this._dLFOD.gain.setTargetAtTime(p.dLFOdepth * 0.22, now, R);

    this._fc.frequency.setTargetAtTime(p.fcHz,             now, R);
    this._fmod.frequency.setTargetAtTime(p.fcHz * p.fmRatio, now, R);
    this._fmdD.gain.setTargetAtTime(p.fmdHz,               now, R);
    this._fLFO.frequency.setTargetAtTime(p.fLFOhz,         now, R);
    this._fLFOD.gain.setTargetAtTime(p.fLFOdep,            now, R);

    // Regenerate the Karplus-Strong buffer at the new pitch + decay
    this._pingBuf = _makeKS(a, p.pingHz, p.pingDecay, p.pingDur);
    this._pingMs  = p.pingMs;
  }

  /** Start all oscillators and the ping scheduler. Call once. */
  start() {
    if (this._started) return;
    this._started = true;
    const now = this._a.currentTime;
    [this._d1, this._d2, this._dLFO,
     this._fc, this._fmod, this._fLFO].forEach(o => o.start(now));
    this._schedulePing();
  }

  _schedulePing() {
    if (!this._started) return;
    // ±30% jitter around the seeded base interval
    const ms = this._pingMs * (0.70 + Math.random() * 0.60);
    this._pingTimer = setTimeout(() => {
      if (this._pingBuf) {
        try {
          const src = this._a.createBufferSource();
          src.buffer = this._pingBuf;
          src.connect(this._pMix);
          src.start(this._a.currentTime);
        } catch (_) { /* AudioContext closed */ }
      }
      this._schedulePing();
    }, ms);
  }

  /**
   * Ramp the output gain.
   * g: target linear gain  tc: time-constant in seconds (default 50 ms)
   */
  setGain(g, tc = 0.05) {
    const now = this._a.currentTime;
    this._out.gain.cancelScheduledValues(now);
    this._out.gain.setTargetAtTime(g, now, tc);
  }

  /** Cancel the ping timer (call when destroying the AudioContext). */
  destroy() {
    if (this._pingTimer) clearTimeout(this._pingTimer);
  }
}
