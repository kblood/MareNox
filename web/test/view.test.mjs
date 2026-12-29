// node --test web/test/view.test.mjs   (after python web/build.py). No browser: pictures are software canvases (viewshot.mjs).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { setupNode, SoftCanvas } from './viewshot.mjs';

const { makeCanvas } = setupNode();   // before images.js: its .png imports are loaded through the hook
const { loadImages } = await import('../images.js');
const { createView, tileHash, dirTo } = await import('../view.js');
const { loadCore } = await import('../core.js');

const HERE = path.dirname(fileURLToPath(import.meta.url));
const images = await loadImages();
const W = 32;
const DX = [1, 1, 0, -1, -1, -1, 0, 1], DY = [0, 1, 1, 1, 0, -1, -1, -1];
// NIGHT_COLOURS of tools/board.py
const NIGHT = new Map([['1c1b22', '0a0c1c'], ['2f2d36', '141a36'], ['47444d', '1f284c'], ['66616a', '333f6a'], ['8d868c', '4f5d8a'], ['4b2a73', '3a2a78']]);

const px = (c, x, y) => {
  const o = (y * c.width + x) * 4;
  return [...c.data.subarray(o, o + 4)];
};
const hexOf = (p) => p.slice(0, 3).map((v) => v.toString(16).padStart(2, '0')).join('');

// one tile of a sheet (fine: 32 x 32), as the source pixels: sheet = SoftCanvas-like {width, data}
function cellOf(sheet, col, row, size = 32) {
  const out = [];
  for (let y = 0; y < size; y++) {
    for (let x = 0; x < size; x++) out.push(px(sheet, col * size + x, row * size + y).join(','));
  }
  return out;
}
function cellOfCanvas(c, col, row, size = 32) {
  const out = [];
  for (let y = 0; y < size; y++) {
    for (let x = 0; x < size; x++) out.push(px(c, col * size + x, row * size + y).join(','));
  }
  return out;
}
const nightOf = (p) => {
  const hex = hexOf(p);
  if (p[3] && NIGHT.has(hex)) {
    const n = NIGHT.get(hex);
    return [parseInt(n.slice(0, 2), 16), parseInt(n.slice(2, 4), 16), parseInt(n.slice(4, 6), 16), p[3]];
  }
  return p;
};

function game(opt = {}) {
  return loadCore().then((core) => {
    core.trial({ a: 0, b: 1, map: 0, front: 0, seed: 1, watch: false, ...opt });
    return core;
  });
}

test('the pictures load with the sizes of docs/ART.md', () => {
  assert.equal(images.ground.rock.width, 128);
  assert.equal(images.ground.rock.height, 128);
  assert.equal(images.ground.sand.height, 64);
  assert.equal(images.effects.shot.width, 256);
  assert.equal(Object.keys(images.units).length, 18);
  assert.equal(Object.keys(images.buildings).length, 24);
  assert.equal(images.units.mote.width, 160);
  assert.equal(images.buildings.core.width, 768);
  assert.equal(images.buildings.core.height, 64);
});

test('tile hash spreads over the four picture kinds, and dirTo follows core u_dir', () => {
  const kinds = new Set();
  for (let x = 0; x < 10; x++) for (let y = 0; y < 10; y++) kinds.add(tileHash(x, y) & 3);
  assert.equal(kinds.size, 4);
  assert.equal(tileHash(3, 5), tileHash(3, 5));
  assert.equal(dirTo(0, 0, 1, 0), 0);    // east
  assert.equal(dirTo(0, 0, 1, 1), 1);    // south-east
  assert.equal(dirTo(0, 0, 0, 1), 2);    // south
  assert.equal(dirTo(0, 0, -1, -1), 5);  // north-west
  assert.equal(dirTo(0, 0, 1, -1), 7);   // north-east
});

test('rock picks its picture by the neighbours that are rock too', async () => {
  const core = await game();
  for (let y = 10; y <= 12; y++) for (let x = 10; x <= 12; x++) core.m_ground[y * W + x] = 3;
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  const ground = view.ground;
  // the middle tile has rock on all four sides: frame 15 (cell 3, 3 of the 4 x 4 sheet)
  assert.deepEqual(cellOfCanvas(ground, 11, 11), cellOf(images.ground.rock, 3, 3), 'centre of a block');
  // the north-west corner has rock to the east and south only: frame 2 + 4 = 6 (cell 2, 1)
  assert.deepEqual(cellOfCanvas(ground, 10, 10), cellOf(images.ground.rock, 2, 1), 'corner of a block');
});

