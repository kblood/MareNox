// node --test web/test/tips.test.mjs
// The tips of the free war (web/tips.js): each tip comes when its fact holds and must not come before it, shows once
// in a war, never two within 20 s, never over an alarm, and not with Advice off. The words are at most 40 letters.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { TEXT } from '../texts.js';
import { TIP_GAP, SIDE_TIPS, createTipper, readAdvice, writeAdvice, ADVICE_KEY, tipState } from '../tips.js';

// a war with nothing out yet: no collector, no field, no fighter, sand at its start
const base = (side = 'quorum') => ({
  side, sand: 400, made: 0, used: 0, collectors: 0, fighters: 0, making: false, homeStands: false,
  fieldSet: false, darkNear: false, enemySeen: false, night: false,
});
// a war past the first tips: a collector out with its field, a fighter out (so only the tip under test can come)
const settled = (side = 'quorum', more = {}) => ({ ...base(side), collectors: 1, fieldSet: true, fighters: 1, ...more });
const at = (tipper, now, state, busy = false) => tipper.next(state, now, busy);

test('the goal comes at 5 s, not before', () => {
  const tp = createTipper();
  assert.equal(at(tp, 49, base()), null);
  assert.equal(at(tp, 50, base()), 'tip.goal');
});

test('with no collector out, the collector tip for the side comes 20 s after the goal, not before', () => {
  for (const [side, key] of [['quorum', 'tip.collect.quorum'], ['mandate', 'tip.collect.mandate'], ['remnant', 'tip.collect.remnant']]) {
    const tp = createTipper();
    assert.equal(at(tp, 50, base(side)), 'tip.goal', side);
    assert.equal(at(tp, 50 + TIP_GAP - 10, base(side)), null, side + ' not 19 s after the goal');
    assert.equal(at(tp, 50 + TIP_GAP, base(side)), key, side + ' 20 s after the goal');
  }
});

test('the collector tip does not come when a collector is out', () => {
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 400, settled()), null);
});

test('with a collector out and no field, the field tip says how to send it to the sand', () => {
  for (const side of ['quorum', 'mandate', 'remnant']) {
    const tp = createTipper();
    at(tp, 50, base(side));
    assert.equal(at(tp, 260, settled(side, { fieldSet: false })), 'tip.field.' + side, side);
  }
});

test('the field tip does not come when the field is set', () => {
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 400, settled('quorum', { collectors: 2, fieldSet: true })), null);
});

test('the power tip comes when the used power is within 4 of the made, and not before', () => {
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 300, settled('quorum', { made: 20, used: 10 })), null, 'ten below made: not yet');
  assert.equal(at(tp, 400, settled('quorum', { made: 20, used: 16 })), 'tip.power', 'four below made');
});

test('the power tip does not come with nothing used', () => {
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 400, settled('quorum', { made: 0, used: 0 })), null);
});

test('the fight tip names the first fighter and its building at 100 s, not before, and not with a fighter out', () => {
  const want = { quorum: 'tip.fight.quorum', mandate: 'tip.fight.mandate', remnant: 'tip.fight.remnant' };
  for (const side of Object.keys(want)) {
    const tp = createTipper();
    at(tp, 50, base(side));
    assert.equal(at(tp, 999, settled(side, { fighters: 0 })), null, side + ' not before 100 s');
    assert.equal(at(tp, 1000, settled(side, { fighters: 0 })), want[side], side);
  }
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 1200, settled('quorum', { fighters: 1 })), null, 'a fighter is out');
});

test('the sand tip comes when sand is over 400 for 30 s with nothing built or made', () => {
  const tp = createTipper();
  at(tp, 50, base());
  const high = settled('quorum', { sand: 401 });
  assert.equal(at(tp, 100, high), null);
  assert.equal(at(tp, 399, high), null, 'not yet at 29.9 s');
  assert.equal(at(tp, 400, high), 'tip.sand', 'at 30 s');
});

