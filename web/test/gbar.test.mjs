// The group buttons 1 2 3 of a touch screen (web/gbar.mjs) at the phone and tablet sizes, with made-up rectangles of the war's
// screen: the map, the top bar, the clock, the panel (its words and small map inside it) and Cancel. Each size: the three
// buttons are 40 px or more, inside the window and the map, not over the middle of the map, not over each other, and not
// over anything that must stay clear. Run: node --test web/test/gbar.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { groupBarLayout, GBAR } from '../gbar.mjs';

const rect = (left, top, width, height) => ({ left, top, width, height });
const right = (r) => r.left + r.width;
const bottom = (r) => r.top + r.height;
const clash = (a, b) => a.left < right(b) && right(a) > b.left && a.top < bottom(b) && bottom(a) > b.top;

// the war's screen at a size: a phone held up has the panel under the map (45 % of the height at most, less 56 px), the
// other sizes have the panel at the right (300 px, 360 px from 1600 wide); the top bar and the clock sit over the map's top.
// These are made-up rectangles with the CSS's numbers: nothing here is measured in a browser (web/play.mjs does that, on main only)
function warAt(vw, vh) {
  const keepClear = [];
  let map, frame = rect(0, 0, vw, vh);
  if (vw <= 720) {
    const panelH = Math.round(0.45 * vh - 56), mapH = vh - panelH;
    map = rect(0, 0, vw, mapH);
    keepClear.push(rect(6, 6, vw - 12, 44));              // the top bar, in one row
    keepClear.push(rect(vw - 80, 50, 80, 36));            // the clock, under the bar at the right
    // the mission's words, as web/index.html and web/campaign.js set them: the goal at 13 px with max-width calc(100% - 92px),
    // the task box at 13 px with 8 px padding, the strip centred 64 px from the bottom; three lines at most each
    keepClear.push(rect(8, 56, vw - 92, 3 * 13 * 1.3));
    keepClear.push(rect(8, 108, vw - 16, 3 * 13 * 1.35 + 16));
    const sw = Math.min(vw - 16, 360);
    keepClear.push(rect((vw - sw) / 2, vh - 64 - 83, sw, 83));
    keepClear.push(rect(0, mapH, vw, panelH));            // the panel: the small map, the chosen units' row, the messages, the build list
    keepClear.push(rect(vw / 2 - 60, mapH - 56, 120, 44));   // Cancel, over the lower edge of the map
  } else {
    const panelW = vw >= 1600 ? 360 : 300;
    map = rect(0, 0, vw - panelW, vh);
    keepClear.push(rect(8, 8, Math.min(440, vw - panelW - 16), 44));   // the top bar, at the map's top left
    // the words, as web/campaign.js sets them: the goal at 14 px, max-width min(88%, 460px); the task box; the strip
    keepClear.push(rect(10, 44, Math.min(0.88 * vw, 460), 3 * 14 * 1.3));
    keepClear.push(rect(10, 66, Math.min(0.88 * vw, 460), 3 * 14 * 1.35 + 16));
    const sw = Math.min(0.92 * vw, 640);
    keepClear.push(rect((vw - sw) / 2, vh - 64 - 83, sw, 83));
    keepClear.push(rect(vw - panelW, 0, panelW, vh));     // the panel at the right
    keepClear.push(rect((vw - panelW) / 2 - 60, vh - 56, 120, 44));    // Cancel, over the lower edge of the map
  }
  return { frame, map, keepClear };
}

const SIZES = [[360, 640], [390, 844], [412, 915], [844, 390], [768, 1024], [1280, 720]];

test('the group buttons are 40 px or more (44 here), and the rule is the touch size', () => {
  assert.ok(GBAR.size >= 40);
  assert.equal(GBAR.size, 44);
});

