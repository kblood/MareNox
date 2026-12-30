// The war together on the page, step 1 of 0.3.0: the look (mark, small map, sound), Esc, the records and the tab, the end box, the wait
// line, a new room on the same page, a computer that takes a slot, and a host that goes before the war. The decisions are in
// web/war-two.mjs (node has no page); the relay and two real cores are used for the rest (the relay on 127.0.0.1 ends with the test).
// Run: node --test web/test/two-screen.test.mjs   (after python web/build.py and python web/scenes-build.py)
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { createRequire } from 'node:module';
import { setupNode } from './viewshot.mjs';
import { loadCore, NET, NONE } from '../core.js';
import { Together } from '../together.mjs';
import { TwoWar, LOOK_MS, LOOK_SOUND, looksOn, playLook, keepsRecord, leaveAsks, escAction, endKeys, waitLine, WAIT_ASK_MS } from '../war-two.mjs';
import { TEXT } from '../texts.js';
import { EFFECT_NAMES, renderEffect } from '../sound-effects.js';

const require = createRequire(import.meta.url);
const { createRelay } = require('../../relay/server.js');
const { makeCanvas } = setupNode();                         // before images.js: its .png imports are loaded through the hook
const { loadImages } = await import('../images.js');
const { createView } = await import('../view.js');

const LIMITS = { TURNS_MESSAGES_PER_SECOND: 100000, TURNS_BYTES_PER_SECOND: 100000000, SEAT_SILENT_CLOSE_MS: 200 };
const DUEL = { war: NET.WAR_DUEL, map: 1, side0: 0, side1: 1, slot0: 0, slot1: 1, level: 1 };
const N = NET.NEWS;

// ---- the decisions, with no page ----

test('a look is a mark for four seconds: shown at 3.9 s, gone at 4 s, and the others stay as they are', () => {
  assert.equal(LOOK_MS, 4000);
  const marks = [{ x: 3, y: 4, t: 1000 }, { x: 5, y: 6, t: 2500 }];
  assert.deepEqual(looksOn(marks, 1000), marks, 'at once: both');
  assert.deepEqual(looksOn(marks, 4999), marks, 'at 3999 ms after the first: both');
  assert.deepEqual(looksOn(marks, 5000), [marks[1]], 'the first is gone at 4000 ms; the second has 2.5 s to go');
  assert.deepEqual(looksOn(marks, 6500), [], 'both gone');
});

test('the partner\'s look plays its sound once, and a sound that is muted or has no audio plays nothing', () => {
  const calls = [];
  const on = { effect: (name, opt) => { calls.push([name, opt]); return true; } };
  const muted = { effect: () => false };          // what web/sound.js says when it is muted or has no audio
  assert.equal(playLook(on), true);
  assert.deepEqual(calls, [[LOOK_SOUND, { near: 0.5 }]], 'the look sound, at half nearness');
  assert.equal(playLook(muted), false, 'muted: nothing starts');
  assert.equal(playLook(null), false, 'no sound at all: no error');
  assert.equal(playLook({}), false, 'a sound without effects: no error');
});

test('the look sound is one of the effects, short, and quieter than the hit', () => {
  assert.ok(EFFECT_NAMES.includes(LOOK_SOUND), 'look_here is in web/sound-effects.js');
  const look = renderEffect(LOOK_SOUND, 22050);
  const hit = renderEffect('hit', 22050);
  // loudness as the ear takes it: the root mean square over the sound (a peak can be one sharp tick)
  const rms = (s) => Math.sqrt(s.samples.reduce((m, v) => m + v * v, 0) / s.samples.length);
  assert.ok(look.seconds <= 0.5, `short: ${look.seconds.toFixed(2)} s`);
  assert.ok(rms(look) > 0.005, 'it is heard');
  assert.ok(rms(look) < rms(hit), `softer than the hit: ${rms(look).toFixed(4)} < ${rms(hit).toFixed(4)}`);
});

