/*
    Bootstrap — wires the shared front-end together for whichever surface we're
    on. Identical for the browser build and the plugin WebView; only
    createTransport() differs (auto-detected). Keep this thin: logic lives in the
    round engine, rendering in scope/hud.
*/

import { createTransport, inPlugin } from './transport/index.mjs';
import { RoundEngine, State } from './logic/round.mjs';
import { loadProfile, saveProfile } from './logic/storage.mjs';
import { Scope } from './ui/scope.mjs';
import { Hud } from './ui/hud.mjs';

async function boot() {
  const root = document.getElementById('app');
  const canvas = root.querySelector('#scope');
  fitCanvas(canvas);
  window.addEventListener('resize', () => fitCanvas(canvas));

  const transport = createTransport();
  const profile = await loadProfile();

  // Free-tier ceiling (monetization.md): the free browser build caps the ladder;
  // the paid plugin runs the full 20 levels uncapped. Same codebase, one switch.
  // FREE_LEVEL_CAP is provisional (baseline ≈ first half) — tune in one place.
  const FREE_LEVEL_CAP = 10;
  const engine = new RoundEngine(transport, {
    profile,
    levelCap: inPlugin() ? null : FREE_LEVEL_CAP,
  });

  const scope = new Scope(canvas, transport, (hz) => engine.commit(hz));
  const hud = new Hud(root);
  hud.bind(engine);

  // SCORE: reveal markers on the scope; cleared when the next round hides.
  engine.on('score', (s) => scope.setReveal({ guessHz: s.guessHz, targetHz: s.targetHz, tier: s.tier }));
  engine.on('round', () => scope.setReveal(null));

  // Persist progression (debounced) whenever the engine snapshots it.
  let saveTimer = null;
  engine.on('profile', (p) => {
    clearTimeout(saveTimer);
    saveTimer = setTimeout(() => saveProfile(p), 250);
  });

  // A/B audition: hold to bypass the hidden boost (pointer or the A key).
  const abBtn = root.querySelector('#btn-ab');
  const press = (on) => engine.audition(!on); // pressed = boost OFF (hear it flat)
  abBtn.addEventListener('pointerdown', () => press(true));
  abBtn.addEventListener('pointerup', () => press(false));
  abBtn.addEventListener('pointerleave', () => press(false));

  // Fresh coin after GAME OVER (SPACE); audition on A.
  window.addEventListener('keydown', (e) => {
    if (e.code === 'Space' && engine.state === State.GAME_OVER) engine.restart();
    if (e.code === 'KeyA') press(true);
  });
  window.addEventListener('keyup', (e) => { if (e.code === 'KeyA') press(false); });

  scope.start();

  // Browsers gate audio until a gesture; the browser build needs a "tap to
  // start" so the AudioContext can resume. The plugin's WebView doesn't.
  if (inPlugin()) {
    await engine.start();
  } else {
    const overlay = root.querySelector('#start-overlay');
    overlay.classList.add('show');
    overlay.addEventListener('pointerdown', async () => {
      overlay.classList.remove('show');
      await engine.start();
    }, { once: true });
  }
}

function fitCanvas(canvas) {
  const dpr = window.devicePixelRatio || 1;
  const r = canvas.getBoundingClientRect();
  canvas.width = Math.max(1, Math.round(r.width * dpr));
  canvas.height = Math.max(1, Math.round(r.height * dpr));
}

boot();
