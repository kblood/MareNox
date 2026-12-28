// The map's pictures for the new rules, on the real core: a mole under the ground is not drawn, a hopper in the air is drawn
// lifted with a shadow, an enemy's hidden fighter is neither drawn nor on the small map, our own mine shows and an enemy's
// does not, a boulder's blows show as cracks. A recording canvas stands in for the page's 2D context.
// Run: node --test web/test/rules-view.test.mjs   (after python web/build.py)
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { setupNode } from './viewshot.mjs';

const { makeCanvas } = setupNode();   // before images.js: its .png imports are loaded through the hook
const { loadImages } = await import('../images.js');
const { createView } = await import('../view.js');
const { loadCore, ORDER, NONE, EV } = await import('../core.js');
const { ROSTER } = await import('../built/data.js');

const images = await loadImages();
const UK = (id) => ROSTER.units.findIndex((e) => e.id === id);
const TILE = 32, AMBER = [0xff, 0xc6, 0x48], INK = [0x0b, 0x0d, 0x17];
const RED = '#d8372f';

// a recording 2D context: every drawImage, fillRect and the alpha it was made with
function recorder(w = 1024, h = 768) {
  const log = [];
  const ctx = {
    log, fillStyle: '#000000', strokeStyle: '#000000', lineWidth: 1, globalAlpha: 1, imageSmoothingEnabled: true,
    fillRect(...a) { log.push({ op: 'fillRect', fill: this.fillStyle, alpha: this.globalAlpha, a }); },
    clearRect() {},
    drawImage(src, ...a) { log.push({ op: 'drawImage', src, alpha: this.globalAlpha, a }); },
    beginPath() {}, ellipse() {}, stroke() {}, fill() {},
  };
  return { width: w, height: h, getContext: () => ctx, ctx, log };
}
const UI = { selected: new Set(), building: null, box: null, aim: null };

// the real core, and a view on a recording canvas; `me` is slot 0
async function world(a, b, map = 0, seed = 1) {
  const core = await loadCore();
  core.trial({ a, b, map, front: 0, seed, watch: false });
  const canvas = recorder();
  const view = createView(canvas, core, { me: 0, images, makeCanvas });
  return { core, view, canvas, ctx: canvas.ctx };
}
const unitDraws = (w, kind, slot) => {
  const src = w.view.sprites.unit(kind, slot);
  return w.ctx.log.filter((r) => r.op === 'drawImage' && r.src === src);
};
// the colour of one dot of the ground at a tile (the ground canvas is at 32 dots a tile)
function groundDot(view, x, y) {
  return [...view.ground.getContext('2d').getImageData(x * TILE + 16, y * TILE + 16, 1, 1).data.subarray(0, 3)];
}
// a free dust tile, a few tiles from the edge
function freeTile(core, x0 = 6, y0 = 6) {
  for (let y = y0; y < 26; y++) for (let x = x0; x < 26; x++) {
    const t = y * core.W + x;
    if (!core.m_occ[t] && core.m_ground[t] === 0) return [x, y];
  }
  return null;
}

test('a mole under the ground is not drawn; on the surface it is', async () => {
  const w = await world(2, 1);   // we are the Remnant
  const [x, y] = freeTile(w.core);
  const m = w.core.putUnit(UK('mole'), x, y);
  assert.notEqual(m, NONE);
  assert.ok(m < w.core.UPS, 'our unit is in slot 0');
  w.view.events([]);
  w.view.draw(0, UI);
  assert.equal(unitDraws(w, UK('mole'), 0).length, 1, 'on the surface: drawn');
  w.core.order(m, ORDER.MOVE, x + 3, y);
  for (let i = 0; i < 200 && w.core.u_mode[m] !== 3; i++) w.core.tick();
  assert.equal(w.core.u_mode[m], 3, 'the mole digs: it is under the ground');
  w.ctx.log.length = 0;
  w.view.events(w.core.events());
  w.view.draw(0, UI);
  assert.equal(unitDraws(w, UK('mole'), 0).length, 0, 'under the ground: not drawn');
});

