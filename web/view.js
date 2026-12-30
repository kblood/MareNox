// The map on the screen: the ground (one canvas of the whole map, only the tiles that changed are painted again), fog,
// buildings, units, effects and the small map. It reads the core and never changes it.
// A tile is 32 dots of the fine set (docs/ART.md); the camera's zoom 1, 2 or 3 makes it 32, 64 or 96 dots.

const TILE = 32;
const NONE = 255, BLD = 0x80;
const DX = [1, 1, 0, -1, -1, -1, 0, 1], DY = [0, 1, 1, 1, 0, -1, -1, -1];          // as core.js: 0 east, 2 south
const G_DUST = 0, G_SAND = 1, G_DARK = 2, G_ROCK = 3, G_BOULDER = 4, G_RIM = 5, G_ICE = 6;   // core.js GROUND
const EV = { STEP: 1, SHOT: 2, DIE: 3, BLD: 4, BORN: 5, GROUND: 6, BIG: 7, DOWN: 9, BLOW: 10, MINE: 11 };
const MODE_UNDER = 3, MODE_FLY = 4;                 // nox.h NOX_UNDER, NOX_FLY
const NOX_MINE = 8;                                 // m_ground bit 3: a mine (not on a boulder, where bits 3..5 count the blows)
const HIDE_TURNS = 4;                               // nox.h NOX_HIDDEN: u_dark from 4 (3 seconds still)
const ALARM_SHOW = 50;                              // core ticks (5 s) the mark of an attack on ours stays on the view and the small map
const CHIP = '#b7c2d1';                             // palette steel3: the chips off a boulder
// sheets by index (docs/GROUND.md); scorch and wall lie over the other ground
const SHEETS = ['dust', 'sand', 'dark', 'rock', 'boulder', 'rim', 'ice', 'scorch', 'wall'];
const S_DUST = 0, S_SAND = 1, S_DARK = 2, S_ROCK = 3, S_BOULDER = 4, S_RIM = 5, S_ICE = 6, S_SCORCH = 7, S_WALL = 8;
// the four colours the game changes per slot (art/palette.json team0-team3)
const TEAM_SRC = [0x40104f, 0x8c1fa8, 0xd64ff0, 0xf7b3ff];
const TEAM_DEFAULT = [[0x0e4d63, 0x1f93a8, 0x6fe3ea, 0xf4f8ff], [0x6e1720, 0xd8372f, 0xd07a1a, 0xffc648]];
// the colours of the ground at night (NIGHT_COLOURS in tools/board.py)
const NIGHT = new Map([[0x1c1b22, 0x0a0c1c], [0x2f2d36, 0x141a36], [0x47444d, 0x1f284c], [0x66616a, 0x333f6a], [0x8d868c, 0x4f5d8a], [0x4b2a73, 0x3a2a78]]);
// the small map: one colour a ground sheet (half of it at night)
const MINI = [0x2f2d36, 0x8d868c, 0x4b2a73, 0x47444d, 0x66616a, 0x1c1b22, 0xb7c2d1, 0x0b0d17, 0x56617d];
// which unit picture cell shows each of the 8 directions: [column, mirrored]; columns N, NE, E, SE, S (docs/ART.md)
const DIR_CELL = [[2, 0], [3, 0], [4, 0], [3, 1], [2, 1], [1, 1], [0, 0], [1, 0]];
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];          // 4 x 4 threshold for the dither
const WHITE = '#f4f8ff', INK = '#0b0d17', GREEN = '#5cc45a', AMBER = '#ffc648', RED = '#d8372f', CYAN = '#6fe3ea';

// A number that looks random per tile, the same on every run. Picks the kind of ground picture.
export function tileHash(x, y) {
  let h = Math.imul(x + 1, 0x9e3779b1) ^ Math.imul(y + 7, 0x85ebca77);
  h ^= h >>> 15;
  h = Math.imul(h, 0x2c1b3c6d);
  h ^= h >>> 12;
  return h >>> 0;
}

// The direction 0..7 (0 east, 1 south-east ... as core u_dir) from one tile centre to another.
export function dirTo(fx, fy, tx, ty) {
  const a = Math.atan2(ty - fy, tx - fx);
  return ((Math.round(a / (Math.PI / 4)) % 8) + 8) % 8;
}

function rgb(v) { return [(v >> 16) & 255, (v >> 8) & 255, v & 255]; }
function blank(w, h) {
  return typeof ImageData === 'function' ? new ImageData(w, h) : { width: w, height: h, data: new Uint8ClampedArray(w * h * 4) };
}
function defaultCanvas(w, h) {
  const c = document.createElement('canvas');
  c.width = w;
  c.height = h;
  return c;
}
// the colour map of one slot: the game's four team colours in place of the palette's
function recolour(p, map) {
  for (let i = 0; i < p.length; i += 4) {
    if (!p[i + 3]) continue;
    const n = map.get((p[i] << 16) | (p[i + 1] << 8) | p[i + 2]);
    if (n !== undefined) {
      p[i] = n >> 16;
      p[i + 1] = (n >> 8) & 255;
      p[i + 2] = n & 255;
    }
  }
}

