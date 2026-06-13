/*
    The transport seam — the ONLY place the browser build and the plugin differ.

    Above this line everything is shared (round engine, scope, HUD). Below it,
    two backends implement the same small interface:

      • WebAudioTransport — the free browser build: pink-noise carrier + a
        peaking BiquadFilter + an AnalyserNode for the scope (Web Audio API).
      • JuceTransport — the plugin: the same controls call DOWN to the C++ DSP
        over JUCE's WebView native bridge, and spectrum frames are pushed UP from
        the audio engine.

    Interface (all no-ops are safe):
      async init()
      setBoost(targetHz, q, gainDb)     hidden boost params (DOWN to the filter)
      setBoostActive(on)                A/B audition (boost on/off)
      setSource('pink' | 'insert')      carrier select
      setPinkTrimDb(db)
      get fftSize / get sampleRate
      readSpectrum(out: Float32Array)   fill `out` (len = fftSize/2) with dB
                                        magnitudes per linear bin; return true if
                                        a frame was available
*/

import { WebAudioTransport } from './webaudio.mjs';
import { JuceTransport } from './juce.mjs';

/** True when running inside the plugin's WebView (JUCE injects __JUCE__). */
export function inPlugin() {
  return typeof window !== 'undefined' && window.__JUCE__ != null;
}

/** Pick the backend for the surface we're running on. */
export function createTransport() {
  return inPlugin() ? new JuceTransport() : new WebAudioTransport();
}
