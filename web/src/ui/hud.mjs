/*
    The HUD — level, XP bar, streak, health bar, tier feedback, GAME OVER.

    DOM-based and event-driven: subscribes to the round engine and updates the
    elements declared in index.html. Pure presentation; no game logic.
*/

const TIER_LABEL = { perfect: 'PERFECT', good: 'GOOD', close: 'CLOSE', miss: 'MISS' };
const TIER_CLASS = { perfect: 'TierPerfect', good: 'TierGood', close: 'TierClose', miss: 'TierMiss' };

export class Hud {
  #el;

  constructor(root) {
    this.#el = {
      level: root.querySelector('#hud-level'),
      xpFill: root.querySelector('#hud-xp-fill'),
      streak: root.querySelector('#hud-streak'),
      healthFill: root.querySelector('#hud-health-fill'),
      feedback: root.querySelector('#hud-feedback'),
      banner: root.querySelector('#hud-banner'),
    };
  }

  bind(engine) {
    engine.on('hud', (s) => this.#onHud(s));
    engine.on('score', (s) => this.#onScore(s));
    engine.on('levelup', (s) => this.#onLevelUp(s));
    engine.on('gameover', (s) => this.#onGameOver(s));
    engine.on('capped', (s) => this.#onCapped(s));
    engine.on('round', () => this.#clearFeedback());
  }

  #onHud(s) {
    this.#el.level.textContent = `LVL ${s.level}`;
    this.#el.xpFill.style.width = `${Math.round(s.progress * 100)}%`;
    this.#el.streak.textContent = s.armed ? `STREAK ${s.streak} ×1.5` : `STREAK ${s.streak}`;
    this.#el.streak.classList.toggle('armed', s.armed);
    this.#el.healthFill.style.width = `${Math.round((s.health / s.healthMax) * 100)}%`;
    this.#el.healthFill.classList.toggle('low', s.health <= 30);
  }

  #onScore(s) {
    const sign = s.xp >= 0 ? '+' : '';
    this.#el.feedback.textContent = `${TIER_LABEL[s.tier]}  ${sign}${s.xp} XP`;
    this.#el.feedback.className = `feedback ${TIER_CLASS[s.tier]}`;
  }

  #onLevelUp(s) {
    this.#banner(`LEVEL ${s.level}`, 1600);
  }

  // Free-tier ceiling reached (browser build only — the plugin is uncapped).
  // A non-blocking conversion nudge; the run keeps playing at the cap level.
  #onCapped(s) {
    this.#banner(`FREE CAP · LVL ${s.cap}`, 2200);
    if (this.#el.feedback) {
      this.#el.feedback.textContent = `Get the plugin for levels ${s.cap + 1}–20 + your own audio`;
      this.#el.feedback.className = 'feedback TierGood';
    }
  }

  #onGameOver(s) {
    this.#el.banner.innerHTML =
      `<div class="go-title TierMiss">GAME OVER</div>` +
      `<div class="go-sub">Reached level ${s.level} — press SPACE for a fresh coin</div>`;
    this.#el.banner.classList.add('show');
  }

  #clearFeedback() {
    this.#el.feedback.textContent = '';
    this.#el.banner.classList.remove('show');
  }

  #banner(text, ms) {
    this.#el.banner.innerHTML = `<div class="go-title">${text}</div>`;
    this.#el.banner.classList.add('show');
    setTimeout(() => this.#el.banner.classList.remove('show'), ms);
  }
}
