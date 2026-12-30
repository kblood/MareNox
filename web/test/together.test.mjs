// Two people in one war, on two real cores (loadCore twice) joined through the real relay (relay/server.js on 127.0.0.1):
// node --test web/test/together.test.mjs. Node has WebSocket and the relay is ours, so no browser is needed.
// The step clock is virtual here: each turn moves the time by one step (100 ms), and the sessions take what has come from the relay
// in real time between the turns. The relay's rate limits are lifted for the tests (a step a tenth of a second is 10 bundles a second
// per seat, and the tests run faster than the game does); the silence before a seat may be closed is 200 ms instead of 10 s.
import test from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { loadCore, NET } from '../core.js';
import { Together } from '../together.mjs';

const require = createRequire(import.meta.url);
const { createRelay } = require('../../relay/server.js');

const LIMITS = { TURNS_MESSAGES_PER_SECOND: 100000, TURNS_BYTES_PER_SECOND: 100000000, SEAT_SILENT_CLOSE_MS: 200 };
const DUEL = { war: NET.WAR_DUEL, map: 1, side0: 0, side1: 1, slot0: 0, slot1: 1, level: 1 };
const SHARED = { war: NET.WAR_SHARED, map: 1, side0: 0, side1: 1, slot0: 0, slot1: 0, level: 1 };
const N = NET.NEWS;

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(pred, ms, label) {
  const end = Date.now() + ms;
  while (!pred()) {
    if (Date.now() > end) throw new Error('timeout: ' + label);
    await sleep(2);
  }
}
// a small random number source, so that a failing test plays the same orders again
function rng(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s + 0x6d2b79f5) >>> 0;
    let t = s;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
function memStore(init = {}) {
  const m = new Map(Object.entries(init));
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k), _m: m };
}

// the relay for one test, and every player of the test is stopped before it ends
async function withRelay(fn) {
  const relay = createRelay({ logSink: () => {}, limits: LIMITS });
  const port = await relay.listen(0);
  const players = [];
  const ctx = { url: `ws://127.0.0.1:${port}/relay`, clock: { t: 100000 }, players };
  try {
    await fn(ctx);
  } finally {
    for (const p of players) p.t.halt();
    await sleep(20);
    await relay.close();
  }
}

async function player(ctx, { name = '', store = memStore(), fingerprint = null } = {}) {
  const core = await loadCore();
  const p = { name, core, store, news: [], done: [], sums: new Map(), refusedBy: null, full: 0 };
  p.t = new Together({
    core, url: ctx.url, store, now: () => ctx.clock.t, wireNow: () => Date.now(), fingerprint,
    beat: () => ({ stop() {} }),                 // the test turns the clock itself (web/together.mjs takes a beat if one is given)
    onNews: (e) => {
      if (e.kind === 'news') p.news.push(e);
      else if (e.kind === 'done') p.done.push(e);
      else p.events = (p.events || []).concat([e]);
    },
  });
  ctx.players.push(p);
  return p;
}

const has = (p, news, seat) => p.news.some((e) => e.news === news && (seat === undefined || e.seat === seat));
const lastCode = (p) => (p.events || []).filter((e) => e.kind === 'welcome').pop()?.code;
// the news that must not come in a good war. A soft refusal is not one of them: 17 says that a seat is not silent long enough to be
// closed yet, and the page asks again later; 15 says the war cannot start now (net/ keeps the line open for both, as the plan says)
const soft = (e) => e.news === N.REFUSED && (e.value === 15 || e.value === 17);
const bad = (p) => p.news.filter((e) => !soft(e) && (e.news === N.NOT_SAME || e.news === N.BAD_MESSAGE || e.news === N.ROOM_OVER || e.news === N.REFUSED))
  .map((e) => `news ${e.news} seat ${e.seat} value ${e.value}`);
const failures = (p) => (p.events || []).filter((e) => ['full', 'nostart', 'long', 'gave_up', 'failed'].includes(e.kind)).map((e) => e.kind);

// one turn: the clock moves a step, the random orders are given, the sessions run what is due, and the sums are looked at
async function turn(ctx, players, r, { orders = true } = {}) {
  ctx.clock.t += 100;
  for (const p of players) {
    if (orders && r() < 0.6) giveRandom(p, r);
    p.t.pump();
  }
  await sleep(1);
  for (const p of players) {
    const s = p.core.netSteps();
    if (s > 0 && s % 10 === 0 && !p.sums.has(s)) p.sums.set(s, p.core.checksum32());
  }
}

// a random move or attack, for units anywhere in the seat's slot: the core refuses what is not the seat's, as it does for everybody
function giveRandom(p, r) {
  const mask = [0, 0, 0, 0, 0].map(() => Math.floor(r() * 256) & Math.floor(r() * 256));
  const x = 2 + Math.floor(r() * 27), y = 2 + Math.floor(r() * 27);
  const code = r() < 0.7 ? 1 : 2;
  p.t.order({ code, mask, x, y });
  p.orders = (p.orders || 0) + 1;
}

