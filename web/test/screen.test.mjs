// The pointer's mapping to the tile under it, at the device ratios 1, 1.25, 1.5, 2 and 3 (web/screen.mjs), in node:
//   node --test web/test/screen.test.mjs
// Each tile's middle goes to the page and back to the same tile; the picture's dots stay whole device pixels.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import {
  TILE_DOTS, pictureScale, backingSize, pointerDot, dotToPage, tileAtDot, tileCentrePage, cameraIn,
} from '../screen.mjs';

const RATIOS = [1, 1.25, 1.5, 2, 3];
const CSS = { w: 360, h: 540 };
const SHEET = [
  { x: 0, y: 0 },          // the map's corner
  { x: 0.3, y: 2.7 },      // a camera between tiles
  { x: 11.9, y: 5.05 },
];

// the page box of the canvas: at 37 px from the left and 11 from the top of the page, its CSS size
function boxAt(ratio) {
  const b = backingSize(CSS.w, CSS.h, ratio);
  return { box: { left: 37, top: 11, width: CSS.w, height: CSS.h }, cw: b.w, ch: b.h };
}

test('the whole number of device pixels in a dot: 1 at 1 and 1.25, 2 at 1.5 and 2, 3 at 3', () => {
  assert.deepEqual(RATIOS.map(pictureScale), [1, 1, 2, 2, 3]);
  assert.equal(pictureScale(undefined), 1, 'no ratio: 1');
  assert.equal(pictureScale(0), 1);
});

test('the canvas has the box\'s device pixels: whole numbers, and the page size is the CSS size', () => {
  assert.deepEqual(backingSize(360, 540, 1), { w: 360, h: 540 });
  assert.deepEqual(backingSize(360, 540, 1.25), { w: 450, h: 675 });
  assert.deepEqual(backingSize(360, 540, 1.5), { w: 540, h: 810 });
  assert.deepEqual(backingSize(360, 540, 2), { w: 720, h: 1080 });
  assert.deepEqual(backingSize(360, 540, 3), { w: 1080, h: 1620 });
});

for (const ratio of RATIOS) {
  for (const zoom of [1, 2, 3]) {
    test(`ratio ${ratio}, zoom ${zoom}: every tile's middle maps back to that tile`, () => {
      const { box, cw, ch } = boxAt(ratio);
      const scale = pictureScale(ratio);
      const tileDots = TILE_DOTS * zoom * scale;
      assert.ok(Number.isInteger(tileDots), 'a tile is a whole number of dots');
      for (const camera of SHEET) {
        // the tiles that the canvas shows from this camera
        const tx0 = Math.floor(camera.x), ty0 = Math.floor(camera.y);
        const tx1 = Math.ceil(camera.x + cw / tileDots), ty1 = Math.ceil(camera.y + ch / tileDots);
        for (let ty = ty0; ty < ty1; ty++) {
          for (let tx = tx0; tx < tx1; tx++) {
            const page = tileCentrePage(tx, ty, camera, tileDots, box, cw, ch);
            const dot = pointerDot(page.x, page.y, box, cw, ch);
            assert.deepEqual(tileAtDot(dot.x, dot.y, camera, tileDots), { x: tx, y: ty }, `tile ${tx},${ty} at ratio ${ratio}`);
          }
        }
      }
    });
  }
}

test('a pointer just inside a tile\'s edges hits that tile, and just outside hits the next one', () => {
  for (const ratio of RATIOS) {
    const { box, cw, ch } = boxAt(ratio);
    const camera = { x: 2, y: 3 };
    const tileDots = TILE_DOTS * 2 * pictureScale(ratio);
    const left = dotToPage((5 - camera.x) * tileDots, (4 - camera.y) * tileDots, box, cw, ch);   // the top-left of tile (5,4)
    const inside = pointerDot(left.x + 0.01, left.y + 0.01, box, cw, ch);
    assert.deepEqual(tileAtDot(inside.x, inside.y, camera, tileDots), { x: 5, y: 4 }, `inside at ratio ${ratio}`);
    const outside = pointerDot(left.x - 0.01, left.y - 0.01, box, cw, ch);
    assert.deepEqual(tileAtDot(outside.x, outside.y, camera, tileDots), { x: 4, y: 3 }, `outside at ratio ${ratio}`);
  }
});

test('the canvas stretched on the page: the pointer at the box\'s corner is the first and the last dot', () => {
  for (const ratio of RATIOS) {
    const { box, cw, ch } = boxAt(ratio);
    const a = pointerDot(box.left, box.top, box, cw, ch);
    const b = pointerDot(box.left + box.width, box.top + box.height, box, cw, ch);
    assert.deepEqual(a, { x: 0, y: 0 });
    assert.ok(Math.abs(b.x - cw) < 1e-9 && Math.abs(b.y - ch) < 1e-9, `far corner at ratio ${ratio}: ${b.x}, ${b.y}`);
  }
});

test('the canvas has the device ratio of pixels per CSS pixel, so the browser does not stretch it', () => {
  for (const ratio of RATIOS) {
    const { box, cw, ch } = boxAt(ratio);
    assert.ok(Math.abs(cw / box.width - ratio) <= 0.5 / box.width, `width at ratio ${ratio}`);
    assert.ok(Math.abs(ch / box.height - ratio) <= 0.5 / box.height, `height at ratio ${ratio}`);
  }
});

test('a tile at the picture scale is the same number of device pixels in each dot: 32 x zoom x scale', () => {
  for (const ratio of RATIOS) {
    const { box, cw } = boxAt(ratio);
    const tileDots = TILE_DOTS * 1 * pictureScale(ratio);
    assert.ok(Number.isInteger(tileDots));
    // the tile's size on the page: its dots over the canvas's dots, times the box's CSS size
    const css = (tileDots * box.width) / cw;
    assert.ok(css > 0 && css < 2 * TILE_DOTS, `a tile at ratio ${ratio} is ${css.toFixed(2)} CSS px`);
  }
});

test('the camera stays inside the map in every corner; a map smaller than the view starts at its corner', () => {
  // the first building of the south-east side, the desktop's picture of 980 x 720 dots, a map of 32 x 32 tiles
  const se = cameraIn(26 - 980 / 64, 26 - 720 / 64, 980, 720, TILE_DOTS, 32);
  assert.deepEqual(se, { x: 32 - 980 / TILE_DOTS, y: Math.min(32 - 720 / TILE_DOTS, 26 - 720 / 64) });
  assert.deepEqual(cameraIn(-5, 90, 320, 320, TILE_DOTS, 32), { x: 0, y: 22 });
  assert.deepEqual(cameraIn(12, 12, 2000, 2000, TILE_DOTS, 32), { x: 0, y: 0 });
});
