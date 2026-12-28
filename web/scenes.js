// The scene renderer: one frame of a scene at time T, the same dots as tools/scene.py render().
// Data: web/built/scenes.js (made by web/scenes-build.py). Screen = 320 x 200 palette indices (0-15); 255 is "no colour" in parts only.
import { SCENE_DATA } from './built/scenes.js';

export const W = 320, H = 200, PH = 152, BAND = 61;     // BAND: the shadow, 40 % of the picture height, rounded as in scene.py
const TYPE_CPS = 25, PART_FPS = 6, FILM_FPS = 12.5;
const SLOTS = { 1: [176], 2: [168, 184], 3: [160, 176, 192] };
const WHITE = 1, CYAN = 3, BLUE = 6, DARK_GREY = 11, LIGHT_GREY = 15;
const TRANS_CUT = 'cut';

const bytes = (s) => (typeof Buffer !== 'undefined' ? Buffer.from(s, 'base64') : Uint8Array.from(atob(s), (c) => c.charCodeAt(0)));

export const PALETTE = SCENE_DATA.palette.map((c) => Uint8Array.from(c));   // 16 x [r, g, b]
const PAL = Uint8Array.from(SCENE_DATA.palette.flat());                         // flat, 3 bytes a colour
export const TINT = SCENE_DATA.tints;                                           // colour name -> palette index

export function sceneNames() { return SCENE_DATA.names.slice(); }
export function getScene(name) { return SCENE_DATA.scenes[name] || null; }
export function timelineOf(scene, lang, picks) { return scene ? scene.timelines[lang + '|' + picks.join(',')] || null : null; }

// ---- assets: decoded once, from the data
export function makeAssets(data = SCENE_DATA) {
  const pics = new Map(), parts = new Map(), faces = new Map();
  const picture = (name) => {
    if (!pics.has(name)) {
      if (!data.pictures[name]) return null;
      const half = bytes(data.pictures[name]);               // 160 x 152
      const idx = new Uint8Array(W * PH);
      for (let y = 0; y < PH; y++) for (let x = 0; x < W; x++) idx[y * W + x] = half[y * 160 + (x >> 1)];
      pics.set(name, idx);
    }
    return pics.get(name);
  };
  const part = (name) => {
    if (!parts.has(name)) {
      const p = data.parts[name];
      if (!p) return null;
      parts.set(name, { n: p.n, w: p.w, h: p.h, idx: bytes(p.data) });
    }
    return parts.get(name);
  };
  const face = (name) => {
    if (!faces.has(name)) {
      if (!data.faces[name]) return null;
      faces.set(name, bytes(data.faces[name]));              // 4 frames of 64 x 64
    }
    return faces.get(name);
  };
  return { picture, part, face };
}

let defaultAssetsCache = null;
export function defaultAssets() {
  if (!defaultAssetsCache) defaultAssetsCache = makeAssets();
  return defaultAssetsCache;
}

// ---- colours
const nearestCache = new Map();
function nearest(r, g, b) {
  const key = (r << 16) | (g << 8) | b;
  let v = nearestCache.get(key);
  if (v === undefined) {
    let best = 0, bestD = Infinity;
    for (let c = 0; c < 16; c++) {
      const dr = r - PAL[c * 3], dg = g - PAL[c * 3 + 1], db = b - PAL[c * 3 + 2];
      const d = dr * dr + dg * dg + db * db;
      if (d < bestD) { bestD = d; best = c; }
    }
    v = best;
    if (nearestCache.size < 200000) nearestCache.set(key, v);
  }
  return v;
}

// screen indices -> RGB bytes (320 x 200 x 3)
export function toRGB(screen) {
  const out = new Uint8Array(W * H * 3);
  for (let i = 0; i < W * H; i++) {
    const c = screen[i] * 3;
    out[i * 3] = PAL[c]; out[i * 3 + 1] = PAL[c + 1]; out[i * 3 + 2] = PAL[c + 2];
  }
  return out;
}

