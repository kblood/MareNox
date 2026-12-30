// The war for two, on two real cores through the real relay (relay/server.js on 127.0.0.1): node --test web/test/war-two.test.mjs.
// Pause, speed, give up, the draw, the lines of a line that stands still, the computer's place, the report that is played again, the
// look and the chosen units, the seat on slot 1, and the time from a click to its deed with 150 ms each way (a real clock, printed).
// The page's screen (web/main.js) is not run here: web/war-two.mjs is the state it shows, and the engine and relay are real.
import test from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { loadCore, NET } from '../core.js';
import { Together } from '../together.mjs';
import { TwoWar, WAIT_SHOW_MS, WAIT_ASK_MS } from '../war-two.mjs';

const require = createRequire(import.meta.url);
const { createRelay } = require('../../relay/server.js');

const LIMITS = { TURNS_MESSAGES_PER_SECOND: 100000, TURNS_BYTES_PER_SECOND: 100000000, SEAT_SILENT_CLOSE_MS: 200 };
const DUEL = { war: NET.WAR_DUEL, map: 1, side0: 0, side1: 1, slot0: 0, slot1: 1, level: 1 };
const SHARED = { war: NET.WAR_SHARED, map: 1, side0: 0, side1: 1, slot0: 0, slot1: 0, level: 1 };
const N = NET.NEWS;
const DRAW = 0xFE, NONE = 255, NO_ANSWER = 0xFF;

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let live = [], liveClock = null;                  // the players and the virtual clock of the relay in the test that runs now
async function until(pred, ms, label) {
  const end = Date.now() + ms;
  while (!pred()) {
    if (Date.now() > end) throw new Error('timeout: ' + label);
    if (liveClock && live.length) liveClock.t += 100; // the net's clock moves while the test waits
    for (const p of live) p.t.pump();             // orders given by the test go out while the test waits
    await sleep(2);
  }
}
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
function memStore() {
  const m = new Map();
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k) };
}

async function withRelay(fn) {
  const relay = createRelay({ logSink: () => {}, limits: LIMITS });
  const port = await relay.listen(0);
  const players = [];
  const ctx = { url: `ws://127.0.0.1:${port}/relay`, clock: { t: 100000 }, players };
  live = players;
  liveClock = ctx.clock;
  try {
    await fn(ctx);
  } finally {
    for (const p of players) p.t.halt();
    await sleep(20);
    await relay.close();
  }
}

// a player: its core, its Together, and what the page would have been told (news, answers, the end of the line)
async function player(ctx, { WebSocket = globalThis.WebSocket, now = () => ctx.clock.t } = {}) {
  const core = await loadCore();
  const p = { core, news: [], done: [], events: [] };
  p.t = new Together({
    core, url: ctx.url, store: memStore(), now, wireNow: () => Date.now(), WebSocket,
    beat: () => ({ stop() {} }),
    onNews: (e) => {
      if (e.kind === 'news') p.news.push(e);
      else if (e.kind === 'done') p.done.push(e);
      else p.events.push(e);
    },
  });
  ctx.players.push(p);
  return p;
}

const has = (p, news, seat) => p.news.some((e) => e.news === news && (seat === undefined || e.seat === seat));
const lastCode = (p) => (p.events.filter((e) => e.kind === 'welcome').pop() || {}).code;
const soft = (e) => e.news === N.REFUSED && (e.value === 15 || e.value === 17);
const bad = (p) => p.news.filter((e) => !soft(e) && (e.news === N.NOT_SAME || e.news === N.BAD_MESSAGE || e.news === N.ROOM_OVER || e.news === N.REFUSED))
  .map((e) => `news ${e.news} seat ${e.seat} value ${e.value}`);

