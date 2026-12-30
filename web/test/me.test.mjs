// The player's slot is a number (me): a war with me = 1 has the computer on slot 0 and the player on slot 1, and the core
// does the same as with me = 0 with the slots turned round. node --test web/test/me.test.mjs (after python web/build.py)
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadCore, ORDER, NONE } from '../core.js';

const WAR = { a: 0, b: 1, map: 0, front: 7, seed: 7921, watch: false };
const MASK_ALL = [0xff, 0xff, 0xff, 0xff, 0xff];   // units 0 to 39 of the player's slot

// how many buildings of a slot stand (the main building counts)
function built(c, slot) {
  let n = 0;
  for (let b = slot * c.BPS; b < slot * c.BPS + c.BPS; b++) if (c.b_kind[b] !== NONE) n++;
  return n;
}

test('me 1: the computer plays slot 0 and builds there; slot 1 (ours) has only its main building', async () => {
  const c = await loadCore();
  assert.equal(c.trial({ ...WAR, me: 1 }), 0, 'the war starts');
  assert.ok(c.netAlone(1, c.front()));
  for (let i = 0; i < 1500; i++) c.netStep(i * 100);     // no orders from us: the computer alone
  assert.equal(built(c, 1), 1, 'our slot 1 has its main building only');
  assert.ok(built(c, 0) > 1, 'the computer on slot 0 has built: ' + built(c, 0));
});

test('me 0 (the same war as before): the computer plays slot 1 and builds there', async () => {
  const c = await loadCore();
  assert.equal(c.trial({ ...WAR, me: 0 }), 0);
  assert.ok(c.netAlone(0, c.front()));
  for (let i = 0; i < 1500; i++) c.netStep(i * 100);
  assert.equal(built(c, 0), 1, 'our slot 0 has its main building only');
  assert.ok(built(c, 1) > 1, 'the computer on slot 1 has built: ' + built(c, 1));
});

test('me 1: an order of ours moves our unit (a unit of slot 1), and the answer comes', async () => {
  const c = await loadCore();
  assert.equal(c.trial({ ...WAR, me: 1 }), 0);
  assert.ok(c.netAlone(1, c.front()));
  // a unit of the side slot 1 plays: the first kind of that side, put on a free tile
  const kind = c.roster.units.findIndex((k) => k.side_index === c.g_side[1]);
  assert.ok(kind >= 0, 'the side has a unit');
  let u = NONE;
  for (let y = 8; y < 30 && u === NONE; y++) for (let x = 8; x < 30 && u === NONE; x++) u = c.putUnit(kind, x, y);
  assert.notEqual(u, NONE, 'a unit is put');
  assert.equal(c.slotOfUnit(u), 1, 'it is slot 1\'s unit');
  c.netEvents();
  assert.ok(c.netOrder({ code: 1, mask: MASK_ALL, x: 12, y: 12 }), 'the order is taken');
  c.netStep(0);
  assert.equal(c.u_mode[u], ORDER.MOVE, 'the unit moves');
  const answers = c.netEvents().filter((e) => e.type === 1);
  assert.equal(answers.length, 1, 'one answer after the step');
});

test('me 1: the fog of our side is slot 1\'s, and it is seen round our main building', async () => {
  const c = await loadCore();
  assert.equal(c.trial({ ...WAR, me: 1 }), 0);
  assert.ok(c.netAlone(1, c.front()));
  for (let i = 0; i < 20; i++) c.netStep(i * 100);
  let mine = 0, theirs = 0;
  for (let b = c.BPS; b < 2 * c.BPS; b++) if (c.b_kind[b] !== NONE) mine = b;
  assert.ok(mine >= c.BPS, 'our main building is in slot 1');
  assert.ok(c.fog(1, c.b_x[mine], c.b_y[mine]) >= 1, 'our main building is seen by slot 1');
  for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] !== NONE) theirs = b + 1;
  assert.ok(theirs >= 1, 'the computer\'s main building is in slot 0');
});