// the state at time T, as scene.py's state_at()
export function stateAt(events, T) {
  const st = { pic: null, prev: null, trans: TRANS_CUT, picT: 0, picDur: 0, parts: [], face: null, say: null, choose: null, stars: null, scan: false, effects: [] };
  const parts = new Map();
  for (const e of events) {
    if (e.t > T + 1e-9) break;
    switch (e.op) {
      case 'pic': st.prev = st.pic; st.pic = e.name; st.trans = e.trans; st.picT = e.t; st.picDur = e.dur; break;
      case 'part': parts.set(e.id, e); break;
      case 'clear': parts.clear(); st.face = null; break;
      case 'face': st.face = e; break;
      case 'say': st.say = e; st.choose = null; break;
      case 'choose': st.choose = e; st.say = null; break;
      case 'stars': st.stars = e; break;
      case 'scan': st.scan = e.on; break;
      case 'effect': st.effects.push(e); break;
    }
  }
  st.parts = [...parts.values()];
  if (st.choose && T >= st.choose.t + st.choose.dur) st.choose = null;
  return st;
}

// ---- the transitions, on RGB screens of 320 x 152
function blackRGB() { return new Uint8Array(W * PH * 3); }

function transition(old, cur, kind, p) {
  // old, cur: { idx, rgb } or null (black)
  const cRGB = cur ? cur.rgb : blackRGB(), oRGB = old ? old.rgb : blackRGB();
  if (p >= 1 || kind === 'cut') return Uint8Array.from(cRGB);
  if (kind === 'fade') {
    const out = new Uint8Array(W * PH * 3);
    if (p < 0.5) { const k = 1 - 2 * p; for (let i = 0; i < out.length; i++) out[i] = Math.trunc(oRGB[i] * k); }
    else { const k = 2 * p - 1; for (let i = 0; i < out.length; i++) out[i] = Math.trunc(cRGB[i] * k); }
    return out;
  }
  const out = Uint8Array.from(oRGB);
  if (kind === 'wipe') {
    const b = Math.trunc(p * W);
    for (let y = 0; y < PH; y++) for (let x = 0; x < b; x++) {
      const i = (y * W + x) * 3; out[i] = cRGB[i]; out[i + 1] = cRGB[i + 1]; out[i + 2] = cRGB[i + 2];
    }
  } else if (kind === 'scan') {
    const b = Math.trunc(p * PH);
    const n = b * W * 3;
    for (let i = 0; i < n; i++) out[i] = cRGB[i];
    if (b > 0 && b < PH) for (let x = 0; x < W; x++) { const i = (b * W + x) * 3; out[i] = PAL[WHITE * 3]; out[i + 1] = PAL[WHITE * 3 + 1]; out[i + 2] = PAL[WHITE * 3 + 2]; }
  } else if (kind === 'dissolve') {
    for (let y = 0; y < PH; y++) for (let x = 0; x < W; x++) {
      const tile = (y >> 3) * 40 + (x >> 3);
      const h = (Math.imul(tile, 0x9E3779B1) >>> 0) / 4294967296;
      if (h < p) { const i = (y * W + x) * 3; out[i] = cRGB[i]; out[i + 1] = cRGB[i + 1]; out[i + 2] = cRGB[i + 2]; }
    }
  }
  return out;
}

// a small generator for glitch and shake. NOTE: tools/scene.py uses numpy's generator there, so these two effects
// differ from the PC's picture (see the report of the story lane); every other step is the same.
function makeRng(seed) {
  let s = seed >>> 0;
  return () => { s = (Math.imul(1664525, s) + 1013904223) >>> 0; return s / 4294967296; };
}

// star points of one layer, as scene.py star_points()
function starPoints(seed, layer) {
  const count = { 1: 120, 2: 60, 3: 30 }[layer];
  let s = (seed + layer * 7919) >>> 0;
  const out = [];
  for (let i = 0; i < count; i++) {
    s = (Math.imul(1664525, s) + 1013904223) >>> 0; const x = (s >>> 8) % W;
    s = (Math.imul(1664525, s) + 1013904223) >>> 0; const y = (s >>> 8) % PH;
    out.push([i, x, y]);
  }
  return out;
}

function setRGB(rgb, i, c) { rgb[i] = PAL[c * 3]; rgb[i + 1] = PAL[c * 3 + 1]; rgb[i + 2] = PAL[c * 3 + 2]; }

