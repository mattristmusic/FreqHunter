/*
    Shared spectrum display grid.

    The scope draws on a fixed LOG-frequency grid so the same rendering code works
    for both transports. Each backend fills this grid its own way:
      • Web Audio: AnalyserNode gives linear-frequency dB bins → rebinLinearToLog()
      • Plugin: the C++ analyser log-bins on its side and pushes the grid up
        (small payload), so JuceTransport just copies the frame.

    Keep DISPLAY_BINS / range in sync with the plugin's analyser binning
    (app/Source/PluginProcessor — spectrum push) or the two scopes will differ.
*/

export const DISPLAY_BINS = 256;
export const DISPLAY_FMIN = 20.0;
export const DISPLAY_FMAX = 20000.0;
export const DB_FLOOR = -100.0; // empty bins read as silence, not -Infinity

const LOG_MIN = Math.log2(DISPLAY_FMIN);
const LOG_MAX = Math.log2(DISPLAY_FMAX);

/** Center frequency (Hz) of each display bin — also the scope's x mapping. */
export function displayBinFrequencies() {
  const out = new Float32Array(DISPLAY_BINS);
  for (let i = 0; i < DISPLAY_BINS; i++) {
    const t = i / (DISPLAY_BINS - 1);
    out[i] = 2 ** (LOG_MIN + t * (LOG_MAX - LOG_MIN));
  }
  return out;
}

/** Normalized x in [0,1] for a frequency on the log grid (scope + crosshair). */
export function freqToX(hz) {
  return (Math.log2(hz) - LOG_MIN) / (LOG_MAX - LOG_MIN);
}

/** Inverse: a click at normalized x → frequency (the guess). */
export function xToFreq(x) {
  return 2 ** (LOG_MIN + Math.min(1, Math.max(0, x)) * (LOG_MAX - LOG_MIN));
}

/**
 * Re-bin linear-frequency dB magnitudes (AnalyserNode output) onto the log
 * display grid by averaging the linear bins that fall in each log bin (and
 * nearest-bin for sparse low-frequency bins). `out` length must be DISPLAY_BINS.
 */
export function rebinLinearToLog(linearDb, sampleRate, fftSize, out) {
  const hzPerBin = sampleRate / fftSize;
  const nLinear = linearDb.length;
  for (let i = 0; i < DISPLAY_BINS; i++) {
    const t0 = i / DISPLAY_BINS;
    const t1 = (i + 1) / DISPLAY_BINS;
    const f0 = 2 ** (LOG_MIN + t0 * (LOG_MAX - LOG_MIN));
    const f1 = 2 ** (LOG_MIN + t1 * (LOG_MAX - LOG_MIN));
    let lo = Math.floor(f0 / hzPerBin);
    let hi = Math.ceil(f1 / hzPerBin);
    lo = Math.max(0, Math.min(nLinear - 1, lo));
    hi = Math.max(lo + 1, Math.min(nLinear, hi));
    let sum = 0;
    let count = 0;
    for (let b = lo; b < hi; b++) {
      const v = linearDb[b];
      if (Number.isFinite(v)) { sum += v; count++; }
    }
    out[i] = count > 0 ? sum / count : DB_FLOOR;
  }
  return out;
}
