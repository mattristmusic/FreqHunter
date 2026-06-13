/*
    WebAudioTransport — the free browser build's audio engine.

    Pink-noise carrier (the web build is pink-only; a web page can't be a DAW
    insert — monetization.md) → a peaking BiquadFilter (the hidden boost; RBJ
    cookbook, same family as the plugin's juce::dsp peak filter, so the colour
    matches) → an AnalyserNode (feeds the scope) → destination.

    A/B audition ramps the filter gain to 0 dB (flat = bypass) rather than
    re-patching the graph, so it's click-free. Detection stays source-agnostic:
    the scope reads whatever the analyser sees.
*/

import { DISPLAY_BINS, rebinLinearToLog } from '../logic/spectrum.mjs';

const FFT_SIZE = 4096; // dsp.md baseline (≈11.7 Hz bins at ≤48 kHz)
const RAMP_MS = 18; // click-free param ramps (dsp.md smoothing)

export class WebAudioTransport {
  #ctx = null;
  #filter = null;
  #analyser = null;
  #source = null;
  #freqData = null;
  #activeGainDb = 18; // the level's boost; restored when audition turns on
  #boostOn = true;

  get fftSize() { return FFT_SIZE; }
  get sampleRate() { return this.#ctx ? this.#ctx.sampleRate : 48000; }
  get displayBins() { return DISPLAY_BINS; }

  async init() {
    if (this.#ctx) return;
    const Ctx = window.AudioContext || window.webkitAudioContext;
    this.#ctx = new Ctx();
    // Browsers gate audio until a gesture; main.mjs resumes on first click.
    if (this.#ctx.state === 'suspended') {
      try { await this.#ctx.resume(); } catch { /* resumed later on gesture */ }
    }

    this.#source = this.#makePinkNoise();

    this.#filter = this.#ctx.createBiquadFilter();
    this.#filter.type = 'peaking';
    this.#filter.frequency.value = 1000;
    this.#filter.Q.value = 0.5;
    this.#filter.gain.value = this.#activeGainDb;

    this.#analyser = this.#ctx.createAnalyser();
    this.#analyser.fftSize = FFT_SIZE;
    this.#analyser.smoothingTimeConstant = 0.6;
    this.#freqData = new Float32Array(this.#analyser.frequencyBinCount);

    this.#source.connect(this.#filter);
    this.#filter.connect(this.#analyser);
    this.#analyser.connect(this.#ctx.destination);
    this.#source.start();
  }

  setBoost(targetHz, q, gainDb) {
    if (!this.#filter) return;
    const now = this.#ctx.currentTime;
    const t = now + RAMP_MS / 1000;
    this.#activeGainDb = gainDb;
    this.#filter.frequency.exponentialRampToValueAtTime(Math.max(1, targetHz), t);
    this.#filter.Q.linearRampToValueAtTime(q, t);
    if (this.#boostOn) this.#filter.gain.linearRampToValueAtTime(gainDb, t);
  }

  setBoostActive(on) {
    this.#boostOn = on;
    if (!this.#filter) return;
    const t = this.#ctx.currentTime + RAMP_MS / 1000;
    this.#filter.gain.linearRampToValueAtTime(on ? this.#activeGainDb : 0, t);
  }

  // The browser build is pink-only; 'insert' is the plugin's headline
  // capability. Keep the API for parity; here it stays the pink bed.
  setSource(_kind) { /* pink-only in the browser */ }

  setPinkTrimDb(_db) { /* single fixed bed level in the browser build */ }

  // Fill `out` (len = displayBins) on the shared log grid, so the scope code is
  // identical to the plugin's (which pushes the same grid from C++).
  readSpectrum(out) {
    if (!this.#analyser) return false;
    this.#analyser.getFloatFrequencyData(this.#freqData); // dB per linear bin
    rebinLinearToLog(this.#freqData, this.sampleRate, FFT_SIZE, out);
    return true;
  }

  /** A few seconds of looping pink noise (Paul Kellet refined filter). */
  #makePinkNoise() {
    const seconds = 4;
    const len = this.sampleRate * seconds;
    const buffer = this.#ctx.createBuffer(1, len, this.sampleRate);
    const data = buffer.getChannelData(0);
    let b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (let i = 0; i < len; i++) {
      const white = Math.random() * 2 - 1;
      b0 = 0.99886 * b0 + white * 0.0555179;
      b1 = 0.99332 * b1 + white * 0.0750759;
      b2 = 0.969 * b2 + white * 0.153852;
      b3 = 0.8665 * b3 + white * 0.3104856;
      b4 = 0.55 * b4 + white * 0.5329522;
      b5 = -0.7616 * b5 - white * 0.016898;
      data[i] = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362) * 0.11;
      b6 = white * 0.115926;
    }
    const node = this.#ctx.createBufferSource();
    node.buffer = buffer;
    node.loop = true;
    return node;
  }
}
