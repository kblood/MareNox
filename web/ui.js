// The hand and the panel of the web game: choose, order, place, group, scroll, messages.
// Plain DOM and canvas, no packages. Words come from texts.js, colours from art/palette.json, look from ui.css.
import { EV, NONE, BLD, GROUND, ORDER } from './core.js';
import { TEXT } from './texts.js';
import { TEXT_RULES } from './texts-rules.js';
import { UI_CSS } from './ui-css.js';
import { createTipper, tipState } from './tips.js';
import { groupBarLayout } from './gbar.mjs';
import { pointerDot } from './screen.mjs';

const WORDS = { ...TEXT, ...TEXT_RULES };
const AUTO = ['mote', 'hauler'];           // driven by a hive's or a refinery's field: never ordered one by one
const FIELD_HOSTS = ['hive', 'refinery'];  // with one of them chosen, a click on the ground sets its field
const BIG = ['glass', 'driver', 'hammer']; // big weapons the core fires (nox_fire)
const SHAFTS = ['shaft', 'minehead'];      // the tunnel's ends: Remnant units go in by themselves
const BOULDER_FIGHTERS = ['trooper', 'ox']; // sent to a boulder with NOX_ATTACK: they break it
// the orders as the engine has them (core/link.h): the codes past ORDER's three are the core's own too
const LINK = { MOVE: 1, ATTACK: 2, HIT: 3, BUILD: 4, MAKE: 5, FIELD: 6, FIRE: 7, PAUSE: 8, SPEED: 9 };
const NO_ANSWER = 0xFF;                      // the engine's refusal (core/link.h LINK_NO)
const MODE_UNDER = 3, MODE_FLY = 4;        // nox.h NOX_UNDER (not on the map), NOX_FLY (a hopper in the air)
const HIDE_TURNS = 4;                      // nox.h NOX_HIDDEN: u_dark from 4
const MINES = 2;                           // a rider lays 2 mines in its life (u_load counts them)
const HAMMER_CHG = 150;                    // nox_int.h HAMMER_CHG (120 s); the web core does not export it
const QUEUE = 3;                           // NOX_QUEUE: packs a building can hold
const NEAR = 6;                            // NEAR_BASE: Mandate and Remnant build this close to their own
const MINI = 160;                          // minimap size, CSS pixels
const SCROLL = 9, EDGE = 10, DRAG = 5;     // tiles a second with keys; px from the edge; px before a press is a drag
const DOUBLE_MS = 350, GROUP_MS = 500, GROUP_HOLD = 500, MSG_TICKS = 60, ALARM_GAP = 30;
const AIM_RING = { glass: [0.5, 0.5, 1.5], driver: [1, 1, 1], hammer: [0.5, 0.5, 0.5] };  // centre x, y and radius in tiles: where the big weapon hits
// palette.json: green1, red1, cyan2
const GREEN = '#5cc45a', RED = '#d8372f', CYAN = '#6fe3ea';

