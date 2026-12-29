// node --test web/test/campaign.test.mjs   (after: python web/build.py and python web/scenes-build.py)
// The 18 missions in the wasm: each starts, its checksums after 600 ticks equal those of the PC core (core/test/mission.c,
// built here with clang), its words fit the page, idle play ends, the rules of what may be built hold; the campaign's
// progress, the order of the missions and the queue of words.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdirSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCore } from '../core.js';
import { sceneNames } from '../scenes.js';
import {
  SIDES, NAMES, MISSIONS, WORDS, createProgress, createWordQueue, holdTicks, linesOf, parseMission, sceneOf,
  wordSlot, newSeed, missionIndex,
} from '../campaign.js';

const ROOT = fileURLToPath(new URL('../../', import.meta.url));
const TICKS = 600;
const hex = (n) => n.toString(16).padStart(4, '0');

// a fake localStorage: a map with the same two calls
function memoryStorage() {
  const m = new Map();
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), m };
}
const brokenStorage = () => ({
  getItem() { throw new Error('SecurityError'); },
  setItem() { throw new Error('QuotaExceededError'); },
});

// ---- the PC core's lines (core/test/mission.c, the same loop as below) ----
let pcLines = null;
function pcCore() {
  if (pcLines) return pcLines;
  const cc = process.env.PC_CLANG || 'clang';   // the build machine has clang on the PATH
  const exe = path.join(ROOT, 'core', 'built', 'mission.exe');
  mkdirSync(path.join(ROOT, 'core', 'built'), { recursive: true });
  const srcs = ['nox', 'see', 'way', 'move', 'fight', 'work', 'ai', 'tables', 'mission'].map((n) => path.join(ROOT, 'core', n + '.c'));
  execFileSync(cc, ['-std=c89', '-Wall', '-Wextra', '-pedantic', '-Werror', '-O2', '-DNOX_MISSIONS', '-DTICKS=' + TICKS,
    path.join(ROOT, 'core', 'test', 'mission.c'), ...srcs, '-o', exe], { stdio: 'pipe' });
  pcLines = execFileSync(exe, [], { encoding: 'utf8' }).split(/\r?\n/).filter((l) => l.startsWith('M '));
  return pcLines;
}

// the same loop as core/test/mission.c, in the page's core
function wasmLines(c) {
  const out = [];
  for (let i = 0; i < 18; i++) {
    assert.ok(c.mission(i, 77 + i), 'mission ' + i + ' starts');
    c.computer(0);
    let t;
    for (t = 1; t <= TICKS && c.winner() === null; t++) {
      c.tick();
      if (t % 250 === 0) out.push(`M ${i} ${t} ${hex(c.checksum())}`);
    }
    out.push(`M ${i} ends ${t} ${c.winner() === null ? 255 : c.winner()} ${hex(c.checksum())}`);
  }
  return out;
}

test('every mission starts in the wasm', async () => {
  const c = await loadCore();
  assert.equal(c.missions, 18);
  for (let side = 0; side < 3; side++) {
    for (let k = 0; k < MISSIONS; k++) {
      const i = missionIndex(side, k);
      assert.ok(c.missionMade(i), 'made: ' + i);
      assert.ok(c.mission(i, 1 + i), 'starts: ' + i);
      assert.equal(c.g_mission[0], 1, 'a mission is on');
    }
  }
});

test('the checksums after 600 ticks equal the PC core', async () => {
  const c = await loadCore();
  const pc = pcCore();
  const mine = wasmLines(c);
  assert.equal(mine.length, pc.length, 'same number of lines');
  for (let n = 0; n < pc.length; n++) assert.equal(mine[n], pc[n], 'line ' + n);
});

test('the words fit: at most 3 lines of 36 signs, each text in English and Danish', async () => {
  const c = await loadCore();
  const bad = [];
  for (let i = 0; i < 18; i++) {
    for (let k = 0; ; k++) {
      const text = c.words(i, k);
      if (text === null) break;
      const lines = linesOf(text);
      if (lines.length > 3) bad.push(`mission ${i} word ${k}: ${lines.length} lines`);
      for (const line of lines) if (line.length > 36) bad.push(`mission ${i} word ${k}: ${line.length} signs: ${line}`);
    }
  }
  assert.deepEqual(bad, []);
});

test('idle play reaches an end in every mission', async () => {
  const c = await loadCore();
  const not = [];
  for (let i = 0; i < 18; i++) {
    assert.ok(c.mission(i, 77 + i));
    let t = 0;
    for (; t < 16000 && c.winner() === null; t++) c.tick();   // nobody orders anything; the longest clock is 1504 s
    if (c.winner() === null) not.push(i);
  }
  assert.deepEqual(not, []);
});