test('sand with less than 30 in it takes the half-empty row', async () => {
  const core = await game();
  const t = 20 * W + 20;
  core.m_ground[t] = 1;
  core.m_amt[t] = 10;
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  const f = tileHash(20, 20) & 3;
  assert.deepEqual(cellOfCanvas(view.ground, 20, 20), cellOf(images.ground.sand, f, 1), 'half empty');
  core.m_amt[t] = 60;
  core.tick();
  view.events([]);
  view.draw(0, {});
  assert.deepEqual(cellOfCanvas(view.ground, 20, 20), cellOf(images.ground.sand, f, 0), 'full again');
});

test('the night is the second set of ground colours, one hard edge by rows', async () => {
  const core = await game({ front: 16 });
  const dark = [...Array(W).keys()].filter((y) => core.dark(y));
  const day = [...Array(W).keys()].filter((y) => !core.dark(y));
  assert.ok(dark.length > 0 && day.length > 0, 'the night band is in the picture');
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  const dustAt = (y) => {
    for (let x = 0; x < W; x++) if ((core.m_ground[y * W + x] & 7) === 0 && !(core.m_occ[y * W + x] & 0x80)) return x;
    return -1;
  };
  for (const y of [dark[0], day[0]]) {
    const x = dustAt(y);
    assert.ok(x >= 0);
    const f = tileHash(x, y) & 3;
    const want = cellOf(images.ground.dust, f, 0).map((s) => s.split(',').map(Number)).map(nightOf);
    const gotPx = [];
    for (let j = 0; j < 32; j++) for (let i = 0; i < 32; i++) gotPx.push(px(view.ground, x * 32 + i, y * 32 + j));
    const expect = core.dark(y) ? want : cellOf(images.ground.dust, f, 0).map((s) => s.split(',').map(Number));
    assert.deepEqual(gotPx.map((p) => p.join(',')), expect.map((p) => p.join(',')), `row ${y} ${core.dark(y) ? 'night' : 'day'}`);
  }
});

test('a unit sheet mirrors its west and south-west cells, and its team colours are the slot\'s', async () => {
  const core = await game();
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  const s0 = view.sprites.unit(0, 0), s1 = view.sprites.unit(0, 1);
  const cell = (c, d, r) => {
    const out = [];
    for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) out.push(px(c, d * 32 + x, r * 32 + y).join(','));
    return out;
  };
  const mirror = (c, d, r) => {
    const out = [];
    for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) out.push(px(c, d * 32 + 31 - x, r * 32 + y).join(','));
    return out;
  };
  for (let r = 0; r < 4; r++) {
    assert.deepEqual(cell(s0, 4, r), mirror(s0, 0, r), `west is east mirrored, row ${r}`);
    assert.deepEqual(cell(s0, 3, r), mirror(s0, 1, r), `south-west is south-east mirrored, row ${r}`);
    assert.deepEqual(cell(s0, 5, r), mirror(s0, 7, r), `north-west is north-east mirrored, row ${r}`);
  }
  // the palette's team colour does not survive in slot 1; slot 1's colour is there instead
  const hasColour = (c, v) => {
    const p = [(v >> 16) & 255, (v >> 8) & 255, v & 255].join(',');
    for (let i = 0; i < c.data.length; i += 4) if (c.data[i + 3] && [c.data[i], c.data[i + 1], c.data[i + 2]].join(',') === p) return true;
    return false;
  };
  const teamSrc = { team0: 0x40104f, team1: 0x8c1fa8, team2: 0xd64ff0, team3: 0xf7b3ff };
  // the trooper (index 7) carries team colours; the mote does not
  const t0 = view.sprites.unit(7, 0), t1 = view.sprites.unit(7, 1);
  const srcTeams = Object.values(teamSrc).filter((v) => hasColour(images.units.trooper, v));
  assert.ok(srcTeams.length > 0, 'the trooper carries team colours to change');
  for (const v of srcTeams) assert.equal(hasColour(t1, v), false, 'palette team colour replaced in slot 1');
  assert.ok(hasColour(t1, 0x6e1720) || hasColour(t1, 0xd8372f), 'the slot 1 colour is there');
});