// createView(canvas, core, {me, images, teams, makeCanvas}). images: loadImages(); teams: [[4 colours of slot 0], [slot 1]] as numbers.
export function createView(canvas, core, opt = {}) {
  if (!opt.images) throw new Error('createView: images from loadImages() are missing');
  const images = opt.images;
  const me = opt.me ? 1 : 0;
  const makeCanvas = opt.makeCanvas || defaultCanvas;
  const R = core.roster;
  const W = core.W, U = core.U, B = core.B, UPS = core.UPS, BPS = core.BPS;
  const ctx = canvas.getContext('2d');
  ctx.imageSmoothingEnabled = false;
  let cw = canvas.width, ch = canvas.height;
  let dotScale = 1;                          // device pixels a dot of the art is (web/screen.mjs): whole numbers

  // ---- pictures, made once ----
  const pixels = (src) => {
    const c = makeCanvas(src.width, src.height), x = c.getContext('2d');
    x.drawImage(src, 0, 0);
    return x.getImageData(0, 0, src.width, src.height);
  };
  const canvasOf = (d) => {
    const c = makeCanvas(d.width, d.height);
    c.getContext('2d').putImageData(d, 0, 0);
    return c;
  };
  // the side's colour for what is ours to see on the map (the lighter team colour of slot 0)
  const goalColour = '#' + ((opt.teams || TEAM_DEFAULT)[0][2] >>> 0).toString(16).padStart(6, '0');
  const teamMap = [0, 1].map((slot) => {
    const cols = (opt.teams || TEAM_DEFAULT)[slot];
    return new Map(TEAM_SRC.map((src, i) => [src, cols[i]]));
  });
  const daySheets = [], nightSheets = [];
  for (let i = 0; i < SHEETS.length; i++) {
    const src = images.ground[SHEETS[i]];
    daySheets.push(src);
    const d = pixels(src);
    for (let p = 0; p < d.data.length; p += 4) {
      if (!d.data[p + 3]) continue;
      const n = NIGHT.get((d.data[p] << 16) | (d.data[p + 1] << 8) | d.data[p + 2]);
      if (n !== undefined) [d.data[p], d.data[p + 1], d.data[p + 2]] = rgb(n);
    }
    nightSheets.push(canvasOf(d));
  }
  const unitCache = new Map(), buildingCache = new Map();
  // 8 directions x 4 rows of 32 x 32 dots: the mirrored cells are made here, not drawn mirrored
  const unitSprite = (k, slot) => {
    const key = k * 2 + slot;
    if (unitCache.has(key)) return unitCache.get(key);
    const s = pixels(images.units[R.units[k].id]).data, out = blank(256, 128), o = out.data;
    for (let r = 0; r < 4; r++) {
      for (let d = 0; d < 8; d++) {
        const [col, flip] = DIR_CELL[d];
        for (let y = 0; y < TILE; y++) {
          for (let x = 0; x < TILE; x++) {
            const sx = col * TILE + (flip ? TILE - 1 - x : x);
            const si = ((r * TILE + y) * 160 + sx) * 4, di = ((r * TILE + y) * 256 + d * TILE + x) * 4;
            o[di] = s[si];
            o[di + 1] = s[si + 1];
            o[di + 2] = s[si + 2];
            o[di + 3] = s[si + 3];
          }
        }
      }
    }
    recolour(o, teamMap[slot]);
    const c = canvasOf(out);
    unitCache.set(key, c);
    return c;
  };
  const buildingSprite = (k, slot) => {
    const key = k * 2 + slot;
    if (buildingCache.has(key)) return buildingCache.get(key);
    const d = pixels(images.buildings[R.buildings[k].id]);
    recolour(d.data, teamMap[slot]);
    const c = canvasOf(d);
    buildingCache.set(key, c);
    return c;
  };

  // The ground: one canvas of the map at TILE dots a tile. A tile's key says what it looks like; only changed keys are painted.
  const groundCanvas = makeCanvas(W * TILE, W * TILE), gctx = groundCanvas.getContext('2d');
  gctx.imageSmoothingEnabled = false;
  const miniCanvas = makeCanvas(W, W), mctx = miniCanvas.getContext('2d');
  const keys = new Uint32Array(W * W), miniColour = new Uint32Array(W * W);
  const scorch = new Uint8Array(W * W);           // 0 none, else 1..4: burnt ground kind (docs/GROUND.md)
  let groundTick = -1;
  const lay = [0, 0, 0, 0, 0];                    // scratch: layer 0 and 1 as codes (sheet * 16 + frame + 1), scorch kind, cracks, mine
  let showMines = false;                          // our own mines are drawn: our side is the Remnant's; an enemy's never
  const code = (s, f) => s * 16 + f + 1;
  const isRock = (n) => (core.m_ground[n] & 7) === G_ROCK;
  const isRim = (n) => (core.m_ground[n] & 7) === G_RIM;
  const mask16 = (x, y, t, same) => {
    let m = 0;
    if (y > 0 && same(t - W)) m |= 1;
    if (x < W - 1 && same(t + 1)) m |= 2;
    if (y < W - 1 && same(t + W)) m |= 4;
    if (x > 0 && same(t - 1)) m |= 8;
    return m;
  };
  function layers(x, y) {
    const t = y * W + x, g = core.m_ground[t] & 7, amt = core.m_amt[t], h = tileHash(x, y);
    let s = S_DUST, f = h & 3, over = 0;
    if (g === G_ROCK) { s = S_ROCK; f = mask16(x, y, t, isRock); }
    else if (g === G_RIM) { s = S_RIM; f = mask16(x, y, t, isRim); }
    else if (g === G_SAND) { s = S_SAND; f = (amt < 30 ? 4 : 0) + (h & 3); }
    else if (g === G_DARK) { s = S_DARK; f = (amt < 30 ? 4 : 0) + (h & 3); }
    else if (g === G_ICE) { s = S_ICE; }
    else if (g === G_BOULDER) over = code(S_BOULDER, h & 1);
    const occ = core.m_occ[t];
    if (occ & BLD) over = code(S_WALL, mask16(x, y, t, (n) => core.m_occ[n] === occ));   // a building's pad
    lay[0] = code(s, f);
    lay[1] = over;
    lay[2] = scorch[t];
    // a boulder's blows (bits 3..5) show as cracks; a mine (bit 3, not on a boulder) as a small mark, ours only
    const raw = core.m_ground[t];
    const blows = g === G_BOULDER ? (raw >> 3) & 7 : 0;
    lay[3] = blows >= 5 ? 3 : blows >= 3 ? 2 : blows >= 1 ? 1 : 0;
    lay[4] = g !== G_BOULDER && (raw & NOX_MINE) && showMines ? 1 : 0;
  }
  function putSheet(c, x, y, night) {
    const s = (c - 1) >> 4, f = (c - 1) & 15;
    gctx.drawImage((night ? nightSheets : daySheets)[s], (f % 4) * TILE, (f >> 2) * TILE, TILE, TILE, x * TILE, y * TILE, TILE, TILE);
  }
  // code-made marks on the ground canvas: a crack of dots, more with each level; a plus of amber dots for a mine
  function paintCracks(x, y, level) {
    const h = tileHash(x, y);
    let px = 2 + (h & 3) * 3, py = 4 + ((h >> 2) & 3) * 4;
    gctx.fillStyle = INK;
    for (let i = 0; i < 3 * level; i++) {
      gctx.fillRect(x * TILE + px, y * TILE + py, 2, 2);
      px += 2;
      py += i & 1 ? -3 : 3;
    }
  }
  function paintMine(x, y) {
    const cx = x * TILE + TILE / 2, cy = y * TILE + TILE / 2;
    gctx.fillStyle = AMBER;
    gctx.fillRect(cx - 1, cy - 4, 2, 8);
    gctx.fillRect(cx - 4, cy - 1, 8, 2);
  }
  function syncGround() {
    const T = core.ticks();
    if (T === groundTick) return;
    groundTick = T;
    showMines = R.sides[core.g_side[me]].id === 'remnant';
    for (let y = 0; y < W; y++) {
      const night = core.dark(y) ? 1 : 0;
      for (let x = 0; x < W; x++) {
        const t = y * W + x;
        layers(x, y);
        const key = ((((lay[0] * 145 + lay[1]) * 5 + lay[2]) * 4 + lay[3]) * 2 + lay[4]) * 2 + night;
        if (key !== keys[t]) {
          keys[t] = key;
          gctx.clearRect(x * TILE, y * TILE, TILE, TILE);
          putSheet(lay[0], x, y, night);
          if (lay[1]) putSheet(lay[1], x, y, night);
          if (lay[2]) putSheet(code(S_SCORCH, lay[2] - 1), x, y, night);
          if (lay[3]) paintCracks(x, y, lay[3]);
          if (lay[4]) paintMine(x, y);
          view.stats.repainted++;
        }
        let c = MINI[(lay[0] - 1) >> 4];
        if (night) c = (c & 0xfefefe) >> 1;
        if (c !== miniColour[t]) {
          miniColour[t] = c;
          mctx.fillStyle = '#' + c.toString(16).padStart(6, '0');
          mctx.fillRect(x, y, 1, 1);
        }
      }
    }
  }
  // fog dither: 2 x 2 dot squares, half and a quarter of them dark (the outer tile of a fog edge)
  const dither = [0.5, 0.25].map((density) => {
    const c = makeCanvas(TILE, TILE), d = c.getContext('2d');
    d.fillStyle = '#000000';
    for (let j = 0; j < 16; j++) {
      for (let i = 0; i < 16; i++) {
        if (BAYER[(j & 3) * 4 + (i & 3)] < density * 16) d.fillRect(i * 2, j * 2, 2, 2);
      }
    }
    return c;
  });

  // ---- what happens: per unit and building, kept from the last tick ----
  const ux = new Int32Array(U), uy = new Int32Array(U), uk = new Uint8Array(U).fill(NONE);
  const bx = new Int32Array(B), by = new Int32Array(B), bk = new Uint8Array(B).fill(NONE);
  const ox = new Float32Array(U), oy = new Float32Array(U), t0 = new Int32Array(U), gdur = new Uint8Array(U);
  const stepN = new Uint8Array(U), lastStep = new Int32Array(U), hasStep = new Uint8Array(U);
  const aimT = new Int32Array(U), aimDir = new Uint8Array(U), hasAim = new Uint8Array(U);
  const fx = [], wrecks = [], rubble = [];
  const slotOfUnit = (u) => (u >= UPS ? 1 : 0);
  const slotOfSide = (sideIndex) => (core.g_side[0] === sideIndex ? 0 : 1);
  const age = (T, born) => (T - born) & 0xffff;
  const seenAt = (x, y) => {
    const tx = Math.floor(x), ty = Math.floor(y);
    if (tx < 0 || ty < 0 || tx >= W || ty >= W) return 0;
    return Math.min(2, core.fog(me, tx, ty));
  };
  const visibleAt = (x, y, mine) => mine || seenAt(x, y) === 2;
  // a Remnant fighter that has stood still for 3 seconds (nox.h NOX_HIDDEN); the core's u_dark is 0 when the build has none
  const KIND = {};
  R.units.forEach((e, k) => { KIND[e.id] = k; });
  const hiddenU = (u) => {
    const k = core.u_kind[u];
    return !!core.u_dark && k >= KIND.rider && k <= KIND.whisper && core.u_dark[u] >= HIDE_TURNS;
  };
  // drawn: not under the ground, and (ours, or an enemy's that is seen now and not hidden)
  const drawnU = (u) => {
    if (core.u_kind[u] === NONE || core.u_mode[u] === MODE_UNDER) return false;
    if (slotOfUnit(u) === me) return true;
    return seenAt(core.u_x[u], core.u_y[u]) === 2 && !hiddenU(u);
  };
  const stampScorch = (x, y, w, h) => {
    for (let j = 0; j < h; j++) {
      for (let i = 0; i < w; i++) {
        const tx = x + i, ty = y + j;
        if (tx < W && ty < W) scorch[ty * W + tx] = 1 + ((tileHash(tx, ty) >>> 5) & 3);
      }
    }
  };
  const addFx = (e) => { if (fx.length < 400) fx.push(e); };
  // centre of a unit (number) or building (number | BLD): what a shot names
  const centreOf = (c) => {
    if (c & BLD) {
      const b = c & 0x7f;
      if (bk[b] === NONE) return null;
      const r = R.buildings[bk[b]];
      return [bx[b] + r.size[0] / 2, by[b] + r.size[1] / 2];
    }
    return c < U && uk[c] !== NONE ? [ux[c] + 0.5, uy[c] + 0.5] : null;
  };
  const weaponOf = (c) => {
    if (c & BLD) return 1;                                // buildings: rockets
    const r = R.units[uk[c]];
    if (r.id === 'thrower') return 2;                      // the thrown rock
    return r.side === 'quorum' ? 3 : r.side === 'mandate' ? 0 : 1;
  };
  function onStep(u, d, T) {
    const k = core.u_kind[u];
    if (k === NONE) return;
    const x = core.u_x[u], y = core.u_y[u];
    ox[u] = x - DX[d];
    oy[u] = y - DY[d];
    t0[u] = T;
    gdur[u] = Math.min(40, Math.max(1, (core.u_wake[u] - T + 1) & 255));   // the step lasts until its wake
    stepN[u]++;
    lastStep[u] = T;
    hasStep[u] = 1;
    if (R.units[k].moves === 'wheels' && visibleAt(x, y, slotOfUnit(u) === me)) {
      addFx({ kind: 'anim', sheet: 'puff', x: ox[u] + 0.5, y: oy[u] + 0.5, born: T, life: 12, frames: 6, size: 1, loop: false });
    }
  }
  function onShot(a, b, T) {
    const from = centreOf(a), to = centreOf(b);
    if (!from || !to) return;
    if (a < U) {
      aimT[a] = T;
      hasAim[a] = 1;
      aimDir[a] = dirTo(from[0], from[1], to[0], to[1]);
    }
    if (seenAt(from[0], from[1]) === 2 || seenAt(to[0], to[1]) === 2) {
      addFx({ kind: 'shot', from, to, weapon: weaponOf(a), born: T, life: 3 });
    }
  }
  function onDie(a, x, y, T) {
    const building = (a & BLD) !== 0, k = a & 0x7f;
    if (building) {
      const r = R.buildings[k], [w, h] = r.size;
      stampScorch(x, y, w, h);
      if (seenAt(x, y) === 2) addFx({ kind: 'anim', sheet: 'bigboom', x: x + w / 2, y: y + h / 2, born: T, life: 8, frames: 8, size: 2, loop: false });
      if (seenAt(x, y) >= 1) rubble.push({ k, x, y, slot: slotOfSide(r.side_index), born: T, life: 600 });
    } else {
      const r = R.units[k];
      stampScorch(x, y, 1, 1);
      if (seenAt(x, y) === 2) addFx({ kind: 'anim', sheet: 'boom', x: x + 0.5, y: y + 0.5, born: T, life: 6, frames: 6, size: 1, loop: false });
      if (seenAt(x, y) >= 1) wrecks.push({ k, x, y, slot: slotOfSide(r.side_index), born: T, life: 300 });
    }
  }
  function onBig(k, x, y, T) {
    stampScorch(x, y, 2, 2);
    if (seenAt(x, y) !== 2) return;
    if (R.buildings[k].id === 'glass') addFx({ kind: 'anim', sheet: 'beam', x: x + 0.5, y: y + 0.5, born: T, life: 40, frames: 4, size: 1, loop: true });
    else addFx({ kind: 'anim', sheet: 'bigboom', x: x + 0.5, y: y + 0.5, born: T, life: 8, frames: 8, size: 2, loop: false });
  }
  // a unit goes under the ground or takes off: a puff of dust on its tile
  function onDown(u, x, y, T) {
    if (visibleAt(x, y, slotOfUnit(u) === me)) addFx({ kind: 'anim', sheet: 'puff', x: x + 0.5, y: y + 0.5, born: T, life: 12, frames: 6, size: 1, loop: false });
  }
  // a blow on a boulder: chips fly
  function onBlow(x, y, T) {
    if (seenAt(x, y) === 2) addFx({ kind: 'chips', x: x + 0.5, y: y + 0.5, born: T, life: 6 });
  }
  // a unit drove on a mine: a boom, and the ground is burnt
  function onMine(x, y, T) {
    stampScorch(x, y, 1, 1);
    if (seenAt(x, y) === 2) addFx({ kind: 'anim', sheet: 'boom', x: x + 0.5, y: y + 0.5, born: T, life: 6, frames: 6, size: 1, loop: false });
  }

  // ---- camera ----
  const tileSize = () => TILE * view.camera.zoom * dotScale;   // a tile in the canvas's dots
  const sxOf = (x) => Math.round((x - view.camera.x) * tileSize());
  const syOf = (y) => Math.round((y - view.camera.y) * tileSize());
  const onScreen = (x, y, w, h) => {
    const c = view.camera, t = tileSize();
    return x + w > c.x && y + h > c.y && x < c.x + cw / t && y < c.y + ch / t;
  };
  // where a unit is drawn now: between its old and new tile during its step
  const unitPos = (u, alpha, T) => {
    let x = core.u_x[u], y = core.u_y[u];
    const a = age(T, t0[u]) + alpha;
    if (gdur[u] && a < gdur[u]) {
      const f = a / gdur[u];
      x = ox[u] + (x - ox[u]) * f;
      y = oy[u] + (y - oy[u]) * f;
    }
    return [x, y];
  };
  const isMoving = (u, T) => hasStep[u] && age(T, lastStep[u]) <= 2;

  // ---- the view object ----
  const view = {
    camera: { x: 0, y: 0, zoom: 1 },
    // houses ordered and not begun yet, as {k, x, y}: drawn pale at their place (web/ui.js sets it)
    pale: [],
    stats: { repainted: 0 },
    sheets: { day: daySheets, night: nightSheets },
    // for tests and the picture: the ground canvas, the sprite makers, where a unit is drawn now
    ground: groundCanvas,
    sprites: { unit: unitSprite, building: buildingSprite },
    unitAt: (u, alpha = 0) => unitPos(u, alpha, core.ticks()),
    get effects() { return fx; },
    // w, h: the canvas's pixels; scale: the device pixels of one dot of the art (web/screen.mjs)
    resize(w, h, scale = 1) {
      canvas.width = w;
      canvas.height = h;
      ctx.imageSmoothingEnabled = false;     // assigning the size resets the context to its defaults (smoothing on)
      cw = w;
      ch = h;
      dotScale = scale;
    },
    get scale() { return dotScale; },
    // a tile's size in the canvas's dots (zoom and scale on)
    tileDots() { return tileSize(); },
    // the ground is painted again at the next picture (a building placed while the war is paused)
    groundChanged() { groundTick = -1; },
    toTile(px, py) {
      const t = tileSize();
      return { x: view.camera.x + px / t, y: view.camera.y + py / t };
    },
    events(list) {
      const T = core.ticks();
      for (let u = 0; u < U; u++) if (core.u_kind[u] !== NONE) { ux[u] = core.u_x[u]; uy[u] = core.u_y[u]; uk[u] = core.u_kind[u]; }
      for (let b = 0; b < B; b++) if (core.b_kind[b] !== NONE) { bx[b] = core.b_x[b]; by[b] = core.b_y[b]; bk[b] = core.b_kind[b]; }
      for (const e of list) {
        if (e.what === EV.STEP) onStep(e.a, e.b, T);
        else if (e.what === EV.SHOT) onShot(e.a, e.b, T);
        else if (e.what === EV.DIE) onDie(e.a, e.b, e.c, T);
        else if (e.what === EV.BORN) {
          if (core.u_kind[e.a] !== NONE && visibleAt(core.u_x[e.a], core.u_y[e.a], slotOfUnit(e.a) === me))
            addFx({ kind: 'anim', sheet: 'spark', x: core.u_x[e.a] + 0.5, y: core.u_y[e.a] + 0.5, born: T, life: 4, frames: 4, size: 1, loop: false });
        } else if (e.what === EV.BIG) onBig(e.a, e.b, e.c, T);
        else if (e.what === EV.DOWN) onDown(e.a, e.b, e.c, T);
        else if (e.what === EV.BLOW) onBlow(e.b, e.c, T);
        else if (e.what === EV.MINE) onMine(e.b, e.c, T);
        else if (e.what === EV.GROUND) groundTick = -1;     // another ground there, or a mine: painted again at the next picture
      }
    },
    // a cursor on a tile: 0 at rest, 1 at rest (second), 2 attack here, 3 go here
    mark(x, y, frame) {
      addFx({ kind: 'mark', x, y, frame, born: core.ticks(), life: 10 });
    },
    draw(alpha = 0, ui = {}) {
      const T = core.ticks(), c = view.camera, t = tileSize();
      syncGround();
      ctx.globalAlpha = 1;
      ctx.fillStyle = '#000000';
      ctx.fillRect(0, 0, cw, ch);
      // ground: one drawImage of what is on the screen
      const gx0 = Math.max(0, c.x), gy0 = Math.max(0, c.y), gx1 = Math.min(W, c.x + cw / t), gy1 = Math.min(W, c.y + ch / t);
      if (gx1 > gx0 && gy1 > gy0) {
        ctx.drawImage(groundCanvas, gx0 * TILE, gy0 * TILE, (gx1 - gx0) * TILE, (gy1 - gy0) * TILE,
          sxOf(gx0), syOf(gy0), sxOf(gx1) - sxOf(gx0), syOf(gy1) - syOf(gy0));
      }
      // fog: a tile of a darker kind is dark; a fog edge gets the dither
      const dark = (x, y) => (x < 0 || y < 0 || x >= W || y >= W ? -1 : [1, 0.5, 0][seenAt(x, y)]);
      const tx0 = Math.max(0, Math.floor(c.x)), ty0 = Math.max(0, Math.floor(c.y));
      const tx1 = Math.min(W, Math.ceil(c.x + cw / t)), ty1 = Math.min(W, Math.ceil(c.y + ch / t));
      for (let y = ty0; y < ty1; y++) {
        for (let x = tx0; x < tx1; x++) {
          const d = dark(x, y);
          if (d <= 0) continue;
          const edge = dark(x - 1, y) < d && dark(x - 1, y) >= 0 || dark(x + 1, y) < d && dark(x + 1, y) >= 0 ||
            dark(x, y - 1) < d && dark(x, y - 1) >= 0 || dark(x, y + 1) < d && dark(x, y + 1) >= 0;
          const px = sxOf(x), py = syOf(y), pw = sxOf(x + 1) - px, ph = syOf(y + 1) - py;
          if (edge) {
            ctx.drawImage(dither[d === 1 ? 0 : 1], px, py, pw, ph);
          } else {
            ctx.globalAlpha = d;
            ctx.fillStyle = '#000000';
            ctx.fillRect(px, py, pw, ph);
            ctx.globalAlpha = 1;
          }
        }
      }
      // what stands in the remains of a fight: rubble and wrecks, for a while
      for (let i = rubble.length - 1; i >= 0; i--) if (age(T, rubble[i].born) >= rubble[i].life) rubble.splice(i, 1);
      for (let i = wrecks.length - 1; i >= 0; i--) if (age(T, wrecks[i].born) >= wrecks[i].life) wrecks.splice(i, 1);
      for (const r of rubble) {
        if (!onScreen(r.x, r.y, R.buildings[r.k].size[0], R.buildings[r.k].size[1])) continue;
        const [w, h] = R.buildings[r.k].size, s = buildingSprite(r.k, r.slot);
        ctx.drawImage(s, 7 * w * TILE, 0, w * TILE, h * TILE, sxOf(r.x), syOf(r.y), sxOf(r.x + w) - sxOf(r.x), syOf(r.y + h) - syOf(r.y));
      }
      for (const w of wrecks) {
        if (!onScreen(w.x, w.y, 1, 1)) continue;
        ctx.drawImage(unitSprite(w.k, w.slot), 0, 3 * TILE, TILE, TILE, sxOf(w.x), syOf(w.y), sxOf(w.x + 1) - sxOf(w.x), syOf(w.y + 1) - syOf(w.y));
      }
      // buildings, from the top of the map down
      const chosen = ui.building != null ? ui.building : -1;
      const bList = [];
      for (let b = 0; b < B; b++) {
        if (core.b_kind[b] === NONE) continue;
        const k = core.b_kind[b], [w, h] = R.buildings[k].size;
        if (!onScreen(core.b_x[b], core.b_y[b], w, h)) continue;
        if (!visibleAt(core.b_x[b], core.b_y[b], (b >= BPS ? 1 : 0) === me)) continue;
        bList.push(b);
      }
      bList.sort((p, q) => core.b_y[p] - core.b_y[q]);
      for (const b of bList) {
        const k = core.b_kind[b], [w, h] = R.buildings[k].size, slot = b >= BPS ? 1 : 0, r = R.buildings[k];
        const left = core.b_left[b];
        let frame;
        if (left) frame = Math.min(3, Math.floor((1 - left / Math.max(1, (r.seconds * 5) >> 1)) * 4));
        else if (core.b_hp[b] * 2 < r.hp) frame = 6;
        else frame = 4 + ((T / 10) | 0) % 2;
        const s = buildingSprite(k, slot);
        ctx.drawImage(s, frame * w * TILE, 0, w * TILE, h * TILE, sxOf(core.b_x[b]), syOf(core.b_y[b]),
          sxOf(core.b_x[b] + w) - sxOf(core.b_x[b]), syOf(core.b_y[b] + h) - syOf(core.b_y[b]));
        ctx.fillStyle = slot === me ? CYAN : RED;
        ctx.fillRect(sxOf(core.b_x[b]), syOf(core.b_y[b] + h) - Math.max(2, 2 * c.zoom * dotScale), sxOf(core.b_x[b] + w) - sxOf(core.b_x[b]), Math.max(2, 2 * c.zoom * dotScale));
      }
      // the houses ordered and not begun: the finished picture, pale (web/ui.js keeps the list)
      if (view.pale.length) {
        ctx.globalAlpha = 0.45;
        for (const p of view.pale) {
          const [w, h] = R.buildings[p.k].size;
          if (!onScreen(p.x, p.y, w, h)) continue;
          ctx.drawImage(buildingSprite(p.k, me), 4 * w * TILE, 0, w * TILE, h * TILE, sxOf(p.x), syOf(p.y),
            sxOf(p.x + w) - sxOf(p.x), syOf(p.y + h) - syOf(p.y));
        }
        ctx.globalAlpha = 1;
      }
      // units, from the top down; a unit that is hit or chosen gets its bar
      // a unit under the ground is not drawn; a hopper in the air is drawn lifted, after everything (see below)
      const uList = [];
      for (let u = 0; u < U; u++) {
        if (!drawnU(u)) continue;
        const [x, y] = unitPos(u, alpha, T);
        if (!onScreen(x, y, 1, 1)) continue;
        uList.push([u, x, y]);
      }
      uList.sort((p, q) => p[2] - q[2]);
      const flying = (u) => core.u_mode[u] === MODE_FLY;
      const lifted = (u, y) => (flying(u) ? y - 1 / 3 : y);   // a third of a tile up
      // who is whose: a ring under each unit, a bar under each building (cyan ours, red theirs), so the two sides never look alike
      const ts = tileSize(), zz = Math.max(1, c.zoom * dotScale);
      for (const [u, x, y] of uList) {
        if (flying(u)) continue;
        ctx.strokeStyle = slotOfUnit(u) === me ? CYAN : RED;
        ctx.lineWidth = zz;
        ctx.beginPath();
        ctx.ellipse(sxOf(x) + ts / 2, syOf(y) + ts * 0.86, ts * 0.34, ts * 0.12, 0, 0, Math.PI * 2);
        ctx.stroke();
      }
      for (const [u, x, y] of uList) {
        if (flying(u)) continue;
        const k = core.u_kind[u], slot = slotOfUnit(u);
        const shooting = hasAim[u] && age(T, aimT[u]) <= 3;
        const dir = shooting ? aimDir[u] : core.u_dir[u];
        const row = shooting ? 2 : isMoving(u, T) ? stepN[u] & 1 : 0;
        // our own hidden fighter is drawn dimmed, so the player knows it is there
        ctx.globalAlpha = slot === me && hiddenU(u) ? 0.5 : 1;
        ctx.drawImage(unitSprite(k, slot), dir * TILE, row * TILE, TILE, TILE, sxOf(x), syOf(y), sxOf(x + 1) - sxOf(x), syOf(y + 1) - syOf(y));
        ctx.globalAlpha = 1;
      }
      // effects
      for (let i = fx.length - 1; i >= 0; i--) {
        const e = fx[i], a = age(T, e.born) + alpha;
        if (a >= e.life) { fx.splice(i, 1); continue; }
        if (e.kind === 'anim') {
          const f = e.loop ? Math.floor(a / 2) % e.frames : Math.min(e.frames - 1, Math.floor(a * e.frames / e.life));
          // x, y are the centre of the picture, in tiles; size is its width in tiles
          const s = e.size * tileSize(), half = e.size / 2;
          ctx.drawImage(images.effects[e.sheet], f * TILE, 0, TILE, TILE,
            Math.round((e.x - half - c.x) * tileSize()), Math.round((e.y - half - c.y) * tileSize()), s, s);
        } else if (e.kind === 'shot') {
          const p = Math.min(1, a / e.life), x = e.from[0] + (e.to[0] - e.from[0]) * p, y = e.from[1] + (e.to[1] - e.from[1]) * p;
          const f = e.weapon * 2 + (Math.floor(a) % 2);
          ctx.drawImage(images.effects.shot, f * TILE, 0, TILE, TILE, sxOf(x - 0.5), syOf(y - 0.5), tileSize(), tileSize());
        } else if (e.kind === 'mark') {
          ctx.drawImage(images.effects.cursor, e.frame * TILE, 0, TILE, TILE, sxOf(e.x), syOf(e.y), tileSize(), tileSize());
        } else if (e.kind === 'chips') {
          // four code-made chips, flying out from the blow and falling
          const p = Math.min(1, a / e.life), dot = Math.max(2, 2 * c.zoom * dotScale);
          ctx.fillStyle = CHIP;
          for (const [dx, dy] of [[-0.3, -0.2], [0.2, -0.3], [0.3, 0.1], [-0.1, 0.25]]) {
            const x = e.x + dx * (0.5 + p), y = e.y + dy * (0.5 + p) + p * p * 0.5;
            ctx.fillRect(sxOf(x), syOf(y), dot, dot);
          }
        }
      }
      // a hopper in the air: a dark shadow on its tile, the hopper lifted above it, drawn over everything
      for (const [u, x, y] of uList) {
        if (!flying(u)) continue;
        ctx.globalAlpha = 0.45;
        ctx.fillStyle = INK;
        ctx.fillRect(sxOf(x) + ts * 0.2, syOf(y) + ts * 0.62, ts * 0.6, ts * 0.14);
        ctx.globalAlpha = 1;
        const dir = core.u_dir[u], row = isMoving(u, T) ? stepN[u] & 1 : 0;
        ctx.drawImage(unitSprite(core.u_kind[u], slotOfUnit(u)), dir * TILE, row * TILE, TILE, TILE,
          sxOf(x), syOf(lifted(u, y)), sxOf(x + 1) - sxOf(x), syOf(y + 1) - syOf(y));
      }
      // choice marks and bars
      const z = c.zoom, bar = Math.max(2, 2 * z * dotScale);
      const drawBar = (px, py, w, frac) => {
        ctx.fillStyle = INK;
        ctx.fillRect(px, py, w, bar);
        ctx.fillStyle = frac > 0.5 ? GREEN : frac > 0.25 ? AMBER : RED;
        ctx.fillRect(px, py, Math.round(w * frac), bar);
      };
      for (const [u, x, y0] of uList) {
        const sel = ui.selected && ui.selected.has(u);
        const y = lifted(u, y0);
        const hp = core.u_hp[u], max = R.units[core.u_kind[u]].hp;
        if (sel) ctx.drawImage(images.effects.cursor, 0, 0, TILE, TILE, sxOf(x), syOf(y), tileSize(), tileSize());
        if (hp < max || sel) drawBar(sxOf(x) + Math.round(tileSize() * 0.1), syOf(y), Math.round(tileSize() * 0.8), hp / max);
      }
      for (const b of bList) {
        const k = core.b_kind[b], [w, h] = R.buildings[k].size, r = R.buildings[k];
        const x = core.b_x[b], y = core.b_y[b];
        if (b === chosen) ctx.drawImage(images.effects.cursor, TILE, 0, TILE, TILE, sxOf(x), syOf(y), sxOf(x + w) - sxOf(x), syOf(y + h) - syOf(y));
        if (ui.aim === b) ctx.drawImage(images.effects.cursor, 2 * TILE, 0, TILE, TILE, sxOf(x), syOf(y), sxOf(x + w) - sxOf(x), syOf(y + h) - syOf(y));
        if (core.b_hp[b] < r.hp || b === chosen) drawBar(sxOf(x) + Math.round(tileSize() * 0.1), syOf(y), Math.round(tileSize() * (w - 0.2)), core.b_hp[b] / r.hp);
      }
      // an attack on ours: a red arrow at the edge of the view, toward the place, when the place is off the screen; it blinks
      if (ui.alarm && T - ui.alarm.tick < ALARM_SHOW && T % 10 < 6) {
        const ax = sxOf(ui.alarm.x + 0.5), ay = syOf(ui.alarm.y + 0.5);
        if (ax < 0 || ay < 0 || ax >= cw || ay >= ch) {
          const m = 14, cx = cw / 2, cy = ch / 2, dx = ax - cx, dy = ay - cy, len = Math.hypot(dx, dy) || 1;
          const k = Math.min(dx ? (cw / 2 - m) / Math.abs(dx) : Infinity, dy ? (ch / 2 - m) / Math.abs(dy) : Infinity);
          const px = cx + dx * k, py = cy + dy * k, ux = dx / len, uy = dy / len, s = Math.max(6, 3 * z + 4);
          ctx.fillStyle = RED;
          ctx.beginPath();
          ctx.moveTo(px + ux * s, py + uy * s);
          ctx.lineTo(px - ux * s * 0.5 - uy * s * 0.7, py - uy * s * 0.5 + ux * s * 0.7);
          ctx.lineTo(px - ux * s * 0.5 + uy * s * 0.7, py - uy * s * 0.5 - ux * s * 0.7);
          ctx.closePath();
          ctx.fill();
        }
      }
      // the way out or the goal: a frame round each place of the win line, blinking (0.8 s on, 0.8 s off)
      if (ui.goals && ui.goals.length && Math.floor(T / 8) % 2 === 0) {
        ctx.strokeStyle = goalColour;
        ctx.lineWidth = Math.max(2, (c.zoom || 2) * dotScale);
        for (const g of ui.goals) {
          const x0 = sxOf(g.x - g.r), y0 = syOf(g.y - g.r), x1 = sxOf(g.x + g.r + 1), y1 = syOf(g.y + g.r + 1);
          ctx.strokeRect(x0 + 1, y0 + 1, x1 - x0 - 2, y1 - y0 - 2);
        }
        ctx.lineWidth = 1;
      }
      // the way lost: a red frame round each place of the lose line, blinking the same way
      if (ui.loses && ui.loses.length && Math.floor(T / 8) % 2 === 0) {
        ctx.strokeStyle = RED;
        ctx.lineWidth = Math.max(2, (c.zoom || 2) * dotScale);
        for (const g of ui.loses) {
          const x0 = sxOf(g.x - g.r), y0 = syOf(g.y - g.r), x1 = sxOf(g.x + g.r + 1), y1 = syOf(g.y + g.r + 1);
          ctx.strokeRect(x0 + 1, y0 + 1, x1 - x0 - 2, y1 - y0 - 2);
        }
        ctx.lineWidth = 1;
      }
      if (ui.box) {
        const bx0 = sxOf(ui.box.x0), by0 = syOf(ui.box.y0), bx1 = sxOf(ui.box.x1), by1 = syOf(ui.box.y1);
        ctx.fillStyle = WHITE;
        ctx.fillRect(bx0, by0, bx1 - bx0, z);
        ctx.fillRect(bx0, by1, bx1 - bx0, z);
        ctx.fillRect(bx0, by0, z, by1 - by0);
        ctx.fillRect(bx1, by0, z, by1 - by0);
      }
    },
    // the small map at (x, y), size x size dots; the fog, the groups that move in it, the camera's place
    minimap(out, x, y, size, ui = {}) {
      const T = core.ticks();
      syncGround();
      const s = size / W, cs = W >> 4 || 1;
      out.imageSmoothingEnabled = false;
      out.drawImage(miniCanvas, 0, 0, W, W, x, y, size, size);
      for (let cy = 0; cy < 16; cy++) {
        for (let cx = 0; cx < 16; cx++) {
          const st = seenAt(cx * cs, cy * cs);
          if (st === 2) continue;
          out.globalAlpha = st === 0 ? 0.85 : 0.4;
          out.fillStyle = INK;
          out.fillRect(x + cx * cs * s, y + cy * cs * s, cs * s, cs * s);
        }
      }
      out.globalAlpha = 1;
      // enemy groups that move in the fog: six or more on one block of the map
      const block = Math.max(1, W >> 3), counts = new Map();
      for (let u = 0; u < U; u++) {
        if (core.u_kind[u] === NONE || core.u_mode[u] === MODE_UNDER || slotOfUnit(u) === me || !isMoving(u, T)) continue;
        if (seenAt(core.u_x[u], core.u_y[u]) === 2 || hiddenU(u)) continue;
        const key = (Math.floor(core.u_y[u] / block) * 1000) + Math.floor(core.u_x[u] / block);
        counts.set(key, (counts.get(key) || 0) + 1);
      }
      out.fillStyle = '#8d868c';
      out.globalAlpha = 0.6;
      for (const [key, n] of counts) {
        if (n < 6) continue;
        const bxk = key % 1000, byk = Math.floor(key / 1000);
        out.fillRect(x + bxk * block * s, y + byk * block * s, block * s, block * s);
      }
      out.globalAlpha = 1;
      // an attack on ours: a red ring on the small map at the place, while it blinks
      if (ui.alarm && T - ui.alarm.tick < ALARM_SHOW && T % 10 < 6) {
        const ax = x + (ui.alarm.x + 0.5) * s, ay = y + (ui.alarm.y + 0.5) * s;
        out.globalAlpha = 1;
        out.strokeStyle = RED;
        out.lineWidth = 2;
        out.strokeRect(ax - 5, ay - 5, 10, 10);
      }
      // a look (a war together): a blue square on the small map where the mark is on the ground; ui.looks holds the ones still to show
      if (ui.looks && ui.looks.length) {
        out.globalAlpha = 1;
        out.strokeStyle = '#7fd0ff';
        out.lineWidth = 1;
        for (const l of ui.looks) out.strokeRect(x + (l.x + 0.5) * s - 5, y + (l.y + 0.5) * s - 5, 10, 10);
      }
      // units: mine, and the enemy's that are seen now
      const dot = Math.max(1, Math.round(s));
      for (let u = 0; u < U; u++) {
        if (!drawnU(u)) continue;             // not on the map (under the ground), or an enemy's that is hidden or unseen
        const mine = slotOfUnit(u) === me;
        out.fillStyle = mine ? (ui.selected && ui.selected.has(u) ? WHITE : '#6fe3ea') : '#d8372f';
        out.fillRect(x + core.u_x[u] * s, y + core.u_y[u] * s, dot, dot);
      }
      // the way out or the goal, on the small map too (the same blink)
      if (ui.goals && ui.goals.length && Math.floor(T / 8) % 2 === 0) {
        out.globalAlpha = 1;
        out.strokeStyle = goalColour;
        out.lineWidth = 1;
        for (const g of ui.goals) {
          out.strokeRect(x + (g.x - g.r) * s + 0.5, y + (g.y - g.r) * s + 0.5, (2 * g.r + 1) * s - 1, (2 * g.r + 1) * s - 1);
        }
      }
      if (ui.loses && ui.loses.length && Math.floor(T / 8) % 2 === 0) {
        out.globalAlpha = 1;
        out.strokeStyle = RED;
        out.lineWidth = 1;
        for (const g of ui.loses) {
          out.strokeRect(x + (g.x - g.r) * s + 0.5, y + (g.y - g.r) * s + 0.5, (2 * g.r + 1) * s - 1, (2 * g.r + 1) * s - 1);
        }
      }
      // the camera's place
      const c = view.camera, t = tileSize();
      const rx = x + c.x * s, ry = y + c.y * s, rw = (cw / t) * s, rh = (ch / t) * s;
      out.fillStyle = WHITE;
      out.fillRect(rx, ry, rw, 1);
      out.fillRect(rx, ry + rh, rw, 1);
      out.fillRect(rx, ry, 1, rh);
      out.fillRect(rx + rw, ry, 1, rh);
    },
    // a point on the small map (the same x, y, size as minimap) to a tile
    minimapTile(px, py, x, y, size) {
      return { x: ((px - x) / size) * W, y: ((py - y) / size) * W };
    },
  };
  syncGround();
  return view;
}