test('what may be built and made follows the mission', async () => {
  const c = await loadCore();
  const bld = c.roster.buildings.findIndex((b) => b.id === 'hive');
  const mote = c.roster.units.findIndex((u) => u.id === 'mote');
  assert.ok(c.mission(0, 1));                       // quorum-1: the hive, the mote
  assert.equal(c.mayBuild(bld), true);
  assert.equal(c.mayMake(mote), true);
  const other = c.roster.buildings.findIndex((b, i) => i !== bld && b.side_index === 0);
  assert.equal(c.mayBuild(other), false, 'a building that the mission does not give');
  c.trial({ a: 0, b: 1, map: 0, seed: 3 });         // a free war: everything
  assert.equal(c.g_mission[0], 0);
  assert.equal(c.mayBuild(other), true);
});

test('the words of a mission: the task in the language, the timetable in order', async () => {
  const c = await loadCore();
  const en = c.words(0, wordSlot(WORDS.TASK, 'en'));
  const da = c.words(0, wordSlot(WORDS.TASK, 'da'));
  assert.match(en, /hive on dust/);
  assert.notEqual(en, da);
  assert.ok(c.words(0, wordSlot(WORDS.WON, 'en')).length > 0);
  assert.equal(c.words(0, 999), null, 'past the last word');
  assert.equal(c.words(18, 0), null, 'no such mission');
});

test('the scenes of the campaign exist (briefings, ends, hidden ending)', () => {
  const names = sceneNames();
  for (let side = 0; side < 3; side++) {
    for (let k = 0; k < MISSIONS; k++) assert.ok(names.includes(sceneOf(side, k)), sceneOf(side, k));
    assert.ok(names.includes('win-' + SIDES[side]), 'win-' + SIDES[side]);
    assert.ok(names.includes('end-' + SIDES[side]), 'end-' + SIDES[side]);
  }
  assert.ok(names.includes('end-hidden'));
  assert.ok(names.includes('defeat'));
  assert.ok(names.includes('intro'));
});

test('the names of the missions are there for every side', () => {
  for (const side of NAMES) {
    assert.equal(side.length, MISSIONS);
    for (const n of side) assert.ok(n.en && n.da);
  }
});

test('parseMission reads a name', () => {
  assert.deepEqual(parseMission('quorum-1'), { side: 0, k: 0 });
  assert.deepEqual(parseMission('remnant-6'), { side: 2, k: 5 });
  assert.equal(parseMission('quorum-7'), null);
  assert.equal(parseMission('nothing'), null);
  assert.equal(parseMission(null), null);
});

test('progress: the first mission is open, the next after a win, the others locked', () => {
  const p = createProgress(null);
  assert.equal(p.reached(0, 0, true), true);
  assert.equal(p.reached(0, 1, true), false);
  assert.equal(p.reached(0, 0, false), false, 'a mission that is not made is never open');
  p.markWon(0, 0);
  assert.equal(p.won(0, 0), true);
  assert.equal(p.reached(0, 1, true), true);
  assert.equal(p.reached(0, 2, true), false);
  assert.equal(p.reached(1, 0, true), true, 'another side starts at its first');
  assert.equal(p.reached(1, 1, true), false);
  assert.equal(p.count(0), 1);
});

test('progress: "open all" opens the list, not the hidden ending', () => {
  const p = createProgress(null);
  p.setOpenAll(true);
  for (let k = 0; k < MISSIONS; k++) assert.equal(p.reached(2, k, true), true);
  assert.equal(p.hiddenEnding(), false);
});

test('progress: the hidden ending needs the sixth of all three sides', () => {
  const p = createProgress(null);
  p.markWon(0, 5);
  p.markWon(1, 5);
  assert.equal(p.hiddenEnding(), false);
  p.markWon(2, 5);
  assert.equal(p.hiddenEnding(), true);
});

test('progress: next after a win, none after the sixth', () => {
  const p = createProgress(null);
  assert.deepEqual(p.next(1, 2), { side: 1, k: 3 });
  assert.equal(p.next(1, 5), null);
});

test('progress: kept in the storage, and read again by a new page', () => {
  const s = memoryStorage();
  const a = createProgress(s);
  assert.equal(a.kept, true);
  a.markWon(1, 0);
  a.setIntroSeen();
  const b = createProgress(s);
  assert.equal(b.won(1, 0), true);
  assert.equal(b.introSeen, true);
  assert.equal(b.reached(1, 1, true), true);
  const raw = JSON.parse(s.m.get('mare-nox.campaign.v1'));
  assert.equal(raw.won['mandate-1'], true);
});