test('fog: never seen is black, seen and far is clear ground at the base', async () => {
  const core = await game();
  const c = new SoftCanvas(1024, 1024);
  const v = createView(c, core, { me: 0, images, makeCanvas });
  v.camera = { x: 0, y: 0, zoom: 1 };
  v.draw(0, {});
  assert.equal(hexOf(px(c, 31 * 32 + 16, 31 * 32 + 16)), '000000', 'far corner is never seen');
  const near = px(c, 4 * 32 + 16, 6 * 32 + 16);
  assert.notEqual(hexOf(near), '000000', 'near the base is seen');
});

test('a step glides from the old tile to the new one, and ends there', async () => {
  const core = await game({ watch: true });
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  let found = null;
  for (let i = 0; i < 400 && !found; i++) {
    core.tick();
    const list = core.events();
    view.events(list);
    const e = list.find((ev) => ev.what === 1);
    if (e) found = { u: e.a, d: e.b };
  }
  assert.ok(found, 'a unit stepped');
  const { u, d } = found;
  const [x0, y0] = view.unitAt(u, 0);
  assert.equal(x0, core.u_x[u] - DX[d]);
  assert.equal(y0, core.u_y[u] - DY[d]);
  const [x1, y1] = view.unitAt(u, 1000);
  assert.equal(x1, core.u_x[u]);
  assert.equal(y1, core.u_y[u]);
});

test('the ground is repainted only where a tile changed', async () => {
  const core = await game();
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  const first = view.stats.repainted;
  assert.equal(first, W * W, 'every tile once at the start');
  view.draw(0, {});
  view.draw(0.5, {});
  assert.equal(view.stats.repainted, first, 'no tick, nothing repainted');
  core.tick();
  view.events(core.events());
  view.draw(0, {});
  const delta = view.stats.repainted - first;
  assert.ok(delta < W * W, `one tick repaints only what changed (${delta})`);
});

test('zoom and the camera: toTile gives the tile under a dot', async () => {
  const core = await game();
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  view.camera = { x: 3, y: 4, zoom: 2 };
  assert.deepEqual(view.toTile(128, 64), { x: 5, y: 5 });
  view.camera = { x: 0, y: 0, zoom: 3 };
  assert.deepEqual(view.toTile(96, 192), { x: 1, y: 2 });
});

test('a mark shows for its life and then goes', async () => {
  const core = await game();
  const view = createView(new SoftCanvas(128, 128), core, { me: 0, images, makeCanvas });
  view.mark(5, 5, 2);
  assert.ok(view.effects.some((e) => e.kind === 'mark'));
  for (let i = 0; i < 12; i++) {
    core.tick();
    view.events(core.events());
  }
  view.draw(0, {});
  assert.equal(view.effects.some((e) => e.kind === 'mark'), false);
});

test('the small map is drawn and shows the camera', async () => {
  const core = await game();
  const view = createView(new SoftCanvas(64, 64), core, { me: 0, images, makeCanvas });
  const out = new SoftCanvas(300, 300);
  view.camera = { x: 0, y: 0, zoom: 1 };
  view.minimap(out.getContext('2d'), 10, 10, 256, {});
  assert.notEqual(px(out, 12, 12)[3], 0, 'the frame of the map');
  assert.deepEqual(view.minimapTile(10 + 128, 10 + 128, 10, 10, 256), { x: 16, y: 16 });
});

test('the picture on disk is a PNG that decodes', () => {
  const buf = readFileSync(path.join(HERE, '..', '..', 'art', 'ground', 'fine', 'rock.png'));
  assert.equal(buf.readUInt32BE(16), 128);
  assert.ok(buf.subarray(0, 8).equals(Buffer.from([137, 80, 78, 71, 13, 10, 26, 10])));
});

// a canvas resets its 2D context when its size is set (smoothing back on): a resize must leave the pixels sharp
test('a resize keeps the picture unsmoothed: the size of the canvas resets the context', async () => {
  const core = await game();
  const canvas = new SoftCanvas(64, 64);
  const ctx = canvas.getContext('2d');
  let w = 64, h = 64;
  Object.defineProperty(canvas, 'width', { get: () => w, set: (v) => { w = v; ctx.imageSmoothingEnabled = true; } });
  Object.defineProperty(canvas, 'height', { get: () => h, set: (v) => { h = v; ctx.imageSmoothingEnabled = true; } });
  const view = createView(canvas, core, { me: 0, images, makeCanvas });
  assert.equal(ctx.imageSmoothingEnabled, false, 'set at the start');
  view.resize(128, 96);
  assert.equal(canvas.width, 128);
  assert.equal(ctx.imageSmoothingEnabled, false, 'still off after the resize');
});
