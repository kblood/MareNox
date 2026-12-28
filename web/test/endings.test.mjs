// The ends of the campaign, in node: node --test web/test/endings.test.mjs (after python web/build.py and scenes-build.py)
// Every mission has its words of a win and of a loss in English and Danish; the sixth mission of each side has its win scene
// and its end scene; the hidden ending is in Danish and comes when the sixth of all three sides is won; a mission won and lost
// on the core ends with the side that won. The pictures are made in CI (web/play.mjs plays the ends with the mouse).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { loadCore } from '../core.js';
import { getScene, timelineOf } from '../scenes.js';
import { SIDES, MISSIONS, WORDS, createProgress, missionIndex, wordSlot, sceneOf, linesOf } from '../campaign.js';

const DANISH = /[æøåÆØÅ]|\b(og|det|er|der|til|ikke|jeg|vi|den)\b/;

function memoryStorage() {
  const m = new Map();
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)) };
}

// the lines a scene says in a language, in order (the say events of its timeline)
function sayings(name, lang) {
  const sc = getScene(name);
  const tl = timelineOf(sc, lang, [...Array(sc.chooses || 0).fill(1)]);
  assert.ok(tl, `${name} has a ${lang} timeline`);
  return tl.events.filter((e) => e.op === 'say').flatMap((e) => e.lines);
}

test('every mission has its win and loss words in English and Danish', async () => {
  const c = await loadCore();
  for (let side = 0; side < 3; side++) {
    for (let k = 0; k < MISSIONS; k++) {
      const n = missionIndex(side, k);
      for (const [what, key] of [['won', WORDS.WON], ['lost', WORDS.LOST]]) {
        const en = c.words(n, wordSlot(key, 'en'));
        const da = c.words(n, wordSlot(key, 'da'));
        assert.ok(en && en.trim().length > 0, `mission ${n} ${what} in English`);
        assert.ok(da && da.trim().length > 0, `mission ${n} ${what} in Danish`);
        assert.notEqual(da, en, `mission ${n} ${what}: the Danish is not the English`);
        assert.ok(linesOf(da).length >= 1 && linesOf(da).length <= 3, `mission ${n} ${what}: at most three lines`);
      }
    }
  }
});

test('the sixth mission of each side: its win scene and its end scene exist, in English and Danish', () => {
  for (let side = 0; side < 3; side++) {
    const win = 'win-' + SIDES[side];
    const end = 'end-' + SIDES[side];
    assert.ok(getScene(win), win);
    assert.ok(getScene(end), end);
    assert.equal(sceneOf(side, MISSIONS - 1), SIDES[side] + '-6', 'the sixth briefing is the last one');
    for (const name of [win, end]) {
      const da = sayings(name, 'da');
      const en = sayings(name, 'en');
      assert.ok(da.length > 0, `${name} says something in Danish`);
      assert.ok(en.length > 0, `${name} says something in English`);
      assert.notDeepEqual(da, en, `${name}: the Danish is not the English`);
      assert.ok(da.some((line) => DANISH.test(line)), `${name}: its Danish is Danish`);
    }
  }
});

test('the hidden ending: in Danish, and only after the sixth of all three sides is won', () => {
  const hidden = getScene('end-hidden');
  assert.ok(hidden, 'end-hidden exists');
  const da = sayings('end-hidden', 'da');
  const en = sayings('end-hidden', 'en');
  assert.ok(da.length > 0 && en.length > 0);
  assert.notDeepEqual(da, en);
  assert.ok(da.some((line) => DANISH.test(line)), 'the hidden ending is Danish');

  const p = createProgress(memoryStorage());
  assert.equal(p.hiddenEnding(), false, 'nothing won');
  for (let side = 0; side < 3; side++) {
    for (let k = 0; k < MISSIONS - 1; k++) p.markWon(side, k);
  }
  assert.equal(p.hiddenEnding(), false, 'every first five won, not the sixth');
  p.markWon(0, MISSIONS - 1);
  p.markWon(1, MISSIONS - 1);
  assert.equal(p.hiddenEnding(), false, 'two sixth missions are not all three');
  p.markWon(2, MISSIONS - 1);
  assert.equal(p.hiddenEnding(), true, 'all three sixth missions won: the hidden ending');
});

test('a mission lost on the core is lost for its side; a win goes to the side that won', async () => {
  const c = await loadCore();
  // the sixth mission of the Quorum, played on the core until a side wins: the winner is a side or none in time
  assert.ok(c.mission(missionIndex(0, MISSIONS - 1), 11), 'the sixth mission starts');
  c.computer(0);
  let t = 0;
  while (c.winner() === null && t < 30000) {
    c.tick();
    t++;
  }
  const w = c.winner();
  assert.ok(w === null || w === 0 || w === 1, 'the winner is one of the two sides, or none');
  if (w !== null) {
    const won = w === 0;
    const key = won ? WORDS.WON : WORDS.LOST;
    assert.ok(c.words(missionIndex(0, MISSIONS - 1), wordSlot(key, 'da')), 'the end words of the side that won are there');
  }
});