test('progress: two pages on one storage keep both wins (a second tab does not write over the first)', () => {
  const s = memoryStorage();
  const tabA = createProgress(s);
  const tabB = createProgress(s);            // read before A won anything
  tabA.markWon(0, 0);
  tabB.markWon(0, 1);                        // B's own memory has no win of A's: they must both stay
  tabA.setIntroSeen();
  tabB.setOpenAll(true);
  const fresh = createProgress(s);
  assert.equal(fresh.won(0, 0), true, 'A\'s win is kept');
  assert.equal(fresh.won(0, 1), true, 'B\'s win is kept');
  assert.equal(fresh.introSeen, true, 'the intro seen in A is kept');
  assert.equal(fresh.openAll, true);
  tabA.reset();
  assert.equal(createProgress(s).count(0), 0, 'a reset empties the storage');
});

test('progress: a storage that refuses lives for this visit only', () => {
  const p = createProgress(brokenStorage());
  assert.equal(p.kept, false);
  p.markWon(0, 0);                                  // no throw
  assert.equal(p.won(0, 0), true, 'it lives for this visit');
  assert.equal(p.kept, false);
});

test('progress: a damaged storage entry is ignored', () => {
  const s = memoryStorage();
  s.setItem('mare-nox.campaign.v1', '{not json');
  const p = createProgress(s);
  assert.equal(p.won(0, 0), false);
  s.setItem('mare-nox.campaign.v1', 'null');
  assert.equal(createProgress(s).count(0), 0);
});

test('a new seed each time, never the same as before', () => {
  let prev = 0;
  const seen = new Set();
  for (let n = 0; n < 200; n++) {
    const s = newSeed(prev);
    assert.notEqual(s, prev);
    assert.ok(s >= 1 && s <= 65535);
    seen.add(s);
    prev = s;
  }
  assert.ok(seen.size > 150);
  assert.equal(newSeed(5, () => 0), 1);
  assert.notEqual(newSeed(1, () => 0), 1, 'the seed before is never repeated');
});

test('the words queue: one line at a time, in order, each for its time', () => {
  const shown = [];
  const q = createWordQueue({ show: (text) => shown.push(text) });
  q.push('first');
  q.push('second');
  q.push('third');
  assert.equal(q.current(), 'first');
  assert.equal(q.queued(), 2);
  const hold = holdTicks('first');
  q.tick(hold - 1);
  assert.equal(q.current(), 'first', 'still on');
  q.tick(1);
  assert.equal(q.current(), 'second', 'then the next');
  q.tick(holdTicks('second'));
  assert.equal(q.current(), 'third');
  q.tick(holdTicks('third'));
  assert.equal(q.current(), null, 'then nothing');
  assert.deepEqual(shown, ['first', 'second', 'third', null]);
});

test('the words queue: never two lines on the map at once', () => {
  const shown = [];
  const q = createWordQueue({ show: (t) => shown.push(t) });
  for (let n = 0; n < 20; n++) q.push('line ' + n + ' ' + 'x'.repeat(n * 5));
  let max = 0;
  for (let n = 0; n < 3000 && (q.current() !== null || q.queued() > 0); n++) {
    q.tick(1);
    if (q.current() !== null) max = Math.max(max, 1);
  }
  assert.equal(max, 1);
  const lines = shown.filter((x) => x !== null);
  assert.equal(lines.length, 20);
  assert.equal(lines[19], 'line 19 ' + 'x'.repeat(95));
});

test('the words queue: a line is held 5 to 14 seconds, and clear empties it', () => {
  assert.equal(holdTicks(''), 50);
  assert.equal(holdTicks('a'.repeat(500)), 140);
  const q = createWordQueue();
  q.push('one');
  q.push('two');
  q.clear();
  assert.equal(q.current(), null);
  assert.equal(q.queued(), 0);
  q.push('');
  assert.equal(q.current(), null, 'an empty line is no line');
});

test('linesOf splits the lines of a text', () => {
  assert.deepEqual(linesOf('a|b | c'), ['a', 'b', 'c']);
  assert.deepEqual(linesOf(null), []);
  assert.deepEqual(linesOf('x||'), ['x']);
});

test('a mission cannot be started when it is not there', async () => {
  const c = await loadCore();
  assert.equal(c.missionMade(99), false);
  assert.equal(c.mission(99, 1), false);
  assert.ok(c.mission(0, 1));
  assert.equal(c.winner(), null, 'the war goes on: no winner yet');
});

test('progress: "open all" set in one tab stays when the other tab wins a mission', () => {
  const s = memoryStorage();
  const tabA = createProgress(s);
  const tabB = createProgress(s);            // read before B opened everything
  tabB.setOpenAll(true);
  tabA.markWon(0, 0);                        // A saves: its own openAll is still false
  assert.equal(createProgress(s).openAll, true, '"open all" is kept');
  assert.equal(createProgress(s).won(0, 0), true, 'and the win too');
});
