// The layout rules (web/layout.mjs) with made-up numbers: each good screen passes, and each rule fails when its number is broken.
// Run: node --test web/test/layout.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { judgeLayout } from '../layout.mjs';

// a box from its top-left corner and its size
const box = (left, top, width, height) => ({ left, top, right: left + width, bottom: top + height, width, height });
const btn = (label, left, top, width, height, menu = true) => ({ label, menu, ...box(left, top, width, height) });
const row = (label, top, extra = {}) => ({
  label, ...box(8, top, 374, 60), off: false, whole: true, visible: true, covered: false,
  priceOk: true, picOut: false, cut: false, dup: false, ...extra,
});
const text = (fs, label = 'words') => ({ fs, label });
const expectProblem = (res, pattern) => {
  assert.ok(res.problems.some((p) => pattern.test(p)), 'expected a problem like ' + pattern + ', got: ' + JSON.stringify(res.problems));
};
const expectOk = (res) => assert.deepEqual(res.problems, [], 'expected no problems, got: ' + JSON.stringify(res.problems));

// ---- a title (the menu) at 360 x 640: seven buttons in one column, all in the window ----
function titleAt(vw, vh, over = {}) {
  const btns = [];
  for (let i = 0; i < 7; i++) btns.push(btn('B' + i, 16, 20 + i * 50, vw - 32, 44));   // seven rows of 50: the last one ends at 364
  return {
    texts: [text(16)], docW: vw, off: [], buttons: btns, menu: { scrollH: vh, clientH: vh, scrollW: vw, clientW: vw },
    box: box(16, 150, vw - 32, 360), parts: [], bar: null, panel: null, rows: [], mini: null, endBox: null, ...over,
  };
}

test('a good title at 360 x 640 passes; a button under the window, or a menu that scrolls, fails', () => {
  expectOk(judgeLayout('menu', 360, 640, titleAt(360, 640)));
  const under = titleAt(360, 640);
  under.buttons[6] = btn('Last', 16, 620, 328, 44);          // bottom at 664 in a 640 window: cut
  expectProblem(judgeLayout('menu', 360, 640, under), /not whole in the window: "Last"/);
  const scrolls = titleAt(360, 640, { menu: { scrollH: 700, clientH: 640, scrollW: 360, clientW: 360 } });
  expectProblem(judgeLayout('menu', 360, 640, scrolls), /the menu scrolls: 700 px/);
});

test('the sides at 360 x 640: a card narrower than the title\'s buttons fails', () => {
  const ok = titleAt(360, 640, { box: box(16, 100, 328, 400), menu: { scrollH: 640, clientH: 640, scrollW: 360, clientW: 360 } });
  expectOk(judgeLayout('cmp', 360, 640, ok));
  const narrow = titleAt(390, 844, { box: box(116, 100, 172, 400) });   // 172 px of a 390 px window: 44 %
  expectProblem(judgeLayout('cmp', 390, 844, narrow), /the buttons are 172 px wide/);
});

test('a phone on its side (844 x 390): a 40 px button fails the 44 px rule on the title and the sides', () => {
  const ok = titleAt(844, 390, { box: box(300, 20, 560, 330) });
  expectOk(judgeLayout('menu', 844, 390, ok));
  const small = titleAt(844, 390, { box: box(300, 20, 560, 330) });
  small.buttons[2] = btn('Small', 300, 200, 560, 40);
  expectProblem(judgeLayout('menu', 844, 390, small), /button 560 x 40: "Small"/);
  expectProblem(judgeLayout('cmp', 844, 390, small), /button 560 x 40: "Small"/);
});

test('the words: a text under the size of the place fails', () => {
  const small = titleAt(360, 640, { texts: [text(12, 'tiny')] });
  expectProblem(judgeLayout('menu', 360, 640, small), /text 12 px under 13 px: "tiny"/);
});

// ---- a war with a chosen building ----
function warAt(vw, vh, rows, over = {}) {
  const portrait = vw <= 720;
  const ph = portrait ? Math.round(vh * 0.45 - 56) : vh;   // the panel: under the map held up (at most 45 % less the bar), at the right on its side
  const panel = portrait ? box(0, vh - ph, vw, ph) : box(vw - 300, 0, 300, vh);
  const map = portrait ? box(0, 0, vw, vh - ph) : box(0, 0, vw - 300, vh);
  return {
    texts: [text(14)], docW: vw, off: [], buttons: [], menu: null, box: null, parts: [],
    bar: { rect: box(6, 6, vw - 12, 44), kids: [box(6, 6, 44, 44), box(56, 6, 44, 44)] },
    panel, root: box(0, 0, vw, vh), canvas: map, mini: portrait ? 122 : 100, rows, endBox: null, ...over,
  };
}

test('a good war at 390 x 844 (two whole rows) passes', () => {
  expectOk(judgeLayout('war', 390, 844, warAt(390, 844, [row('Hive', 600), row('Foundry', 664)])));
});

test('a war: no whole build row fails; one is not enough at 390 x 844 (two needed)', () => {
  const none = warAt(360, 640, [row('Hive', 600, { whole: false })]);
  expectProblem(judgeLayout('war', 360, 640, none), /0 whole build row\(s\) in the panel without scrolling \(at least 1 here\)/);
  const one = warAt(390, 844, [row('Hive', 600), row('Foundry', 664, { whole: false })]);
  expectProblem(judgeLayout('war', 390, 844, one), /1 whole build row\(s\) .*\(at least 2 here\)/);
});

