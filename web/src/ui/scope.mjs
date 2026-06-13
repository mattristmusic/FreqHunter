/*
    The scope — log-frequency spectrum + one-click guessing, on a <canvas>.

    Reads the latest spectrum frame from the transport each animation frame
    (same code for both backends — the frame is already on the shared log grid),
    draws the phosphor trace, the hover crosshair, and (on SCORE) the revealed
    target marker. A click commits a guess via the supplied callback.

    Phosphor glow is a one-liner here (ctx.shadowBlur) — the arcade look the
    design system specs, native to the web platform (design-system.md).
*/

import { freqToX, xToFreq, DB_FLOOR } from '../logic/spectrum.mjs';

const CYAN = '#19f0d4';
const AMBER = '#ffb627';
const MAGENTA = '#ff2e88';
const VIOLET = '#7b5cff';
const DB_TOP = -20; // top of the dB window (maps to canvas top)
const GRID_HZ = [50, 100, 200, 500, 1000, 2000, 5000, 10000];

export class Scope {
  #canvas;
  #ctx;
  #transport;
  #onCommit;
  #frame;
  #hoverX = null;
  #reveal = null; // { guessHz, targetHz, tier } during SCORE
  #raf = 0;

  constructor(canvas, transport, onCommit) {
    this.#canvas = canvas;
    this.#ctx = canvas.getContext('2d');
    this.#transport = transport;
    this.#onCommit = onCommit;
    this.#frame = new Float32Array(transport.displayBins).fill(DB_FLOOR);

    canvas.addEventListener('pointermove', (e) => {
      this.#hoverX = this.#localX(e);
    });
    canvas.addEventListener('pointerleave', () => { this.#hoverX = null; });
    canvas.addEventListener('pointerdown', (e) => {
      const x = this.#localX(e);
      this.#onCommit(xToFreq(x));
    });
  }

  start() {
    const loop = () => {
      this.#draw();
      this.#raf = requestAnimationFrame(loop);
    };
    loop();
  }
  stop() { cancelAnimationFrame(this.#raf); }

  /** Called by main on SCORE to flash the revealed target; null clears it. */
  setReveal(reveal) { this.#reveal = reveal; }

  #localX(e) {
    const r = this.#canvas.getBoundingClientRect();
    return (e.clientX - r.left) / r.width;
  }

  #dbToY(db, h) {
    const t = (DB_TOP - db) / (DB_TOP - DB_FLOOR); // 0 at top, 1 at floor
    return Math.max(0, Math.min(1, t)) * h;
  }

  #draw() {
    const ctx = this.#ctx;
    const { width: w, height: h } = this.#canvas;
    ctx.clearRect(0, 0, w, h);

    // grid (octave-ish verticals)
    ctx.lineWidth = 1;
    ctx.strokeStyle = 'rgba(123,92,255,0.18)';
    ctx.fillStyle = 'rgba(138,134,184,0.7)';
    ctx.font = '10px monospace';
    for (const hz of GRID_HZ) {
      const x = freqToX(hz) * w;
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x, h);
      ctx.stroke();
      ctx.fillText(hz >= 1000 ? `${hz / 1000}k` : `${hz}`, x + 3, h - 4);
    }

    // spectrum trace (glow)
    this.#transport.readSpectrum(this.#frame);
    ctx.save();
    ctx.beginPath();
    for (let i = 0; i < this.#frame.length; i++) {
      const x = (i / (this.#frame.length - 1)) * w;
      const y = this.#dbToY(this.#frame[i], h);
      i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
    }
    ctx.strokeStyle = CYAN;
    ctx.lineWidth = 2;
    ctx.shadowColor = CYAN;
    ctx.shadowBlur = 12;
    ctx.stroke();
    ctx.restore();

    // hover crosshair (no easing — 1:1 with the pointer, scope-authentic)
    if (this.#hoverX != null && !this.#reveal) {
      const x = this.#hoverX * w;
      ctx.strokeStyle = AMBER;
      ctx.lineWidth = 1;
      ctx.setLineDash([4, 4]);
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x, h);
      ctx.stroke();
      ctx.setLineDash([]);
    }

    // reveal markers on SCORE: guess (tier hue) + target (vague marker, no cents)
    if (this.#reveal) {
      const gx = freqToX(this.#reveal.guessHz) * w;
      const tx = freqToX(this.#reveal.targetHz) * w;
      const hue = this.#reveal.tier === 'miss' ? MAGENTA
        : this.#reveal.tier === 'perfect' ? '#39ff14' : AMBER;
      this.#marker(ctx, tx, h, CYAN, 'TARGET');
      this.#marker(ctx, gx, h, hue, 'YOU');
    }
  }

  #marker(ctx, x, h, color, label) {
    ctx.save();
    ctx.strokeStyle = color;
    ctx.fillStyle = color;
    ctx.lineWidth = 2;
    ctx.shadowColor = color;
    ctx.shadowBlur = 10;
    ctx.beginPath();
    ctx.moveTo(x, 0);
    ctx.lineTo(x, h);
    ctx.stroke();
    ctx.font = 'bold 10px monospace';
    ctx.fillText(label, x + 4, 14);
    ctx.restore();
  }
}