export function createUI(opt) {
  const { root, canvas, core, view } = opt;
  const doc = opt.doc || globalThis.document;
  const win = opt.win || globalThis;
  const clock = opt.now || (() => Date.now());
  const me = opt.me || 0;
  const picture = opt.picture || (() => null);
  const sound = opt.sound || null;
  // true while the How to play pages cover the war: the war's keys wait until they close
  const covered = opt.covered || (() => false);
  const RO = core.roster, UN = RO.units, BD = RO.buildings;
  const W = core.W, UPS = core.UPS, BPS = core.BPS;
  const kindU = {}, kindB = {};
  UN.forEach((e, k) => { kindU[e.id] = k; });
  BD.forEach((e, k) => { kindB[e.id] = k; });
  const REMNANT = RO.sides.findIndex((s) => s.id === 'remnant');
  // mayBuild(kind) and mayMake(kind) take a roster index (building or unit). Absent: all allowed. What they refuse is not listed.
  const mayBuild = opt.mayBuild || (() => true);
  const mayMake = opt.mayMake || (() => true);

  let lang = opt.lang === 'da' ? 'da' : 'en';
  let unlocked = false;
  let tnow = 0;                 // core ticks, as of ui.tick()
  let lastFrame = clock();
  let msgs = [];                // {text, t}
  let lastAlarmMsg = -1000;
  const held = {};              // key -> true while down
  const listeners = [];
  let press = null;             // {x, y, button, moved, shift} in canvas pixels
  let pan = null;               // last point of a middle-button drag
  let pinch = null;             // {mx, my, d} two fingers
  let mouse = null;             // last point over the canvas, or null
  let lastClick = null;         // {x, y, t} for double clicks
  let lastGroup = null;         // {d, t} for "twice centres"
  let lastKeys = {};            // last rendered signatures, by part
  let touchMode = false;        // the last press was a touch: the words say tap, not click
  let ended = false;            // the war is over (ui.finish): no group buttons
  const picCache = new Map();
  const lastMode = new Uint8Array(2 * UPS).fill(0xff);   // each unit's mode at the last tick (0xff: no unit): a comeback is not new

  const ui = {
    selected: new Set(),        // unit numbers
    building: null,             // chosen building number
    placing: null,              // building kind being placed
    box: null,                  // {x0, y0, x1, y1} in tiles while dragging a box
    aim: null,                  // building about to fire its big weapon
    aimTap: null,               // a touch screen: the tile tapped first; a second tap on it fires (the ring shows it)
    hover: null,                // tile under the mouse
    attackOn: false,            // attack button: ground orders are attack-moves
    paused: false,
    alarm: null,                // {x, y}: last shot at something of ours
    groups: [],                 // 1..9: Set of unit numbers
    lang,
  };

  // ---- words and small helpers ----
  const t = (key, vars) => {
    const e = WORDS[key];
    let s = e ? e[lang] || e.en || key : key;
    if (vars) for (const k of Object.keys(vars)) s = s.split('{' + k + '}').join(String(vars[k]));
    return s;
  };
  const rs = (key, vars) => ({ key, vars: vars || {} });   // a reason, as data
  const why = (r) => (r ? t(r.key, r.vars) : '');
  const nm = (e) => (lang === 'da' ? e.da : e.en);
  const el = (tag, cls, text) => {
    const e = doc.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const slotU = (u) => (u >= UPS ? 1 : 0);
  const slotB = (b) => (b >= BPS ? 1 : 0);
  const side = () => core.g_side[me];
  const ownU = (u) => u >= 0 && u < 2 * UPS && core.u_kind[u] !== NONE && slotU(u) === me;
  const seen = (x, y) => core.fog(me, x, y) >= 2;      // 3 is a cell looked at a moment ago (FOG_FRESH), 2 the same a little later
  const pct = (f) => Math.max(0, Math.min(100, Math.round(f * 100)));
  const buildTicks = (e) => (e.seconds * 5) >> 1;   // building time in 4-tick steps
  const packTicks = (e) => (e.seconds * 5) >> 1;
  // price, and what it needs (shown even when it is there)
  const costText = (e, withNeeds = true) => {
    let s = e.sand + ' ' + t('ui.sand');
    if (e.helium) s += ' ' + e.helium + ' ' + t('ui.helium');
    if (withNeeds && e.needs_index >= 0) s += ' · ' + t('ui.needs', { b: nm(BD[e.needs_index]) });
    return s;
  };
  // a phone (a narrow window or a short one): the panel's words and pictures are smaller, the buyable rows first
  const phoneNow = () => !!(win.matchMedia && (win.matchMedia('(max-width: 720px)').matches || win.matchMedia('(max-height: 500px)').matches));
  const PHONE_PIC = 0.5;                     // a building's picture on a phone: half size

  function finished(k) {
    for (let b = me * BPS; b < me * BPS + BPS; b++) if (core.b_kind[b] === k && core.b_left[b] === 0) return true;
    return false;
  }
  function ownUnits() {
    const out = [];
    for (let u = me * UPS; u < me * UPS + UPS; u++) if (core.u_kind[u] !== NONE) out.push(u);
    return out;
  }
  // ---- what the rules say about a unit: on the map, takes an order, hidden ----
  const idOf = (u) => UN[core.u_kind[u]].id;
  const underU = (u) => core.u_mode[u] === MODE_UNDER;     // not on the map: not drawn, not clicked, no order
  const flyingU = (u) => core.u_mode[u] === MODE_FLY;      // a hopper in the air: drawn lifted, takes no order
  const hiddenU = (u) => !!core.u_dark && core.u_kind[u] >= kindU.rider && core.u_kind[u] <= kindU.whisper && core.u_dark[u] >= HIDE_TURNS;
  const shownU = (u) => ownU(u) && !underU(u);             // one of ours that is on the map: the choice shows it
  const takesOrder = (u) => shownU(u) && !flyingU(u) && !AUTO.includes(idOf(u));
  const orderable = () => [...ui.selected].filter(takesOrder);
  const isShaft = (b) => core.b_kind[b] !== NONE && SHAFTS.includes(BD[core.b_kind[b]].id) && core.b_left[b] === 0;
  const isHammer = (b) => core.b_kind[b] !== NONE && BD[core.b_kind[b]].id === 'hammer';
  function bldAt(x, y, enemy) {
    const lo = (enemy ? 1 - me : me) * BPS;
    for (let b = lo; b < lo + BPS; b++) {
      const k = core.b_kind[b];
      if (k === NONE) continue;
      const [w, h] = BD[k].size;
      if (x >= core.b_x[b] && x < core.b_x[b] + w && y >= core.b_y[b] && y < core.b_y[b] + h) {
        if (!enemy || seen(x, y)) return b;
      }
    }
    return null;
  }
  function unitAt(x, y, enemy) {
    const lo = (enemy ? 1 - me : me) * UPS;
    for (let u = lo; u < lo + UPS; u++) {
      if (core.u_kind[u] === NONE || core.u_x[u] !== x || core.u_y[u] !== y) continue;
      if (enemy ? seen(x, y) && !hiddenU(u) && !underU(u) : shownU(u)) return u;
    }
    return null;
  }

  // ---- reasons: the same rules as the core, in words ----
  // the orders waiting for their answer (see giveOrder) hold back their price: sand and helium shown are what is left
  const pending = [];
  const heldSand = () => pending.reduce((n, p) => n + p.sand, 0);
  const heldHe = () => pending.reduce((n, p) => n + p.he, 0);
  const sandLeft = () => Math.max(0, core.g_sand[me] - heldSand());
  const heLeft = () => Math.max(0, core.g_he4[me] - heldHe());
  const houses = () => pending.filter((p) => p.house).map((p) => p.house);   // pale houses: {k, x, y}
  // the queue of a building as shown: the packs the core has, and the units ordered but not yet taken
  const queueN = (b) => core.b_qn[b] + pending.filter((p) => p.make && p.make.b === b).length;
  function queueK(b) {
    if (core.b_qn[b]) return core.b_qk[b];
    const p = pending.find((q) => q.make && q.make.b === b);
    return p ? p.make.k : -1;
  }
  function price(e) {
    if (sandLeft() < e.sand) return rs('r.sand');
    if (heLeft() < e.helium * 4) return rs('r.helium');
    return null;
  }
  // the count and what it needs; the panel also shows the price
  function countNeeds(k) {
    if (core.g_nb[me] + houses().length >= BPS) return rs('r.max');
    const n = BD[k].needs_index;
    if (n >= 0 && !finished(n)) return rs('r.needs', { b: nm(BD[n]) });
    return null;
  }
  function buildReason(k) {
    return countNeeds(k) || price(BD[k]);
  }
  // the ground part, the way the core checks it, for one origin tile
  function groundReason(k, x, y) {
    const e = BD[k], w = e.size[0], h = e.size[1];
    if (x < 1 || y < 1 || x + w >= W || y + h >= W) return rs('r.blocked');
    // a place under a house that is ordered and not begun yet is taken
    for (const hs of houses()) {
      const pw = BD[hs.k].size[0], ph = BD[hs.k].size[1];
      if (x < hs.x + pw && hs.x < x + w && y < hs.y + ph && hs.y < y + h) return rs('r.blocked');
    }
    for (let j = 0; j < h; j++) {
      for (let i = 0; i < w; i++) {
        const tt = (y + j) * W + x + i, g = core.m_ground[tt];
        if (core.m_occ[tt] || (g & 0x80)) return rs('r.blocked');
        // bits 3..5 hold a mine or a boulder's blows: the kind of ground is the low 3 bits
        if ((g & 7) === GROUND.SAND || (g & 7) === GROUND.DARK) return rs('r.sand_below');
      }
    }
    if (k !== kindB.core && e.side_index === 0) {
      return core.s_sig[core.cell(x, y)] ? null : rs('r.signal');
    }
    for (let b = me * BPS; b < me * BPS + BPS; b++) {
      if (core.b_kind[b] === NONE) continue;
      const dx = core.b_x[b] - x, dy = core.b_y[b] - y;
      if (dx >= -NEAR && dx <= NEAR && dy >= -NEAR && dy <= NEAR) return null;
    }
    return rs('r.far');
  }
  // a place on the map: count, needs, ground, price
  function placeReason(k, x, y) {
    return countNeeds(k) || groundReason(k, x, y) || price(BD[k]);
  }
  function makeReason(b, k) {
    const e = UN[k];
    if (core.b_left[b]) return rs('r.building');
    if (e.needs_index >= 0 && !finished(e.needs_index)) return rs('r.needs', { b: nm(BD[e.needs_index]) });
    if (queueN(b) >= QUEUE) return rs('r.queue_full');
    if (queueN(b) && queueK(b) !== k) return rs('r.queue_other');
    return price(e);
  }

  // ---- tunnels, mines and the Deep Hammer: the same rules as the core, in words ----
  const ownShafts = () => {
    const out = [];
    for (let b = me * BPS; b < me * BPS + BPS; b++) if (core.b_kind[b] !== NONE && isShaft(b)) out.push(b);
    return out;
  };
  // Remnant units chosen go in at a shaft of ours by themselves: a click on the shaft is a move to its tile.
  // A hopper (a Mandate unit) is only sent there the same way: it flies.
  const goesToShaft = (u) => UN[core.u_kind[u]].side_index === REMNANT || idOf(u) === 'hopper';
  function tunnelOrder(b) {
    const ids = orderable().filter(goesToShaft);
    if (!ids.length) return false;
    giveOrder({ code: LINK.MOVE, mask: maskOf(ids), x: core.b_x[b], y: core.b_y[b] });
    if (view.mark) view.mark(core.b_x[b], core.b_y[b], 3);
    return true;
  }
  // a rider lays a mine where it stands: 2 in its life, not on a boulder, not on another mine
  function mineReason(u) {
    const tt = core.u_y[u] * W + core.u_x[u], g = core.m_ground[tt];
    if (core.u_load[u] >= MINES) return rs('r.mines_used');
    if ((g & 7) === GROUND.BOULDER) return rs('r.mine_boulder');
    if (g & 8) return rs('r.mine_here');
    return null;
  }
  function layMines() {
    const riders = orderable().filter((u) => idOf(u) === 'rider');
    if (!riders.length) return;
    let laid = 0, first = null;
    for (const u of riders) {
      const r = mineReason(u);
      if (r) { first = first || r; continue; }
      if (giveOrder({ code: LINK.MOVE, mask: maskOf([u]), x: core.u_x[u], y: core.u_y[u] })) laid++;   // only what the war took
    }
    msg(laid ? t('m.mine') : why(first));
  }
  // the Deep Hammer hits 8 tiles straight north, east, south or west of one of our shafts, through the tile named (work.c hammer)
  function hammerReach(x, y) {
    if (x < 1 || y < 1 || x >= W - 1 || y >= W - 1) return false;
    for (const b of ownShafts()) {
      const w = BD[core.b_kind[b]].size[0], h = BD[core.b_kind[b]].size[1], bx = core.b_x[b], by = core.b_y[b];
      if (y - by >= 0 && y - by < h) {
        const lo = x < bx ? (bx > 8 ? bx - 8 : 0) : bx + w;
        if (x - lo >= 0 && x - lo < 8) return true;
      } else if (x - bx >= 0 && x - bx < w) {
        const lo = y < by ? (by > 8 ? by - 8 : 0) : by + h;
        if (y - lo >= 0 && y - lo < 8) return true;
      }
    }
    return false;
  }
  function hammerReason(b, x, y) {
    if (!ownShafts().length) return rs('r.hammer_no_shaft', { b: nm(BD[core.b_kind[b]]) });
    return hammerReach(x, y) ? null : rs('r.hammer_reach');
  }
  // what a click on this tile would do, for the hint line: through a tunnel, or break a boulder
  function orderHint(tt) {
    if (!inMap(tt) || !orderable().length) return '';
    const b = bldAt(tt.x, tt.y, false);
    if (b != null && isShaft(b) && orderable().some(goesToShaft)) return t('ui.tunnel');
    if ((core.m_ground[tt.y * W + tt.x] & 7) === GROUND.BOULDER && orderable().some((u) => BOULDER_FIGHTERS.includes(idOf(u)))) return t('ui.break');
    return '';
  }

  // ---- messages from the core's events ----
  function msg(text) {
    msgs.push({ text, t: tnow });
    if (msgs.length > 6) msgs.shift();
  }
  // the tips of the free war (web/tips.js): one line at a time, once each in a war, 20 s apart, never over an alarm
  const tipper = createTipper({ advice: !!opt.tips });
  // ---- the orders go one way out (core.netOrder): net/ carries each one out at its step, and the answer comes then.
  // answers holds one callback per order taken, in the order they were given; ui.tick() hands the answers out.
  const maskOf = (ids) => {                  // link.h mask: bit k of byte k >> 3 is unit k of our slot
    const m = [0, 0, 0, 0, 0];
    for (const u of ids) { const k = u - me * core.UPS; m[k >> 3] |= 1 << (k & 7); }
    return m;
  };
  // pending (above) holds one entry per order taken, oldest first, until its answer. An entry with a hold keeps its price
  // (hold: sand, he in quarters, and a house {k, x, y} or a unit make {b, k}) until the step that answers it: the core has
  // taken the price or refused it in that same step, so the number shown does not jump.
  function giveOrder(o, answer = null, hold = null) {
    if (!core.netOrder(o)) { msg(t('r.too_many')); return false; }   // the waiting room is full, or no war: nothing is marked done
    pending.push({ cb: answer, sand: hold ? hold.sand : 0, he: hold ? hold.he : 0, house: hold ? hold.house || null : null, make: hold ? hold.make || null : null });
    view.pale = houses();
    return true;
  }
  // in a war together the page reads the engine's events itself (web/together.mjs) and hands over this seat's answers (ui.deliver)
  const inbox = [];
  function takeAnswers() {
    const evs = opt.together ? inbox.splice(0) : core.netEvents();
    for (const ev of evs) {
      if (ev.type !== 1) continue;           // type 1: an order's answer; 2 is the engine's news
      const p = pending.shift();             // the answers come in the order the orders were given
      if (!p) continue;
      view.pale = houses();
      if (p.cb) p.cb(ev.answer !== NO_ANSWER, ev);
    }
  }
  let sentSand = false;        // a collector was ordered to the sand: a borer has no field of its own
  const COLLECTORS = ['mote', 'hauler', 'borer'];
  function houseInShadow() {
    for (let b = me * BPS; b < me * BPS + BPS; b++) {
      if (core.b_kind[b] === NONE) continue;
      const h = BD[core.b_kind[b]].size[1];
      for (let y = core.b_y[b]; y < core.b_y[b] + h; y++) if (core.dark(y)) return true;
    }
    return false;
  }
  function hintsTick() {
    if (!opt.tips) return;
    const s = tipState(core, me, { field: sentSand, night: houseInShadow() });
    const key = tipper.next(s, tnow, tnow - lastAlarmMsg < MSG_TICKS);
    if (key) msg(t(key));
  }
  // what a unit or building is for (texts.js, keys what.<id>)
  const whatText = (id) => { const e = WORDS['what.' + id]; return e ? e[lang] || e.en : ''; };
  // what a unit or building is for: the line under the pointer, or the one tapped (a phone has no pointer)
  let whatHover = null, whatTap = null;
  function targetPos(code) {
    if (code === NONE) return null;
    if (code & BLD) {
      const b = code & 0x7f;
      if (b >= 2 * BPS || core.b_kind[b] === NONE) return null;
      return { slot: slotB(b), x: core.b_x[b], y: core.b_y[b] };
    }
    if (code >= 2 * UPS || core.u_kind[code] === NONE) return null;
    return { slot: slotU(code), x: core.u_x[code], y: core.u_y[code] };
  }
  // the side a shot comes from, seen from the target: 0 north, then clockwise, as pc/hand.c's from_side (the same words)
  const DIR_KEYS = ['dir.n', 'dir.ne', 'dir.e', 'dir.se', 'dir.s', 'dir.sw', 'dir.w', 'dir.nw'];
  function fromSide(dx, dy) {
    const ax = Math.abs(dx), ay = Math.abs(dy);
    let v = dy < 0 ? -1 : dy > 0 ? 1 : 0, h = dx < 0 ? -1 : dx > 0 ? 1 : 0;
    if (2 * ax < ay) h = 0;                  // nearly straight north or south
    if (2 * ay < ax) v = 0;                  // nearly straight east or west
    if (v < 0 && h === 0) return 0;
    if (v < 0 && h > 0) return 1;
    if (h > 0) return v === 0 ? 2 : 3;
    if (v > 0 && h === 0) return 4;
    if (v > 0) return h < 0 ? 5 : 4;
    if (v < 0) return 7;
    return h < 0 ? 6 : 0;
  }
  function shooterPos(code) {
    if (code === NONE) return null;
    if (code & BLD) {
      const b = code & 0x7f;
      if (b >= 2 * BPS || core.b_kind[b] === NONE) return null;
      return { x: core.b_x[b], y: core.b_y[b] };
    }
    if (code >= 2 * UPS || core.u_kind[code] === NONE) return null;
    return { x: core.u_x[code], y: core.u_y[code] };
  }
  function onEvent(ev) {
    const { what, a, b, c } = ev;
    if (what === EV.BORN) {
      // a unit that comes up again from under the ground was made long ago: it is not "ready" and not counted
      if (lastMode[a] !== MODE_UNDER && slotU(a) === me && core.u_kind[a] !== NONE) msg(t('m.made', { u: nm(UN[core.u_kind[a]]) }));
    } else if (what === EV.BLOW) {
      if (sound && sound.effect && seen(b, c)) sound.effect('chip', { near: 0.6 });
    } else if (what === EV.MINE) {
      if (sound && sound.effect && seen(b, c)) sound.effect('boom_small', { near: 0.8 });
    } else if (what === EV.DIE) {
      if (a & BLD) {
        const e = BD[a & 0x7f];
        if (e && e.side_index === side()) msg(t('m.lost_b', { b: nm(e) }));
      } else if (UN[a] && UN[a].side_index === side()) {
        msg(t('m.lost', { u: nm(UN[a]) }));
      }
    } else if (what === EV.BLD) {
      if (slotB(a) === me && core.b_kind[a] !== NONE && core.b_left[a] === 0) msg(t('m.built', { b: nm(BD[core.b_kind[a]]) }));
    } else if (what === EV.SHOT) {
      const p = targetPos(b);
      if (p && p.slot === me) {
        ui.alarm = { x: p.x, y: p.y, tick: tnow };      // the mark on the small map and at the edge of the view
        if (tnow - lastAlarmMsg > ALARM_GAP) {
          lastAlarmMsg = tnow;
          const from = shooterPos(a);
          if (from) msg(t('m.attack_from', { d: t(DIR_KEYS[fromSide(from.x - p.x, from.y - p.y)]) }));
          else msg(t('m.attack'));
        }
      }
    } else if (what === EV.BIG) {
      if (BD[a] && BD[a].side_index === side()) msg(t('m.big_mine', { b: nm(BD[a]) }));
      else if (BD[a] && core.fog(me, b, c) >= 1) msg(t('m.big_enemy', { b: nm(BD[a]) }));
    }
  }

  // ---- camera: geometry from the view, so it does not matter how the view draws ----
  function geom() {
    const a = view.toTile(0, 0), bb = view.toTile(100, 100);
    const s = 100 / (bb.x - a.x);
    // the canvas's dots (web/screen.mjs: the canvas has the box's device pixels), so the view's sizes are in dots
    const cw = canvas.width || canvas.clientWidth, ch = canvas.height || canvas.clientHeight;
    return { s, ax: a.x, ay: a.y, cw, ch, vw: cw / s, vh: ch / s };
  }
  function clampCam() {
    const g = geom(), c = view.camera;
    c.x = Math.min(Math.max(0, c.x), Math.max(0, W - g.vw));
    c.y = Math.min(Math.max(0, c.y), Math.max(0, W - g.vh));
  }
  function camBy(tx, ty) { view.camera.x += tx; view.camera.y += ty; clampCam(); }
  function centreOn(x, y) {
    const g = geom();
    view.camera.x = x + 0.5 - g.vw / 2;
    view.camera.y = y + 0.5 - g.vh / 2;
    clampCam();
  }
  function zoomBy(d) {
    view.camera.zoom = Math.min(3, Math.max(1, (view.camera.zoom || 1) + d));
    clampCam();
  }
  function tileAt(p) {
    const f = view.toTile(p.x, p.y);
    return { x: Math.floor(f.x), y: Math.floor(f.y) };
  }
  function inMap(tt) { return tt.x >= 0 && tt.y >= 0 && tt.x < W && tt.y < W; }
  function scroll(dt) {
    let dx = 0, dy = 0;
    if (held.ArrowLeft || (held.a && ui.selected.size === 0)) dx -= 1;     // with units chosen, A is attack-move
    if (held.ArrowRight || held.d) dx += 1;
    if (held.ArrowUp || held.w) dy -= 1;
    if (held.ArrowDown || held.s) dy += 1;
    if (mouse && !press && !pan) {
      const g = geom();
      if (mouse.x >= 0 && mouse.x < g.cw && mouse.y >= 0 && mouse.y < g.ch) {
        if (mouse.x < dotsOf(EDGE)) dx -= 1; else if (mouse.x > g.cw - dotsOf(EDGE)) dx += 1;
        if (mouse.y < dotsOf(EDGE)) dy -= 1; else if (mouse.y > g.ch - dotsOf(EDGE)) dy += 1;
      }
    }
    if (dx || dy) camBy(dx * SCROLL * dt, dy * SCROLL * dt);
  }

  // ---- choosing and ordering ----
  function selectOnScreen(k) {
    const g = geom(), x0 = Math.floor(g.ax), y0 = Math.floor(g.ay);
    const x1 = Math.ceil(g.ax + g.vw), y1 = Math.ceil(g.ay + g.vh);
    ui.selected = new Set(ownUnits().filter(shownU).filter((u) => core.u_kind[u] === k &&
      core.u_x[u] >= x0 && core.u_x[u] <= x1 && core.u_y[u] >= y0 && core.u_y[u] <= y1));
    ui.building = null;
  }
  function boxSelect(x0, y0, x1, y1, add) {
    const lo = { x: Math.min(x0, x1), y: Math.min(y0, y1) }, hi = { x: Math.max(x0, x1), y: Math.max(y0, y1) };
    const found = ownUnits().filter(shownU).filter((u) => core.u_x[u] >= lo.x && core.u_x[u] <= hi.x && core.u_y[u] >= lo.y && core.u_y[u] <= hi.y);
    if (found.length) {
      ui.selected = add ? new Set([...ui.selected, ...found]) : new Set(found);
      ui.building = null;
    } else if (!add) {
      ui.selected = new Set();
    }
  }
  function orderGround(tt) {
    const mode = ui.attackOn || held.a ? ORDER.ATTACK : ORDER.MOVE;
    const boulder = (core.m_ground[tt.y * W + tt.x] & 7) === GROUND.BOULDER;
    // on a boulder the fighters break it (ATTACK); the others take the mode
    const ids = orderable();
    const breakers = boulder ? ids.filter((u) => BOULDER_FIGHTERS.includes(idOf(u))) : [];
    const rest = ids.filter((u) => !breakers.includes(u));
    if (breakers.length) giveOrder({ code: LINK.ATTACK, mask: maskOf(breakers), x: tt.x, y: tt.y });
    if (rest.length) giveOrder({ code: mode, mask: maskOf(rest), x: tt.x, y: tt.y });
    if (orderable().some((u) => COLLECTORS.includes(idOf(u)))) sentSand = true;
    if (boulder && view.mark) view.mark(tt.x, tt.y, 2);
  }
  function orderHit(eu, eb) {
    const ids = orderable();
    if (!ids.length) return;
    const code = eu != null ? eu : (eb | BLD);
    const kind = eu != null ? core.u_kind[eu] : core.b_kind[eb];     // what the sender sees there
    giveOrder({ code: LINK.HIT, mask: maskOf(ids), what: code, kind });
  }
  function placeAt(tt) {
    const k = ui.placing;
    const r = placeReason(k, tt.x, tt.y);
    if (!r && core.canBuild(k, tt.x, tt.y)) {
      // said at once; the war says yes or no at its step, and the house is then drawn (view.groundChanged: a paused war does not tick)
      const e = BD[k];
      const hold = { sand: e.sand, he: e.helium * 4, house: { k, x: tt.x, y: tt.y } };
      if (!giveOrder({ code: LINK.BUILD, kind: k, x: tt.x, y: tt.y }, (ok) => {
        if (ok) view.groundChanged();
        else msg(why(placeReason(k, tt.x, tt.y) || rs('r.cant')));     // the house is gone from the list now: the place is as it is
      }, hold)) return;
      msg(t('ui.started'));
      ui.placing = null;
      return;
    }
    msg(why(r || rs('r.cant')));
  }
  function fireAt(tt) {
    const b = ui.aim;
    // the hammer is refused in words, and the aim stays for the next click
    if (isHammer(b)) {
      const r = hammerReason(b, tt.x, tt.y);
      if (r) { msg(why(r)); return; }
    }
    ui.aim = null;
    ui.aimTap = null;
    giveOrder({ code: LINK.FIRE, what: b, kind: core.b_kind[b], x: tt.x, y: tt.y }, (ok) => { if (!ok) msg(t('r.charging')); });
  }
  function leftClick(tt, p, pr) {
    const double = lastClick && lastClick.x === tt.x && lastClick.y === tt.y && clock() - lastClick.t < DOUBLE_MS;
    lastClick = { x: tt.x, y: tt.y, t: clock() };
    const u = unitAt(tt.x, tt.y, false);
    if (u != null) {
      if (double) return selectOnScreen(core.u_kind[u]);
      if (pr.shift) {
        const s = new Set(ui.selected);
        if (s.has(u)) s.delete(u); else s.add(u);
        ui.selected = s;
      } else {
        ui.selected = new Set([u]);
      }
      ui.building = null;
      return;
    }
    const b = bldAt(tt.x, tt.y, false);
    if (b != null) {
      if (isShaft(b) && tunnelOrder(b)) return;    // the Remnant units go in; the shaft is not chosen
      ui.building = b;
      ui.selected = new Set();
      return;
    }
    const eu = unitAt(tt.x, tt.y, true), eb = bldAt(tt.x, tt.y, true);
    if (eu != null || eb != null) {
      if (orderable().length) orderHit(eu, eb);
      return;
    }
    if (ui.selected.size) {
      if (orderable().length) orderGround(tt);
      return;
    }
    if (ui.building != null && FIELD_HOSTS.includes(BD[core.b_kind[ui.building]].id)) {
      const hid = ui.building;
      giveOrder({ code: LINK.FIELD, what: hid, kind: core.b_kind[hid], x: tt.x, y: tt.y }, (ok) => { if (!ok) msg(why(rs('r.cant'))); });
      msg(t('ui.field_set'));
      return;
    }
    ui.building = null;
  }
  // right button: cancels a placing or an aim; orders the chosen units that take orders; with none of them it lets go
  // of the chosen building and of the whole choice
  function clickAt(button, p, pr) {
    const tt = tileAt(p);
    if (button === 2) {
      if (ui.placing != null || ui.aim != null) { cancelPlaceAim(); return; }
      if (orderable().length && inMap(tt)) {
        const sb = bldAt(tt.x, tt.y, false);
        if (sb != null && isShaft(sb) && tunnelOrder(sb)) return;
        const eu = unitAt(tt.x, tt.y, true), eb = bldAt(tt.x, tt.y, true);
        if (eu != null || eb != null) orderHit(eu, eb); else orderGround(tt);
        return;
      }
      ui.building = null;
      ui.selected = new Set();
      return;
    }
    if (!inMap(tt)) return;
    if (ui.placing != null) { placeAt(tt); return; }
    if (ui.aim != null) {
      // a touch: the first tap shows the ring where it hits, the second tap on the same place fires; a mouse click fires
      const again = ui.aimTap && ui.aimTap.x === tt.x && ui.aimTap.y === tt.y;
      if (pr && pr.touch && !again) { ui.aimTap = tt; return; }
      fireAt(tt);
      return;
    }
    leftClick(tt, p, pr);
  }
  function clearAll() {
    ui.selected = new Set();
    ui.building = null;
    ui.placing = null;
    ui.aim = null;
    ui.aimTap = null;
    ui.box = null;
  }
  // the Cancel button and the right button: lets go of a placing and of an aim
  function cancelPlaceAim() {
    ui.placing = null;
    ui.aim = null;
    ui.aimTap = null;
  }
  // Stop (the button, S): the chosen units that take orders stop where they stand (ORDER.STOP, as pc/hand.c order_stop)
  function stopOrders() {
    const ids = orderable();
    if (ids.length) giveOrder({ code: ORDER.STOP, mask: maskOf(ids) });
  }
  // Clear (the button): the choice goes; a chosen building lets go too
  function clearChoice() {
    ui.selected = new Set();
    ui.building = null;
  }
  function makeGroup(d) {
    ui.groups[d] = new Set(ownUnits().filter((u) => ui.selected.has(u)));
    msg(t('ui.group_set', { n: d }));
  }
  // a group made by a hold on a touch screen: the chosen units, or a line saying there are none
  function storeGroup(d) {
    if (![...ui.selected].some(ownU)) { msg(t('ui.group_none')); return; }
    makeGroup(d);
  }
  function recallGroup(d) {
    const g = ui.groups[d];
    if (!g) return;
    const alive = [...g].filter(ownU);
    if (!alive.length) return;
    ui.selected = new Set(alive);
    ui.building = null;
    if (lastGroup && lastGroup.d === d && clock() - lastGroup.t < GROUP_MS) {
      const u = alive[0];
      centreOn(core.u_x[u], core.u_y[u]);
    }
    lastGroup = { d, t: clock() };
  }
  function togglePause() {
    const next = !ui.paused;
    // the page shows the pause only when the war has taken the order (a full waiting room refuses it)
    if (!giveOrder({ code: LINK.PAUSE, what: next ? 1 : 0 })) return;   // the war stops its ticks at the step; the rounds go on
    // together, the pause shows when the war carries it out (ui.setPaused, from the engine's news); alone, at once
    if (opt.together) return;
    ui.paused = next;
    if (opt.onPause) opt.onPause(ui.paused);
  }
  function unlock() {
    if (!unlocked && sound && sound.unlock) { unlocked = true; sound.unlock(); }
  }

  // ---- input: mouse, touch, keys ----
  // a page point to the canvas's dots: the picture is drawn in dots, the box on the page may be another size
  const local = (x, y) => pointerDot(x, y, canvas.getBoundingClientRect(), canvas.width, canvas.height);
  // n page pixels (EDGE, DRAG) as dots of the canvas: the same distance on the page at any device ratio
  const dotsOf = (n) => {
    const w = canvas.getBoundingClientRect().width;
    return w ? (n * canvas.width) / w : n;
  };
  const on = (target, type, fn) => { target.addEventListener(type, fn); listeners.push([target, type, fn]); };
  const pinchOf = (ts) => {
    const a = local(ts[0].clientX, ts[0].clientY), b = local(ts[1].clientX, ts[1].clientY);
    return { mx: (a.x + b.x) / 2, my: (a.y + b.y) / 2, d: Math.hypot(a.x - b.x, a.y - b.y) };
  };
  function finish(p) {
    if (pan) { pan = null; return; }
    if (!press) return;
    const pr = press;
    press = null;
    ui.box = null;
    if (pr.button === 0 && pr.moved && ui.placing == null && ui.aim == null) {
      const a = tileAt(pr), bb = tileAt(p);
      boxSelect(a.x, a.y, bb.x, bb.y, pr.shift);
      return;
    }
    clickAt(pr.button, p, pr);
  }

  on(canvas, 'mousedown', (e) => {
    if (e.preventDefault) e.preventDefault();
    const p = local(e.clientX, e.clientY);
    mouse = p;
    touchMode = false;
    unlock();
    if (e.button === 1) { pan = p; return; }
    press = { x: p.x, y: p.y, button: e.button === 2 ? 2 : 0, moved: false, shift: !!e.shiftKey };
  });
  on(canvas, 'mousemove', (e) => {
    const p = local(e.clientX, e.clientY);
    mouse = p;
    ui.hover = inMap(tileAt(p)) ? tileAt(p) : null;
    if (pan) { camBy((pan.x - p.x) / geom().s, (pan.y - p.y) / geom().s); pan = p; return; }
    if (press && press.button === 0) {
      if (!press.moved && Math.hypot(p.x - press.x, p.y - press.y) > dotsOf(DRAG)) press.moved = true;
      if (press.moved && ui.placing == null && ui.aim == null) {
        const a = tileAt(press), bb = tileAt(p);
        ui.box = { x0: Math.min(a.x, bb.x), y0: Math.min(a.y, bb.y), x1: Math.max(a.x, bb.x), y1: Math.max(a.y, bb.y) };
      }
    }
  });
  on(canvas, 'mouseup', (e) => finish(local(e.clientX, e.clientY)));
  on(canvas, 'mouseleave', () => { mouse = null; ui.hover = null; });
  on(canvas, 'contextmenu', (e) => { if (e.preventDefault) e.preventDefault(); });
  on(canvas, 'wheel', (e) => {
    if (e.preventDefault) e.preventDefault();
    zoomBy(e.deltaY < 0 ? 1 : -1);
  });
  on(canvas, 'touchstart', (e) => {
    if (e.preventDefault) e.preventDefault();
    unlock();
    touchMode = true;
    const ts = e.touches;
    // a second finger landing: the drawn box goes, and the fingers scroll and zoom
    if (ts.length >= 2) { press = null; ui.box = null; pinch = pinchOf(ts); return; }
    const p = local(ts[0].clientX, ts[0].clientY);
    mouse = p;
    press = { x: p.x, y: p.y, button: 0, moved: false, shift: false, touch: true };
  });
  on(canvas, 'touchmove', (e) => {
    if (e.preventDefault) e.preventDefault();
    const ts = e.touches;
    if (pinch && ts.length >= 2) {
      const q = pinchOf(ts);
      camBy((pinch.mx - q.mx) / geom().s, (pinch.my - q.my) / geom().s);
      pinch.mx = q.mx; pinch.my = q.my;
      if (q.d > pinch.d * 1.5) { zoomBy(1); pinch.d = q.d; } else if (q.d * 1.5 < pinch.d) { zoomBy(-1); pinch.d = q.d; }
      return;
    }
    if (press && ts.length === 1) {
      const p = local(ts[0].clientX, ts[0].clientY);
      mouse = p;
      if (!press.moved && Math.hypot(p.x - press.x, p.y - press.y) > dotsOf(DRAG)) press.moved = true;
      if (press.moved && ui.placing == null && ui.aim == null) {
        const a = tileAt(press), bb = tileAt(p);
        ui.box = { x0: Math.min(a.x, bb.x), y0: Math.min(a.y, bb.y), x1: Math.max(a.x, bb.x), y1: Math.max(a.y, bb.y) };
      }
    }
  });
  on(canvas, 'touchend', (e) => {
    if (e.preventDefault) e.preventDefault();
    if (pinch) { if (e.touches.length < 2) pinch = null; return; }
    if (e.touches.length === 0) {
      const c = e.changedTouches && e.changedTouches[0];
      finish(c ? local(c.clientX, c.clientY) : (press || mouse || { x: 0, y: 0 }));
      // the lifted finger is no pointer any more: a last touch near the edge must not keep the view scrolling
      mouse = null;
    }
  });
  const GROUP_KEYS = /^[1-9]$/;
  on(win, 'keydown', (e) => {
    if (covered()) return;      // the pages over the war have their own keys (Esc closes them)
    const k = e.key;
    if (k === 'Escape') { clearAll(); return; }
    if ((k === 'm' || k === 'M') && !e.ctrlKey && !e.metaKey) { layMines(); return; }
    // S stops the chosen units (as the PC); it also scrolls down while held, as before
    if ((k === 's' || k === 'S') && !e.ctrlKey && !e.metaKey && orderable().length) stopOrders();
    if (k === ' ') {
      if (e.preventDefault) e.preventDefault();
      if (ui.alarm) centreOn(ui.alarm.x, ui.alarm.y);
      return;
    }
    if (k === 'p' || k === 'P') { togglePause(); return; }
    if (GROUP_KEYS.test(k)) {
      if (e.preventDefault) e.preventDefault();
      const d = Number(k);
      if (e.ctrlKey || e.metaKey) makeGroup(d); else recallGroup(d);
      return;
    }
    if (e.ctrlKey || e.metaKey) return;
    const name = k.length === 1 ? k.toLowerCase() : k;
    if (['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'a', 'd', 'w', 's'].includes(name)) {
      held[name] = true;
      if (e.preventDefault && name.startsWith('Arrow')) e.preventDefault();
    }
  });
  on(win, 'keyup', (e) => {
    const k = e.key, name = k.length === 1 ? k.toLowerCase() : k;
    held[name] = false;
  });
  on(win, 'blur', () => { for (const k of Object.keys(held)) held[k] = false; });
  on(win, 'mouseup', (e) => { if (press || pan) finish(local(e.clientX, e.clientY)); });

  // ---- the panel ----
  const panel = el('div', 'mn-panel mn-' + RO.sides[side()].id);
  const mini = el('canvas', 'mn-mini');
  mini.width = MINI;
  mini.height = MINI;
  const miniCtx = mini.getContext ? mini.getContext('2d') : null;
  const stock = el('div', 'mn-stock');
  const stockEls = [el('span', 'mn-sand'), el('span', 'mn-he'), el('span', 'mn-pow')];
  stockEls.forEach((s) => stock.appendChild(s));
  // a tap on the power words says what made and used are (a hover shows the same as its title)
  stockEls[2].addEventListener('click', () => msg(t('ui.power_help')));
  const hint = el('div', 'mn-hint');
  const whatEl = el('div', 'mn-what');
  const sel = el('div', 'mn-sel');
  const cmd = el('div', 'mn-cmd');
  const bld = el('div', 'mn-build');
  const msgEl = el('div', 'mn-msgs');
  const tools = el('div', 'mn-tools');
  const attackBtn = el('button', 'mn-btn mn-attack', t('ui.attack'));
  const pauseBtn = el('button', 'mn-btn mn-pause', t('ui.pause'));
  attackBtn.addEventListener('click', () => { ui.attackOn = !ui.attackOn; });
  pauseBtn.addEventListener('click', togglePause);
  tools.appendChild(attackBtn);
  tools.appendChild(pauseBtn);
  // with units chosen: Attack, Stop and Clear, above the lists (the keys A, S and Esc do the same)
  const orders = el('div', 'mn-orders');
  const oAttack = el('button', 'mn-btn mn-order-attack', t('ui.attack'));
  const oStop = el('button', 'mn-btn mn-order-stop', t('ui.stop'));
  const oClear = el('button', 'mn-btn mn-order-clear', t('ui.clear'));
  oAttack.addEventListener('click', () => { ui.attackOn = !ui.attackOn; });
  oStop.addEventListener('click', stopOrders);
  oClear.addEventListener('click', clearChoice);
  [oAttack, oStop, oClear].forEach((b) => orders.appendChild(b));
  orders.style.display = 'none';
  // the groups 1 2 3 for a touch screen (no keys there): three buttons over a corner of the map (web/gbar.mjs places them),
  // shown with a choice or a filled group, and only on a touch screen (ui.css). A tap calls the group (a second tap soon
  // after centres it, as the key does); a hold of half a second stores the chosen units. Each shows how many of its units live.
  const groupBtns = [1, 2, 3].map((d) => {
    const b = el('button', 'mn-btn mn-group');
    const num = el('span', 'mn-gnum', String(d));
    const cnt = el('span', 'mn-gcount');
    b.appendChild(num);
    b.appendChild(cnt);
    b.type = 'button';
    let timer = null, didHold = false;
    const stopTimer = () => { if (timer != null) (win.clearTimeout || globalThis.clearTimeout)(timer); timer = null; };
    b.addEventListener('pointerdown', () => {
      didHold = false;
      stopTimer();
      timer = (win.setTimeout || globalThis.setTimeout)(() => { timer = null; didHold = true; storeGroup(d); }, GROUP_HOLD);
    });
    b.addEventListener('pointerup', stopTimer);
    b.addEventListener('pointerleave', stopTimer);
    b.addEventListener('pointercancel', stopTimer);
    b.addEventListener('click', () => {
      if (didHold) { didHold = false; return; }    // the hold stored the group; its click is not a call
      recallGroup(d);
    });
    b.addEventListener('contextmenu', (e) => { if (e.preventDefault) e.preventDefault(); });
    return b;
  });
  // the Cancel button over the lower edge of the map: while a building is placed or a big weapon is aimed
  const cancelBtn = el('button', 'mn-cancel', t('ui.cancel'));
  cancelBtn.style.display = 'none';
  cancelBtn.addEventListener('click', cancelPlaceAim);
  // the messages (the tips too) sit under the hint: the build list is longer than a screen and the panel scrolls
  [mini, stock, hint, msgEl, whatEl, sel, orders, cmd, bld, tools].forEach((e) => panel.appendChild(e));
  // a click on the minimap centres the view there
  mini.addEventListener('mousedown', (e) => {
    const r = mini.getBoundingClientRect();
    // the displayed size: 160 px, or 120 and 100 px on a phone (ui.css)
    centreOn(Math.floor(((e.clientX - r.left) / r.width) * W), Math.floor(((e.clientY - r.top) / r.height) * W));
  });

  const overlay = el('canvas', 'mn-overlay');
  const octx = overlay.getContext ? overlay.getContext('2d') : null;
  root.classList.add('mn-root');
  if (canvas.parentNode !== root) root.appendChild(canvas);
  root.appendChild(panel);
  root.appendChild(overlay);
  root.appendChild(cancelBtn);
  groupBtns.forEach((b) => root.appendChild(b));
  if (doc.head && !(doc.getElementById && doc.getElementById('mn-ui-style'))) {
    const style = el('style');
    style.id = 'mn-ui-style';
    style.textContent = UI_CSS;
    doc.head.appendChild(style);
  }

  // pictures: the whole sheet from picture(id), cut by CSS
  function sheetUrl(id) {
    if (!picCache.has(id)) {
      const p = picture(id);
      picCache.set(id, p ? (typeof p === 'string' ? p : p.toDataURL()) : null);
    }
    return picCache.get(id);
  }
  function picEl(pic) {
    const d = el('div', 'mn-pic');
    const url = sheetUrl(pic.id);
    if (!url) { d.classList.add('mn-nopic'); return d; }
    let cw, ch, sw, sh, px, py, s;
    if (pic.size) {
      const fw = pic.size[0] * 32, fh = pic.size[1] * 32;   // frame 5 of 8, done
      const k = pic.sc || 1;                                 // 1, or half on a phone
      cw = fw; ch = fh; sw = 8 * fw; sh = fh; px = 4 * fw; py = 0; s = k;
    } else {
      cw = 32; ch = 32; sw = 160; sh = 128; px = 0; py = 0; s = 2;   // N, move a
    }
    d.style.width = cw * s + 'px';
    d.style.height = ch * s + 'px';
    d.style.backgroundImage = 'url("' + url + '")';
    d.style.backgroundSize = sw * s + 'px ' + sh * s + 'px';
    d.style.backgroundPosition = -px * s + 'px ' + -py * s + 'px';
    return d;
  }
  function bar(f) {
    const b = el('div', 'mn-bar');
    const i = el('div', 'mn-bar-in');
    i.style.width = pct(f) + '%';
    b.appendChild(i);
    return b;
  }

  function modelSel() {
    const m = { title: '', pic: null, lines: [], bar: null };
    if (ui.building != null) {
      const b = ui.building, e = BD[core.b_kind[b]];
      m.title = nm(e);
      m.pic = { id: e.id, size: e.size, sc: phoneNow() ? PHONE_PIC : 1 };
      if (core.b_left[b]) {
        m.bar = 1 - core.b_left[b] / buildTicks(e);
        m.lines.push(t('ui.building', { p: pct(m.bar) }));
      } else {
        m.lines.push(t('ui.ready'));
      }
      if (queueN(b)) {
        const u = UN[queueK(b)];
        m.lines.push(t('ui.making', { u: nm(u), n: queueN(b) }));
        m.bar2 = core.b_qn[b] ? 1 - core.b_ql[b] / packTicks(u) : 0;
      }
      return m;
    }
    const ids = [...ui.selected].filter(shownU);
    if (ids.length === 1) {
      const u = ids[0], e = UN[core.u_kind[u]];
      m.title = nm(e);
      m.pic = { id: e.id };
      m.lines.push(t('ui.hp', { hp: core.u_hp[u], max: e.hp }));
      m.lines.push(t('ui.kills', { n: core.u_kills[u] }));
    } else if (ids.length > 1) {
      const counts = {};
      for (const u of ids) { const id = UN[core.u_kind[u]].id; counts[id] = (counts[id] || 0) + 1; }
      m.title = t('ui.chosen', { n: ids.length });
      m.lines = Object.keys(counts).map((id) => nm(UN[kindU[id]]) + ' ' + counts[id]);
    }
    return m;
  }
  function modelCmd() {
    const lines = [], items = [];
    if (ui.building != null) {
      const b = ui.building, k = core.b_kind[b], bid = BD[k].id;
      if (FIELD_HOSTS.includes(bid)) lines.push(t('ui.field'));
      if (BIG.includes(bid)) {
        const need = bid === 'glass' ? core.GLASS_CHG : bid === 'hammer' ? HAMMER_CHG : core.DRIVER_CHG;
        const ready = core.b_chg[b] >= need;
        let reason = ready ? null : rs('r.charging');
        if (ready && bid === 'hammer' && !ownShafts().length) reason = rs('r.hammer_no_shaft', { b: nm(BD[k]) });
        items.push({ act: 'aim', b, label: t('ui.big'), pic: null, cost: '', reason, what: whatText(bid) });
      }
      RO.units.forEach((u, id) => {
        if (u.made_at_index !== k || !mayMake(id)) return;
        items.push({ act: 'make', b, k: id, label: nm(u), pic: { id: u.id }, cost: costText(u), reason: makeReason(b, id), what: whatText(u.id) });
      });
    } else if (ui.selected.size) {
      lines.push(t(orderable().length ? 'ui.orders' : 'ui.auto'));
      const riders = orderable().filter((u) => idOf(u) === 'rider');
      if (riders.length) {
        const laid = riders.reduce((n, u) => n + core.u_load[u], 0);
        lines.push(t('ui.mines_laid', { n: laid, m: riders.length * MINES }));
        const ok = riders.some((u) => !mineReason(u));
        items.push({ act: 'mine', label: t('ui.lay_mine'), pic: null, cost: '', reason: ok ? null : mineReason(riders[0]) });
      }
    }
    return { lines, items };
  }
  function modelBuild() {
    const out = [];
    const sc = phoneNow() ? PHONE_PIC : 1;
    BD.forEach((e, k) => {
      if (e.side_index !== side() || !mayBuild(k)) return;
      // the warning line says "needs ..." when a needed building is missing: the price line leaves it out then
      const warnNeeds = core.g_nb[me] < BPS && e.needs_index >= 0 && !finished(e.needs_index);
      out.push({ k, label: nm(e), cost: costText(e, !warnNeeds) + ' · ' + e.seconds + ' ' + t('ui.s'), pic: { id: e.id, size: e.size, sc }, reason: buildReason(k), placing: ui.placing === k, what: whatText(e.id) });
    });
    // on a phone the rows that can be bought now come first (the list keeps its order inside each group)
    if (sc !== 1) out.sort((a, b) => (a.reason ? 1 : 0) - (b.reason ? 1 : 0));
    return out;
  }
  function onBuild(it) {
    const r = buildReason(it.k);      // read at the click: the orders just before it count
    if (r) { msg(why(r)); return; }
    ui.placing = ui.placing === it.k ? null : it.k;
    ui.aim = null;
  }
  function onCmd(it) {
    const r = it.act === 'make' ? makeReason(it.b, it.k) : it.reason;   // a unit's reason is read at the click too
    if (r) { msg(why(r)); return; }
    if (it.act === 'aim') { cancelPlaceAim(); ui.aim = it.b; return; }      // an aim takes the place of a placing
    if (it.act === 'mine') { layMines(); return; }
    if (it.act === 'make') {
      const e = UN[it.k];
      giveOrder({ code: LINK.MAKE, what: it.b, kind: core.b_kind[it.b], made: it.k }, (ok) => {
        if (ok) msg(t('ui.queued', { u: it.label }));
        else msg(why(makeReason(it.b, it.k)));
      }, { sand: e.sand, he: e.helium * 4, make: { b: it.b, k: it.k } });
    }
  }
  // the rows of a list: picture, name, price, the reason when it cannot be done
  function renderItems(host, items, onClick) {
    for (const it of items) {
      const row = el('button', 'mn-btn mn-item' + (it.reason ? ' mn-off' : '') + (it.placing ? ' mn-on' : ''));
      if (it.act === undefined && it.k !== undefined) row.dataset.kind = String(it.k);   // a building of the build list (tests pick by kind)
      if (it.pic) row.appendChild(picEl(it.pic));
      const txt = el('div', 'mn-txt');
      txt.appendChild(el('div', 'mn-name', it.label));
      if (it.cost) txt.appendChild(el('div', 'mn-cost', it.cost));
      if (it.reason) txt.appendChild(el('div', 'mn-why', why(it.reason)));
      row.appendChild(txt);
      row.addEventListener('pointerenter', () => { whatHover = it.what || null; });
      row.addEventListener('pointerleave', () => { whatHover = null; });
      row.addEventListener('click', () => { whatTap = it.what || null; onClick(it); });
      host.appendChild(row);
    }
  }
  // a part of the panel is rebuilt only when what it shows changes; a click in between is never lost
  function refreshPart(key, model, render) {
    const sig = JSON.stringify(model);
    if (lastKeys[key] !== sig) {
      lastKeys[key] = sig;
      render(model);
    }
  }
  function renderSel(m) {
    sel.textContent = '';
    if (!m.title) return;
    if (m.pic) sel.appendChild(picEl(m.pic));
    // the words in one column beside the picture (a phone puts them in a row with it)
    const txt = el('div', 'mn-sel-txt');
    txt.appendChild(el('div', 'mn-title', m.title));
    for (const line of m.lines) txt.appendChild(el('div', 'mn-line', line));
    if (m.bar != null) txt.appendChild(bar(m.bar));
    if (m.bar2 != null) txt.appendChild(bar(m.bar2));
    sel.appendChild(txt);
  }
  function refreshSelModel() {
    const m = modelSel();
    // progress is kept in steps of 5 %, so the panel is not rebuilt for every tick
    if (m.bar != null) m.bar = Math.round(m.bar * 20) / 20;
    if (m.bar2 != null) m.bar2 = Math.round(m.bar2 * 20) / 20;
    refreshPart('sel', m, renderSel);
  }
  function refreshPanels() {
    refreshSelModel();
    const c = modelCmd();
    refreshPart('cmd', c, (m) => {
      cmd.textContent = '';
      for (const line of m.lines) cmd.appendChild(el('div', 'mn-line', line));
      renderItems(cmd, m.items, onCmd);
    });
    refreshPart('build', modelBuild(), (items) => {
      bld.textContent = '';
      bld.appendChild(el('div', 'mn-head', t('ui.build')));
      renderItems(bld, items, onBuild);
    });
    const texts = msgs.filter((m) => tnow - m.t < MSG_TICKS).map((m) => m.text);
    refreshPart('msgs', texts, (list) => {
      msgEl.textContent = '';
      for (const s of list) msgEl.appendChild(el('div', 'mn-msg', s));
    });
  }
  function refreshStock() {
    const vals = [
      t('ui.sand') + ' ' + sandLeft(),
      t('ui.helium') + ' ' + Math.floor(heLeft() / 4),
      t('ui.power_mu', { m: core.g_made[me], u: core.g_used[me] }),
    ];
    vals.forEach((v, i) => { if (stockEls[i].textContent !== v) stockEls[i].textContent = v; });
    const help = t('ui.power_help');
    if (stockEls[2].title !== help) stockEls[2].title = help;
    panel.classList.toggle('mn-short', core.g_used[me] > core.g_made[me]);
  }
  function refreshHint() {
    let s = '', red = false;
    if (ui.placing != null) {
      const h = ui.hover;
      s = t(touchMode ? 'ui.place_tap' : 'ui.place');
      if (h && !core.canBuild(ui.placing, h.x, h.y)) {
        const r = placeReason(ui.placing, h.x, h.y);
        s = why(r) || t('r.cant');
        // the signal's red line: no signal here, and why (only the core and the masts give a signal)
        if (r && r.key === 'r.signal') { s = t('ui.signal'); red = true; }
      } else if (h && buildReason(ui.placing)) s = why(buildReason(ui.placing));
    }
    else if (ui.aim != null) {
      // a touch says what the next tap does: the first shows the ring, the second fires
      const tapWords = ui.aimTap ? 'ui.aim_fire' : 'ui.aim_tap';
      s = t(touchMode ? tapWords : 'ui.aim');
      if (isHammer(ui.aim)) {
        const h = ui.aimTap || ui.hover;
        s = touchMode ? t(tapWords) : t('ui.aim_hammer');
        if (h) { const r = hammerReason(ui.aim, h.x, h.y); if (r) s = why(r); }
      }
    }
    else if (ui.paused) s = t('ui.paused');
    else if (core.g_used[me] > core.g_made[me]) s = t('ui.power_short');
    else if (ui.hover) s = orderHint(ui.hover);
    if (hint.textContent !== s) hint.textContent = s;
    hint.classList.toggle('mn-red', red);
    // the line of what a thing is for: the pointer's, else the one tapped; nothing chosen: none
    const chosen = ui.placing != null || ui.building != null || ui.aim != null || ui.selected.size > 0;
    if (!chosen) whatTap = null;
    const what = whatHover || whatTap || '';
    if (whatEl.textContent !== what) whatEl.textContent = what;
    const pt = ui.paused ? t('ui.resume') : t('ui.pause');
    if (pauseBtn.textContent !== pt) pauseBtn.textContent = pt;
    const at = t('ui.attack');
    if (attackBtn.textContent !== at) attackBtn.textContent = at;
    attackBtn.classList.toggle('on', ui.attackOn);
    // the chosen units' row, the Cancel button, and the group buttons' words
    orders.style.display = ui.selected.size ? '' : 'none';
    oAttack.style.display = oStop.style.display = orderable().length ? '' : 'none';      // units that steer themselves take no orders
    oAttack.classList.toggle('on', ui.attackOn);
    for (const [b, key] of [[oAttack, 'ui.attack'], [oStop, 'ui.stop'], [oClear, 'ui.clear'], [cancelBtn, 'ui.cancel']]) {
      if (b.textContent !== t(key)) b.textContent = t(key);
    }
    const aiming = ui.placing != null || ui.aim != null;
    cancelBtn.style.display = aiming ? '' : 'none';
  }

  // ---- the groups on a touch screen: shown with something to do with them, placed by web/gbar.mjs, counted alive ----
  // how many of a group's units live: the dead stay in the set, but are not counted
  const liveIn = (d) => (ui.groups[d] ? [...ui.groups[d]].filter(ownU).length : 0);
  // a rectangle of the page, relative to the war's root (the buttons are placed in the root)
  const relBox = (e, rb) => {
    const r = e.getBoundingClientRect();
    return { left: r.left - rb.left, top: r.top - rb.top, width: r.width, height: r.height };
  };
  const put = (e, k, v) => { if (e.style[k] !== v) e.style[k] = v; };
  // a touch screen: any pointer coarse (a touch laptop with a trackpad as its main pointer counts too); read each picture
  const touchNow = () => !!(win.matchMedia && win.matchMedia('(any-pointer: coarse)').matches);
  function refreshGroups() {
    const counts = [1, 2, 3].map(liveIn);
    // something to do with them: units chosen, or a group with units in it; none once the war is over, and none on a
    // screen without a touch (ui.css hides them there: no rectangle is read, so a desktop's picture makes no layout)
    const show = !ended && touchNow() && ([...ui.selected].some(ownU) || counts.some((n) => n > 0));
    let lay = null;
    if (show) {
      const rb = root.getBoundingClientRect();
      // what must stay clear: everything in the root but the map and the buttons (the top bar, the panel, Cancel), and the clock
      const keep = [...root.children, ...(opt.keepClear || [])].filter((e) => e !== canvas && e !== overlay && !groupBtns.includes(e));
      lay = groupBarLayout({ width: rb.width, height: rb.height }, relBox(canvas, rb), keep.map((e) => relBox(e, rb)));
    }
    const gh = t('ui.group_hint');
    groupBtns.forEach((b, i) => {
      const at = lay ? lay.buttons[i] : null;
      put(b, 'display', at ? '' : 'none');
      if (at) { put(b, 'left', at.left + 'px'); put(b, 'top', at.top + 'px'); }
      const n = counts[i];
      const cnt = b.children[1];
      const c = n ? String(n) : '';
      if (cnt.textContent !== c) cnt.textContent = c;
      b.classList.toggle('mn-gempty', n === 0);
      if (b.title !== gh) b.title = gh;
    });
  }

  // ---- drawing on the overlay: boxes, and green and red squares for placing ----
  function sizeOverlay() {
    const g = geom();
    if (overlay.width !== g.cw) overlay.width = g.cw;
    if (overlay.height !== g.ch) overlay.height = g.ch;
    overlay.style.left = (canvas.offsetLeft || 0) + 'px';
    overlay.style.top = (canvas.offsetTop || 0) + 'px';
    // the box is the CSS size (the canvas's box on the page); the bitmap above is in dots, so a 2x screen does not double it
    overlay.style.width = (canvas.clientWidth || g.cw) + 'px';
    overlay.style.height = (canvas.clientHeight || g.ch) + 'px';
    cancelBtn.style.left = (canvas.offsetLeft || 0) + (canvas.clientWidth || 0) / 2 + 'px';
    cancelBtn.style.top = (canvas.offsetTop || 0) + (canvas.clientHeight || 0) - 12 + 'px';
  }
  function drawOverlay() {
    if (!octx) return;
    const g = geom();
    octx.clearRect(0, 0, overlay.width, overlay.height);
    const px = (x) => (x - g.ax) * g.s, py = (y) => (y - g.ay) * g.s;
    if (ui.box) {
      octx.strokeStyle = CYAN;
      octx.lineWidth = 1;
      octx.strokeRect(px(ui.box.x0) + 0.5, py(ui.box.y0) + 0.5, (ui.box.x1 + 1 - ui.box.x0) * g.s - 1, (ui.box.y1 + 1 - ui.box.y0) * g.s - 1);
    }
    if (ui.placing != null) {
      const k = ui.placing, [w, h] = BD[k].size;
      const x0 = Math.max(1, Math.floor(g.ax)), y0 = Math.max(1, Math.floor(g.ay));
      const x1 = Math.min(W - 2, Math.floor(g.ax + g.vw)), y1 = Math.min(W - 2, Math.floor(g.ay + g.vh));
      const money = !buildReason(k);
      octx.globalAlpha = 0.4;
      for (let y = y0; y <= y1; y++) {
        for (let x = x0; x <= x1; x++) {
          const ok = money && core.canBuild(k, x, y);
          octx.fillStyle = ok ? GREEN : RED;
          octx.fillRect(px(x) + 2, py(y) + 2, g.s - 4, g.s - 4);
        }
      }
      octx.globalAlpha = 1;
      if (ui.hover) {
        const ok = money && core.canBuild(k, ui.hover.x, ui.hover.y);
        octx.strokeStyle = ok ? GREEN : RED;
        octx.lineWidth = 2;
        octx.strokeRect(px(ui.hover.x) + 1, py(ui.hover.y) + 1, w * g.s - 2, h * g.s - 2);
      }
    }
    if (ui.aim != null && isHammer(ui.aim)) {
      // where the Deep Hammer can be aimed: green squares, 8 tiles from a shaft of ours
      const x0 = Math.max(1, Math.floor(g.ax)), y0 = Math.max(1, Math.floor(g.ay));
      const x1 = Math.min(W - 2, Math.floor(g.ax + g.vw)), y1 = Math.min(W - 2, Math.floor(g.ay + g.vh));
      octx.globalAlpha = 0.35;
      octx.fillStyle = GREEN;
      for (let y = y0; y <= y1; y++) {
        for (let x = x0; x <= x1; x++) {
          if (hammerReach(x, y)) octx.fillRect(px(x) + 2, py(y) + 2, g.s - 4, g.s - 4);
        }
      }
      octx.globalAlpha = 1;
    }
    if (ui.aim != null && ui.aimTap) {
      // a touch: the ring is where the big weapon hits (AIM_RING), red when the hammer cannot reach the tile
      const [ox, oy, rr] = AIM_RING[BD[core.b_kind[ui.aim]].id] || [0.5, 0.5, 0.5];
      const ok = !isHammer(ui.aim) || hammerReach(ui.aimTap.x, ui.aimTap.y);
      octx.strokeStyle = ok ? CYAN : RED;
      octx.lineWidth = 2;
      octx.beginPath();
      octx.arc(px(ui.aimTap.x + ox), py(ui.aimTap.y + oy), rr * g.s, 0, Math.PI * 2);
      octx.stroke();
    }
    if (ui.aim != null && ui.hover) {
      const ok = !isHammer(ui.aim) || hammerReach(ui.hover.x, ui.hover.y);
      octx.strokeStyle = ok ? GREEN : RED;
      octx.lineWidth = 2;
      octx.strokeRect(px(ui.hover.x) + 1, py(ui.hover.y) + 1, g.s - 2, g.s - 2);
    }
    octx.lineWidth = 1;
  }

  // ---- the three things the game calls ----
  ui.frame = () => {
    if (ui.building != null && core.b_kind[ui.building] === NONE) ui.building = null;
    if (ui.aim != null && core.b_kind[ui.aim] === NONE) ui.aim = null;
    if (ui.aim == null) ui.aimTap = null;
    const now = clock();
    const dt = Math.min(0.25, Math.max(0, (now - lastFrame) / 1000));
    lastFrame = now;
    scroll(dt);
    sizeOverlay();
    drawOverlay();
    refreshStock();
    refreshHint();
    refreshPanels();
    refreshGroups();
    if (miniCtx) view.minimap(miniCtx, 0, 0, MINI, ui);
  };
  ui.deliver = (ev) => { inbox.push(ev); };   // together: one answer record of this seat ({type 1, answer, ...}), as core.netEvents gives
  ui.setPaused = (v) => {                      // together: the war has paused or gone on (the engine's news)
    ui.paused = !!v;
    if (opt.onPause) opt.onPause(ui.paused);
  };
  ui.order = giveOrder;                  // the page's own orders (speed) go the same way and get their answers the same way
  ui.waiting = () => pending.length;     // orders that wait for their answer: a save runs one step first (web/main.js)
  ui.tick = () => {
    takeAnswers();
    tnow = core.ticks();
    for (const ev of core.events()) onEvent(ev);
    for (const u of [...ui.selected]) if (!ownU(u)) ui.selected.delete(u);
    if (ui.building != null && (core.b_kind[ui.building] === NONE || slotB(ui.building) !== me)) ui.building = null;
    if (ui.aim != null && core.b_kind[ui.aim] === NONE) ui.aim = null;
    for (let u = 0; u < 2 * UPS; u++) lastMode[u] = core.u_kind[u] === NONE ? 0xff : core.u_mode[u];
    hintsTick();
  };
  ui.finish = () => {          // the war is over: the end box is up, so the tools (Attack, Pause) go
    tools.style.display = 'none';
    orders.style.display = 'none';
    cancelBtn.style.display = 'none';
    ended = true;
    pending.length = 0;                   // the war is over: its orders wait no more
    view.pale = [];
    groupBtns.forEach((b) => { b.style.display = 'none'; });
    // and no choice, placing, aim or hint of the war stays: the panel's lines would show under the end box (a field's hint did)
    ui.selected.clear();
    ui.building = null;
    ui.placing = null;
    ui.aim = null;
    ui.aimTap = null;
    ui.box = null;
    ui.hover = null;
    whatTap = null;
    whatHover = null;
    for (const e of [hint, whatEl, sel, cmd, bld, msgEl]) e.textContent = '';
  };
  ui.setLang = (l) => {
    lang = l === 'da' ? 'da' : 'en';
    ui.lang = lang;
    lastKeys = {};
  };
  ui.destroy = () => {
    for (const [target, type, fn] of listeners) target.removeEventListener(type, fn);
    listeners.length = 0;
    if (panel.parentNode) panel.parentNode.removeChild(panel);
    if (overlay.parentNode) overlay.parentNode.removeChild(overlay);
    if (cancelBtn.parentNode) cancelBtn.parentNode.removeChild(cancelBtn);
    for (const b of groupBtns) if (b.parentNode) b.parentNode.removeChild(b);
  };
  return ui;
}
