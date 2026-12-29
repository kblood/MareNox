// Where the group buttons 1, 2, 3 go on a touch screen: a pure function of the window, the map and the things that must stay clear.
// web/ui.js measures the page (rectangles in CSS pixels, relative to the war's root) and places the three buttons where this says;
// web/test/gbar.test.mjs checks it at the phone and tablet sizes. Rectangles are {left, top, width, height}.
//
// The rules: each button is GBAR.size px square (44: a touch needs 40 or more); the buttons stand in a row or a column (a
// screen held up or on its side: whichever fits first), at the corner of the map, GBAR.edge px from its edges; none is over
// another thing that must stay clear (the top bar, the clock, the words, the panel, Cancel), and none is over the middle of the
// map where the fight is (the middle GBAR.busy share of its width and height).

export const GBAR = { size: 44, gap: 6, edge: 8, busy: 0.6 };

const CORNERS = ['bottom-right', 'bottom-left', 'top-right', 'top-left'];   // the thumb reaches the bottom first
const SHAPES = ['row', 'column'];

const box = (r) => ({ left: r.left, top: r.top, right: r.left + r.width, bottom: r.top + r.height, width: r.width, height: r.height });
const overlaps = (a, b) => a.left < b.right && a.right > b.left && a.top < b.bottom && a.bottom > b.top;
const inside = (a, r) => a.left >= r.left && a.top >= r.top && a.right <= r.right && a.bottom <= r.bottom;

// frame: the window's {width, height}; map: the map's rectangle; keepClear: rectangles the buttons must not cover
// (a rectangle with no size is nothing). Returns {vertical, box, buttons: [{left, top, width, height} x 3]} or null when no
// place is clear. Pure: the arguments are not changed.
export function groupBarLayout(frame, map, keepClear = []) {
  const S = GBAR.size, G = GBAR.gap, E = GBAR.edge;
  const m = box(map);
  const win = { left: 0, top: 0, right: frame.width, bottom: frame.height };
  const bw = m.width * GBAR.busy, bh = m.height * GBAR.busy;
  const busy = { left: m.left + (m.width - bw) / 2, top: m.top + (m.height - bh) / 2, width: bw, height: bh };
  const blocked = [busy, ...keepClear.filter((r) => r.width > 0 && r.height > 0).map(box)];
  for (const shape of SHAPES) {
    const long = 3 * S + 2 * G;
    const w = shape === 'row' ? long : S, h = shape === 'row' ? S : long;
    for (const corner of CORNERS) {
      const left = corner.endsWith('right') ? m.right - E - w : m.left + E;
      const top = corner.startsWith('bottom') ? m.bottom - E - h : m.top + E;
      const here = { left, top, right: left + w, bottom: top + h, width: w, height: h };
      if (!inside(here, m) || !inside(here, win)) continue;
      if (blocked.some((b) => overlaps(b, here))) continue;
      const buttons = [0, 1, 2].map((i) => (shape === 'row'
        ? { left: left + i * (S + G), top, width: S, height: S }
        : { left, top: top + i * (S + G), width: S, height: S }));
      return { vertical: shape === 'column', box: { left, top, width: w, height: h }, buttons };
    }
  }
  return null;
}