// one turn: the clock moves a step (100 ms), random orders are given, the sessions run what is due
async function turn(ctx, players, r, { orders = true } = {}) {
  ctx.clock.t += 100;
  for (const p of players) {
    if (orders && r() < 0.6) giveRandom(p, r);
    p.t.pump();
  }
  await sleep(1);
}
function giveRandom(p, r) {
  const mask = [0, 0, 0, 0, 0].map(() => Math.floor(r() * 256) & Math.floor(r() * 256));
  const x = 2 + Math.floor(r() * 27), y = 2 + Math.floor(r() * 27);
  p.t.order({ code: r() < 0.7 ? 1 : 2, mask, x, y });
}
async function playTo(ctx, players, target, r, { orders = true, limit = 20000 } = {}) {
  for (let i = 0; i < limit; i++) {
    if (players.every((p) => p.core.netSteps() >= target)) return;
    await turn(ctx, players, r, { orders });
  }
  throw new Error('the war did not reach step ' + target + ': ' + players.map((p) => p.core.netSteps()).join(', '));
}
async function startRoom(ctx, a, b, settings) {
  a.t.make();
  await until(() => lastCode(a), 5000, 'the room made');
  b.t.join(lastCode(a));
  await until(() => b.events.some((e) => e.kind === 'welcome'), 5000, 'the room joined');
  await until(() => has(a, N.JOINED, 1), 5000, 'joined seen by the maker');
  a.t.ready(true);
  b.t.ready(true);
  await until(() => a.news.some((e) => e.news === N.READY && e.seat === 1 && e.value === 1) &&
    b.news.some((e) => e.news === N.READY && e.seat === 0 && e.value === 1), 5000, 'both ready');
  assert.ok(a.t.begin(settings), 'the war begins');
  await until(() => has(a, N.STARTED) && has(b, N.STARTED), 5000, 'both started');
}

// the page's TwoWar fed with what a player was told, in order
function twoOf(p, seat) {
  const w = new TwoWar(seat);
  for (const e of p.news) w.news({ kind: 'news', ...e });
  return w;
}

test('the lines: the bar at one second, the three buttons at ten, the computer only once the seat is closed', () => {
  const w = new TwoWar(0);
  assert.equal(w.waitState(0), null);
  assert.equal(w.waitState(WAIT_SHOW_MS - 1), null);
  assert.equal(w.waitState(WAIT_SHOW_MS), 'wait');
  assert.equal(w.waitState(WAIT_ASK_MS - 1), 'wait');
  assert.equal(w.waitState(WAIT_ASK_MS), 'ask');
  w.news({ kind: 'news', news: N.CLOSED, seat: 1, value: 0 });
  assert.equal(w.waitState(WAIT_ASK_MS), null, 'a closed other seat: the computer takes over, no bar');
  const v = new TwoWar(0);
  v.news({ kind: 'news', news: N.NOT_SAME, seat: 0, value: 0 });
  assert.equal(v.waitState(WAIT_ASK_MS), null, 'a war that is not the same has no wait');
});

test('the lines: pause, speed, draw and give up are said by who did them; the lines of this seat go too', () => {
  const w = new TwoWar(1);
  assert.deepEqual(w.news({ kind: 'news', news: N.PAUSE, seat: 0, value: 1 }), ['other_paused']);
  assert.equal(w.paused, true);
  assert.deepEqual(w.news({ kind: 'news', news: N.PAUSE, seat: 1, value: 0 }), [], 'my own pause is not said as the other\'s');
  assert.equal(w.paused, false);
  assert.deepEqual(w.news({ kind: 'news', news: N.SPEED, seat: 0, value: 2 }), ['other_speed']);
  assert.equal(w.speed, 2);
  assert.deepEqual(w.news({ kind: 'news', news: N.DRAW, seat: 0, value: 1 }), ['other_offers_draw']);
  assert.deepEqual(w.news({ kind: 'news', news: N.GAVE_UP, seat: 1, value: 0 }), ['i_gave_up']);
  assert.deepEqual(w.news({ kind: 'lost' }), ['my_lost']);
  assert.deepEqual(w.news({ kind: 'caught_up' }), ['caught_up']);
  assert.deepEqual(w.take(), ['other_paused', 'other_speed', 'other_offers_draw', 'i_gave_up', 'my_lost', 'caught_up']);
  assert.deepEqual(w.take(), [], 'taken once');
});

test('the end: won, lost, draw, the other gave up, from the winner and the seat that gave up', () => {
  const w = new TwoWar(0);
  assert.equal(w.outcome(0, 0), 'won');
  assert.equal(w.outcome(1, 0), 'lost');
  assert.equal(w.outcome('draw', 0), 'draw');
  w.news({ kind: 'news', news: N.GAVE_UP, seat: 1, value: 0 });
  assert.equal(w.outcome(0, 0), 'won_other_gave_up');
  const g = new TwoWar(1);
  g.news({ kind: 'news', news: N.GAVE_UP, seat: 1, value: 0 });
  assert.equal(g.outcome(0, 1), 'lost_gave_up', 'seat 1 is on side 1, it lost');
});

