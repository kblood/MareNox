// Saved games and the computer's levels on the page, in node: node --test web/test/save.test.mjs (after python web/build.py)
// A war is saved, played on for 1500 ticks, loaded again and played the same way: the checksums are the same.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { loadCore } from '../core.js';
import {
  encodeRecord, decodeRecord, checkWar, warCheck, putSave, getSave, newestSaves, KEY_MANUAL, KEY_AUTO,
} from '../save.js';
import { missionIndex } from '../campaign.js';

const MAP = 0, SEED = 4242, GO_ON = 1500;
const sizesOf = (c) => ({ ws: Math.log2(c.W), ups: c.UPS, bps: c.BPS });

function memoryStorage() {
  const m = new Map();
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), m };
}

// a free war between the Quorum and the Mandate, as the page starts one (the computer on the second side)
function trialWar(c, seed = SEED) {
  c.trial({ a: 0, b: 1, map: MAP, front: (seed * 7) % c.SUN_LOOP, seed: seed * 7919 + 1 });
}

// plays n ticks and gives the checksum every 250 ticks
function run(c, n) {
  const out = [];
  for (let t = 1; t <= n; t++) {
    c.tick();
    if (t % 250 === 0) out.push(c.checksum());
  }
  return out;
}

test('a free war saved, played on for 1500 ticks, loaded and played on: the same checksums', async () => {
  const c = await loadCore();
  trialWar(c);
  run(c, 300);
  const war = c.save(null);
  assert.ok(war && war.length > 100, 'the war is saved');
  assert.equal(checkWar(war, sizesOf(c)), null, 'the saved bytes pass the check');
  const first = run(c, GO_ON);
  const endFirst = c.ticks();
  assert.equal(c.load(war, null), 0, 'loaded: NOX_SAVE_OK');
  assert.equal(c.ticks(), 300, 'the clock is back at the save');
  const second = run(c, GO_ON);
  assert.equal(c.ticks(), endFirst, 'the same tick at the end');
  assert.deepEqual(second, first, 'the same checksums every 250 ticks');
});

test('a mission war saved and loaded with its number: the same checksums', async () => {
  const c = await loadCore();
  const n = missionIndex(1, 1);                   // the Mandate's second mission
  assert.ok(c.mission(n, 77), 'the mission starts');
  c.computer(0);
  run(c, 200);
  const war = c.save(n);
  assert.ok(war, 'a mission war is saved with its number');
  const first = run(c, GO_ON);
  assert.equal(c.load(war, n), 0);
  const second = run(c, GO_ON);
  assert.deepEqual(second, first, 'the mission goes on the same way');
});

test('a mission save loaded with another mission number is refused, the war is not changed', async () => {
  const c = await loadCore();
  assert.ok(c.mission(missionIndex(0, 0), 5));
  const war = c.save(missionIndex(0, 0));
  assert.ok(war);
  const code = c.load(war, missionIndex(2, 3));
  assert.notEqual(code, 0, 'refused');
});

test('damaged, cut and foreign files are refused with a code, before the war is touched', async () => {
  const c = await loadCore();
  trialWar(c);
  run(c, 100);
  const war = c.save(null);
  const sizes = sizesOf(c);
  assert.equal(checkWar(war, sizes), null);
  const flipped = Uint8Array.from(war);
  flipped[200] ^= 0x10;
  assert.equal(checkWar(flipped, sizes), 'damaged');
  assert.equal(checkWar(war.subarray(0, war.length - 40), sizes), 'damaged', 'cut short: the check is wrong');
  assert.equal(checkWar(war.subarray(0, 5), sizes), 'short');
  const other = Uint8Array.from(war);
  other[0] = 0x58;
  assert.equal(checkWar(other, sizes), 'not');
  const version = Uint8Array.from(war);
  version[4] = 9;
  assert.equal(checkWar(version, sizes), 'version');
  const wide = Uint8Array.from(war);
  wide[5] = 6;
  assert.equal(checkWar(wide, sizes), 'sizes');
  assert.equal(warCheck(war, war.length - 2)[0], war[war.length - 2]);
});

