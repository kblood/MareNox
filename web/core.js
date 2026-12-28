// The rules core in the browser (or in node). All state is read straight out of the core's memory.
import { ROSTER, WASM } from './built/data.js';

export const NONE = 255, BLD = 0x80;
export const ORDER = { STOP: 0, MOVE: 1, ATTACK: 2 };
export const EV = { STEP: 1, SHOT: 2, DIE: 3, BLD: 4, BORN: 5, GROUND: 6, BIG: 7 };
export const GROUND = { DUST: 0, SAND: 1, DARK: 2, ROCK: 3, BOULDER: 4, RIM: 5, ICE: 6 };
// u_dir: the step a unit took last: 0 east, 1 south-east, 2 south ... 7 north-east
export const DX = [1, 1, 0, -1, -1, -1, 0, 1], DY = [0, 1, 1, 1, 0, -1, -1, -1];

const bytes = (s) => (typeof Buffer !== 'undefined' ? Buffer.from(s, 'base64') : Uint8Array.from(atob(s), (c) => c.charCodeAt(0)));

export async function loadCore() {
  const { instance } = await WebAssembly.instantiate(bytes(WASM), {});
  const e = instance.exports, mem = e.memory.buffer;
  const u8 = (name, n) => new Uint8Array(mem, e[name].value, n);
  const u16 = (name, n) => new Uint16Array(mem, e[name].value, n);
  const [W, UPS, BPS, NUNITS, NBLDS, EVENTS, SUN_ROWS, SUN_LOOP, FS, LOADS, START_SAND, GLASS_CHG, DRIVER_CHG] = u16('web_size', 13);
  const U = 2 * UPS, B = 2 * BPS, T = W * W;
  const c = { W, UPS, BPS, U, B, T, NUNITS, NBLDS, SUN_ROWS, SUN_LOOP, FS, LOADS, START_SAND, GLASS_CHG, DRIVER_CHG, roster: ROSTER };
  for (const n of 'kind x y dir hp mode wake tgt kills load cell job'.split(' ')) c['u_' + n] = u8('u_' + n, U);
  for (const n of 'kind x y hp left qn qk ql chg fx fy'.split(' ')) c['b_' + n] = u8('b_' + n, B);
  for (const n of ['m_ground', 'm_occ', 'm_amt']) c[n] = u8(n, T);
  c.s_fog = [u8('s_fog', 512).subarray(0, 256), u8('s_fog', 512).subarray(256)];
  c.s_sig = u8('s_sig', 256);
  c.g_sand = u16('g_sand', 2);
  c.g_he4 = u16('g_he4', 2);          // helium in quarters
  c.g_made = u8('g_made', 2);
  c.g_used = u8('g_used', 2);
  c.g_side = u8('g_side', 2);
  c.g_nb = u8('g_nb', 2);
  const front = u8('g_front', 1), nev = u8('g_nev', 1), ev = u8('g_ev', EVENTS * 4), map = u8('web_map', 256);

  // ---- questions ----
  c.tile = (x, y) => y * W + x;
  c.cell = (x, y) => ((y >> FS) << 4) | (x >> FS);
  c.slotOfUnit = (u) => (u >= UPS ? 1 : 0);
  c.slotOfBuilding = (b) => (b >= BPS ? 1 : 0);
  c.front = () => front[0];
  c.dark = (y) => ((front[0] + y - W) & 255) < SUN_ROWS;
  c.fog = (slot, x, y) => c.s_fog[slot][c.cell(x, y)];    // 0 never seen, 1 seen once, 2 and more: seen now
  c.events = () => { const out = []; for (let i = 0; i < nev[0]; i++) out.push({ what: ev[4 * i], a: ev[4 * i + 1], b: ev[4 * i + 2], c: ev[4 * i + 3] }); return out; };
  c.ground = (t) => c.m_ground[t] & 7;
  c.ticks = () => e.nox_ticks();
  c.checksum = () => e.nox_checksum();
  c.winner = () => { const w = e.nox_winner(); return w === NONE ? null : w; };   // a side number or null

  // ---- deeds ----
  c.trial = ({ a = 0, b = 1, map: m = 0, front: f = 0, seed = 1, watch = false }) => {
    if (typeof m === 'number') e.web_take_map(m); else for (let i = 0; i < 256; i++) map[i] = m.charCodeAt(i);
    e.web_trial(a, b, f, seed, watch ? 1 : 0);
  };
  c.start = (letters, a, b, f, seed) => { for (let i = 0; i < 256; i++) map[i] = letters.charCodeAt(i); e.nox_start(e.web_map.value, a, b, f, seed); };
  c.tick = () => e.nox_tick();
  c.putUnit = (kind, x, y) => e.nox_put_unit(kind, x, y);
  c.putBuilding = (kind, x, y) => e.nox_put_bld(kind, x, y);
  c.order = (unit, order, x, y) => e.nox_order(unit, order, x, y);
  c.hit = (unit, target) => e.nox_hit(unit, target);       // target: unit number, or BLD | building number
  c.canBuild = (kind, x, y) => !!e.nox_can_build(kind, x, y);
  c.build = (kind, x, y) => { const b = e.nox_build(kind, x, y); return b === NONE ? null : b; };
  c.make = (building, kind) => !!e.nox_make(building, kind);
  c.field = (building, x, y) => e.nox_field(building, x, y);
  c.fire = (building, x, y) => !!e.nox_fire(building, x, y);
  c.computer = (slot) => e.nox_computer(slot);
  return c;
}