// steps of a war until every player who is still in it has reached the target, with the turns of the clock
async function playTo(ctx, players, target, r, { orders = true, limit = 20000 } = {}) {
  for (let i = 0; i < limit; i++) {
    if (players.every((p) => p.core.netSteps() >= target)) return;
    await turn(ctx, players, r, { orders });
  }
  throw new Error('the war did not reach step ' + target + ': ' + players.map((p) => p.core.netSteps()).join(', '));
}

// the sums both players took at the same step are equal, and there are as many of them as the steps ask for
function assertSame(a, b, target, { minCompared = Math.floor(target / 10) - 2 } = {}) {
  let compared = 0;
  for (const [step, sum] of a.sums) {
    if (!b.sums.has(step)) continue;
    compared++;
    assert.equal(b.sums.get(step), sum, `sum at step ${step}`);
  }
  assert.ok(compared >= minCompared, `compared ${compared} sums, want ${minCompared}`);
}

// a room made by a and joined by b, both ready, and the war begun by a with the settings given
async function startRoom(ctx, a, b, settings) {
  a.t.make();
  await until(() => lastCode(a), 5000, 'the room made');
  b.t.join(lastCode(a));
  await until(() => (b.events || []).some((e) => e.kind === 'welcome'), 5000, 'the room joined');
  await until(() => has(a, N.JOINED, 1), 5000, 'joined seen by the maker');
  a.t.ready(true);
  b.t.ready(true);
  await until(() => a.news.some((e) => e.news === N.READY && e.seat === 1 && e.value === 1) &&
    b.news.some((e) => e.news === N.READY && e.seat === 0 && e.value === 1), 5000, 'both ready');
  assert.ok(a.t.begin(settings), 'the war begins');
  await until(() => has(a, N.STARTED) && has(b, N.STARTED), 5000, 'both started');
}

test('a duel through the relay: make, join by code, ready, start, 400 steps with random orders from both, equal sums', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, { name: 'A' }), b = await player(ctx, { name: 'B' });
    const r = rng(11);
    await startRoom(ctx, a, b, DUEL);
    const before = a.core.checksum32();
    await playTo(ctx, [a, b], 400, r);
    assert.deepEqual(bad(a), [], 'no bad news for A');
    assert.deepEqual(bad(b), [], 'no bad news for B');
    assert.deepEqual(failures(a), [], 'no failures for A');
    assert.deepEqual(failures(b), [], 'no failures for B');
    assert.ok(a.orders > 100 && b.orders > 100, 'both gave orders');
    assert.notEqual(a.core.checksum32(), before, 'the war moved');
    assertSame(a, b, 400);
    assert.equal(a.core.checksum32(), b.core.checksum32(), 'equal at the end');
  });
});

test('a line cut in the middle of the war comes back by the journal, and the war goes on alike', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, { name: 'A' }), b = await player(ctx, { name: 'B' });
    const r = rng(23);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 150, r);
    b.t.wire.ws.close();                         // the line goes; B's engine waits and the wire tries again after 1 s
    await until(() => has(b, N.CAUGHT_UP) && b.t.wire.ws, 15000, 'B back in the war');
    await playTo(ctx, [a, b], 330, r);
    assert.deepEqual(bad(a), [], 'no bad news for A');
    assert.deepEqual(bad(b), [], 'no bad news for B');
    assert.ok(has(b, N.GONE, 0) || has(a, N.GONE, 1), 'the other side saw the line go');
    assertSame(a, b, 330, { minCompared: 20 });
  });
});

test('a reloaded page comes back with the code and secret it kept in its store', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, { name: 'A' });
    const storeB = memStore();
    const b = await player(ctx, { name: 'B', store: storeB });
    const r = rng(31);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 120, r);
    assert.ok(storeB.getItem('marenox-room'), 'the room is in the store');
    b.t.halt();                                  // the page is gone: nothing of B runs any more
    const b2 = await player(ctx, { name: 'B again', store: storeB });
    assert.ok(b2.t.resume(), 'the page finds its room');
    await until(() => has(b2, N.CAUGHT_UP), 15000, 'B2 caught up');
    // B2 ran the steps up to here from the journal in one go: its own sums of those steps are not looked at here (the engine
    // compares every sum of the journal with A's anyway); the sums after that point are compared one by one
    const caught = b2.core.netSteps();
    assert.ok(caught >= 100, 'B2 came back with the war at ' + caught);
    await playTo(ctx, [a, b2], 260, r);
    assert.deepEqual(bad(a).concat(bad(b2)), [], 'no bad news');
    assertSame(a, b2, 260, { minCompared: Math.floor((260 - caught) / 10) - 1 });
  });
});

