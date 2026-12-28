// Pictures without a browser. A small software canvas that does what view.js asks (drawImage with source rectangles, fillRect,
// clearRect, getImageData, no smoothing), a PNG reader and writer on node's zlib, and the node stand-ins that view.js and
// images.js need: Image, a canvas factory, and the PNG imports (a loader hook gives each .png file its path).
//   node web/test/viewshot.mjs [out.png] [ticks]   renders a real game after 1500 ticks (or ticks); default test-results/view.png
//   node web/test/viewshot.mjs [out.png] scene    renders a fixed scene of the new rules; default test-results/viewshot-scene.png
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { inflateSync, deflateSync } from 'node:zlib';
import { register } from 'node:module';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const HOOK = `
import { fileURLToPath } from 'node:url';
export async function load(url, context, nextLoad) {
  if (url.endsWith('.png')) {
    return { format: 'module', shortCircuit: true, source: 'export default ' + JSON.stringify(fileURLToPath(url)) + ';' };
  }
  return nextLoad(url, context);
}`;

// ---- PNG ----
export function decodePng(buf) {
  let p = 8, w = 0, h = 0, bd = 0, ct = 0;
  const idat = [];
  while (p < buf.length) {
    const len = buf.readUInt32BE(p), type = buf.toString('latin1', p + 4, p + 8), data = buf.subarray(p + 8, p + 8 + len);
    if (type === 'IHDR') { w = data.readUInt32BE(0); h = data.readUInt32BE(4); bd = data[8]; ct = data[9]; }
    else if (type === 'IDAT') idat.push(data);
    else if (type === 'IEND') break;
    p += 12 + len;
  }
  if (bd !== 8 || (ct !== 6 && ct !== 2)) throw new Error(`png: only 8-bit RGB or RGBA (bit depth ${bd}, type ${ct})`);
  const bpp = ct === 6 ? 4 : 3, stride = w * bpp, raw = inflateSync(Buffer.concat(idat));
  const out = new Uint8ClampedArray(w * h * 4);
  let prev = new Uint8Array(stride), rp = 0;
  for (let y = 0; y < h; y++) {
    const f = raw[rp++], line = new Uint8Array(stride);
    for (let i = 0; i < stride; i++) {
      const x = raw[rp++], a = i >= bpp ? line[i - bpp] : 0, b = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
      let v;
      if (f === 0) v = x;
      else if (f === 1) v = x + a;
      else if (f === 2) v = x + b;
      else if (f === 3) v = x + ((a + b) >> 1);
      else {
        const pp = a + b - c, pa = Math.abs(pp - a), pb = Math.abs(pp - b), pc = Math.abs(pp - c);
        v = x + (pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
      }
      line[i] = v & 255;
    }
    for (let x = 0; x < w; x++) {
      const o = (y * w + x) * 4, s = x * bpp;
      out[o] = line[s];
      out[o + 1] = line[s + 1];
      out[o + 2] = line[s + 2];
      out[o + 3] = bpp === 4 ? line[s + 3] : 255;
    }
    prev = line;
  }
  return { width: w, height: h, data: out };
}

const CRC = new Uint32Array(256).map((_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});
const crc32 = (buf) => {
  let c = 0xffffffff;
  for (const b of buf) c = CRC[(c ^ b) & 255] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
};
function chunk(type, data) {
  const head = Buffer.alloc(8), body = Buffer.concat([Buffer.from(type, 'latin1'), data]), tail = Buffer.alloc(4);
  head.writeUInt32BE(data.length, 0);
  tail.writeUInt32BE(crc32(body), 0);
  return Buffer.concat([head.subarray(0, 4), body, tail]);
}
// RGBA, 8 bits, no filter: img = {width, height, data}
export function encodePng(img) {
  const { width: w, height: h, data } = img;
  const raw = Buffer.alloc((w * 4 + 1) * h);
  for (let y = 0; y < h; y++) {
    raw[y * (w * 4 + 1)] = 0;
    Buffer.from(data.buffer, data.byteOffset + y * w * 4, w * 4).copy(raw, y * (w * 4 + 1) + 1);
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0);
  ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8;
  ihdr[9] = 6;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}

// ---- the software canvas ----
const hex = (s) => {
  const v = parseInt(s.slice(1), 16);
  return [(v >> 16) & 255, (v >> 8) & 255, v & 255];
};
export class SoftCanvas {
  constructor(w, h) {
    this.width = w;
    this.height = h;
    this.data = new Uint8ClampedArray(w * h * 4);
    this.ctx = null;
  }
  getContext() {
    if (!this.ctx) this.ctx = new SoftCtx(this);
    return this.ctx;
  }
}
class SoftCtx {
  constructor(c) {
    this.c = c;
    this.fill = [0, 0, 0];
    this.globalAlpha = 1;
    this.imageSmoothingEnabled = true;
  }
  set fillStyle(s) { this.fill = s.startsWith('#') ? hex(s) : [0, 0, 0]; }
  get fillStyle() { return '#' + this.fill.map((v) => v.toString(16).padStart(2, '0')).join(''); }
  // source over, straight alpha
  blend(p, r, g, b, a) {
    const d = this.c.data;
    if (a >= 255) { d[p] = r; d[p + 1] = g; d[p + 2] = b; d[p + 3] = 255; return; }
    if (a <= 0) return;
    const sa = a / 255, da = d[p + 3] / 255, oa = sa + da * (1 - sa);
    if (oa <= 0) return;
    d[p] = (r * sa + d[p] * da * (1 - sa)) / oa;
    d[p + 1] = (g * sa + d[p + 1] * da * (1 - sa)) / oa;
    d[p + 2] = (b * sa + d[p + 2] * da * (1 - sa)) / oa;
    d[p + 3] = oa * 255;
  }
  bounds(x, y, w, h) {
    const x0 = Math.max(0, Math.round(x)), y0 = Math.max(0, Math.round(y));
    const x1 = Math.min(this.c.width, Math.round(x + w)), y1 = Math.min(this.c.height, Math.round(y + h));
    return [x0, y0, x1, y1];
  }
  fillRect(x, y, w, h) {
    const [x0, y0, x1, y1] = this.bounds(x, y, w, h), a = Math.round(this.globalAlpha * 255);
    const [r, g, b] = this.fill;
    for (let j = y0; j < y1; j++) for (let i = x0; i < x1; i++) this.blend((j * this.c.width + i) * 4, r, g, b, a);
  }
  // outlines are not drawn by this canvas: rings and ellipses are left out of the picture
  beginPath() {}
  ellipse() {}
  stroke() {}
  clearRect(x, y, w, h) {
    const [x0, y0, x1, y1] = this.bounds(x, y, w, h), d = this.c.data;
    for (let j = y0; j < y1; j++) for (let i = x0; i < x1; i++) d.fill(0, (j * this.c.width + i) * 4, (j * this.c.width + i) * 4 + 4);
  }
  // drawImage(src, dx, dy) | (src, dx, dy, dw, dh) | (src, sx, sy, sw, sh, dx, dy, dw, dh)
  drawImage(src, ...a) {
    let sx = 0, sy = 0, sw = src.width, sh = src.height, dx, dy, dw, dh;
    if (a.length === 2) [dx, dy, dw, dh] = [a[0], a[1], src.width, src.height];
    else if (a.length === 4) [dx, dy, dw, dh] = a;
    else [sx, sy, sw, sh, dx, dy, dw, dh] = a;
    const x0 = Math.round(dx), y0 = Math.round(dy), x1 = Math.round(dx + dw), y1 = Math.round(dy + dh);
    const ga = this.globalAlpha, fa = Math.round(ga * 255);
    const cw = this.c.width, ch = this.c.height;
    for (let j = Math.max(0, y0); j < Math.min(ch, y1); j++) {
      const sj = Math.min(src.height - 1, Math.max(0, Math.floor(sy + ((j + 0.5 - dy) * sh) / dh)));
      for (let i = Math.max(0, x0); i < Math.min(cw, x1); i++) {
        const si = Math.min(src.width - 1, Math.max(0, Math.floor(sx + ((i + 0.5 - dx) * sw) / dw)));
        const s = (sj * src.width + si) * 4, sa = (src.data[s + 3] * fa) / 255;
        if (sa <= 0) continue;
        this.blend((j * cw + i) * 4, src.data[s], src.data[s + 1], src.data[s + 2], sa);
      }
    }
  }
  getImageData(x, y, w, h) {
    const out = { width: w, height: h, data: new Uint8ClampedArray(w * h * 4) };
    for (let j = 0; j < h; j++) {
      for (let i = 0; i < w; i++) {
        const sx = x + i, sy = y + j;
        if (sx < 0 || sy < 0 || sx >= this.c.width || sy >= this.c.height) continue;
        const s = (sy * this.c.width + sx) * 4, o = (j * w + i) * 4;
        out.data.set(this.c.data.subarray(s, s + 4), o);
      }
    }
    return out;
  }
  putImageData(img, x, y) {
    for (let j = 0; j < img.height; j++) {
      for (let i = 0; i < img.width; i++) {
        const dx = x + i, dy = y + j;
        if (dx < 0 || dy < 0 || dx >= this.c.width || dy >= this.c.height) continue;
        const o = (dy * this.c.width + dx) * 4, s = (j * img.width + i) * 4;
        this.c.data.set(img.data.subarray(s, s + 4), o);
      }
    }
  }
}

// ---- node stand-ins ----
class NodeImage {
  constructor() {
    this.onload = null;
    this.onerror = null;
    this.width = 0;
    this.height = 0;
    this.data = null;
  }
  set src(v) {
    this._src = v;
    setTimeout(() => {
      try {
        const buf = v.startsWith('data:') ? Buffer.from(v.slice(v.indexOf(',') + 1), 'base64') : readFileSync(v);
        const img = decodePng(buf);
        this.width = img.width;
        this.height = img.height;
        this.data = img.data;
        if (this.onload) this.onload();
      } catch (e) {
        if (this.onerror) this.onerror(e);
      }
    }, 0);
  }
  get src() { return this._src; }
}

// Makes node able to load images.js and view.js: the PNG hook, Image, and the canvas factory. Returns {makeCanvas}.
export function setupNode() {
  register('data:text/javascript,' + encodeURIComponent(HOOK));
  if (!globalThis.Image) globalThis.Image = NodeImage;
  return { makeCanvas: (w, h) => new SoftCanvas(w, h) };
}

// ---- the picture ----
async function render(out, ticks) {
  const { makeCanvas } = setupNode();
  const { loadImages } = await import('../images.js');
  const { createView } = await import('../view.js');
  const { loadCore } = await import('../core.js');
  const images = await loadImages();
  const core = await loadCore();
  core.trial({ a: 0, b: 1, map: 0, front: 16, seed: 1, watch: true });
  const canvas = new SoftCanvas(1024, 768);
  const view = createView(canvas, core, { me: 0, images, makeCanvas });
  for (let i = 0; i < ticks && core.winner() === null; i++) {
    core.tick();
    view.events(core.events());
  }
  view.camera = { x: 0, y: 0, zoom: 2 };
  view.draw(0.5, { selected: new Set(), building: null, box: null, aim: null });
  const ctx = canvas.getContext('2d');
  view.minimap(ctx, 1024 - 260, 8, 256, { selected: new Set() });
  mkdirSync(path.dirname(out), { recursive: true });
  writeFileSync(out, encodePng(canvas));
  console.log(`wrote ${out}: tick ${core.ticks()}, repainted ${view.stats.repainted} ground tiles`);
}

// ---- the scene: our Remnant on the left, the Mandate enemy in flight; the new rules in one picture ----
// Remnant is slot 0 (we), the Mandate slot 1 (the computer). Every state set here is a rule the core keeps; the
// hidden rider is set hidden at once (u_dark 4) because standing still takes many ticks.
function findArea(c, w, h) {
  for (let y = 4; y < c.W - h - 4; y++) for (let x = 4; x < c.W - w - 4; x++) {
    let ok = true;
    for (let j = 0; j < h && ok; j++) for (let i = 0; i < w && ok; i++) {
      const t = (y + j) * c.W + x + i;
      ok = !c.m_occ[t] && (c.m_ground[t] & 0xc7) === 0;
    }
    if (ok) return [x, y];
  }
  throw new Error('no open ground for the scene');
}
async function renderScene(out) {
  const { makeCanvas } = setupNode();
  const { loadImages } = await import('../images.js');
  const { createView } = await import('../view.js');
  const { loadCore, ORDER } = await import('../core.js');
  const images = await loadImages();
  const core = await loadCore();
  const UK = (id) => core.roster.units.findIndex((e) => e.id === id);
  core.trial({ a: 2, b: 1, map: 0, seed: 1 });
  const view = createView(new SoftCanvas(1024, 768), core, { me: 0, images, makeCanvas });
  const step = () => { core.tick(); view.events(core.events()); };
  const [x0, y0] = findArea(core, 10, 4);
  // a mine: the rider is sent to its own tile (it lays the mine there), then walks two tiles on
  const rider = core.putUnit(UK('rider'), x0 + 1, y0 + 1);
  core.order(rider, ORDER.MOVE, x0 + 1, y0 + 1);
  core.order(rider, ORDER.MOVE, x0 + 3, y0 + 1);
  // a hidden unit of ours: a rider that has stood still (dimmed when it is ours)
  const hidden = core.putUnit(UK('rider'), x0 + 7, y0);
  core.u_dark[hidden] = 4;
  // a mole digging: it goes under, and the picture is taken as it comes up
  const mole = core.putUnit(UK('mole'), x0 + 3, y0 + 2);
  core.order(mole, ORDER.MOVE, x0 + 9, y0 + 2);
  for (let i = 0; i < 1500 && core.u_mode[mole] !== 3; i++) step();
  for (let i = 0; i < 1500 && core.u_mode[mole] === 3; i++) step();
  // a Mandate hopper flying over the field (the enemy: lifted, shadow on its tile)
  const hopper = core.putUnit(UK('hopper'), x0, y0 + 3);
  core.order(hopper, ORDER.MOVE, x0 + 9, y0 + 3);
  for (let i = 0; i < 600 && core.u_mode[hopper] !== 4; i++) step();
  // a boulder half broken: three of its seven blows (m_ground bits 3..5 hold the count, see fight.c blow)
  const bt = (y0 + 5) * core.W + x0 + 5;
  core.m_ground[bt] = 4 | (3 << 3);
  for (let i = 0; i < 4; i++) step();
  const canvas = new SoftCanvas(1024, 768);
  const picture = createView(canvas, core, { me: 0, images, makeCanvas });
  picture.events(core.events());
  picture.camera = { x: x0 - 1, y: y0 - 2, zoom: 2 };
  picture.draw(0.5, { selected: new Set(), building: null, box: null, aim: null });
  const ctx = canvas.getContext('2d');
  picture.minimap(ctx, 1024 - 260, 8, 256, { selected: new Set() });
  mkdirSync(path.dirname(out), { recursive: true });
  writeFileSync(out, encodePng(canvas));
  const list = [];
  for (let u = 0; u < core.U; u++) {
    if (core.u_kind[u] === 255) continue;
    list.push(`${core.roster.units[core.u_kind[u]].id}@${core.u_x[u]},${core.u_y[u]} mode ${core.u_mode[u]} dark ${core.u_dark[u]} side ${u < core.UPS ? 'ours' : 'enemy'}`);
  }
  console.log(`wrote ${out}: tick ${core.ticks()}, area ${x0},${y0}; units: ${list.join('; ')}`);
}

if (process.argv[1] && fileURLToPath(import.meta.url) === path.resolve(process.argv[1])) {
  const here = path.dirname(fileURLToPath(import.meta.url));
  const job = process.argv[3] === 'scene'
    ? renderScene(process.argv[2] || path.join(here, '..', '..', 'test-results', 'viewshot-scene.png'))
    : render(process.argv[2] || path.join(here, '..', '..', 'test-results', 'view.png'), Number(process.argv[3]) || 1500);
  job.catch((e) => {
    console.error(e);
    process.exit(1);
  });
}