// draws a picture index map (or colour) on the RGB screen; the same rules as scene.py paste()
function paste(rgb, idx, fw, fh, x, y, offset, alphaOpaque) {
  const x0 = Math.max(x, 0), y0 = Math.max(y, 0), x1 = Math.min(x + fw, W), y1 = Math.min(y + fh, PH);
  if (x1 <= x0 || y1 <= y0) return;
  for (let yy = y0; yy < y1; yy++) for (let xx = x0; xx < x1; xx++) {
    const c = idx[offset + (yy - y) * fw + (xx - x)];
    if (!alphaOpaque && c === 255) continue;
    setRGB(rgb, (yy * W + xx) * 3, c);
  }
}

// draws the text of the screen (palette indices), as scene.py draw_text(); glyphs leave the ground where they have no dot
function drawText(screen, data, x, y, s, colour) {
  for (let k = 0; k < s.length; k++) {
    const x0 = x + 8 * k;
    if (x0 + 8 > W) break;
    const rows = data.font[s[k]] || data.font['?'];
    for (let gy = 0; gy < 8; gy++) for (let gx = 0; gx < 8; gx++) {
      if ((rows[gy] >> (7 - gx)) & 1) screen[(y + gy) * W + x0 + gx] = colour;
    }
  }
}

function centredX(s) { return Math.max(0, Math.trunc((W - 8 * s.length) / 2)); }