test('a seat that leaves is closed after its silence, and the computer takes the slot: the war goes on', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, { name: 'A' }), b = await player(ctx, { name: 'B' });
    const r = rng(47);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 60, r);
    b.t.halt();                                  // B is gone for good: no line, no tries
    let asked = 0, ordered = false, other = -1;
    for (let i = 0; i < 20000 && !ordered; i++) {
      // the page asks the relay to close B once B has been silent for ten seconds (the engine's own time); then it orders the computer
      if (!has(a, N.CLOSED, 1) && i % 20 === 0 && a.t.closeSeat(1)) asked++;
      if (has(a, N.CLOSED, 1) && !ordered) {
        // the relay's draw may have put A on slot 1: B's slot is the other one, whichever it is
        other = 1 - a.core.netMySlot();
        assert.ok(a.t.computerFor(other, 1), 'the computer order is taken');
        ordered = true;
      }
      await turn(ctx, [a], r);
    }
    assert.ok(asked > 0 && ordered, 'the seat was closed and the computer ordered');
    // the order runs at its step: the clock goes on until the news says the computer has the slot
    for (let i = 0; i < 2000 && !a.news.some((e) => e.news === N.COMPUTER && e.value === other); i++) await turn(ctx, [a], r);
    assert.ok(a.news.some((e) => e.news === N.COMPUTER && e.value === other), 'the computer took the slot of B');
    const from = a.core.netSteps();
    await playTo(ctx, [a], from + 150, r);
    assert.equal(a.core.netMySlot() === other ? 1 : 0, 0, 'A is not the slot the computer took');
    assert.deepEqual(bad(a), [], 'no bad news for A');
    assert.deepEqual(failures(a), [], 'no failures for A');
  });
});

test('the shared side: two seats on slot 0 against the computer, 200 steps with random orders, equal sums', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, { name: 'A' }), b = await player(ctx, { name: 'B' });
    const r = rng(59);
    await startRoom(ctx, a, b, SHARED);
    await playTo(ctx, [a, b], 200, r);
    assert.deepEqual(bad(a), [], 'no bad news for A');
    assert.deepEqual(bad(b), [], 'no bad news for B');
    assert.deepEqual(failures(a).concat(failures(b)), [], 'no failures');
    assert.equal(a.core.netMySlot(), 0, 'A plays slot 0');
    assert.equal(b.core.netMySlot(), 0, 'B plays slot 0');
    assertSame(a, b, 200);
  });
});

test('a wrong fingerprint is refused, and the page does not try again', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, { name: 'A' });
    const b = await player(ctx, { name: 'B', fingerprint: (a.core.fingerprint() + 1) >>> 0 });
    a.t.make();
    await until(() => lastCode(a), 5000, 'the room made');
    b.t.join(lastCode(a));
    await until(() => has(b, N.REFUSED), 5000, 'B refused');
    assert.equal(b.news.find((e) => e.news === N.REFUSED).value, 3, 'refused for the rules');
    assert.equal(b.t.wire.stopped, true, 'the wire stopped');
    await sleep(300);
    assert.equal(b.t.wire.ws, null, 'no second try');
  });
});

test('a wrong code is refused, and the page does not try again', async () => {
  await withRelay(async (ctx) => {
    const b = await player(ctx, { name: 'B' });
    b.t.join('ZZZZZZ');
    await until(() => has(b, N.REFUSED), 5000, 'B refused');
    assert.equal(b.news.find((e) => e.news === N.REFUSED).value, 4, 'there is no room with that code');
    assert.equal(b.t.wire.stopped, true, 'the wire stopped');
  });
});

test('an outgoing queue that is full says so by an event, and a message too long for the page is refused', async () => {
  const core = await loadCore();
  // a hello is 35 bytes with its length: 65536 bytes take about 1870 of them; the page never let them pile up like this
  for (let i = 0; i < 2000; i++) core.netMeet({ mode: NET.JOIN, code: 'ABCDEF', language: 0, fingerprint: 7, now: 0 });
  const out = core.netOut();
  assert.ok(out.length > 1800 && out.length < 1900, `${out.length} messages kept`);
  assert.ok(out.every((m) => m[0] === 1 && m.length === 33), 'each kept message is a whole hello');
  assert.ok(core.netOutFull() > 0, 'the rest were counted');
  const full = core.netEvents().filter((e) => e.type === NET.EVENT.FULL);
  assert.ok(full.length > 0, 'and said by an event');
  assert.equal(core.netMessage(new Uint8Array(16449), 0), false, 'a message longer than the page takes is refused');
  assert.equal(core.netMessage(new Uint8Array(16448), 0), true, 'the longest one is taken');
});

// the computer's clock set back an hour (or jumping) must not stop a war together: the war's own clock only goes forward
test('the war clock is not the wall clock: a wall clock set back an hour does not stop the war', async () => {
  const real = Date.now;
  const t = new Together({ core: {}, url: null, fingerprint: 'x', store: memStore() });   // no relay: the clock alone is looked at
  const a = t.now();
  Date.now = () => real() - 3600 * 1000;
  try {
    await sleep(20);
    const b = t.now();
    assert.ok(b >= a, 'the clock went back: ' + a + ' then ' + b);
    assert.ok(b - a >= 10, 'the clock did not move: ' + (b - a));
  } finally {
    Date.now = real;
  }
});
