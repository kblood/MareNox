// A war alone goes through net/ (docs/MULTIPLAYER.md): the same checksums on every tick as the war the core gives when it is
// ticked and ordered directly, and an order given between two ticks is carried out just before the next one.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadCore, ORDER } from '../core.js';

const WAR = { a: 0, b: 1, map: 0, front: 7, seed: 7921, watch: true };
const MASK_ALL = [0xff, 0xff, 0xff, 0xff, 0xff];   // units 0 to 39 of the slot: all of them, as a mask

test('alone, a war with no orders has the checksums of the directly ticked war', async () => {
  const direct = await loadCore(), net = await loadCore();
  direct.trial(WAR);
  net.trial(WAR);
  assert.ok(net.netAlone(0, WAR.front));
  for (let i = 0; i < 1500; i++) {
    assert.equal(net.checksum(), direct.checksum(), `tick ${i}`);
    direct.tick();
    assert.equal(net.netStep(i * 100), 1, `step ${i} ran`);
  }
  assert.equal(net.checksum(), direct.checksum(), 'after 1500 ticks');
});

test('alone, an order given between ticks is carried out just before the next tick, as the core gives it', async () => {
  const direct = await loadCore(), net = await loadCore(), still = await loadCore();
  direct.trial(WAR);
  net.trial(WAR);
  still.trial(WAR);
  net.netAlone(0, WAR.front);
  // 40 units of slot 0: the ones alive are taken, as link_do takes them; the directly ordered war does the same by hand
  const x = 12, y = 14;
  for (let t = 0; t < 300; t++) {
    if (t % 50 === 3) {
      for (let u = 0; u < direct.UPS; u++) if (direct.u_hp[u]) direct.order(u, ORDER.MOVE, x, y);
      assert.ok(net.netOrder({ code: 1, mask: MASK_ALL, x, y }), 'the order is taken');
    }
    direct.tick();
    assert.equal(net.netStep(t * 100), 1);
    assert.equal(net.checksum(), direct.checksum(), `tick ${t} after the order`);
    if (t === 299) assert.notEqual(net.checksum(), still.checksum(), 'the orders changed the war (so the test can tell)');
    still.tick();
  }
});

test('the answer to an order comes after its step, as an event', async () => {
  const net = await loadCore();
  net.trial(WAR);
  net.netAlone(0, WAR.front);
  net.netEvents();                                   // the news that the war began
  net.netOrder({ code: 4, what: 0, kind: 0, x: 3, y: 3 });   // a build: the answer is an event, whatever the war says
  assert.deepEqual(net.netEvents().filter((e) => e.type === 1), [], 'no answer before the step has run');
  net.netStep(0);
  const done = net.netEvents().filter((e) => e.type === 1);
  assert.equal(done.length, 1, 'one answer after the step');
  assert.equal(done[0].code, 4);
  assert.equal(done[0].x, 3);
  assert.equal(done[0].y, 3);
});