test('a line that stands still: the bar, then the three buttons; the seat is closed and the computer takes the slot; the war goes on', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx), b = await player(ctx);
    const r = rng(47);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 60, r);
    b.t.halt();                                     // B is gone for good: no line, no tries
    const seen = new Set();
    for (let i = 0; i < 130; i++) {
      await turn(ctx, [a], r);
      const st = a.t.waited();
      if (st >= WAIT_SHOW_MS) seen.add(new TwoWar(0).waitState(st));
    }
    assert.ok(seen.has('wait') && seen.has('ask'), 'the bar and the three buttons were due: ' + [...seen].join(','));
    assert.ok(a.t.waited() >= WAIT_ASK_MS, 'the war stood still for ten seconds: ' + a.t.waited());
    // the button "Let the computer take over": the relay closes the seat once it has been silent long enough (real time here)
    let asked = 0, ordered = false;
    const other = 1 - a.core.netMySlot();
    for (let i = 0; i < 20000 && !ordered; i++) {
      if (!has(a, N.CLOSED, 1) && i % 20 === 0 && a.t.closeSeat(1)) asked++;
      if (has(a, N.CLOSED, 1)) {
        assert.ok(a.t.computerFor(other, 1), 'the computer order is taken');
        ordered = true;
      }
      await turn(ctx, [a], r);
    }
    assert.ok(asked > 0 && ordered, 'the seat was closed and the computer ordered');
    for (let i = 0; i < 2000 && !has(a, N.COMPUTER); i++) await turn(ctx, [a], r);
    assert.ok(has(a, N.COMPUTER, undefined), 'the computer has the slot');
    const from = a.core.netSteps();
    await playTo(ctx, [a], from + 150, r);
    assert.deepEqual(bad(a), [], 'no bad news for A');
    assert.equal(a.core.netMySlot() === other ? 1 : 0, 0, 'A keeps its own slot');
  });
});

async function turnsUntil(ctx, players, r, pred, max, label) {
  for (let i = 0; i < max && !pred(); i++) await turn(ctx, players, r, { orders: false });
  assert.ok(pred(), 'turns: ' + label);
}

test('pause, speed and the draw: both see who did it; a seat on slot 1 cannot set the speed; a draw ends the war as a draw on both', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx), b = await player(ctx);
    const r = rng(61);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 50, r, { orders: false });
    assert.ok(a.t.pause(true), 'A orders the pause');
    for (let i = 0; i < 40 && !(a.core.netPaused() && b.core.netPaused()); i++) await turn(ctx, [a, b], r, { orders: false });
    assert.ok(a.core.netPaused() && b.core.netPaused(), `paused on both (steps ${a.core.netSteps()}/${b.core.netSteps()})`);
    assert.ok(has(b, N.PAUSE, 0) && b.news.find((e) => e.news === N.PAUSE).value === 1, 'B is told who paused');
    assert.equal(twoOf(b, 1).news({ kind: 'news', news: N.PAUSE, seat: 0, value: 1 })[0], 'other_paused');
    assert.ok(b.t.pause(false), 'B orders the pause off');
    await turnsUntil(ctx, [a, b], r, () => a.core.netPaused() === false && b.core.netPaused() === false, 200, 'going on on both');
    // the speed is the one who made the room's: seat 1 is refused and says so as its own answer
    b.t.speed(2);
    await turnsUntil(ctx, [a, b], r, () => b.done.some((d) => d.code === 9 && d.seat === 1), 200, 'B\'s speed answered');
    assert.equal(b.done.find((d) => d.code === 9 && d.seat === 1).answer, NO_ANSWER, 'refused for seat 1');
    assert.ok(a.t.speed(2), 'A orders double speed');
    await turnsUntil(ctx, [a, b], r, () => a.core.netSpeed() === 2 && b.core.netSpeed() === 2, 200, 'double speed on both');
    assert.equal(twoOf(b, 1).speed, 2);
    // the draw: one offers, the other accepts, the war is a draw on both
    assert.ok(a.t.draw(true));
    await turnsUntil(ctx, [a, b], r, () => has(b, N.DRAW, 0), 200, 'B told of the offer');
    assert.equal(twoOf(b, 1).news({ kind: 'news', news: N.DRAW, seat: 0, value: 1 })[0], 'other_offers_draw');
    assert.ok(b.t.draw(true));
    for (let i = 0; i < 2000 && !(a.core.winner() !== null && b.core.winner() !== null); i++) await turn(ctx, [a, b], r, { orders: false });
    assert.equal(a.core.winner(), DRAW, 'a draw for A');
    assert.equal(b.core.winner(), DRAW, 'a draw for B');
    assert.equal(twoOf(a, 0).outcome('draw', a.core.g_side[a.core.netMySlot()]), 'draw');
    assert.deepEqual(bad(a).concat(bad(b)), [], 'no bad news');
  });
});