// one frame: the screen as palette indices, 320 x 200
export function renderFrame(tl, T, assets = defaultAssets(), data = SCENE_DATA) {
  const st = stateAt(tl.events, T);
  const cur = st.pic ? pictureRGB(assets, st.pic) : null;
  const old = st.prev ? pictureRGB(assets, st.prev) : null;
  const p = st.picDur <= 0 ? 1 : Math.min(1, (T - st.picT) / st.picDur);
  const rgb = transition(old, cur, st.trans, p);

  if (st.stars && st.stars.n) {
    for (let layer = 1; layer <= st.stars.n; layer++) {
      const colour = { 1: DARK_GREY, 2: LIGHT_GREY, 3: WHITE }[layer];
      for (const [i, x0, y] of starPoints(st.stars.seed, layer)) {
        if (layer === 2 && Math.floor((T + i * 0.13) / 0.8) % 2 !== 0) continue;
        const x = layer === 3 ? (((x0 - Math.floor(T / 1.6)) % W) + W) % W : x0;
        if (cur && cur.idx[y * W + x] !== 0) continue;   // stars only show on black of the new picture (no picture: all black)
        setRGB(rgb, (y * W + x) * 3, colour);
      }
    }
  }

  for (const part of st.parts) {
    const pa = assets.part(part.name);
    if (!pa) continue;
    const dt = T - part.t;
    const q = Math.min(1, dt / Math.max(part.dur, 1e-6));
    const x = Math.floor(part.x0 + (part.x1 - part.x0) * q + 0.5);
    const y = Math.floor(part.y0 + (part.y1 - part.y0) * q + 0.5);
    const f = Math.trunc(dt * PART_FPS) % pa.n;   // int() in scene.py: dt may be a hair below 0
    paste(rgb, pa.idx, pa.w, pa.h, x, y, f * pa.w * pa.h, false);
  }

  if (st.face) {
    const fa = assets.face(st.face.name);
    if (fa) {
      const say = st.say;
      const speaking = say && say.t <= T && T < say.end;
      let idx = speaking ? [0, 1, 2, 1][Math.trunc(T * 6.25) % 4] : ((T % 3.7) < 0.12 ? 3 : 0);
      const x = st.face.side === 'left' ? 16 : 240;
      paste(rgb, fa, 64, 64, x, 88, idx * 64 * 64, true);
    }
  }

  const active = st.effects.filter((e) => e.t <= T && T < e.t + e.dur);
  const of = (name) => active.filter((e) => e.name === name);
  for (const e of of('shadow')) {
    const top = PH - (PH + BAND) * ((T - e.t) / e.dur);
    const t0 = Math.floor(top + 0.5);
    const a = Math.max(t0, 0), b = Math.min(t0 + BAND, PH);
    for (let y = a; y < b; y++) for (let x = 0; x < W; x++) {
      const i = (y * W + x) * 3;
      for (let k = 0; k < 3; k++) rgb[i + k] = Math.trunc(rgb[i + k] * 0.45 + PAL[BLUE * 3 + k] * 0.55);
    }
  }
  for (const e of of('tint')) {
    const c = TINT[e.arg];
    for (let i = 0; i < W * PH * 3; i += 3) for (let k = 0; k < 3; k++) rgb[i + k] = Math.trunc(rgb[i + k] * 0.6 + PAL[c * 3 + k] * 0.4);
  }
  for (const e of of('glitch')) {
    const rng = makeRng(Math.trunc(T * FILM_FPS) + Math.trunc(e.t * 1000));
    for (let k = 0; k < 5; k++) {
      const y = Math.floor(rng() * PH), h = 1 + Math.floor(rng() * 6), dx = Math.floor(rng() * 33) - 16;
      for (let yy = y; yy < Math.min(y + h, PH); yy++) {
        const row = Uint8Array.from(rgb.subarray(yy * W * 3, (yy + 1) * W * 3));
        for (let x = 0; x < W; x++) {
          const src = ((x - dx) % W + W) % W;
          for (let q = 0; q < 3; q++) rgb[(yy * W + x) * 3 + q] = row[src * 3 + q];
        }
      }
    }
  }
  for (const e of of('shake')) {
    const q = (T - e.t) / e.dur;
    const rng = makeRng(Math.trunc(T * FILM_FPS) + 99991 + Math.trunc(e.t * 1000));
    const dx = Math.trunc((Math.floor(rng() * 15) - 7) * (1 - q));
    const dy = Math.trunc((Math.floor(rng() * 7) - 3) * (1 - q));
    const src = Uint8Array.from(rgb);
    rgb.fill(0);
    for (let y = 0; y < PH; y++) {
      const sy = y - dy;
      if (sy < 0 || sy >= PH) continue;
      for (let x = 0; x < W; x++) {
        const sx = x - dx;
        if (sx < 0 || sx >= W) continue;
        for (let k = 0; k < 3; k++) rgb[(y * W + x) * 3 + k] = src[(sy * W + sx) * 3 + k];
      }
    }
  }
  if (st.scan) {
    for (let y = 1; y < PH; y += 2) for (let x = 0; x < W; x++) {
      const i = (y * W + x) * 3;
      for (let k = 0; k < 3; k++) rgb[i + k] = Math.trunc(rgb[i + k] * 0.7);
    }
  }
  if (of('flash').length) {
    for (let i = 0; i < W * PH * 3; i += 3) setRGB(rgb, i, WHITE);
  }

  // to the 16 colours of the C64, then the text
  const screen = new Uint8Array(W * H);
  for (let i = 0; i < W * PH; i++) screen[i] = nearest(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
  if (st.choose) {
    const ch = st.choose;
    ch.options.forEach((option, i) => {
      const sel = i + 1 === ch.pick;
      const s = (sel ? '> ' : '  ') + option;
      drawText(screen, data, centredX(s), SLOTS[2][i], s, sel ? CYAN : LIGHT_GREY);
    });
  } else if (st.say) {
    const say = st.say;
    let left = Math.min(say.n, Math.trunc((T - say.t) * TYPE_CPS) + 1);
    const slots = SLOTS[say.lines.length];
    say.lines.forEach((line, i) => {
      const show = line.slice(0, Math.max(left, 0));
      left -= line.length;
      drawText(screen, data, centredX(line), slots[i], show, WHITE);
    });
  }
  return screen;
}

const rgbOfPicture = new WeakMap();
function pictureRGB(assets, name) {
  const idx = assets.picture(name);
  if (!idx) return null;
  if (!rgbOfPicture.has(idx)) {
    const rgb = new Uint8Array(W * PH * 3);
    for (let i = 0; i < W * PH; i++) {
      const c = idx[i] * 3;
      rgb[i * 3] = PAL[c]; rgb[i * 3 + 1] = PAL[c + 1]; rgb[i * 3 + 2] = PAL[c + 2];
    }
    rgbOfPicture.set(idx, rgb);
  }
  return { idx, rgb: rgbOfPicture.get(idx) };
}