test('the sand tip does not come while something is made, or with sand at 400', () => {
  const tp = createTipper();
  at(tp, 50, base());
  for (let t = 100; t < 800; t += 10) at(tp, t, settled('quorum', { sand: 401, making: true }));
  assert.equal(at(tp, 800, settled('quorum', { sand: 401, making: true })), null, 'while making');
  const tp2 = createTipper();
  at(tp2, 50, base());
  assert.equal(at(tp2, 900, settled('quorum', { sand: 400 })), null, 'at 400 is not over 400');
});

test('the helium tip comes when a home stands and no dark sand is near it', () => {
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 500, settled('quorum', { homeStands: true, darkNear: true })), null, 'dark sand near');
  assert.equal(at(tp, 600, settled('quorum', { homeStands: false, darkNear: false })), null, 'no home');
  assert.equal(at(tp, 700, settled('quorum', { homeStands: true, darkNear: false })), 'tip.helium');
});

test('the scout tip comes at 5 minutes with no enemy building seen, and not before or after a sighting', () => {
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 2999, settled()), null, 'not before 5 min');
  assert.equal(at(tp, 3000, settled()), 'tip.scout');
  const tp2 = createTipper();
  at(tp2, 50, base());
  assert.equal(at(tp2, 3000, settled('quorum', { enemySeen: true })), null, 'an enemy building was seen');
});

test('two tips are never within 20 s of each other', () => {
  const tp = createTipper();
  assert.equal(at(tp, 50, base()), 'tip.goal');
  // the collector tip is due, but 20 s have not passed since the goal
  assert.equal(at(tp, 200, base()), null);
  assert.equal(at(tp, 50 + TIP_GAP, base()), 'tip.collect.quorum');
});

test('no tip comes over an alarm; it waits for the alarm to be gone', () => {
  const tp = createTipper();
  assert.equal(at(tp, 50, base(), true), null, 'busy');
  assert.equal(at(tp, 51, base(), false), 'tip.goal', 'the goal waits, then comes');
});

test('each tip shows once in a war', () => {
  const tp = createTipper();
  assert.equal(at(tp, 50, base()), 'tip.goal');
  assert.equal(at(tp, 50 + TIP_GAP, base()), 'tip.collect.quorum');
  assert.equal(at(tp, 50 + 2 * TIP_GAP, base()), null, 'the collector tip is not shown twice');
  assert.equal(at(tp, 50 + 3 * TIP_GAP, base()), null, 'nor the goal');
});

test('with Advice off no tip comes', () => {
  const tp = createTipper({ advice: false });
  assert.equal(at(tp, 50, base()), null);
  assert.equal(at(tp, 3000, base()), null);
});

test('the night line comes once, as a tip, when a house is in the shadow', () => {
  const tp = createTipper();
  at(tp, 50, base());
  assert.equal(at(tp, 300, settled('quorum', { night: true })), 'hint.night');
  assert.equal(at(tp, 600, settled('quorum', { night: true })), null);
});

test('Advice is kept in the browser: on by default, off after writeAdvice(false)', () => {
  const m = new Map();
  const st = { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)) };
  assert.equal(readAdvice(st), true, 'nothing stored: on');
  writeAdvice(st, false);
  assert.equal(m.get(ADVICE_KEY), '0');
  assert.equal(readAdvice(st), false, 'off, as stored');
  writeAdvice(st, true);
  assert.equal(readAdvice(st), true);
  assert.equal(readAdvice(null), true, 'no storage: on');
  const broken = { getItem() { throw new Error('SecurityError'); }, setItem() { throw new Error('QuotaExceededError'); } };
  assert.equal(readAdvice(broken), true, 'refused storage: on for this visit');
  assert.doesNotThrow(() => writeAdvice(broken, false));
});

test('every tip has its English and Danish words, and a line is at most 40 letters', () => {
  const keys = [
    'tip.goal', 'tip.power', 'tip.sand', 'tip.helium', 'tip.scout', 'ui.signal', 'ui.power_help',
    ...['quorum', 'mandate', 'remnant'].flatMap((s) => ['tip.collect.' + s, 'tip.field.' + s, 'tip.fight.' + s]),
  ];
  for (const k of keys) {
    const e = TEXT[k];
    assert.ok(e, k + ' is in texts.js');
    assert.ok(e.en && e.da, k + ' has en and da');
    if (!k.startsWith('tip.')) continue;          // the 40-letter line is for the tips
    for (const lang of ['en', 'da']) {
      const letters = e[lang].replace(/[^\p{L}]/gu, '').length;
      assert.ok(letters <= 40, k + ' ' + lang + ' has ' + letters + ' letters');
    }
  }
});