test('Esc in a war together: a choice is let go first, else the war\'s menu opens and shuts; never in a war alone or after the war', () => {
  const base = { together: true, over: false };
  assert.equal(escAction({ ...base, holding: true, menuOpen: false }), 'let_go', 'a placing or a choice: let go, the menu stays shut');
  assert.equal(escAction({ ...base, holding: true, menuOpen: true }), 'menu', 'the menu is open: it shuts, even with a choice');
  assert.equal(escAction({ ...base, holding: false, menuOpen: false }), 'menu', 'nothing held: the menu opens');
  assert.equal(escAction({ ...base, holding: false, menuOpen: true }), 'menu', 'the menu shuts');
  assert.equal(escAction({ together: false, over: false, holding: false, menuOpen: false }), 'none', 'a war alone: not this key');
  assert.equal(escAction({ together: true, over: true, holding: false, menuOpen: false }), 'none', 'the war is over: no menu');
});

test('the records and the tab: a war together keeps no record and asks before the tab is left only while it runs', () => {
  assert.equal(keepsRecord({ together: true }), false, 'a war together: no save, no autosave');
  assert.equal(keepsRecord({ together: false }), true, 'a war alone keeps its record');
  assert.equal(keepsRecord(null), true, 'no war: nothing to refuse');
  assert.equal(leaveAsks({ together: true, over: false, running: true }), true, 'running: asks');
  assert.equal(leaveAsks({ together: true, over: 'won', running: false }), false, 'the end box is up: no question');
  assert.equal(leaveAsks({ together: true, over: false, running: false }), false, 'stopped: no question');
  assert.equal(leaveAsks({ together: false, over: false, running: true }), false, 'a war alone: no question here');
  assert.equal(leaveAsks(null), false);
});

test('the end box of a war together offers a new room and the menu; no Again and no Next', () => {
  const keys = endKeys();
  assert.deepEqual(keys, ['two.new_room', 'two.back_menu']);
  for (const k of keys) assert.ok(TEXT[k] && TEXT[k].en && TEXT[k].da, `${k} has English and Danish`);
  assert.equal(TEXT['two.new_room'].en, 'Make a new room');
  assert.equal(TEXT['two.new_room'].da, 'Lav et nyt rum');
  for (const k of keys) assert.ok(!/again|next/i.test(k), k);
});

test('the wait line: coming back, my line lost, the bar with seconds from one second, the three buttons from ten', () => {
  const w = new TwoWar(0);
  assert.deepEqual(waitLine(w, 500, false, 0), { line: null, ask: false }, 'half a second: nothing');
  assert.deepEqual(waitLine(w, 1000, false, 0), { line: { key: 'two.wait', secs: 1 }, ask: false }, 'one second: the bar');
  assert.deepEqual(waitLine(w, 9999, false, 0), { line: { key: 'two.wait', secs: 9 }, ask: false }, 'nine seconds: still the bar');
  assert.deepEqual(waitLine(w, WAIT_ASK_MS, false, 0), { line: { key: 'two.wait', secs: 10 }, ask: true }, 'ten seconds: the buttons');
  assert.deepEqual(waitLine(w, 300, true, 42), { line: { key: 'two.coming_back', n: 42 }, ask: false }, 'coming back: the steps to go');
  w.news({ kind: 'lost' });
  assert.deepEqual(waitLine(w, 300, false, 0), { line: { key: 'two.my_lost' }, ask: false }, 'my line lost: said first');
  w.news({ kind: 'caught_up' });
  assert.equal(waitLine(w, 300, false, 0).line, null, 'caught up: nothing');
  const gone = new TwoWar(0);
  gone.news({ kind: 'news', seat: 1, news: N.CLOSED, value: 0 });
  assert.deepEqual(waitLine(gone, 20000, false, 0), { line: null, ask: false }, 'the other seat is closed: the computer takes over, no bar');
});

test('main.js takes these decisions from web/war-two.mjs (the page is not run in node)', () => {
  const src = fs.readFileSync(new URL('../main.js', import.meta.url), 'utf8');
  for (const name of ['looksOn', 'playLook', 'keepsRecord', 'leaveAsks', 'escAction', 'endKeys', 'waitLine']) {
    assert.match(src, new RegExp('\\b' + name + '\\('), `main.js calls ${name}`);
  }
  assert.match(src, /addMark\(n\.x, n\.y, true\)/, 'the partner\'s look is a mark with the sound');
  assert.match(src, /battle\.ui\.looks = battle\.marks/, 'the small map gets the marks still to show');
  assert.doesNotMatch(src, /battle\.together \|\| battle\.over \|\| battle\.watch/, 'autosave goes by keepsRecord');
});

// ---- the small map: a look is a blue square where the mark is ----

