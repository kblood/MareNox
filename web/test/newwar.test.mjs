// A new war starts from nothing: played after another war it has the same checksum on every tick as in a fresh program.
// (A field nox_start forgets makes the machines of a network game differ from the first tick.)
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadCore } from '../core.js';

const TICKS = 1500;
const played = async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, front: 7, seed: 7920, watch: true });
  for (let i = 0; i < 2500 && c.winner() === null; i++) c.tick();
  return c;
};
const same = (fresh, used, what) => {
  for (let i = 0; i <= TICKS; i++) {
    if (used.checksum() !== fresh.checksum()) assert.fail(`${what}: another checksum than in a fresh program at tick ${i}`);
    fresh.tick();
    used.tick();
  }
};

test('a free war after another war is the war of a fresh program', async () => {
  const used = await played();
  for (const [a, b, map, seed] of [[1, 2, 1, 2], [0, 2, 1, 4], [2, 1, 5, 9]]) {
    const fresh = await loadCore();
    for (const c of [fresh, used]) c.trial({ a, b, map, front: 3, seed, watch: true });
    same(fresh, used, `${a}-${b} map ${map}`);
  }
});

test('a mission after another war is the mission of a fresh program', async () => {
  const used = await played();
  for (const n of [0, 7, 17]) {
    const fresh = await loadCore();
    for (const c of [fresh, used]) assert.ok(c.mission(n, 5));
    same(fresh, used, `mission ${n}`);
  }
});