test('a war at 360 x 640 and at 844 x 390: one whole row passes', () => {
  expectOk(judgeLayout('war', 360, 640, warAt(360, 640, [row('Hive', 500)])));
  expectOk(judgeLayout('war', 844, 390, warAt(844, 390, [row('Hive', 120)])));
});

test('a war with no build row shown fails', () => {
  expectProblem(judgeLayout('war', 360, 640, warAt(360, 640, [])), /no build row shown/);
});

test('on a phone the rows that can be bought come first', () => {
  const wrong = warAt(390, 844, [row('Core', 600, { off: true }), row('Hive', 664)]);
  expectProblem(judgeLayout('war', 390, 844, wrong), /a row that cannot be bought comes before one that can/);
  const right = warAt(390, 844, [row('Hive', 600), row('Core', 664, { off: true })]);
  expectOk(judgeLayout('war', 390, 844, right));
});

test('a row cut by the panel is not whole; a row covered by something else fails', () => {
  const cut = warAt(390, 844, [row('Hive', 600), row('Foundry', 664, { whole: false })]);
  expectProblem(judgeLayout('war', 390, 844, cut), /at least 2 here/);
  const covered = warAt(360, 640, [row('Hive', 500, { covered: true })]);
  expectProblem(judgeLayout('war', 360, 640, covered), /covered at "Hive"/);
});

test('the foundry\'s price line and warning line do not say the same ("needs Hive" once)', () => {
  const twice = warAt(360, 640, [row('Foundry', 500, { dup: true })]);
  expectProblem(judgeLayout('war', 360, 640, twice), /says the same twice: "Foundry"/);
});

test('a row without its price and time, or cut, or with the picture out of it, fails', () => {
  expectProblem(judgeLayout('war', 360, 640, warAt(360, 640, [row('Hive', 500, { priceOk: false })])), /without its price and time/);
  expectProblem(judgeLayout('war', 360, 640, warAt(360, 640, [row('Hive', 500, { cut: true })])), /build row cut/);
  expectProblem(judgeLayout('war', 360, 640, warAt(360, 640, [row('Hive', 500, { picOut: true })])), /picture out of its row/);
});

test('the small map: 120 px held up, 100 px on a phone on its side', () => {
  expectProblem(judgeLayout('war', 390, 844, warAt(390, 844, [row('Hive', 600), row('Foundry', 664)], { mini: 110 })), /small map is 110 px wide/);
  expectProblem(judgeLayout('war', 844, 390, warAt(844, 390, [row('Hive', 120)], { mini: 90 })), /small map is 90 px on a phone on its side/);
  expectOk(judgeLayout('war', 844, 390, warAt(844, 390, [row('Hive', 120)], { mini: 100 })));
});

test('the bars above and below the map take at most 45 % of a phone held up', () => {
  const tall = warAt(360, 640, [row('Hive', 500)], { panel: box(0, 330, 360, 310) });
  expectProblem(judgeLayout('war', 360, 640, tall), /bars above and below the map take/);
});

test('the top line of a war is one row', () => {
  const wraps = warAt(844, 390, [row('Hive', 120)], { bar: { rect: box(6, 6, 300, 90), kids: [box(6, 6, 44, 44), box(6, 60, 44, 44)] } });
  expectProblem(judgeLayout('war', 844, 390, wraps), /top line wraps/);
});

// ---- the victory box ----
function endAt(vw, vh, endBox, over = {}) {
  return { ...warAt(vw, vh, [], over), endBox };
}

test('a victory at 844 x 390 over the map only passes; over the panel fails', () => {
  expectOk(judgeLayout('end', 844, 390, endAt(844, 390, box(120, 80, 320, 230))));
  expectProblem(judgeLayout('end', 844, 390, endAt(844, 390, box(400, 80, 320, 230))), /end box covers the panel/);
});

test('the victory box\'s buttons are whole in the window too', () => {
  const ok = endAt(844, 390, box(120, 60, 320, 230));
  ok.buttons = [{ ...btn('Next', 130, 250, 80, 44, false), end: true }];
  expectOk(judgeLayout('end', 844, 390, ok));
  const cut = endAt(844, 390, box(120, 60, 320, 230));
  cut.buttons = [btn('Next', 130, 360, 80, 44, false)];
  cut.buttons[0].end = true;
  expectProblem(judgeLayout('end', 844, 390, cut), /end button not whole in the window: "Next"/);
});

test('a victory box covering the top bar fails; one outside the window fails', () => {
  expectProblem(judgeLayout('end', 844, 390, endAt(844, 390, box(120, 20, 320, 230))), /end box covers the top bar/);
  expectProblem(judgeLayout('end', 844, 390, endAt(844, 390, box(120, 200, 320, 230))), /not whole in the window/);
});

// ---- the desktop: the menus use the width of the window ----
test('desktop menus use 60 % of the width; less fails', () => {
  const parts = (w) => ({ texts: [text(14)], docW: 1280, off: [], buttons: [], menu: null, box: null, parts: [box(100, 0, w, 700)], rows: [] });
  expectOk(judgeLayout('menu', 1280, 720, parts(800)));
  expectProblem(judgeLayout('menu', 1280, 720, parts(500)), /uses 39 % of the width/);
});

test('the window: a sideways scroll, or something off the edge, fails', () => {
  expectProblem(judgeLayout('menu', 360, 640, titleAt(360, 640, { docW: 400 })), /sideways scroll: page 400 px/);
  expectProblem(judgeLayout('menu', 360, 640, titleAt(360, 640, { off: [{ label: 'Wide', left: -5, right: 340 }] })), /off the window: "Wide"/);
});