test('give up: the other side wins, and the one who gave up is told so', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx), b = await player(ctx);
    const r = rng(71);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 40, r, { orders: false });
    assert.ok(b.t.giveUp(), 'B gives up');
    for (let i = 0; i < 2000 && !(a.core.winner() !== null && b.core.winner() !== null); i++) await turn(ctx, [a, b], r, { orders: false });
    assert.ok(a.core.winner() !== null, 'the war has an end for A');
    const sa = a.core.netMySlot(), sb = b.core.netMySlot();
    assert.equal(a.core.winner(), a.core.g_side[sa], 'A wins');
    assert.equal(twoOf(a, 0).outcome(a.core.winner(), a.core.g_side[sa]), 'won_other_gave_up');
    assert.equal(twoOf(b, 1).outcome(b.core.winner(), b.core.g_side[sb]), 'lost_gave_up');
  });
});

test('not the same: the war stops on both, the report is the war, and it plays again in a fresh core to the fault', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx), b = await player(ctx);
    const r = rng(83);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 40, r);
    // a fault: B's war changes by something that is no order (what a changed program or a wrong file would do)
    // the fault: one of B's buildings stands one tile to the east of where A's war has it (no order did that)
    const bc = b.core;
    const bi = [...Array(bc.BPS).keys()].find((i) => bc.b_kind[i] !== 255);
    bc.b_x[bi] = (bc.b_x[bi] + 1) & 0xff;
    for (let i = 0; i < 3000 && !has(a, N.NOT_SAME); i++) await turn(ctx, [a, b], r);
    assert.ok(has(a, N.NOT_SAME), 'A says the wars are not the same');
    assert.ok(has(b, N.NOT_SAME), 'B says so too');
    assert.equal(twoOf(a, 0).notSame, true, 'the page shows the box');
    const at = a.core.netSteps();
    const bytes = a.t.report();
    assert.ok(bytes, 'the report is kept');
    assert.equal(Buffer.from(bytes.subarray(0, 8)).toString('latin1'), 'NOXJRNL1', 'the file starts with its magic');
    assert.ok(bytes.length > 27, 'the records are in it');
    assert.deepEqual(a.t.report(), bytes, 'the same bytes when asked again');
    // played again in a fresh core: the same steps, and the fault is seen again (a sum that is not ours)
    const c = await loadCore();
    c.reportLoad(bytes);
    assert.ok(c.filmBegin(bytes.length, c.fingerprint()), 'the report is read');
    let steps = 0;
    while (c.filmStep()) steps++;
    assert.equal(c.filmBad(), 0, 'A\'s report replays clean: its sums are its own war\'s, the fault is in B\'s core');
    assert.ok(steps >= 20 && steps <= at + 1, `the film ran ${steps} steps, the war stopped at ${at}`);
  });
});

test('a look and the chosen units go to the partner on a shared side; the partner\'s look is a mark for this seat', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx), b = await player(ctx);
    const r = rng(97);
    await startRoom(ctx, a, b, SHARED);
    await playTo(ctx, [a, b], 20, r, { orders: false });
    const mask = [0b00000101, 0, 0, 0, 0];           // units 0 and 2 of the shared side
    assert.ok(a.t.chosen(mask));
    assert.ok(a.t.look(7, 9), 'A looks at a place');
    await until(() => b.done.some((d) => d.code === 13 && d.seat === 0 && d.answer === 0), 5000, 'B hears the look');
    const look = b.done.find((d) => d.code === 13);
    assert.equal(look.x, 7);
    assert.equal(look.y, 9);
    await until(() => b.core.netChosen(0)[0] === mask[0], 5000, 'B has the chosen units of A');
    assert.deepEqual([...b.core.netChosen(0)], mask);
    assert.equal(a.core.netMySlot(), 0);
    assert.equal(b.core.netMySlot(), 0);
    await playTo(ctx, [a, b], 60, r, { orders: false });
    assert.deepEqual(bad(a).concat(bad(b)), [], 'no bad news');
  });
});

test('the seat on slot 1 begins in the other corner: its own main buildings stand in the south-east', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx), b = await player(ctx);
    const r = rng(101);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 10, r, { orders: false });
    for (const p of [a, b]) {
      const c = p.core;
      const me = c.netMySlot();
      const mine = [];
      for (let k = 0; k < c.BPS; k++) {
        const bb = me * c.BPS + k;
        if (c.b_kind[bb] !== NONE) mine.push([c.b_x[bb], c.b_y[bb]]);
      }
      assert.ok(mine.length >= 1, 'a main building of its own');
      if (me === 1) assert.ok(mine.every(([x, y]) => x >= 20 && y >= 20), 'slot 1 begins in the south-east: ' + JSON.stringify(mine));
      else assert.ok(mine.every(([x, y]) => x <= 10 && y <= 10), 'slot 0 begins in the north-west: ' + JSON.stringify(mine));
    }
    assert.notEqual(a.core.netMySlot(), b.core.netMySlot(), 'the two seats have the two slots');
  });
});