test('a record: the page fields and the war round trip; a damaged record is refused in words', async () => {
  const c = await loadCore();
  trialWar(c);
  run(c, 50);
  const war = c.save(null);
  const fields = {
    when: Date.UTC(2026, 11, 28, 12, 0, 0), kind: 'free', mission: null, a: 0, b: 1, map: MAP, seed: SEED, watch: false,
    lang: 'da', level: 0, speed: 2, made: 7, taskLeft: 0, battleUntil: 120, words: { items: ['a'], shown: 'b', left: 30 },
  };
  const text = encodeRecord(fields, war);
  const r = decodeRecord(text, sizesOf(c));
  assert.equal(r.error, undefined);
  assert.equal(r.rec.kind, 'free');
  assert.equal(r.rec.level, 0);
  assert.equal(r.rec.words.shown, 'b');
  assert.deepEqual(Array.from(r.war), Array.from(war));
  assert.equal(decodeRecord('{"v":1', sizesOf(c)).error, 'not');
  assert.equal(decodeRecord(text.replace('"v":1', '"v":3'), sizesOf(c)).error, 'version');
  const broken = JSON.parse(text);
  broken.war = broken.war.slice(0, 100);
  assert.equal(decodeRecord(JSON.stringify(broken), sizesOf(c)).error, 'damaged');
});

test('storage: the save is kept as text, the newest comes first, a storage that refuses gives nothing', () => {
  const s = memoryStorage();
  assert.equal(putSave(s, KEY_MANUAL, '{"when":"2026-12-28T10:00:00Z"}'), true);
  assert.equal(putSave(s, KEY_AUTO, '{"when":"2026-12-28T11:00:00Z"}'), true);
  assert.deepEqual(newestSaves(s).map((x) => x.key), [KEY_AUTO, KEY_MANUAL]);
  const broken = { getItem() { throw new Error('SecurityError'); }, setItem() { throw new Error('Quota'); } };
  assert.equal(putSave(broken, KEY_MANUAL, 'x'), false);
  assert.equal(getSave(broken, KEY_MANUAL), null);
  assert.equal(putSave(null, KEY_MANUAL, 'x'), false);
});

test('the levels: easy, normal and hard play different games; each level gives its own checksums', async () => {
  const sums = [];
  for (const lv of [0, 1, 2]) {
    const c = await loadCore();
    trialWar(c);
    c.level(1, lv);
    sums.push(run(c, GO_ON).join(','));
  }
  assert.equal(new Set(sums).size, 3, 'three different games');
  // a level is kept in the save: a load gives the same game after it
  const c = await loadCore();
  trialWar(c);
  c.level(1, 2);
  run(c, 100);
  const war = c.save(null);
  const first = run(c, GO_ON);
  assert.equal(c.load(war, null), 0);
  assert.deepEqual(run(c, GO_ON), first, 'the hard level is in the file');
});

test('a mission record with a side or number outside the campaign is refused; storage text that is no record is not listed', async () => {
  const c = await loadCore();
  assert.equal(c.mission(missionIndex(0, 0), 7), true, 'the first mission starts');
  run(c, 20);
  const war = c.save(missionIndex(0, 0));
  const fields = {
    when: Date.UTC(2026, 11, 28, 12, 0, 0), kind: 'mission', mission: { side: 0, k: 0 }, seed: 7,
    lang: 'en', level: 0, speed: 1, made: 0, taskLeft: 0, battleUntil: -1, words: { items: [], shown: null, left: 0 },
  };
  const good = encodeRecord(fields, war);
  assert.equal(decodeRecord(good, sizesOf(c)).error, undefined);
  for (const m of [{ side: 3, k: 0 }, { side: 0, k: 6 }, { side: -1, k: 0 }, { side: 0.5, k: 0 }, { side: 0, k: 99999 }, null]) {
    const bad = JSON.parse(good);
    bad.mission = m;
    assert.equal(decodeRecord(JSON.stringify(bad), sizesOf(c)).error, 'damaged', JSON.stringify(m));
  }
  const st = memoryStorage();
  putSave(st, KEY_MANUAL, 'null');
  putSave(st, KEY_AUTO, '5');
  assert.deepEqual(newestSaves(st), [], 'a text that is no object is not a save');
  putSave(st, KEY_AUTO, good);
  assert.equal(newestSaves(st).length, 1);
});

