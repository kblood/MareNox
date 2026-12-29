// How to play (web/howto.js): the seven pages' words, in English and Danish, fit the page at 360 x 640 by an estimate:
// a body of at most 14 lines of 36 signs (the same count as the campaign's words). The estimate: the box is 331 px wide
// (92 % of 360) and the body is 16 px sans-serif, so a line holds about 40 signs; 14 lines of 22 px fit beside the picture,
// the title, Back / Next, the keys line and Close in 640 px high. The real measure is web/layout.mjs (howto), which
// web/shots.mjs runs in the browser job on main only. Run: node --test web/test/howto.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { TEXT } from '../texts.js';

const PAGES = Object.keys(TEXT).filter((k) => /^how\.\d+$/.test(k)).sort();
const SIGNS = 36, MAX_LINES = 14;

// the lines a paragraph takes when its words are wrapped at SIGNS signs (a word is never cut)
function linesOf(paragraph) {
  let n = 1, len = 0;
  for (const w of paragraph.split(' ')) {
    if (len === 0) len = w.length;
    else if (len + 1 + w.length <= SIGNS) len += 1 + w.length;
    else { n++; len = w.length; }
  }
  return n;
}

test('there are seven pages of How to play, each with a title and a body, in English and Danish', () => {
  assert.equal(PAGES.length, 7);
  for (const k of PAGES) {
    for (const lg of ['en', 'da']) {
      const parts = TEXT[k][lg].split('|');
      assert.ok(parts[0].trim().length > 0, `${k} ${lg}: a title`);
      assert.ok(parts.length >= 2, `${k} ${lg}: a body`);
      assert.ok(parts[0].length <= SIGNS, `${k} ${lg}: the title is short: ${parts[0]}`);
    }
  }
});

test('each page body fits: at most 14 lines of 36 signs at 360 x 640 (the estimate), in English and Danish', () => {
  const bad = [];
  for (const k of PAGES) {
    for (const lg of ['en', 'da']) {
      const body = TEXT[k][lg].split('|').slice(1);
      const lines = body.reduce((n, p) => n + linesOf(p), 0);
      if (lines > MAX_LINES) bad.push(`${k} ${lg}: ${lines} lines`);
    }
  }
  assert.deepEqual(bad, []);
});

test('the touch part of How to play (page 3) names the buttons 1, 2, 3 and the tap, the second tap and the hold, in both languages', () => {
  for (const lg of ['en', 'da']) {
    const body = TEXT['how.3'][lg].split('|').slice(1).join(' ');
    assert.match(body, /1, 2, 3/, lg);
    assert.match(body, /tap|tryk/i, lg);
  }
  assert.match(TEXT['how.3'].en, /second tap/);
  assert.match(TEXT['how.3'].en, /half-second hold/);
  assert.match(TEXT['how.3'].da, /halvt sekunds hold/);
});