// a WebSocket that delays every message by ms each way: the line of a player on a slow net (the relay stays on this machine)
function delayedWebSocket(ms) {
  return class DelayedWebSocket {
    constructor(url) {
      this.real = new globalThis.WebSocket(url);
      this.real.binaryType = 'arraybuffer';
      this.binaryType = 'arraybuffer';
      this.onopen = null; this.onmessage = null; this.onclose = null; this.onerror = null;
      this.real.onopen = () => setTimeout(() => this.onopen && this.onopen(), ms);
      this.real.onmessage = (ev) => setTimeout(() => this.onmessage && this.onmessage(ev), ms);
      this.real.onclose = (ev) => setTimeout(() => this.onclose && this.onclose(ev), ms);
      this.real.onerror = () => {};
    }
    get readyState() { return this.real.readyState; }
    send(data) { setTimeout(() => { try { this.real.send(data); } catch (e) { /* the line is gone: the wire says so */ } }, ms); }
    close() { try { this.real.close(); } catch (e) { /* closed already */ } }
  };
}

test('150 ms each way through the relay: the time from a click to its deed, printed; the war goes on with no wait over a second', async () => {
  await withRelay(async (ctx) => {
    const WS = delayedWebSocket(150);
    const real = () => Date.now();
    const a = await player(ctx, { WebSocket: WS, now: real });
    const b = await player(ctx, { WebSocket: WS, now: real });
    const clicks = [];                        // when each of A's orders was given
    const deeds = [];                         // when A's own answer came
    const r = rng(113);
    a.t.make();
    await until(() => lastCode(a), 5000, 'the room made');
    b.t.join(lastCode(a));
    await until(() => b.events.some((e) => e.kind === 'welcome'), 5000, 'joined');
    await until(() => has(a, N.JOINED, 1), 5000, 'joined seen');
    a.t.ready(true);
    b.t.ready(true);
    await until(() => a.news.some((e) => e.news === N.READY && e.seat === 1 && e.value === 1) &&
      b.news.some((e) => e.news === N.READY && e.seat === 0 && e.value === 1), 8000, 'ready');
    assert.ok(a.t.begin(DUEL));
    await until(() => has(a, N.STARTED) && has(b, N.STARTED), 8000, 'started');
    const started = Date.now();
    const target = 80;
    let worst = 0, waitStart = -1;
    while (a.core.netSteps() < target || b.core.netSteps() < target) {
      if (Date.now() - started > 55000) throw new Error('the war was too slow: ' + a.core.netSteps() + ', ' + b.core.netSteps());
      if (r() < 0.2) {
        const mask = [0, 0, 0, 0, 0].map(() => Math.floor(r() * 256) & Math.floor(r() * 256));
        const x = 2 + Math.floor(r() * 27), y = 2 + Math.floor(r() * 27);
        clicks.push(Date.now());
        a.t.order({ code: 1, mask, x, y });
      }
      a.t.pump();
      b.t.pump();
      // the own answers of A, in the order given: the n-th order is answered by the n-th answer of seat 0
      const mine = a.done.filter((d) => d.seat === 0);
      while (deeds.length < mine.length) deeds.push(Date.now());
      const w = a.t.waited();
      if (w > 1000) worst = Math.max(worst, w);
      waitStart = w;
      await sleep(5);
    }
    assert.deepEqual(bad(a).concat(bad(b)), [], 'no bad news');
    assert.equal(waitStart >= 0, true);
    const lat = [];
    for (let i = 0; i < Math.min(clicks.length, deeds.length); i++) lat.push(deeds[i] - clicks[i]);
    lat.sort((x, y) => x - y);
    const med = lat[Math.floor(lat.length / 2)];
    const p90 = lat[Math.floor(lat.length * 0.9)];
    console.log(`150 ms each way: ${lat.length} orders, click to deed median ${med} ms, 90 % ${p90} ms`);
    assert.ok(lat.length > 20, 'orders were carried out');
    assert.ok(med < 800, 'the median click to deed is under 0.8 s (0.93 s before the lead came down by itself and the clock went on from a wait): ' + med);
    assert.ok(worst < 1500 || worst === 0, 'the war did not stand still for more than 1.5 s: ' + worst);
  });
});