test('a hopper in the air is drawn a third of a tile up, with a dark shadow on its tile', async () => {
  const w = await world(1, 2);   // we are the Mandate: the hopper is ours
  const [x, y] = freeTile(w.core);
  const h = w.core.putUnit(UK('hopper'), x, y);
  assert.ok(h < w.core.UPS, 'our hopper is in slot 0');
  assert.notEqual(h, NONE);
  w.core.order(h, ORDER.MOVE, x + 8, y);
  let flew = false;
  for (let i = 0; i < 300 && !flew; i++) {
    w.core.tick();
    if (w.core.u_mode[h] === 4) flew = true;
  }
  assert.ok(flew, 'the hopper took off');
  const hx = w.core.u_x[h], hy = w.core.u_y[h];
  w.ctx.log.length = 0;
  w.view.events(w.core.events());
  w.view.draw(0, UI);
  const draws = unitDraws(w, UK('hopper'), 0);
  assert.equal(draws.length, 1, 'drawn once');
  assert.equal(draws[0].a[5], Math.round((hy - 1 / 3) * TILE), 'lifted by a third of a tile');
  assert.equal(draws[0].a[4], Math.round(hx * TILE), 'on its own column');
  const shadow = w.ctx.log.find((r) => r.op === 'fillRect' && r.alpha === 0.45 && r.fill === '#0b0d17');
  assert.ok(shadow, 'a dark shadow');
  assert.equal(shadow.a[0], hx * TILE + TILE * 0.2, 'the shadow is on its tile');
  assert.equal(shadow.a[1], hy * TILE + TILE * 0.62, 'the shadow is on its tile, down');
  // above everything: the hopper is the last unit picture drawn
  const last = w.ctx.log.filter((r) => r.op === 'drawImage' && r.src === w.view.sprites.unit(UK('hopper'), 0)).pop();
  assert.equal(last.a[5], Math.round((hy - 1 / 3) * TILE));
});

test('an enemy hidden fighter is not drawn and not on the small map; an enemy seen and not hidden is', async () => {
  const w = await world(1, 2);   // we are the Mandate; the Remnant is the enemy
  const [x, y] = freeTile(w.core, 12, 12);
  const r = w.core.putUnit(UK('rider'), x, y);
  assert.ok(r >= w.core.UPS, 'the enemy rider is in slot 1');
  // seen now, and hidden: it has stood still for 4 looks (nox.h NOX_HIDDEN); the test sets the state the core reads
  w.core.fog = () => 2;
  const dark = w.core.u_dark.slice();
  dark[r] = 4;
  w.core.u_dark = dark;
  w.view.draw(0, UI);
  assert.equal(unitDraws(w, UK('rider'), 1).length, 0, 'hidden: not drawn');
  const hiddenMini = recorder(160, 160);
  w.view.minimap(hiddenMini.ctx, 0, 0, 160, UI);
  const dotAt = (log) => log.some((q) => q.op === 'fillRect' && q.fill === RED && q.a[0] === x * 5 && q.a[1] === y * 5);
  assert.ok(!dotAt(hiddenMini.log), 'hidden: not on the small map');
  dark[r] = 0;
  w.view.draw(0, UI);
  assert.equal(unitDraws(w, UK('rider'), 1).length, 1, 'not hidden: drawn');
  const seenMini = recorder(160, 160);
  w.view.minimap(seenMini.ctx, 0, 0, 160, UI);
  assert.ok(dotAt(seenMini.log), 'not hidden: on the small map');
});

test('our own hidden fighter is drawn dimmed, so the player knows it is there', async () => {
  const w = await world(2, 1);   // we are the Remnant
  const [x, y] = freeTile(w.core, 12, 12);
  const r = w.core.putUnit(UK('rider'), x, y);
  assert.ok(r < w.core.UPS, 'our rider is in slot 0');
  const dark = w.core.u_dark.slice();
  dark[r] = 4;
  w.core.u_dark = dark;
  w.view.draw(0, UI);
  const draws = unitDraws(w, UK('rider'), 0);
  assert.equal(draws.length, 1, 'drawn');
  assert.equal(draws[0].alpha, 0.5, 'dimmed');
  dark[r] = 0;
  w.ctx.log.length = 0;
  w.view.draw(0, UI);
  assert.equal(unitDraws(w, UK('rider'), 0)[0].alpha, 1, 'not hidden: full');
});