for (const [vw, vh] of SIZES) {
  test(`groups at ${vw} x ${vh}: three buttons 40 px or more, inside the window and the map, clear of the middle, the panel and each other`, () => {
    const w = warAt(vw, vh);
    const lay = groupBarLayout(w.frame, w.map, w.keepClear);
    assert.ok(lay, 'a place is clear');
    assert.equal(lay.buttons.length, 3, 'one button for each group 1 2 3');
    const busy = rect(w.map.left + w.map.width * 0.2, w.map.top + w.map.height * 0.2, w.map.width * 0.6, w.map.height * 0.6);
    for (const b of lay.buttons) {
      assert.ok(b.width >= 40 && b.height >= 40, `at least 40 px: ${b.width} x ${b.height}`);
      assert.ok(b.left >= 0 && b.top >= 0 && right(b) <= vw && bottom(b) <= vh, 'inside the window: ' + JSON.stringify(b));
      assert.ok(b.left >= w.map.left && b.top >= w.map.top && right(b) <= right(w.map) && bottom(b) <= bottom(w.map), 'inside the map');
      assert.equal(clash(b, busy), false, 'not over the middle of the map: ' + JSON.stringify(b));
      for (const k of w.keepClear) assert.equal(clash(b, k), false, 'not over ' + JSON.stringify(k) + ': ' + JSON.stringify(b));
    }
    for (let i = 0; i < 3; i++) for (let j = i + 1; j < 3; j++) {
      assert.equal(clash(lay.buttons[i], lay.buttons[j]), false, 'the buttons do not overlap');
    }
  });
}

test('the buttons stand in a row or a column, and the box is theirs', () => {
  const w = warAt(390, 844);
  const lay = groupBarLayout(w.frame, w.map, w.keepClear);
  const [a, b, c] = lay.buttons;
  if (lay.vertical) {
    assert.equal(a.left, b.left); assert.equal(b.left, c.left);
    assert.ok(b.top > a.top && c.top > b.top);
  } else {
    assert.equal(a.top, b.top); assert.equal(b.top, c.top);
    assert.ok(b.left > a.left && c.left > b.left);
  }
  assert.equal(lay.box.width, lay.vertical ? GBAR.size : 3 * GBAR.size + 2 * GBAR.gap);
  assert.equal(lay.box.height, lay.vertical ? 3 * GBAR.size + 2 * GBAR.gap : GBAR.size);
});

test('a thing in the corner the buttons would take moves them to another corner, still clear', () => {
  const w = warAt(1280, 720);
  const first = groupBarLayout(w.frame, w.map, w.keepClear);
  // the corner the first choice took, covered by a made-up thing: the buttons go elsewhere
  const cover = rect(first.box.left - 10, first.box.top - 10, first.box.width + 20, first.box.height + 20);
  const moved = groupBarLayout(w.frame, w.map, [...w.keepClear, cover]);
  assert.ok(moved, 'another place is clear');
  for (const b of moved.buttons) assert.equal(clash(b, cover), false, 'clear of the thing');
  assert.notDeepEqual(moved.buttons[0], first.buttons[0]);
});

test('empty rectangles are nothing: they do not move the buttons', () => {
  const w = warAt(412, 915);
  const plain = groupBarLayout(w.frame, w.map, w.keepClear);
  const withEmpty = groupBarLayout(w.frame, w.map, [...w.keepClear, rect(0, 0, 0, 0), rect(100, 100, 0, 50)]);
  assert.deepEqual(withEmpty, plain);
});

test('a map too small for three buttons has no place: null (the page then shows none)', () => {
  assert.equal(groupBarLayout(rect(0, 0, 80, 80), rect(0, 0, 80, 80), []), null);
});

test('the layout is a pure function: the same numbers give the same place, and the arguments do not change', () => {
  const w = warAt(844, 390);
  const copy = JSON.stringify(w);
  const one = groupBarLayout(w.frame, w.map, w.keepClear);
  const two = groupBarLayout(w.frame, w.map, w.keepClear);
  assert.deepEqual(one, two);
  assert.equal(JSON.stringify(w), copy, 'the rectangles are not changed');
});