function recorder(w = 160, h = 160) {
  const log = [];
  const ctx = {
    log, fillStyle: '#000000', strokeStyle: '#000000', lineWidth: 1, globalAlpha: 1, imageSmoothingEnabled: true,
    fillRect(...a) { log.push({ op: 'fillRect', fill: this.fillStyle, alpha: this.globalAlpha, a }); },
    strokeRect(...a) { log.push({ op: 'strokeRect', stroke: this.strokeStyle, a }); },
    clearRect() {},
    drawImage(src, ...a) { log.push({ op: 'drawImage', src, alpha: this.globalAlpha, a }); },
    beginPath() {}, ellipse() {}, stroke() {}, fill() {},
  };
  return { width: w, height: h, getContext: () => ctx, ctx, log };
}

test('the small map shows a look where its mark is, as long as the look is shown; nothing without a look', async () => {
  const images = await loadImages();
  const core = await loadCore();
  core.trial({ a: 0, b: 1, map: 0, front: 0, seed: 1, watch: false });
  const canvas = recorder(320, 320);
  const view = createView(canvas, core, { me: 0, images, makeCanvas });
  const ui = { selected: new Set(), building: null, box: null, aim: null };
  const blue = (log) => log.filter((q) => q.op === 'strokeRect' && q.stroke === '#7fd0ff');
  const s = 160 / core.W;   // the small map at 160 px; the test draws it at the size the page uses
  view.minimap(canvas.ctx, 0, 0, 160, ui);
  assert.equal(blue(canvas.log).length, 0, 'no look: no blue square');
  canvas.log.length = 0;
  ui.looks = looksOn([{ x: 7, y: 9, t: 0 }], 3000);
  view.minimap(canvas.ctx, 0, 0, 160, ui);
  const hit = blue(canvas.log);
  assert.equal(hit.length, 1, 'a look still to show: one square');
  assert.equal(hit[0].a[0], (7 + 0.5) * s - 5, 'at the look\'s place, x');
  assert.equal(hit[0].a[1], (9 + 0.5) * s - 5, 'at the look\'s place, y');
  canvas.log.length = 0;
  ui.looks = looksOn([{ x: 7, y: 9, t: 0 }], 4000);
  view.minimap(canvas.ctx, 0, 0, 160, ui);
  assert.equal(blue(canvas.log).length, 0, 'four seconds on: the square is gone');
});

// ---- two real cores and the relay ----

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(pred, ms, label) {
  const end = Date.now() + ms;
  while (!pred()) {
    if (Date.now() > end) throw new Error('timeout: ' + label);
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
  try {
    await fn(ctx);
  } finally {
    for (const p of players) p.t.halt();
    await sleep(20);
    await relay.close();
  }
}
async function player(ctx, name) {
  const core = await loadCore();
  const p = { name, core, news: [], events: [], sums: new Map(), orders: 0 };
  p.t = new Together({
    core, url: ctx.url, store: memStore(), now: () => ctx.clock.t, wireNow: () => Date.now(),
    beat: () => ({ stop() {} }),
    onNews: (e) => {
      if (e.kind === 'news') p.news.push(e);
      else p.events.push(e);
    },
  });
  ctx.players.push(p);
  return p;
}
const has = (p, news, seat) => p.news.some((e) => e.news === news && (seat === undefined || e.seat === seat));
const lastCode = (p) => p.events.filter((e) => e.kind === 'welcome').pop()?.code;
const welcomes = (p) => p.events.filter((e) => e.kind === 'welcome').length;

async function turn(ctx, players, r) {
  ctx.clock.t += 100;
  for (const p of players) {
    if (r() < 0.6) {
      const mask = [0, 0, 0, 0, 0].map(() => Math.floor(r() * 256) & Math.floor(r() * 256));
      p.t.order({ code: r() < 0.7 ? 1 : 2, mask, x: 2 + Math.floor(r() * 27), y: 2 + Math.floor(r() * 27) });
    }
    p.t.pump();
  }
  await sleep(1);
}
async function playTo(ctx, players, target, r, limit = 20000) {
  for (let i = 0; i < limit; i++) {
    if (players.every((p) => p.core.netSteps() >= target)) return;
    await turn(ctx, players, r);
  }
  throw new Error('the war did not reach step ' + target);
}
async function startRoom(ctx, a, b, settings) {
  a.t.make();
  await until(() => lastCode(a), 5000, 'the room made');
  b.t.join(lastCode(a));
  await until(() => welcomes(b) === 1, 5000, 'the room joined');
  await until(() => has(a, N.JOINED, 1), 5000, 'joined seen by the maker');
  a.t.ready(true);
  b.t.ready(true);
  await until(() => a.news.some((e) => e.news === N.READY && e.seat === 1 && e.value === 1) &&
    b.news.some((e) => e.news === N.READY && e.seat === 0 && e.value === 1), 5000, 'both ready');
  assert.ok(a.t.begin(settings), 'the war begins');
  await until(() => has(a, N.STARTED) && has(b, N.STARTED), 5000, 'both started');
}
// the buildings and units of a slot that stand now
function countSlot(core, slot) {
  let n = 0;
  for (let b = slot * core.BPS; b < slot * core.BPS + core.BPS; b++) if (core.b_kind[b] !== NONE) n++;
  for (let u = slot * core.UPS; u < slot * core.UPS + core.UPS; u++) if (core.u_kind[u] !== NONE) n++;
  return n;
}

test('a room can be left and a new one made on the same page (the end box\'s button): the second room is made and welcomed', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, 'A');
    a.t.make();
    await until(() => lastCode(a), 5000, 'the first room made');
    const first = lastCode(a);
    a.t.leave();                                   // the page leaves the room (the end box's button, or Back)
    a.t.make();                                    // the same page makes a new room: the line must open again
    await until(() => welcomes(a) === 2, 5000, 'the second room made on the same page');
    assert.notEqual(lastCode(a), first, 'a new code');
  });
});