test('our own mine shows on the ground of a Remnant player; an enemy mine never', async () => {
  // the Remnant is ours: a rider lays a mine where it stands
  const ours = await world(2, 1);
  const [x, y] = freeTile(ours.core);
  const r = ours.core.putUnit(UK('rider'), x, y);
  assert.ok(r < ours.core.UPS);
  ours.view.draw(0, UI);
  assert.notDeepEqual(groundDot(ours.view, x, y), AMBER, 'no mine yet');
  ours.core.order(r, ORDER.MOVE, x, y);
  assert.equal(ours.core.m_ground[y * ours.core.W + x] & 8, 8, 'the core laid the mine');
  ours.view.events(ours.core.events());
  ours.view.draw(0, UI);
  assert.deepEqual(groundDot(ours.view, x, y), AMBER, 'ours: a mark on the ground');

  // the Remnant is the enemy: its mine is never drawn for us
  const theirs = await world(1, 2);
  const [ex, ey] = freeTile(theirs.core);
  const e = theirs.core.putUnit(UK('rider'), ex, ey);
  assert.ok(e >= theirs.core.UPS);
  theirs.core.order(e, ORDER.MOVE, ex, ey);
  assert.equal(theirs.core.m_ground[ey * theirs.core.W + ex] & 8, 8, 'the core laid the mine');
  theirs.view.events(theirs.core.events());
  theirs.view.draw(0, UI);
  assert.notDeepEqual(groundDot(theirs.view, ex, ey), AMBER, 'theirs: never drawn');
});

test('a boulder that is hit shows cracks on the ground; the ground is painted again', async () => {
  const w = await world(1, 2, 6);   // map 6: boulders; we are the Mandate, with a trooper
  const core = w.core;
  let spot = null;
  for (let y = 2; y < 30 && !spot; y++) for (let x = 2; x < 30 && !spot; x++) {
    const t = y * core.W + x;
    if ((core.m_ground[t] & 7) !== 4 || core.m_occ[t]) continue;
    const l = y * core.W + x - 1;
    if (!core.m_occ[l] && (core.m_ground[l] & 0xc7) === 0) spot = [x, y];
  }
  assert.ok(spot, 'a boulder with a free tile beside it');
  const [bx, by] = spot;
  const tr = core.putUnit(UK('trooper'), bx - 1, by);
  assert.ok(tr < core.UPS);
  w.view.draw(0, UI);
  const before = [...w.view.ground.getContext('2d').getImageData(bx * TILE, by * TILE, TILE, TILE).data];
  core.order(tr, ORDER.ATTACK, bx, by);
  const blows = [];
  for (let i = 0; i < 400 && !blows.length; i++) {
    core.tick();
    for (const e of core.events()) if (e.what === EV.BLOW) blows.push(e);
  }
  assert.ok(blows.length > 0, 'the trooper hits the boulder');
  assert.equal(blows[0].b, bx);
  assert.equal(blows[0].c, by);
  w.view.events(core.events());
  w.view.draw(0, UI);
  const after = [...w.view.ground.getContext('2d').getImageData(bx * TILE, by * TILE, TILE, TILE).data];
  assert.notDeepEqual(after, before, 'the ground of the boulder is painted again');
  const ink = (d) => { let n = 0; for (let p = 0; p < d.length; p += 4) if (d[p] === INK[0] && d[p + 1] === INK[1] && d[p + 2] === INK[2]) n++; return n; };
  assert.ok(ink(after) > ink(before), 'cracks in ink');
});

test('the view reads the new rules without an error for a few hundred ticks', async () => {
  const w = await world(2, 1, 0, 5);
  for (let i = 0; i < 300; i++) {
    w.core.tick();
    w.view.events(w.core.events());
    w.view.draw(0.5, UI);
    w.view.minimap(recorder(160, 160).ctx, 0, 0, 160, UI);
  }
  assert.ok(w.core.ticks() >= 300 || w.core.winner() !== null);
  assert.ok(Number.isFinite(w.view.stats.repainted));
});
