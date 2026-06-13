/*
    JuceTransport — the plugin's audio engine, reached over JUCE's WebView
    native bridge. Same interface as WebAudioTransport, so everything above the
    transport seam (round engine, scope, HUD) is byte-for-byte identical to the
    browser build — that's the synchrony guarantee.

    Bridge design — EVENTS ONLY (the most robust, symmetric JUCE 8 channel):
      • JS → C++ (control): window.__JUCE__.backend.emitEvent('fhControl', {cmd,…}).
        The C++ editor registers one withEventListener("fhControl", …) and
        dispatches by cmd to the DSP. JS draws the target + computes (Q, gain);
        the C++ DSP just executes the filter (app.md control contract).
      • C++ → JS (spectrum): the editor pushes log-binned dB frames as a
        "fhSpectrum" event (emitEventIfBrowserIsVisible); we keep the latest.
      • Startup data (sampleRate, fftSize, restored profile) arrives via
        window.__JUCE__.initialisationData (withInitialisationData on the C++
        side) — no request/response handshake needed.

    Events are the one WebView channel JUCE 8 supports symmetrically and
    stably, so this avoids the native-function invoke/complete protocol. Pin the
    event names against the C++ editor (app/Source/PluginEditor) — they must match.
*/

import { DISPLAY_BINS, DB_FLOOR } from '../logic/spectrum.mjs';

const SPECTRUM_EVENT = 'fhSpectrum';
const CONTROL_EVENT = 'fhControl';

export function juceBackend() {
  return typeof window !== 'undefined' ? window.__JUCE__?.backend : undefined;
}
export function juceInitData() {
  return (typeof window !== 'undefined' ? window.__JUCE__?.initialisationData : null) ?? {};
}
function emit(cmd, data) {
  juceBackend()?.emitEvent(CONTROL_EVENT, { cmd, ...data });
}

export class JuceTransport {
  #spectrum = new Float32Array(DISPLAY_BINS).fill(DB_FLOOR);
  #haveFrame = false;
  #sampleRate = 48000;
  #fftSize = 4096;

  get fftSize() { return this.#fftSize; }
  get sampleRate() { return this.#sampleRate; }
  get displayBins() { return DISPLAY_BINS; }

  async init() {
    const init = juceInitData();
    if (init.sampleRate) this.#sampleRate = init.sampleRate;
    if (init.fftSize) this.#fftSize = init.fftSize;

    // C++ pushes log-binned dB frames (length DISPLAY_BINS) up here.
    juceBackend()?.addEventListener(SPECTRUM_EVENT, (frame) => {
      const arr = frame?.db ?? frame; // { db: [...] } or a bare array
      if (!arr || arr.length === 0) return;
      const n = Math.min(this.#spectrum.length, arr.length);
      for (let i = 0; i < n; i++) this.#spectrum[i] = arr[i];
      this.#haveFrame = true;
    });
  }

  setBoost(targetHz, q, gainDb) { emit('setBoost', { targetHz, q, gainDb }); }
  setBoostActive(on) { emit('setBoostActive', { on: !!on }); }
  setSource(kind) { emit('setSource', { kind: kind === 'pink' ? 'pink' : 'insert' }); }
  setPinkTrimDb(db) { emit('setPinkTrim', { db }); }

  readSpectrum(out) {
    if (!this.#haveFrame) return false;
    out.set(this.#spectrum.subarray(0, Math.min(out.length, this.#spectrum.length)));
    return true;
  }
}
