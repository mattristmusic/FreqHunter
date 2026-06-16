/*
    survival-v1 fixture parity: the server's survivalStep must reproduce the
    same accumulator the C++ (GameLogic.h SurvivalRun) and the web front-end
    (web/src/logic/scoring.mjs survivalStep) pin against — one frozen fixture,
    one survival-scoring contract across all three implementations.
*/

import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { describe, expect, it } from 'vitest';
import { HEALTH_MAX, survivalStep, type SurvivalState, type Tier } from '../src/game/scoringV1.js';

const here = dirname(fileURLToPath(import.meta.url));
const fixture = JSON.parse(readFileSync(join(here, 'fixtures/survival-v1.json'), 'utf8'));

describe('survival-v1 fixture parity', () => {
  for (const c of fixture.cases as Array<any>) {
    it(c.label, () => {
      let state: SurvivalState = {
        level: c.start.level,
        xpIntoLevel: c.start.xpIntoLevel,
        score: 0,
        streak: 0,
        health: HEALTH_MAX,
      };
      for (const tier of c.tiers as Tier[]) state = survivalStep(state, tier);
      expect(state.score).toBe(c.expect.score);
      expect(state.level).toBe(c.expect.level);
      expect(state.xpIntoLevel).toBe(c.expect.xpIntoLevel);
      expect(state.health).toBe(c.expect.health);
      expect(state.health <= 0).toBe(c.expect.gameOver);
    });
  }
});
