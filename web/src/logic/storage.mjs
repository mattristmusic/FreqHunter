/*
    Profile persistence (app.md -> persistence, global profile).

    The C++ shell owns the real file I/O (ProfileStore: schema-v1 JSON, atomic
    rename, max-XP merge). In the browser there's no file system, so the free
    build keeps progression in localStorage. Same schema either way.

    Plugin path uses the WebView event bridge:
      • load: the restored profile is handed in at startup via
        window.__JUCE__.initialisationData.profile (no handshake).
      • save: emit an "fhControl" {cmd:'saveProfile', json} event; the C++ editor
        writes it through ProfileStore (read-merge-write).
*/

import { inPlugin } from '../transport/index.mjs';
import { juceBackend, juceInitData } from '../transport/juce.mjs';

const KEY = 'freqhunter.profile.v1';

export async function loadProfile() {
  if (inPlugin()) {
    return parse(juceInitData().profile);
  }
  return parse(localStorage.getItem(KEY));
}

export async function saveProfile(profile) {
  const json = JSON.stringify(profile);
  if (inPlugin()) {
    juceBackend()?.emitEvent('fhControl', { cmd: 'saveProfile', json });
    return;
  }
  try { localStorage.setItem(KEY, json); } catch { /* private mode: in-memory only */ }
}

function parse(json) {
  if (!json) return null;
  try {
    return typeof json === 'string' ? JSON.parse(json) : json;
  } catch {
    return null;
  }
}