test('the names in the tips are the roster\'s: the collector, its home, the first fighter and its maker', () => {
  assert.deepEqual(SIDE_TIPS.quorum, { collector: 'mote', home: 'hive', fighter: 'spark', maker: 'foundry' });
  assert.deepEqual(SIDE_TIPS.mandate, { collector: 'hauler', home: 'refinery', fighter: 'trooper', maker: 'barracks' });
  assert.deepEqual(SIDE_TIPS.remnant, { collector: 'borer', home: 'minehead', fighter: 'rider', maker: 'burrow' });
  assert.match(TEXT['tip.fight.quorum'].en, /foundry.*sparks/);
  assert.match(TEXT['tip.fight.mandate'].en, /barracks.*troopers/);
  assert.match(TEXT['tip.fight.remnant'].en, /burrow.*riders/);
});

// tipState reads the core: a fake core with the same arrays and names as web/core.js
function fakeCore() {
  const N = 4;   // units and buildings per slot
  const roster = {
    sides: [{ id: 'quorum' }, { id: 'mandate' }, { id: 'remnant' }],
    units: [{ id: 'mote', role: 'collector' }, { id: 'spark', role: 'fast' }, { id: 'stilt', role: 'heavy' }],
    buildings: [{ id: 'hive' }, { id: 'core' }, { id: 'refinery' }],
  };
  const W = 16, T = W * W, NONE = 255;
  return {
    W, UPS: N, BPS: N, roster,
    g_side: [0, 1], g_sand: [400, 400], g_made: [0, 0], g_used: [0, 0],
    u_kind: new Uint8Array(2 * N).fill(NONE), b_kind: new Uint8Array(2 * N).fill(NONE),
    b_x: new Uint8Array(2 * N), b_y: new Uint8Array(2 * N), b_left: new Uint8Array(2 * N), b_qn: new Uint8Array(2 * N),
    b_fx: new Uint8Array(2 * N).fill(NONE), b_fy: new Uint8Array(2 * N).fill(NONE),
    m_ground: new Uint8Array(T), m_amt: new Uint8Array(T),
    fog: () => 0,
  };
}

test('tipState: a home that stands with its field set, a collector out, and a fighter count', () => {
  const c = fakeCore();
  c.u_kind[0] = 0;                   // our mote: a collector
  c.u_kind[1] = 1;                   // our spark: a fighter
  c.b_kind[0] = 0;                   // our hive
  c.b_left[0] = 0;
  c.b_fx[0] = 3; c.b_fy[0] = 3;      // its field
  const s = tipState(c, 0);
  assert.equal(s.side, 'quorum');
  assert.equal(s.collectors, 1);
  assert.equal(s.fighters, 1);
  assert.equal(s.homeStands, true);
  assert.equal(s.fieldSet, true);
  assert.equal(s.darkNear, false);
});

test('tipState: dark sand near the field is seen, and a tile far away is not', () => {
  const c = fakeCore();
  c.b_kind[0] = 0; c.b_left[0] = 0; c.b_x[0] = 2; c.b_y[0] = 2;
  c.m_ground[3 * 16 + 4] = 2; c.m_amt[3 * 16 + 4] = 5;       // dark sand two tiles from the hive
  assert.equal(tipState(c, 0).darkNear, true);
  const f = fakeCore();
  f.b_kind[0] = 0; f.b_left[0] = 0; f.b_x[0] = 2; f.b_y[0] = 2;
  f.m_ground[15 * 16 + 15] = 2; f.m_amt[15 * 16 + 15] = 5;  // far in the corner
  assert.equal(tipState(f, 0).darkNear, false);
});

test('tipState: an enemy building seen by the player counts; one not seen does not', () => {
  const c = fakeCore();
  c.b_kind[4] = 1;                   // the computer's core (slot 1)
  assert.equal(tipState(c, 0).enemySeen, false);
  c.fog = () => 1;
  assert.equal(tipState(c, 0).enemySeen, true);
});