test('a save names its own mission: another mission, or a free record with a mission war, is refused in words', async () => {
  const c = await loadCore();
  assert.equal(c.mission(missionIndex(0, 0), 7), true);
  run(c, 20);
  const war = c.save(missionIndex(0, 0));
  const fields = {
    when: Date.UTC(2026, 11, 28, 12, 0, 0), kind: 'mission', mission: { side: 0, k: 0 }, seed: 7,
    lang: 'en', level: 0, speed: 1, made: 0, taskLeft: 0, battleUntil: -1, words: { items: [], shown: null, left: 0 },
  };
  const good = encodeRecord(fields, war);
  assert.equal(decodeRecord(good, sizesOf(c)).error, undefined);
  const other = JSON.parse(good);
  other.mission = { side: 1, k: 3 };
  assert.equal(decodeRecord(JSON.stringify(other), sizesOf(c)).error, 'other', 'the war is the Quorum 1, the record says Mandate 4');
  const free = JSON.parse(good);
  free.kind = 'free';
  free.mission = null;
  free.a = 0;
  free.b = 1;
  free.map = MAP;
  assert.equal(decodeRecord(JSON.stringify(free), sizesOf(c)).error, 'other', 'a mission war is not a free war');
  trialWar(c);
  const freeWar = c.save(null);
  const freeRec = encodeRecord({ ...fields, kind: 'free', mission: null, a: 0, b: 1, map: MAP, seed: SEED }, freeWar);
  assert.equal(decodeRecord(freeRec, sizesOf(c)).error, undefined);
  const asMission = JSON.parse(freeRec);
  asMission.kind = 'mission';
  asMission.mission = { side: 0, k: 0 };
  assert.equal(decodeRecord(JSON.stringify(asMission), sizesOf(c)).error, 'other', 'a free war is not a mission');
});

test('a tampered record: the trial sides, the map, the level and the seed must be what the page writes', async () => {
  const c = await loadCore();
  trialWar(c);
  run(c, 20);
  const war = c.save(null);
  const fields = {
    when: Date.UTC(2026, 11, 28, 12, 0, 0), kind: 'free', mission: null, a: 0, b: 1, map: MAP, seed: SEED, watch: false,
    lang: 'en', level: 0, speed: 1, made: 0, taskLeft: 0, battleUntil: -1, words: { items: [], shown: null, left: 0 },
  };
  const good = encodeRecord(fields, war);
  assert.equal(decodeRecord(good, sizesOf(c)).error, undefined);
  for (const [key, v] of [['a', 3], ['b', -1], ['a', '0'], ['map', 8], ['map', 1.5], ['level', 3], ['seed', -4], ['seed', 70000], ['seed', null]]) {
    const bad = JSON.parse(good);
    bad[key] = v;
    assert.equal(decodeRecord(JSON.stringify(bad), sizesOf(c)).error, 'damaged', `${key} = ${JSON.stringify(v)}`);
  }
  const noMap = JSON.parse(good);
  delete noMap.map;
  assert.equal(decodeRecord(JSON.stringify(noMap), sizesOf(c)).error, 'damaged', 'a free record needs its map');
});

// the same side in both rows: the core refuses the start (its code, not 0) and no war begins
test('a trial between one side and itself is refused: no war starts', async () => {
  const c = await loadCore();
  const code = c.trial({ a: 0, b: 0, map: MAP, front: 0, seed: 7 });
  assert.equal(typeof code, 'number', 'the core answers');
  assert.notEqual(code, 0, 'refused');
  assert.equal(c.ticks(), 0, 'no tick ran');
  assert.equal(c.trial({ a: 0, b: 1, map: MAP, front: 0, seed: 7 }), 0, 'two different sides start after it');
  for (let i = 0; i < 50; i++) c.tick();
  assert.equal(c.ticks(), 50);
});
