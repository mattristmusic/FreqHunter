/*
    Parity gate: the shared front-end's frozen game logic (web/src/logic) must
    reproduce the SAME fixtures as the canonical C++ (app/Source/GameLogic.h) and
    the server recompute (server/src/game) — server/test/fixtures/rng-v1.json.

    This is what makes "the plugin gameplay is synchronous with the web version"
    a guarantee rather than a hope: one rng/scoring contract, three
    implementations, one fixture file.

    Run: node web/test/parity.test.mjs   (zero deps; node's built-in assert)
*/

import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

import { splitmix64, SeededTargetSequence, targetSequence, parseSeedHex } from '../src/logic/rng.mjs';
import { speedRunLevelForTarget, speedRunTargetScore, survivalStep, HEALTH_MAX } from '../src/logic/scoring.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const fixture = JSON.parse(
  readFileSync(join(here, '../../server/test/fixtures/rng-v1.json'), 'utf8')
);
const survivalFixture = JSON.parse(
  readFileSync(join(here, '../../server/test/fixtures/survival-v1.json'), 'utf8')
);

let checks = 0;
const REL = 1e-9;
const ABS = 1e-9;

function approxRel(actual, expected, label) {
  const ok = Math.abs(actual - expected) <= REL * Math.max(1, Math.abs(expected));
  assert.ok(ok, `${label}: ${actual} != ${expected} (rel ${REL})`);
  checks++;
}
function approxAbs(actual, expected, label) {
  assert.ok(Math.abs(actual - expected) <= ABS, `${label}: ${actual} != ${expected} (abs ${ABS})`);
  checks++;
}

// 1) splitmix64 streams — bit-exact (BigInt).
for (const stream of fixture.splitmix64Streams) {
  let state = parseSeedHex(stream.initialState);
  stream.outputs.forEach((expected, i) => {
    const { value, state: next } = splitmix64(state);
    assert.equal(value.toString(), expected, `splitmix64 ${stream.initialState}[${i}]`);
    state = next;
    checks++;
  });
}

// 2) Target sequences — octave-uniform + 1/3-octave de-dup, in order.
for (const seq of fixture.targetSequences) {
  const seed = parseSeedHex(seq.seed);
  const got = targetSequence(seed, seq.targetsHz.length, {
    minHz: fixture.bounds.minTargetHz,
    maxHz: fixture.bounds.maxTargetHz,
  });
  seq.targetsHz.forEach((expected, i) => {
    approxRel(got[i], expected, `target ${seq.seed}[${i}]`);
  });
  // and the streaming API agrees with the batch API
  const live = new SeededTargetSequence(seed, {
    minHz: fixture.bounds.minTargetHz,
    maxHz: fixture.bounds.maxTargetHz,
  });
  seq.targetsHz.forEach((expected, i) => {
    approxRel(live.next(), expected, `live target ${seq.seed}[${i}]`);
  });
}

// 3) Speed Run scoring.
if (fixture.speedRun) {
  const sr = fixture.speedRun;

  // 3a) The level ramp: even sweep of the 20-level curve, ending on L20.
  sr.rampLevels.forEach((expected, i) => {
    assert.equal(
      speedRunLevelForTarget(i + 1, sr.numTargets),
      expected,
      `speedRun rampLevels[${i}]`
    );
    checks++;
  });

  // 3b) Per-row board score (tier × levelWeight × speed bonus).
  sr.targetScores.forEach((ts, i) => {
    approxAbs(speedRunTargetScore(ts.tier, ts.level, ts.tCommitMs), ts.score, `speedRun score [${i}]`);
  });
}

// 4) Survival scoring loop — score / streak / level-up / health, per case.
for (const c of survivalFixture.cases) {
  let state = { level: c.start.level, xpIntoLevel: c.start.xpIntoLevel, score: 0, streak: 0, health: HEALTH_MAX };
  for (const tier of c.tiers) state = survivalStep(state, tier);
  assert.equal(state.score, c.expect.score, `survival "${c.label}" score`);
  assert.equal(state.level, c.expect.level, `survival "${c.label}" level`);
  assert.equal(state.xpIntoLevel, c.expect.xpIntoLevel, `survival "${c.label}" xpIntoLevel`);
  assert.equal(state.health, c.expect.health, `survival "${c.label}" health`);
  assert.equal(state.health <= 0, c.expect.gameOver, `survival "${c.label}" gameOver`);
  checks += 5;
}

console.log(`web/logic parity vs rng-v1.json + survival-v1.json: OK (${checks} assertions)`);