test('a computer that takes a slot gives orders: its buildings and units grow after the takeover', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, 'A'), b = await player(ctx, 'B');
    const r = rng(71);
    await startRoom(ctx, a, b, DUEL);
    await playTo(ctx, [a, b], 40, r);
    b.t.halt();                                    // B is gone for good
    const other = 1 - a.core.netMySlot();
    for (let i = 0; i < 20000 && !has(a, N.CLOSED, 1); i++) {
      if (i % 20 === 0) a.t.closeSeat(1);
      await turn(ctx, [a], r);
    }
    assert.ok(has(a, N.CLOSED, 1), 'B\'s seat is closed by the relay');
    assert.ok(a.t.computerFor(other, 1), 'the computer order is taken');
    for (let i = 0; i < 2000 && !has(a, N.COMPUTER); i++) await turn(ctx, [a], r);
    assert.ok(a.news.some((e) => e.news === N.COMPUTER && e.value === other), 'the computer has the slot');
    const before = countSlot(a.core, other);
    await playTo(ctx, [a], a.core.netSteps() + 400, r);
    const after = countSlot(a.core, other);
    assert.ok(after > before, `the computer's side grows: ${before} stand, ${after} after 400 steps`);
    assert.equal(a.core.netMySlot() === other ? 1 : 0, 0, 'A is not the slot the computer took');
  });
});

test('a host whose line goes before the war ends the room: the guest is told why, and the host\'s come back is refused', async () => {
  await withRelay(async (ctx) => {
    const a = await player(ctx, 'A'), b = await player(ctx, 'B');
    a.t.make();
    await until(() => lastCode(a), 5000, 'room made');
    b.t.join(lastCode(a));
    await until(() => welcomes(b) === 1, 5000, 'joined');
    await until(() => has(a, N.JOINED, 1), 5000, 'joined seen');
    a.t.ready(true);
    await until(() => has(b, N.READY, 0), 5000, 'the host ready seen');
    a.t.wire.drop();                               // the host's page is reloaded: its line goes (the relay cannot tell it apart)
    await until(() => b.news.some((e) => e.news === N.ROOM_OVER && e.value === 4), 5000, 'the guest is told the host left');
    await until(() => a.news.some((e) => e.news === N.REFUSED && e.value === 4) || a.events.some((e) => e.kind === 'failed'), 8000,
      'the host\'s come back is refused');
    assert.equal(welcomes(a), 1, 'the host is not welcomed again: the room is gone');
  });
});

test('the page keeps one line for each room it makes: a stopped line is not opened again', async () => {
  const src = fs.readFileSync(new URL('../together.mjs', import.meta.url), 'utf8');
  assert.match(src, /openLine\(\)/, 'make, join and resume open the line through openLine');
  assert.match(src, /if \(this\.wire\.stopped\) this\.wire = new Wire\(this\.wireOpts\)/, 'a stopped line is replaced');
});
