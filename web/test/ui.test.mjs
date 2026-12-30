// The panel and the hand: mouse, touch and keys go to a stand-in document; the orders are checked on a stand-in core,
// then the same on the real core (web/core.js with web/built/core.wasm). Run: node --test web/test/ui.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { loadCore, ORDER, NONE, BLD, EV, GROUND } from '../core.js';
import { ROSTER } from '../built/data.js';
import { createUI } from '../ui.js';
import { TEXT } from '../texts.js';
import { TEXT_RULES } from '../texts-rules.js';
import { UI_CSS } from '../ui-css.js';

const src = fs.readFileSync(new URL('../ui.js', import.meta.url), 'utf8');
const cssText = fs.readFileSync(new URL('../ui.css', import.meta.url), 'utf8');
const palette = JSON.parse(fs.readFileSync(new URL('../../art/palette.json', import.meta.url), 'utf8'));
const BK = (id) => ROSTER.buildings.findIndex((e) => e.id === id);
const UK = (id) => ROSTER.units.findIndex((e) => e.id === id);
const GREEN = '#5cc45a', RED = '#d8372f';

// ---- stand-in document: elements, classes, listeners, a recording 2D context ----
function makeCtx() {
  const ctx = { log: [], fillStyle: '', strokeStyle: '', lineWidth: 1, globalAlpha: 1 };
  for (const m of ['clearRect', 'fillRect', 'strokeRect']) {
    ctx[m] = (...a) => ctx.log.push([m, ctx.fillStyle, ctx.strokeStyle, ...a]);
  }
  ctx.beginPath = () => {};
  ctx.arc = (...a) => ctx.log.push(['arc', ctx.strokeStyle, ...a]);
  ctx.stroke = () => ctx.log.push(['stroke', ctx.strokeStyle]);
  return ctx;
}
class El {
  constructor(tag, doc) {
    this.tagName = tag;
    this.ownerDocument = doc;
    this.children = [];
    this.parentNode = null;
    this.listeners = [];
    this.style = {};
    this.dataset = {};                  // data-* attributes (a build row's kind, web/ui.js)
    this.classes = new Set();
    this._text = '';
    this.id = '';
    this.width = 0;
    this.height = 0;
    this.clientWidth = 0;
    this.clientHeight = 0;
    this.offsetLeft = 0;
    this.offsetTop = 0;
    this.rect = { left: 0, top: 0 };
  }
  get className() { return [...this.classes].join(' '); }
  set className(s) { this.classes = new Set(String(s).split(/\s+/).filter(Boolean)); }
  get classList() {
    const self = this;
    return {
      add: (...c) => c.forEach((x) => self.classes.add(x)),
      contains: (c) => self.classes.has(c),
      toggle: (c, force) => {
        const on = force === undefined ? !self.classes.has(c) : !!force;
        if (on) self.classes.add(c); else self.classes.delete(c);
        return on;
      },
    };
  }
  get textContent() { return this.children.length ? this.children.map((c) => c.textContent).join('') : this._text; }
  set textContent(s) {
    for (const c of this.children) c.parentNode = null;
    this.children = [];
    this._text = String(s);
  }
  appendChild(c) { c.parentNode = this; this.children.push(c); return c; }
  removeChild(c) { this.children = this.children.filter((x) => x !== c); c.parentNode = null; return c; }
  addEventListener(type, fn) { this.listeners.push([type, fn]); }
  removeEventListener(type, fn) { this.listeners = this.listeners.filter(([t, f]) => !(t === type && f === fn)); }
  dispatch(type, ev = {}) {
    for (const [t, f] of [...this.listeners]) if (t === type) f({ preventDefault() {}, ...ev });
  }
  getBoundingClientRect() { return { left: this.rect.left, top: this.rect.top, width: this.clientWidth, height: this.clientHeight }; }
  getContext() { if (!this._ctx) this._ctx = makeCtx(); return this._ctx; }
  toDataURL() { return 'data:image/png;base64,AAAA'; }
}
function makeDoc() {
  const doc = { createElement: (tag) => new El(tag, doc) };
  doc.head = new El('head', doc);
  doc.getElementById = (id) => find(doc.head, (e) => e.id === id) || null;
  return doc;
}
function find(node, pred) {
  for (const c of node.children) {
    if (pred(c)) return c;
    const f = find(c, pred);
    if (f) return f;
  }
  return null;
}
function findAll(node, pred, out = []) {
  for (const c of node.children) {
    if (pred(c)) out.push(c);
    findAll(c, pred, out);
  }
  return out;
}
const byClass = (node, cls) => find(node, (e) => e.classes.has(cls));
const itemsWith = (host, label) => findAll(host, (e) => e.classes.has('mn-item') && e.textContent.startsWith(label));

// ---- stand-in view: the same camera and tile size as the page's plan (32 dots a tile at zoom 1) ----
function makeView() {
  return {
    camera: { x: 0, y: 0, zoom: 1 },
    pale: [],
    minimapCalls: 0,
    toTile(px, py) {
      const s = 32 * this.camera.zoom;
      return { x: this.camera.x + px / s, y: this.camera.y + py / s };
    },
    minimap() { this.minimapCalls++; },
    groundChanged() { this.groundChanges = (this.groundChanges || 0) + 1; },
  };
}

// ---- stand-in core: the state the panel reads, and every order as a record ----
function fakeCore() {
  const W = 32, UPS = 40, BPS = 24, NO = 255;
  const c = {
    W, UPS, BPS, roster: ROSTER, GLASS_CHG: 225, DRIVER_CHG: 75,
    calls: [], t: 0, evs: [], fogFn: null,
    u_kind: new Uint8Array(2 * UPS).fill(NO), u_x: new Uint8Array(2 * UPS), u_y: new Uint8Array(2 * UPS),
    u_hp: new Uint8Array(2 * UPS), u_kills: new Uint8Array(2 * UPS),
    u_mode: new Uint8Array(2 * UPS), u_dark: new Uint8Array(2 * UPS), u_load: new Uint8Array(2 * UPS),
    b_kind: new Uint8Array(2 * BPS).fill(NO), b_x: new Uint8Array(2 * BPS), b_y: new Uint8Array(2 * BPS),
    b_left: new Uint8Array(2 * BPS), b_qn: new Uint8Array(2 * BPS), b_qk: new Uint8Array(2 * BPS),
    b_ql: new Uint8Array(2 * BPS), b_chg: new Uint8Array(2 * BPS), b_fx: new Uint8Array(2 * BPS).fill(NO),
    b_fy: new Uint8Array(2 * BPS).fill(NO),
    m_ground: new Uint8Array(W * W), m_occ: new Uint8Array(W * W), s_sig: new Uint8Array(256).fill(1),
    g_sand: new Uint16Array([400, 400]), g_he4: new Uint16Array(2), g_made: new Uint8Array([30, 30]),
    g_used: new Uint8Array([10, 10]), g_side: Uint8Array.from([0, 1]), g_nb: new Uint8Array(2),
  };
  c.fog = (slot, x, y) => (c.fogFn ? c.fogFn(slot, x, y) : 2);
  c.cell = (x, y) => ((y >> 1) << 4) | (x >> 1);
  c.ticks = () => c.t;
  c.events = () => c.evs.splice(0);
  c.canBuild = (k, x, y) => { c.calls.push(['canBuild', k, x, y]); return x >= 4 && x <= 20 && y >= 4 && y <= 20; };
  c.build = (k, x, y) => { c.calls.push(['build', k, x, y]); return 7; };
  c.make = (b, k) => { c.calls.push(['make', b, k]); return true; };
  c.order = (u, m, x, y) => { c.calls.push(['order', u, m, x, y]); };
  c.hit = (u, t) => { c.calls.push(['hit', u, t]); };
  c.field = (b, x, y) => { c.calls.push(['field', b, x, y]); };
  c.fire = (b, x, y) => { c.calls.push(['fire', b, x, y]); return true; };
  // the orders go one way out (core.netOrder): recorded as the calls above, and answered at the next netEvents (the page's ui.tick)
  c.answers = [];
  // every order taken gets its answer at its step, as the engine does (the answer of a move or a hit is 0)
  c.refuse = false;                          // tests: the waiting room is full, net_order says no
  c.netOrder = (o) => {
    if (c.refuse) return false;
    const k = [];
    for (let u = 0; u < 40; u++) if ((o.mask || [])[u >> 3] & (1 << (u & 7))) k.push(u);
    if (o.code <= 2) for (const u of k) c.calls.push(['order', u, o.code, o.x || 0, o.y || 0]);
    else if (o.code === 3) for (const u of k) c.calls.push(['hit', u, o.what]);
    if (o.code === 4) c.answers.push(c.build(o.kind, o.x, o.y));
    else if (o.code === 5) c.answers.push(c.make(o.what, o.made) ? 0 : 255);
    else if (o.code === 6) { c.field(o.what, o.x, o.y); c.answers.push(0); }
    else if (o.code === 7) c.answers.push(c.fire(o.what, o.x, o.y) ? 0 : 255);
    else if (o.code <= 3) c.answers.push(0);
    return true;
  };
  c.netEvents = () => c.answers.splice(0).map((a) => ({ type: 1, answer: a === null || a === undefined ? 255 : a }));
  c.netStep = () => 1;
  c.netPaused = () => false;
  c.putUnit = (slot, kind, x, y) => {
    const u = slot * 40 + [...c.u_kind.slice(slot * 40, slot * 40 + 40)].indexOf(NO);
    c.u_kind[u] = kind; c.u_x[u] = x; c.u_y[u] = y; c.u_hp[u] = ROSTER.units[kind].hp;
    return u;
  };
  c.putBld = (slot, kind, x, y) => {
    const b = slot * 24 + [...c.b_kind.slice(slot * 24, slot * 24 + 24)].indexOf(NO);
    c.b_kind[b] = kind; c.b_x[b] = x; c.b_y[b] = y; c.b_left[b] = 0; c.b_fx[b] = NO;
    c.g_nb[slot]++;
    return b;
  };
  return c;
}

// the panel and the hand, with a clock the test sets
function setup(core, opts = {}) {
  const doc = makeDoc();
  const root = new El('div', doc);
  const canvas = new El('canvas', doc);
  canvas.clientWidth = 640;
  canvas.clientHeight = 480;
  canvas.width = 640;
  canvas.height = 480;
  canvas.rect = { left: 100, top: 50 };
  root.rect = { left: 100, top: 50 };          // the war's root is the canvas's frame: the map fills it (the group buttons are placed in it)
  root.clientWidth = 640;
  root.clientHeight = 480;
  root.appendChild(canvas);
  const win = new El('window', doc);
  // a touch screen unless the test says a mouse: the group buttons are measured only where any pointer is coarse
  win.coarse = opts.coarse !== false;
  win.matchMedia = (q) => ({ matches: q === '(any-pointer: coarse)' && win.coarse });
  const view = makeView();
  let now = 1000;
  const paused = [];
  const picture = opts.picture || (() => null);
  const ui = createUI({
    root, canvas, core, view, doc, win, picture, lang: opts.lang || 'en', me: opts.me || 0,
    now: () => now, onPause: (p) => paused.push(p), sound: opts.sound || null,
    mayBuild: opts.mayBuild, mayMake: opts.mayMake, covered: opts.covered,
  });
  ui.frame();   // the panel is filled by the first picture
  return {
    doc, root, canvas, win, view, ui, paused,
    panel: byClass(root, 'mn-panel'), overlay: byClass(root, 'mn-overlay'), mini: byClass(root, 'mn-mini'),
    setNow: (t) => { now = t; },
  };
}
// canvas point of the middle of a tile
const at = (x, y) => [x * 32 + 16, y * 32 + 16];
const ev = (px, py, extra = {}) => ({ clientX: 100 + px, clientY: 50 + py, ...extra });
// a click on a tile, then one picture, as the page does
function press(env, x, y, button = 0, extra = {}) {
  const [px, py] = at(x, y);
  env.canvas.dispatch('mousedown', ev(px, py, { button, ...extra }));
  env.canvas.dispatch('mouseup', ev(px, py, { button, ...extra }));
  env.ui.frame();
}
const msgTexts = (env) => findAll(env.panel, (e) => e.classes.has('mn-msg')).map((e) => e.textContent);
const hintText = (env) => byClass(env.panel, 'mn-hint').textContent;

// ---- words, colours, the style ----
test('every word the panel uses is in texts.js, in English and Danish', () => {
  const keys = new Set([...src.matchAll(/\b(?:t|rs)\(\s*'([^']+)'/g)].map((m) => m[1]));
  assert.ok(keys.size > 30, 'found the keys in ui.js');
  const WORDS = { ...TEXT, ...TEXT_RULES };
  for (const k of keys) {
    assert.ok(WORDS[k], 'missing key ' + k);
    assert.ok(WORDS[k].en && WORDS[k].da, 'missing language in ' + k);
  }
  assert.ok(Object.keys(TEXT).every((k) => !(k in TEXT_RULES)), 'a key is in both texts.js and texts-rules.js');
  const same = ['ui.sand', 'ui.helium', 'ui.pause', 'ui.s', 'ui.stop'];
  for (const [k, v] of Object.entries(WORDS)) {
    if (!same.includes(k)) assert.notEqual(v.da, v.en, 'not translated: ' + k);
    assert.doesNotMatch(v.da, /ae|oe|aa/i, 'Danish must use æ ø å: ' + k + ' ' + v.da);
  }
});

test('ui-css.js is the same text as ui.css, and the colours are in art/palette.json', () => {
  assert.equal(UI_CSS, cssText);
  const cols = new Set(Object.values(palette.colours));
  for (const text of [src, cssText]) {
    for (const m of text.matchAll(/#[0-9a-fA-F]{6}\b/g)) assert.ok(cols.has(m[0].toLowerCase()), 'colour not in palette: ' + m[0]);
  }
});

test('one look per side, and the style goes in once', () => {
  const core = fakeCore();
  const a = setup(core);
  assert.ok(a.panel.classes.has('mn-quorum'));
  const style = a.doc.getElementById('mn-ui-style');
  assert.ok(style, 'style in the head');
  assert.equal(style.textContent, UI_CSS);
  setup(core, { me: 1 });
  assert.equal(findAll(a.doc.head, (e) => e.id === 'mn-ui-style').length, 1);
});

test('the overlay is the map\'s size on the page, also when the canvas has two device pixels to a CSS pixel', () => {
  const a = setup(fakeCore());
  // a 2x screen: the canvas has 1280 x 960 dots in a 640 x 480 CSS box
  a.canvas.width = 1280;
  a.canvas.height = 960;
  a.ui.frame();
  assert.equal(a.overlay.width, 1280, 'the overlay bitmap has the canvas dots');
  assert.equal(a.overlay.style.width, '640px', 'the overlay box is the CSS width, not the dots');
  assert.equal(a.overlay.style.height, '480px', 'the overlay box is the CSS height, not the dots');
});

// ---- touch: a big weapon, Cancel, Stop and Clear, the groups, a second finger ----
// a tap on a tile with one finger (touchstart and touchend, as the page gets them), then one picture
function tap(env, x, y) {
  const [px, py] = at(x, y);
  env.canvas.dispatch('touchstart', { touches: [{ clientX: 100 + px, clientY: 50 + py }] });
  env.canvas.dispatch('touchend', { touches: [], changedTouches: [{ clientX: 100 + px, clientY: 50 + py }] });
  env.ui.frame();
}
// the window's timers, held until the test runs them (a hold is 0.5 s)
function heldTimers(env) {
  const list = [];
  env.win.setTimeout = (fn) => { const h = { fn, off: false }; list.push(h); return h; };
  env.win.clearTimeout = (h) => { if (h) h.off = true; };
  return {
    fire() { for (const h of list.splice(0)) if (!h.off) h.fn(); },
    count: () => list.filter((h) => !h.off).length,
  };
}

test('a touch on a big weapon: the first tap shows the ring, a second tap on the same place fires; another place moves the ring', () => {
  const core = fakeCore();
  const env = setup(core);
  const g = core.putBld(0, BK('glass'), 10, 10);
  press(env, 10, 10);
  core.b_chg[g] = core.GLASS_CHG;
  env.ui.frame();
  itemsWith(env.panel, 'Big weapon')[0].dispatch('click');
  assert.equal(env.ui.aim, g);
  tap(env, 20, 20);
  assert.deepEqual(env.ui.aimTap, { x: 20, y: 20 });
  assert.equal(core.calls.filter((c) => c[0] === 'fire').length, 0, 'the first tap does not fire');
  assert.match(hintText(env), /again to fire/, 'a touch says what the next tap does');
  const arcs = env.overlay.getContext().log.filter((r) => r[0] === 'arc');
  assert.ok(arcs.length > 0, 'a ring is drawn at the tap');
  tap(env, 22, 22);
  assert.deepEqual(env.ui.aimTap, { x: 22, y: 22 });
  assert.equal(core.calls.filter((c) => c[0] === 'fire').length, 0, 'a tap elsewhere moves the ring, no shot');
  tap(env, 22, 22);
  assert.deepEqual(core.calls.at(-1), ['fire', g, 22, 22]);
  assert.equal(env.ui.aim, null);
  assert.equal(env.ui.aimTap, null);
});

test('an aim takes the place of a building that was about to be placed', () => {
  const core = fakeCore();
  const env = setup(core);
  const g = core.putBld(0, BK('glass'), 10, 10);
  press(env, 10, 10);
  core.b_chg[g] = core.GLASS_CHG;
  env.ui.frame();
  env.ui.placing = BK('mast');
  itemsWith(env.panel, 'Big weapon')[0].dispatch('click');
  assert.equal(env.ui.placing, null);
  assert.equal(env.ui.aim, g);
});

test('a mouse click on a big weapon fires at once; Cancel lets go of an aim or a placing', () => {
  const core = fakeCore();
  const env = setup(core);
  const g = core.putBld(0, BK('glass'), 10, 10);
  press(env, 10, 10);
  core.b_chg[g] = core.GLASS_CHG;
  env.ui.frame();
  itemsWith(env.panel, 'Big weapon')[0].dispatch('click');
  press(env, 20, 20);
  assert.deepEqual(core.calls.at(-1), ['fire', g, 20, 20], 'one click fires');
  // Cancel over the map: shown while aiming, gone after
  core.b_chg[g] = core.GLASS_CHG;
  env.ui.frame();
  itemsWith(env.panel, 'Big weapon')[0].dispatch('click');
  const cancel = byClass(env.root, 'mn-cancel');
  assert.ok(cancel, 'a Cancel button is over the map');
  env.ui.frame();
  assert.equal(cancel.style.display, '');
  assert.equal(cancel.textContent, 'Cancel');
  cancel.dispatch('click');
  assert.equal(env.ui.aim, null);
  env.ui.frame();
  assert.equal(cancel.style.display, 'none');
  // a house being placed: Cancel lets go of it
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  assert.equal(env.ui.placing, BK('hive'));
  env.ui.frame();
  assert.equal(cancel.style.display, '');
  assert.match(hintText(env), /green square/, 'the line says a tap builds');
  cancel.dispatch('click');
  assert.equal(env.ui.placing, null);
});

test('Stop and Clear: the row shows with units chosen; Stop sends ORDER.STOP to them, Clear empties the choice; S does Stop', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 10, 10);
  const b = core.putUnit(0, UK('spark'), 11, 10);
  press(env, 10, 10);
  env.ui.selected = new Set([a, b]);
  env.ui.frame();
  const row = byClass(env.panel, 'mn-orders');
  assert.equal(row.style.display, '');
  assert.deepEqual([...row.children].map((x) => x.textContent), ['Attack', 'Stop', 'Clear']);
  assert.ok([...row.children].every((x) => x.classes.has('mn-btn')), 'the buttons are panel buttons (44 px on a phone)');
  byClass(env.panel, 'mn-order-stop').dispatch('click');
  assert.deepEqual(core.calls.slice(-2), [['order', a, ORDER.STOP, 0, 0], ['order', b, ORDER.STOP, 0, 0]]);
  // S does the same
  env.win.dispatch('keydown', { key: 's' });
  env.win.dispatch('keyup', { key: 's' });
  assert.deepEqual(core.calls.slice(-2), [['order', a, ORDER.STOP, 0, 0], ['order', b, ORDER.STOP, 0, 0]]);
  byClass(env.panel, 'mn-order-clear').dispatch('click');
  assert.equal(env.ui.selected.size, 0);
  env.ui.frame();
  assert.equal(row.style.display, 'none');
  // the attack button of the row is the same switch as the one below
  env.ui.selected = new Set([a]);
  env.ui.frame();
  byClass(env.panel, 'mn-order-attack').dispatch('click');
  assert.equal(env.ui.attackOn, true);
  env.ui.frame();
  assert.ok(byClass(env.panel, 'mn-order-attack').classes.has('on'));
});

// the three group buttons of a touch screen: they are in the war's root (over the map), not in the panel
const groupBtn = (env, d) => findAll(env.root, (e) => e.classes.has('mn-group'))[d - 1];
const shownBtns = (env) => findAll(env.root, (e) => e.classes.has('mn-group') && e.style.display !== 'none');

test('groups on a touch screen: a tap calls the group, a hold of half a second stores the chosen units; a hold with none chosen says so', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 10, 10);
  const timers = heldTimers(env);
  const g2 = groupBtn(env, 2);
  assert.equal(g2.children[0].textContent, '2');
  press(env, 10, 10);
  assert.deepEqual([...env.ui.selected], [a]);
  // a hold: stored when the timer runs, and the click after it calls nothing
  g2.dispatch('pointerdown');
  assert.equal(timers.count(), 1);
  timers.fire();
  assert.deepEqual([...env.ui.groups[2]], [a]);
  env.ui.selected = new Set();
  g2.dispatch('click');
  assert.equal(env.ui.selected.size, 0, 'the click after a hold does not call');
  // a tap: the group is chosen
  g2.dispatch('pointerdown');
  g2.dispatch('pointerup');
  g2.dispatch('click');
  assert.deepEqual([...env.ui.selected], [a]);
  // a hold with nothing chosen says so, and makes no group
  env.ui.selected = new Set();
  const g3 = groupBtn(env, 3);
  g3.dispatch('pointerdown');
  timers.fire();
  env.ui.frame();
  assert.equal(env.ui.groups[3], undefined);
  assert.ok(msgTexts(env).includes('Choose units first'));
});

test('touch groups: a tap chooses the group, a second tap soon after looks at it (centres); a later one only chooses', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 20, 20);
  env.ui.groups[1] = new Set([a]);
  const g1 = groupBtn(env, 1);
  env.view.camera.x = 0;
  env.setNow(1000);
  g1.dispatch('pointerdown'); g1.dispatch('pointerup'); g1.dispatch('click');
  assert.deepEqual([...env.ui.selected], [a]);
  assert.equal(env.view.camera.x, 0, 'the first tap does not move the view');
  env.setNow(1200);                       // soon after: 200 ms
  g1.dispatch('pointerdown'); g1.dispatch('pointerup'); g1.dispatch('click');
  assert.ok(Math.abs(env.view.camera.x - (20.5 - 10)) < 1e-9, 'the second tap centres on the group: ' + env.view.camera.x);
  env.view.camera.x = 0;
  env.setNow(3000);                       // not soon after: 1.8 s later, the tap only chooses
  g1.dispatch('pointerdown'); g1.dispatch('pointerup'); g1.dispatch('click');
  assert.equal(env.view.camera.x, 0, 'a tap after a long pause does not move the view');
  assert.deepEqual([...env.ui.selected], [a]);
});

test('touch groups: a long press with units chosen makes the group from them, with the message; the count shows the units that live', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 10, 10), b = core.putUnit(0, UK('spark'), 11, 10), c = core.putUnit(0, UK('stilt'), 12, 10);
  const timers = heldTimers(env);
  env.ui.selected = new Set([a, b, c]);
  env.ui.frame();
  const g3 = groupBtn(env, 3);
  assert.equal(g3.style.display, '', 'shown with units chosen');
  g3.dispatch('pointerdown');
  assert.equal(timers.count(), 1, 'the hold is timed');
  timers.fire();
  env.ui.frame();
  assert.deepEqual([...env.ui.groups[3]].sort(), [a, b, c].sort());
  assert.ok(msgTexts(env).includes('Group 3 stored'), 'the message that exists already: ' + msgTexts(env).join(' | '));
  assert.equal(g3.children[1].textContent, '3', 'three units live');
  assert.equal(g3.classes.has('mn-gempty'), false, 'a filled group does not look empty');
  // the dead leave the count, at the next tick (the group keeps them, the number does not)
  core.u_kind[a] = NONE;
  env.ui.tick();
  env.ui.frame();
  assert.equal(g3.children[1].textContent, '2', 'two live');
  assert.equal(env.ui.groups[3].size, 3, 'the group still holds the dead');
  core.u_kind[b] = NONE; core.u_kind[c] = NONE;
  env.ui.tick();
  env.ui.frame();
  assert.equal(g3.children[1].textContent, '', 'no live unit: the count is empty');
  assert.equal(g3.classes.has('mn-gempty'), true, 'an empty group looks empty');
  assert.equal(g3.style.display, 'none', 'nothing chosen, nothing to do: hidden');
});

test('touch groups: a long press with nothing chosen says so, and makes no group; an empty group calls nothing', () => {
  const core = fakeCore();
  const env = setup(core);
  const timers = heldTimers(env);
  const g1 = groupBtn(env, 1);
  g1.dispatch('pointerdown');
  timers.fire();
  env.ui.frame();
  assert.equal(env.ui.groups[1], undefined, 'no group made');
  assert.ok(msgTexts(env).includes('Choose units first'));
  g1.dispatch('pointerdown'); g1.dispatch('pointerup'); g1.dispatch('click');
  assert.equal(env.ui.selected.size, 0, 'an empty group calls nothing');
  assert.equal(g1.classes.has('mn-gempty'), true, 'an empty group looks empty');
  assert.equal(g1.children[1].textContent, '');
});

test('touch groups: the buttons show only with a choice or a group with units, and are placed over the map, clear of the panel, 40 px or more', () => {
  const core = fakeCore();
  const env = setup(core);
  assert.equal(shownBtns(env).length, 0, 'nothing chosen, no group: none shown');
  const a = core.putUnit(0, UK('spark'), 10, 10);
  env.ui.selected = new Set([a]);
  env.ui.frame();
  const shown = shownBtns(env);
  assert.equal(shown.length, 3, 'three buttons with a choice');
  // placed inside the map, not over its middle, 40 px or more, not over each other
  const boxes = shown.map((b) => ({ l: parseFloat(b.style.left), t: parseFloat(b.style.top), w: 44, h: 44 }));
  for (const bx of boxes) {
    assert.ok(bx.l >= 0 && bx.t >= 0 && bx.l + bx.w <= 640 && bx.t + bx.h <= 480, 'inside the window: ' + JSON.stringify(bx));
    const inMiddle = bx.l < 640 * 0.8 && bx.l + bx.w > 640 * 0.2 && bx.t < 480 * 0.8 && bx.t + bx.h > 480 * 0.2;
    assert.equal(inMiddle, false, 'not over the middle of the map: ' + JSON.stringify(bx));
  }
  for (let i = 0; i < 3; i++) for (let j = i + 1; j < 3; j++) {
    const p = boxes[i], q = boxes[j];
    const apart = p.l + p.w <= q.l || q.l + q.w <= p.l || p.t + p.h <= q.t || q.t + q.h <= p.t;
    assert.ok(apart, 'the buttons do not overlap');
  }
  assert.ok(shown.every((b) => b.title.length > 0), 'each has the hint in its title');
});

test('touch groups: a button is not on the map: it is a child of the root, not of the canvas, so its touch is no map press', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 10, 10);
  env.ui.groups[2] = new Set([a]);
  env.ui.frame();
  const g2 = groupBtn(env, 2);
  assert.equal(g2.parentNode, env.root, 'the button is in the root, beside the canvas');
  assert.notEqual(g2.parentNode, env.canvas);
  assert.ok(!env.canvas.listeners.some(([, f]) => f === g2), 'the canvas listens to none of its own');
  g2.dispatch('pointerdown');
  g2.dispatch('pointerup');
  g2.dispatch('click');
  assert.equal(env.ui.box, null, 'no box is drawn');
  assert.deepEqual([...env.ui.selected], [a], 'the tap chooses the group, and nothing else is pressed');
});

test('touch groups: on a screen with a fine pointer (a desktop) nothing is measured and none is shown, even with units chosen', () => {
  const core = fakeCore();
  const env = setup(core, { coarse: false });
  const a = core.putUnit(0, UK('spark'), 10, 10);
  env.ui.groups[1] = new Set([a]);
  env.ui.selected = new Set([a]);
  let reads = 0;
  for (const e of [env.root, env.canvas]) {
    const read = e.getBoundingClientRect;
    e.getBoundingClientRect = function () { reads++; return read.call(this); };
  }
  env.ui.frame();
  env.ui.frame();
  assert.equal(reads, 0, 'no rectangle is read on a desktop');
  assert.equal(shownBtns(env).length, 0, 'none shown');
  // the same war on a touch screen: the rectangles are read and the three are shown
  env.win.coarse = true;
  env.ui.frame();
  assert.ok(reads > 0, 'read on a touch screen');
  assert.equal(shownBtns(env).length, 3, 'shown');
});

test('touch groups: the war over hides them; the groups row is not in the panel any more', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 10, 10);
  env.ui.groups[1] = new Set([a]);
  env.ui.frame();
  assert.equal(groupBtn(env, 1).style.display, '');
  assert.equal(findAll(env.panel, (e) => e.classes.has('mn-group')).length, 0, 'not in the panel');
  env.ui.finish();
  env.ui.frame();
  assert.equal(groupBtn(env, 1).style.display, 'none', 'the war is over: hidden');
});

test('a second finger while a box is drawn removes the box', () => {
  const core = fakeCore();
  const env = setup(core);
  core.putUnit(0, UK('spark'), 10, 10);
  const [x0, y0] = at(10, 10), [x1, y1] = at(13, 13);
  env.canvas.dispatch('touchstart', { touches: [{ clientX: 100 + x0, clientY: 50 + y0 }] });
  env.canvas.dispatch('touchmove', { touches: [{ clientX: 100 + x1, clientY: 50 + y1 }] });
  assert.ok(env.ui.box, 'the box is drawn by one finger');
  env.canvas.dispatch('touchstart', { touches: [{ clientX: 100 + x0, clientY: 50 + y0 }, { clientX: 100 + x1, clientY: 50 + y0 }] });
  assert.equal(env.ui.box, null, 'the second finger takes the box away');
  env.canvas.dispatch('touchend', { touches: [], changedTouches: [] });
  assert.equal(env.ui.selected.size, 0, 'and the lift selects nothing');
});

test('the groups 1 2 3 are shown only on a touch screen (any-pointer: coarse), upright and lying alike, and are 44 px', () => {
  assert.match(cssText, /\.mn-group \{ position: absolute; z-index: 2; display: none;/);
  assert.match(cssText, /@media \(any-pointer: coarse\) \{\s*\.mn-group \{ display: flex; \}/);
  assert.match(cssText, /\.mn-group \{[^}]*width: 44px; height: 44px;/);
  assert.doesNotMatch(cssText, /mn-groups/, 'the old groups row is gone');
});

// ---- the hand, on the stand-in core ----
test('a click chooses a unit and a click on the ground orders it', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 10, 10);
  press(env, 10, 10);
  assert.deepEqual([...env.ui.selected], [u]);
  press(env, 14, 10);
  assert.deepEqual(core.calls.filter((c) => c[0] === 'order').pop(), ['order', u, ORDER.MOVE, 14, 10]);
});

test('attack-move: the attack button, or A held', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 10, 10);
  press(env, 10, 10);
  byClass(env.panel, 'mn-attack').dispatch('click');
  assert.equal(env.ui.attackOn, true);
  press(env, 14, 11);
  assert.deepEqual(core.calls.at(-1), ['order', u, ORDER.ATTACK, 14, 11]);
  byClass(env.panel, 'mn-attack').dispatch('click');
  env.win.dispatch('keydown', { key: 'a' });
  press(env, 15, 11);
  assert.equal(core.calls.at(-1)[2], ORDER.ATTACK);
  env.win.dispatch('keyup', { key: 'a' });
  press(env, 16, 11);
  assert.equal(core.calls.at(-1)[2], ORDER.MOVE);
  env.win.dispatch('keydown', { key: 'Escape' });
  assert.equal(env.ui.selected.size, 0);
});

test('a click on an enemy orders a hit; on an enemy building the building code', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 10, 10);
  const e = core.putUnit(1, UK('trooper'), 12, 10);
  const eb = core.putBld(1, BK('landing'), 20, 20);
  press(env, 10, 10);
  press(env, 12, 10);
  assert.deepEqual(core.calls.at(-1), ['hit', u, e]);
  press(env, 21, 21);
  assert.deepEqual(core.calls.at(-1), ['hit', u, eb | BLD]);
});

test('a box drag selects our units inside it; an empty box lets go', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 5, 5), b = core.putUnit(0, UK('stilt'), 6, 6);
  core.putUnit(0, UK('spark'), 25, 25);
  env.canvas.dispatch('mousedown', ev(4 * 32 + 2, 4 * 32 + 2, { button: 0 }));
  env.canvas.dispatch('mousemove', ev(8 * 32, 8 * 32, { button: 0 }));
  assert.ok(env.ui.box, 'box while dragging');
  env.canvas.dispatch('mouseup', ev(8 * 32, 8 * 32, { button: 0 }));
  assert.deepEqual([...env.ui.selected].sort(), [a, b]);
  assert.equal(env.ui.box, null);
  press(env, 28, 2);
  env.canvas.dispatch('mousedown', ev(28 * 32 + 2, 2 * 32 + 2, { button: 0 }));
  env.canvas.dispatch('mousemove', ev(29 * 32, 3 * 32, { button: 0 }));
  env.canvas.dispatch('mouseup', ev(29 * 32, 3 * 32, { button: 0 }));
  assert.equal(env.ui.selected.size, 0);
});

test('right button orders the chosen units; with none to order it lets go of the building and the choice', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 10, 10);
  press(env, 10, 10);
  press(env, 15, 15, 2);
  assert.deepEqual(core.calls.at(-1), ['order', u, ORDER.MOVE, 15, 15]);
  env.ui.selected = new Set();
  core.putBld(0, BK('hive'), 4, 4);
  press(env, 4, 4);
  assert.equal(env.ui.building, 0);
  press(env, 20, 20, 2);
  assert.equal(env.ui.building, null);
});

test('groups: Ctrl+digit makes, the digit calls, a second press centres', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 20, 20), b = core.putUnit(0, UK('stilt'), 21, 20);
  env.ui.selected = new Set([a, b]);
  env.win.dispatch('keydown', { key: '1', ctrlKey: true });
  assert.deepEqual([...env.ui.groups[1]].sort(), [a, b].sort());
  env.win.dispatch('keydown', { key: 'Escape' });
  env.view.camera.x = 0;
  env.win.dispatch('keydown', { key: '1' });
  assert.deepEqual([...env.ui.selected].sort(), [a, b]);
  env.win.dispatch('keydown', { key: '1' });
  assert.ok(Math.abs(env.view.camera.x - 10.5) < 1e-9, 'centred on the group: ' + env.view.camera.x);
});

test('a double click chooses every unit of that kind on the screen', () => {
  const core = fakeCore();
  const env = setup(core);
  const a = core.putUnit(0, UK('spark'), 5, 5), b = core.putUnit(0, UK('spark'), 6, 6);
  const c3 = core.putUnit(0, UK('spark'), 7, 7), st = core.putUnit(0, UK('stilt'), 8, 8);
  env.setNow(1000);
  press(env, 5, 5);
  env.setNow(1100);
  press(env, 5, 5);
  assert.deepEqual([...env.ui.selected].sort(), [a, b, c3].sort());
  assert.ok(!env.ui.selected.has(st));
});

test('wheel zooms in steps of one and stops at 3', () => {
  const env = setup(fakeCore());
  env.canvas.dispatch('wheel', { deltaY: -1 });
  assert.equal(env.view.camera.zoom, 2);
  env.canvas.dispatch('wheel', { deltaY: -1 });
  env.canvas.dispatch('wheel', { deltaY: -1 });
  assert.equal(env.view.camera.zoom, 3);
});

test('two fingers scroll and zoom', () => {
  const env = setup(fakeCore());
  const two = (d) => [{ clientX: 300, clientY: 200 }, { clientX: 300 + d, clientY: 200 }];
  env.canvas.dispatch('touchstart', { touches: two(100) });
  env.canvas.dispatch('touchmove', { touches: two(220) });
  assert.equal(env.view.camera.zoom, 2);
  env.canvas.dispatch('touchend', { touches: [], changedTouches: [] });
});

test('one finger: a tap chooses, a drag is a box', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 10, 10);
  const [px, py] = at(10, 10);
  env.canvas.dispatch('touchstart', { touches: [{ clientX: 100 + px, clientY: 50 + py }] });
  env.canvas.dispatch('touchend', { touches: [], changedTouches: [{ clientX: 100 + px, clientY: 50 + py }] });
  assert.deepEqual([...env.ui.selected], [u]);
});

// ---- placing, reasons, the build list ----
test('placing: green and red squares come from canBuild; a click on green builds', () => {
  const core = fakeCore();
  const env = setup(core);
  const hive = itemsWith(env.panel, 'Hive')[0];
  assert.ok(hive, 'Hive is in the list');
  hive.dispatch('click');
  assert.equal(env.ui.placing, BK('hive'));
  env.overlay.getContext().log.length = 0;
  env.ui.frame();
  const fills = env.overlay.getContext().log.filter((r) => r[0] === 'fillRect');
  const greens = fills.filter((r) => r[1] === GREEN).length, reds = fills.filter((r) => r[1] === RED).length;
  // visible tiles x 1..20, y 1..15; canBuild is true for 4..20 x 4..15 in the fake
  assert.equal(greens, 17 * 12);
  assert.equal(reds, 20 * 15 - 17 * 12);
  press(env, 10, 10);
  assert.deepEqual(core.calls.filter((c) => c[0] === 'build').pop(), ['build', BK('hive'), 10, 10]);
  assert.equal(env.ui.placing, null);
  hive.dispatch('click');
  press(env, 2, 2);
  assert.equal(env.ui.placing, BK('hive'));
  // the fake says no here, and the reasons find nothing wrong with the ground: the core's answer is "cannot"
  assert.ok(msgTexts(env).includes('cannot be built here'), msgTexts(env).join('|'));
  env.canvas.dispatch('mousemove', ev(2 * 32 + 16, 2 * 32 + 16));
  env.ui.frame();
  assert.equal(hintText(env), 'cannot be built here');
  env.canvas.dispatch('mousemove', ev(10 * 32 + 16, 10 * 32 + 16));
  env.ui.frame();
  assert.equal(hintText(env), 'Click a green square to build');
});

test('a greyed item says why in words; a click says it again', () => {
  const core = fakeCore();
  core.g_sand[0] = 10;
  const env = setup(core);
  const hive = itemsWith(env.panel, 'Hive')[0];
  assert.ok(hive.classes.has('mn-off'));
  assert.match(hive.textContent, /too little sand/);
  hive.dispatch('click');
  env.ui.frame();
  assert.equal(env.ui.placing, null);
  assert.ok(msgTexts(env).some((m) => m.includes('too little sand')), msgTexts(env).join('|'));
  core.g_sand[0] = 400;
  env.ui.frame();
  const foundry = itemsWith(env.panel, 'Foundry')[0];
  assert.match(foundry.textContent, /needs Hive/);
});

test('Danish: the same reasons, with æ ø å', () => {
  const core = fakeCore();
  const env = setup(core, { lang: 'da' });
  env.ui.frame();
  const foundry = itemsWith(env.panel, 'Støberi')[0];
  assert.ok(foundry, 'Støberi is in the Danish list');
  assert.match(foundry.textContent, /kræver Bistade/);
  env.ui.setLang('da');
  core.g_sand[0] = 5;
  env.ui.frame();
  assert.match(itemsWith(env.panel, 'Bistade')[0].textContent, /for lidt sand/);
});

test('the build list is only our side, and pictures are cut from the sheet with CSS', () => {
  const core = fakeCore();
  const pic = new El('canvas', makeDoc());
  const env = setup(core, { picture: (id) => (id === 'hive' ? pic : null) });
  const items = findAll(env.panel, (e) => e.classes.has('mn-item'));
  assert.equal(items.length, ROSTER.buildings.filter((b) => b.side === 'quorum').length);
  const hive = itemsWith(env.panel, 'Hive')[0];
  const p = byClass(hive, 'mn-pic');
  assert.match(p.style.backgroundImage, /^url\("data:image/);
  assert.equal(p.style.backgroundPosition, '-256px 0px');
});

test('a chosen hive makes motes, a click on the ground sets its field, a full queue says so', () => {
  const core = fakeCore();
  const env = setup(core);
  const b = core.putBld(0, BK('hive'), 4, 4);
  press(env, 4, 4);
  assert.equal(env.ui.building, b);
  const mote = itemsWith(env.panel, 'Mote')[0];
  assert.ok(mote, 'motes are made at the hive');
  assert.equal(itemsWith(env.panel, 'Spark').length, 0);
  mote.dispatch('click');
  assert.deepEqual(core.calls.filter((c) => c[0] === 'make').pop(), ['make', b, UK('mote')]);
  press(env, 9, 9);
  assert.deepEqual(core.calls.filter((c) => c[0] === 'field').pop(), ['field', b, 9, 9]);
  assert.ok(msgTexts(env).includes('Field set'));
  core.b_qn[b] = 3;
  env.ui.frame();
  const full = itemsWith(env.panel, 'Mote')[0];
  assert.match(full.textContent, /queue full/);
});

test('P pauses: the flag, the callback, the hint and the button', () => {
  const env = setup(fakeCore());
  env.win.dispatch('keydown', { key: 'p' });
  assert.equal(env.ui.paused, true);
  assert.deepEqual(env.paused, [true]);
  env.ui.frame();
  assert.equal(hintText(env), 'Paused');
  assert.equal(byClass(env.panel, 'mn-pause').textContent, 'Resume');
});

test('a shot at our unit sets the alarm, a message; Space goes to it', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 20, 20);
  core.putUnit(1, UK('trooper'), 25, 20);
  core.evs.push({ what: EV.SHOT, a: 255, b: u, c: 0 });   // NONE: no shooter known, so the plain line
  env.ui.tick();
  assert.deepEqual(env.ui.alarm, { x: 20, y: 20, tick: 0 });
  env.ui.frame();
  assert.ok(msgTexts(env).includes('Under attack'));
  env.view.camera.x = 0;
  env.win.dispatch('keydown', { key: ' ' });
  assert.ok(Math.abs(env.view.camera.x - 10.5) < 1e-9);
});

test('an attack line names the side the shot comes from, as pc/hand.c does (east: the shooter is east of the target)', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 20, 20);
  const shooter = core.putUnit(1, UK('trooper'), 25, 20);
  core.evs.push({ what: EV.SHOT, a: shooter, b: u, c: 0 });
  env.ui.tick();
  env.ui.frame();
  assert.ok(msgTexts(env).includes('Attack from east!'), msgTexts(env).join(' | '));
});

test('arrows and WASD scroll by time, the mouse at the edge too; A scrolls only with nothing chosen', () => {
  const env = setup(fakeCore());
  // nine tiles a second, but one picture moves at most a quarter second: 2.25 tiles
  env.setNow(1000);
  env.win.dispatch('keydown', { key: 'ArrowRight' });
  env.setNow(2000);
  env.ui.frame();
  assert.ok(Math.abs(env.view.camera.x - 2.25) < 1e-9, 'a quarter second: ' + env.view.camera.x);
  env.win.dispatch('keyup', { key: 'ArrowRight' });
  env.win.dispatch('keydown', { key: 'S' });
  env.setNow(2100);
  env.ui.frame();
  assert.ok(Math.abs(env.view.camera.y - 0.9) < 1e-9, 'a tenth of a second: ' + env.view.camera.y);
  env.win.dispatch('keyup', { key: 'S' });
  env.view.camera.x = 5;
  env.canvas.dispatch('mousemove', ev(2, 240));
  env.setNow(4000);
  env.ui.frame();
  assert.ok(Math.abs(env.view.camera.x - 2.75) < 1e-9, 'the edge scrolls left: ' + env.view.camera.x);
});

test('the big weapon: aim when it is charged, the next click on the ground fires', () => {
  const core = fakeCore();
  const env = setup(core);
  const g = core.putBld(0, BK('glass'), 10, 10);
  press(env, 10, 10);
  assert.equal(env.ui.building, g);
  const big = itemsWith(env.panel, 'Big weapon')[0];
  big.dispatch('click');
  env.ui.frame();
  assert.match(msgTexts(env).at(-1) || '', /still charging/);
  assert.equal(env.ui.aim, null);
  core.b_chg[g] = core.GLASS_CHG;
  env.ui.frame();
  itemsWith(env.panel, 'Big weapon')[0].dispatch('click');
  assert.equal(env.ui.aim, g);
  press(env, 20, 20);
  assert.deepEqual(core.calls.at(-1), ['fire', g, 20, 20]);
  assert.equal(env.ui.aim, null);
});

test('the first click unlocks the sound, once', () => {
  let unlocks = 0;
  const env = setup(fakeCore(), { sound: { unlock() { unlocks++; } } });
  press(env, 3, 3);
  press(env, 4, 4);
  assert.equal(unlocks, 1);
});

test('the minimap centres the view on a click', () => {
  const env = setup(fakeCore());
  env.mini.clientWidth = 160;          // the size on the screen (ui.css: 160 px)
  env.mini.clientHeight = 160;
  env.mini.dispatch('mousedown', { clientX: 80, clientY: 40 });
  assert.ok(Math.abs(env.view.camera.x - 6.5) < 1e-9, 'x ' + env.view.camera.x);
});

// a phone shows the small map at 120 px (100 px lying down): the tile is by the size on the screen, not by 160 px
test('the minimap click maps by the displayed size on a phone (120 px, 100 px lying down)', () => {
  const env = setup(fakeCore());
  // the centre of the small map, at 160 px, is the reference: the same centre at 120 px and at 100 px
  const ref = setup(fakeCore());
  ref.mini.clientWidth = 160;
  ref.mini.clientHeight = 160;
  ref.mini.dispatch('mousedown', { clientX: 80, clientY: 80 });
  const phone = setup(fakeCore());
  phone.mini.clientWidth = 120;
  phone.mini.clientHeight = 120;
  phone.mini.dispatch('mousedown', { clientX: 60, clientY: 60 });    // the centre: tile 16 of 32
  assert.deepEqual([phone.view.camera.x, phone.view.camera.y], [ref.view.camera.x, ref.view.camera.y], '120 px');
  const lying = setup(fakeCore());
  lying.mini.clientWidth = 100;
  lying.mini.clientHeight = 100;
  lying.mini.dispatch('mousedown', { clientX: 50, clientY: 50 });    // the centre of 100 px: tile 16
  assert.deepEqual([lying.view.camera.x, lying.view.camera.y], [ref.view.camera.x, ref.view.camera.y], '100 px');
});

// the How to play pages cover the war: its keys wait (Escape closes the pages and does nothing else)
test('while the How to play pages cover the war, its keys wait; Escape is left to the pages', () => {
  const core = fakeCore();
  let covered = false;
  const env = setup(core, { covered: () => covered });
  core.putUnit(0, UK('spark'), 10, 10);
  press(env, 10, 10);
  assert.equal(env.ui.selected.size, 1);
  covered = true;
  env.win.dispatch('keydown', { key: 'Escape' });
  env.win.dispatch('keydown', { key: 's' });
  assert.equal(env.ui.selected.size, 1, 'the choice stays under the pages');
  assert.equal(core.calls.filter((c) => c[0] === 'order').length, 0, 'no order is sent behind the pages');
  covered = false;
  env.win.dispatch('keydown', { key: 'Escape' });
  assert.equal(env.ui.selected.size, 0, 'with the pages closed, Escape lets go as before');
});

test('dead units leave the choice; destroy takes the listeners away', () => {
  const core = fakeCore();
  const env = setup(core);
  const u = core.putUnit(0, UK('spark'), 10, 10);
  press(env, 10, 10);
  core.u_kind[u] = NONE;
  env.ui.tick();
  assert.equal(env.ui.selected.size, 0);
  env.ui.destroy();
  const v = core.putUnit(0, UK('spark'), 12, 12);
  press(env, 12, 12);
  assert.equal(env.ui.selected.has(v), false);
});

test('the placing squares, the minimap and the frame run for a few hundred ticks', () => {
  const core = fakeCore();
  const env = setup(core);
  core.putUnit(0, UK('spark'), 10, 10);
  for (let i = 0; i < 300; i++) {
    core.t = i;
    if (i % 7 === 0) press(env, (i * 3) % 30 + 1, (i * 5) % 30 + 1);
    env.ui.tick();
    env.ui.frame();
  }
  assert.ok(env.view.minimapCalls >= 300);
});

// ---- the real core ----
function openTile(c, x0, y0) {
  for (let y = y0; y < 30; y++) for (let x = x0; x < 30; x++) {
    const t = y * c.W + x;
    if (!c.m_occ[t] && c.m_ground[t] === GROUND.DUST) return [x, y];
  }
  return null;
}

// two open dust tiles in a row, the second two east of the first
function openPair(c, x0, y0) {
  for (let y = y0; y < 30; y++) for (let x = x0; x < 28; x++) {
    const t = y * c.W + x;
    if (!c.m_occ[t] && c.m_ground[t] === GROUND.DUST && !c.m_occ[t + 2] && c.m_ground[t + 2] === GROUND.DUST) return [x, y];
  }
  return null;
}

// the war's step as the page runs it (web/main.js doTicks): the orders of the step, then the tick; the page's answers after it
function step(c, env) {
  c.netStep(0);
  env.ui.tick();
}

test('real core: the squares are canBuild, and a click builds and pays', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  env.overlay.getContext().log.length = 0;
  env.ui.frame();
  const fills = env.overlay.getContext().log.filter((r) => r[0] === 'fillRect');
  let want = 0, have = 0;
  for (let y = 1; y <= 15; y++) for (let x = 1; x <= 20; x++) {
    if (c.canBuild(BK('hive'), x, y)) want++;
  }
  for (const f of fills) if (f[1] === GREEN) have++;
  assert.equal(have, want, 'green squares are exactly the core canBuild tiles');
  assert.ok(want > 0 && want < 300, 'some squares are green, some are not: ' + want);
  let spot = null;
  for (let y = 1; y <= 15 && !spot; y++) for (let x = 1; x <= 20 && !spot; x++) if (c.canBuild(BK('hive'), x, y)) spot = [x, y];
  const before = c.g_sand[0];
  press(env, spot[0], spot[1]);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(c.g_sand[0], before - 150, 'the hive is paid for');
  let found = false;
  for (let b = 0; b < c.BPS; b++) if (c.b_x[b] === spot[0] && c.b_y[b] === spot[1] && c.b_kind[b] === BK('hive')) found = true;
  assert.ok(found, 'a hive stands where the click was');
});

test('real core: a click orders a unit, the attack button makes it an attack-move', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openTile(c, 8, 8);
  const u = c.putUnit(UK('spark'), x, y);
  assert.notEqual(u, NONE);
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.ok(env.ui.selected.has(u));
  press(env, x + 2, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(c.u_mode[u], ORDER.MOVE);
  byClass(env.panel, 'mn-attack').dispatch('click');
  press(env, x + 3, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(c.u_mode[u], ORDER.ATTACK);
});

test('real core: a click on a visible enemy sets its target', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openPair(c, 8, 8);
  const u = c.putUnit(UK('spark'), x, y);
  const e = c.putUnit(UK('trooper'), x + 2, y);
  assert.notEqual(e, NONE, 'the enemy stands there');
  c.netStep(0);
  env.ui.tick();
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  press(env, x + 2, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(c.u_mode[u], ORDER.ATTACK, 'the click was an attack and not a walk to the tile');
  for (let i = 0; i < 20 && c.u_tgt[u] !== e; i++) c.netStep(0);      // the aim is taken at the unit's next deed
  assert.equal(c.u_tgt[u], e, 'target is the enemy');
});

test('real core: an enemy in sight can be clicked in every tick, also where the fog says 3 (looked at a moment ago)', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const hits = [];
  // only heard, so nobody shoots the enemy away: the hit is taken and answered as the engine answers, but not carried out
  const net = c.netOrder, netEv = c.netEvents, heard = [];
  c.netOrder = (o) => {
    if (o.code !== 3) return net(o);
    hits.push(o.what);
    heard.push({ type: 1, answer: 0, code: 3 });
    return true;
  };
  c.netEvents = () => [...heard.splice(0), ...netEv()];
  const [x, y] = openPair(c, 8, 8);
  const u = c.putUnit(UK('spark'), x, y);
  const e = c.putUnit(UK('trooper'), x + 2, y);
  const values = new Set();
  for (let i = 0; i < 40; i++) {
    c.netStep(0);
    env.ui.tick();
    if (c.u_kind[u] === NONE || c.u_kind[e] === NONE) break;
    const f = c.fog(0, c.u_x[e], c.u_y[e]);
    values.add(f);
    env.ui.selected = new Set([u]);
    hits.length = 0;
    env.setNow(2000 + 1000 * i);                   // not a double click
    press(env, c.u_x[e], c.u_y[e]);
    step(c, env);     // the war's step: the order is carried out, the answer comes
    assert.equal(hits.length, f >= 2 ? 1 : 0, 'tick ' + i + ', fog ' + f);
  }
  assert.ok(values.has(3) && values.has(2), 'both kinds of seen-now came by: ' + [...values]);
});

test('real core: a hive makes a mote for its pack and takes a field', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openTile(c, 6, 6);
  const b = c.putBuilding(BK('hive'), x, y);
  assert.notEqual(b, NONE);
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(env.ui.building, b);
  const before = c.g_sand[0];
  itemsWith(env.panel, 'Mote')[0].dispatch('click');
  step(c, env);     // the war's step: the order is carried out
  assert.equal(c.b_qn[b], 1);
  assert.equal(c.g_sand[0], before - 40);
  press(env, x + 4, y + 1);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(c.b_fx[b], x + 4);
  assert.equal(c.b_fy[b], y + 1);
});

test('real core: a few hundred ticks with frames and clicks, no error', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 2 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openTile(c, 8, 8);
  c.putUnit(UK('spark'), x, y);
  let seed = 7;
  const rnd = (n) => { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed % n; };
  for (let i = 0; i < 300; i++) {
    if (i % 5 === 0) press(env, rnd(30), rnd(30), rnd(3) === 2 ? 2 : 0);
    if (i % 11 === 0) env.win.dispatch('keydown', { key: String(1 + rnd(9)) });
    if (i % 13 === 0) env.canvas.dispatch('wheel', { deltaY: rnd(2) ? 1 : -1 });
    c.netStep(0);
    env.ui.tick();
    env.ui.frame();
  }
  assert.ok(c.ticks() >= 300);
});

// ---- the rules of the new core, on the real core: the choice, orders, tunnels, mines, boulders, the hammer, the comeback ----
// a spy on one of the core's functions: every call is recorded, the real one still runs
// the orders go through netOrder now: a spy on one of them records each unit's call in the old form
const ORDER_SPY = {
  order: (o) => (o.code <= 2 ? unitsOf(o).map((u) => [u, o.code, o.x || 0, o.y || 0]) : []),
  hit: (o) => (o.code === 3 ? unitsOf(o).map((u) => [u, o.what]) : []),
  fire: (o) => (o.code === 7 ? [[o.what, o.x, o.y]] : []),
};
function unitsOf(o) {
  const out = [];
  for (let u = 0; u < 40; u++) if (o.mask[u >> 3] & (1 << (u & 7))) out.push(u);
  return out;
}
const spy = (c, name) => {
  const calls = [];
  if (ORDER_SPY[name]) {
    const net = c.netOrder;
    c.netOrder = (o) => { for (const a of ORDER_SPY[name](o)) calls.push(a); return net(o); };
    return calls;
  }
  const orig = c[name];
  c[name] = (...a) => { calls.push(a); return orig(...a); };
  return calls;
};
// a drag with the mouse from one tile to another
function drag(env, a, b) {
  const [ax, ay] = at(a[0], a[1]), [bx, by] = at(b[0], b[1]);
  env.canvas.dispatch('mousedown', ev(ax, ay, { button: 0 }));
  env.canvas.dispatch('mousemove', ev(bx, by));
  env.canvas.dispatch('mouseup', ev(bx, by, { button: 0 }));
  env.ui.frame();
}
// a boulder with a free dust tile beside it (west), as the map 6 has them
function boulderWithRoom(c) {
  for (let y = 2; y < 30; y++) for (let x = 2; x < 30; x++) {
    const t = y * c.W + x;
    if ((c.m_ground[t] & 7) !== GROUND.BOULDER || c.m_occ[t]) continue;
    const l = t - 1;
    if (!c.m_occ[l] && (c.m_ground[l] & 0xc7) === 0) return [x, y];
  }
  return null;
}

test('real core: a mole under the ground is not chosen by a click or a box, and stays in its group', async () => {
  const c = await loadCore();
  c.trial({ a: 2, b: 1, map: 0, seed: 1 });   // we are the Remnant
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openTile(c, 8, 8);
  const m = c.putUnit(UK('mole'), x, y);
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.ok(env.ui.selected.has(m), 'on the surface a click chooses it');
  env.win.dispatch('keydown', { key: '1', ctrlKey: true });   // group 1 keeps it
  c.order(m, ORDER.MOVE, x + 3, y);
  for (let i = 0; i < 200 && c.u_mode[m] !== 3; i++) { c.netStep(0); env.ui.tick(); }
  assert.equal(c.u_mode[m], 3, 'the mole is under the ground');
  env.ui.frame();
  assert.equal(byClass(env.panel, 'mn-sel').textContent, '', 'the choice does not show it');
  env.win.dispatch('keydown', { key: 'Escape' });
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(env.ui.selected.size, 0, 'a click on its tile does not choose it');
  drag(env, [x - 1, y - 1], [x + 1, y + 1]);
  assert.equal(env.ui.selected.size, 0, 'a box does not choose it');
  env.win.dispatch('keydown', { key: '1' });
  assert.ok(env.ui.selected.has(m), 'the group still has it');
  assert.equal(byClass(env.panel, 'mn-sel').textContent, '', 'and the panel does not show it');
});

test('real core: a hopper in the air takes no order, but it can be chosen', async () => {
  const c = await loadCore();
  c.trial({ a: 1, b: 2, map: 0, seed: 1 });   // we are the Mandate: the hopper is ours
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openTile(c, 8, 8);
  const h = c.putUnit(UK('hopper'), x, y);
  c.order(h, ORDER.MOVE, x + 8, y);
  for (let i = 0; i < 300 && c.u_mode[h] !== 4; i++) { c.netStep(0); env.ui.tick(); }
  assert.equal(c.u_mode[h], 4, 'the hopper took off');
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.ok(env.ui.selected.has(h), 'it can be chosen');
  const orders = spy(c, 'order');
  press(env, x + 2, y + 3);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(orders.length, 0, 'no order goes to a hopper in the air');
});

test('real core: an enemy hidden fighter cannot be clicked: no hit is sent to it', async () => {
  const c = await loadCore();
  c.trial({ a: 1, b: 2, map: 0, seed: 1 });   // Mandate ours, Remnant the enemy
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openPair(c, 8, 8);
  const u = c.putUnit(UK('trooper'), x, y);
  const r = c.putUnit(UK('rider'), x + 2, y);
  assert.ok(u !== NONE && r !== NONE, 'both put');
  assert.ok(u < c.UPS && r >= c.UPS);
  c.fog = () => 2;                       // seen now
  const dark = c.u_dark.slice();
  dark[r] = 4;                           // hidden: it has stood still (nox.h NOX_HIDDEN)
  c.u_dark = dark;
  const hits = spy(c, 'hit');
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  press(env, x + 2, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(hits.length, 0, 'hidden: no hit');
  dark[r] = 0;
  press(env, x + 2, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(hits.length, 1, 'not hidden: the hit goes');
  assert.equal(hits[0][1], r);
});

test('real core: a rider lays a mine with the button and with M; two at most, and not twice on one tile', async () => {
  const c = await loadCore();
  c.trial({ a: 2, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openTile(c, 8, 8);
  const r = c.putUnit(UK('rider'), x, y);
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.ok(env.ui.selected.has(r));
  itemsWith(env.panel, 'Lay mine')[0].dispatch('click');
  step(c, env);     // the war's step: the order is carried out
  assert.equal(c.u_load[r], 1, 'the first mine is laid by the button');
  assert.equal(c.m_ground[y * c.W + x] & 8, 8);
  env.win.dispatch('keydown', { key: 'm' });
  step(c, env);     // the war's step: the order is carried out
  env.ui.frame();
  assert.ok(msgTexts(env).includes('a mine is here already'), msgTexts(env).join('|'));
  press(env, x + 1, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  for (let i = 0; i < 100 && c.u_x[r] !== x + 1; i++) { c.netStep(0); env.ui.tick(); }
  assert.equal(c.u_x[r], x + 1);
  env.win.dispatch('keydown', { key: 'M' });
  step(c, env);     // the war's step: the order is carried out
  assert.equal(c.u_load[r], 2, 'the second mine is laid with M');
  for (let i = 0; i < 100 && c.u_x[r] !== x; i++) { c.netStep(0); env.ui.tick(); }
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  env.win.dispatch('keydown', { key: 'm' });
  step(c, env);     // the war's step: the order is carried out
  assert.equal(c.u_load[r], 2, 'never more than two');
  env.ui.frame();
  assert.ok(msgTexts(env).includes('both mines are laid'), msgTexts(env).join('|'));
});

test('real core: a click on our shaft sends the Remnant units through the tunnel; the shaft is not chosen', async () => {
  const c = await loadCore();
  c.trial({ a: 2, b: 1, map: 0, seed: 1 });   // our main building is a minehead, a shaft
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  let mh = -1;
  for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === BK('minehead')) mh = b;
  assert.ok(mh >= 0 && c.b_left[mh] === 0, 'our minehead stands');
  const [x, y] = openTile(c, 8, 8);
  const borer = c.putUnit(UK('borer'), x, y);
  press(env, x, y);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.ok(env.ui.selected.has(borer));
  const orders = spy(c, 'order');
  env.canvas.dispatch('mousemove', ev(...at(c.b_x[mh], c.b_y[mh])));
  env.ui.frame();
  assert.equal(hintText(env), 'Click to go through the tunnel');
  press(env, c.b_x[mh], c.b_y[mh]);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.deepEqual(orders.at(-1), [borer, ORDER.MOVE, c.b_x[mh], c.b_y[mh]], 'a move to the shaft tile');
  assert.equal(env.ui.building, null, 'the shaft is not chosen');
  assert.ok(env.ui.selected.has(borer), 'the unit stays chosen');
});

test('real core: troopers sent to a boulder attack it; the hint says so', async () => {
  const c = await loadCore();
  c.trial({ a: 1, b: 2, map: 6, seed: 1 });   // Mandate ours, map 6 with boulders
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const spot = boulderWithRoom(c);
  assert.ok(spot, 'a boulder with room beside it');
  const [bx, by] = spot;
  const tr = c.putUnit(UK('trooper'), bx - 1, by);
  assert.ok(tr < c.UPS);
  press(env, bx - 1, by);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.ok(env.ui.selected.has(tr));
  const orders = spy(c, 'order');
  env.canvas.dispatch('mousemove', ev(...at(bx, by)));
  env.ui.frame();
  assert.equal(hintText(env), 'Click to break the boulder');
  press(env, bx, by);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.deepEqual(orders.at(-1), [tr, ORDER.ATTACK, bx, by], 'an attack on the boulder');
});

test('real core: the Deep Hammer is aimed where it reaches; a refused aim says why, in words', async () => {
  const c = await loadCore();
  c.trial({ a: 2, b: 1, map: 0, seed: 1 });   // we are the Remnant: our minehead is a shaft
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  let mh = -1;
  for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === BK('minehead')) mh = b;
  const hb = c.putBuilding(BK('hammer'), 12, 12);
  assert.notEqual(hb, NONE);
  for (let i = 0; i < 1300 && c.b_chg[hb] < 150; i++) c.netStep(0);   // the hammer charges: one step each 8 ticks (work.c), 150 steps
  assert.ok(c.b_chg[hb] >= 150, 'charged');
  press(env, 12, 12);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(env.ui.building, hb);
  itemsWith(env.panel, 'Big weapon')[0].dispatch('click');
  assert.equal(env.ui.aim, hb, 'the aim is on');
  const fires = spy(c, 'fire');
  press(env, 30, 30);                              // not in line with the shaft
  assert.equal(fires.length, 0, 'refused: not fired');
  assert.equal(env.ui.aim, hb, 'the aim stays');
  assert.ok(msgTexts(env).includes('Out of reach: only 8 tiles straight north, east, south or west of a shaft'), msgTexts(env).join('|'));
  env.canvas.dispatch('mousemove', ev(...at(30, 30)));
  env.ui.frame();
  assert.match(hintText(env), /^Out of reach/);
  const [mw] = ROSTER.buildings[BK('minehead')].size;
  const tx = c.b_x[mh] + mw + 2, ty = c.b_y[mh];   // 2 tiles east of the shaft, in its row
  env.canvas.dispatch('mousemove', ev(...at(tx, ty)));
  env.ui.frame();
  assert.equal(hintText(env), 'Click a green square: 8 tiles straight from one of your shafts');
  press(env, tx, ty);
  step(c, env);     // the war's step: the order is carried out, the answer comes
  assert.equal(fires.length, 1, 'in reach: fired');
  assert.equal(fires[0][1], tx);
  assert.equal(env.ui.aim, null);
});

test('real core: a unit that comes up again from under the ground is not counted as made', async () => {
  const c = await loadCore();
  c.trial({ a: 2, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  const [x, y] = openTile(c, 8, 8);
  const m = c.putUnit(UK('mole'), x, y);
  c.netStep(0);
  env.ui.tick();                                   // the placing is the first tick: its events are taken here
  for (let i = 0; i < 80; i++) { c.netStep(0); env.ui.tick(); }
  const born = [];
  const orig = c.events;
  c.events = () => { const list = orig(); for (const e of list) if (e.what === EV.BORN) born.push(e.a); return list; };
  c.order(m, ORDER.MOVE, x + 2, y);
  const said = new Set();
  for (let i = 0; i < 500; i++) {
    c.netStep(0);
    env.ui.tick();
    env.ui.frame();
    for (const s of msgTexts(env)) said.add(s);
    if (born.includes(m)) break;
  }
  assert.ok(born.includes(m), 'the mole came up: a BORN event');
  assert.ok(![...said].some((s) => /ready/.test(s)), 'no "ready" for the comeback: ' + [...said].join('|'));
});

test('mayBuild and mayMake take things out of the lists, and what they refuse is not shown', () => {
  const core = fakeCore();
  core.putBld(0, BK('hive'), 6, 6);
  const plain = setup(core);
  assert.ok(itemsWith(plain.panel, 'Hive').length > 0, 'all allowed: the hive is in the list');
  const env = setup(core, { mayBuild: (k) => k !== BK('hive'), mayMake: (k) => k !== UK('mote') });
  assert.equal(itemsWith(env.panel, 'Hive').length, 0, 'refused: not in the build list');
  assert.ok(itemsWith(env.panel, 'Foundry').length > 0 || itemsWith(env.panel, 'Mote').length === 0);
  env.ui.frame();
  assert.equal(itemsWith(env.panel, 'Mote').length, 0, 'refused: not in the make list');
});

// ---- the holds (docs/MULTIPLAYER.md, "What changes in the game" 1 and 2): an order waits for its answer ----
const shownSand = (env) => { env.ui.frame(); return Number(byClass(env.root, 'mn-sand').textContent.replace(/\D+/g, '')); };
// places for kind k that do not touch: canBuild squares, at least 5 tiles apart
function spotsFor(c, k, n) {
  const out = [];
  for (let y = 1; y <= 15 && out.length < n; y++) for (let x = 1; x <= 20 && out.length < n; x++) {
    if (!c.canBuild(k, x, y)) continue;
    if (out.every(([a, b]) => Math.abs(a - x) >= 5 || Math.abs(b - y) >= 5)) out.push([x, y]);
  }
  assert.equal(out.length, n, 'enough places for the test');
  return out;
}
const hivesAt = (c, x, y) => { let n = 0; for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === BK('hive') && c.b_x[b] === x && c.b_y[b] === y) n++; return n; };
// with the lead at 8 the first steps carry nothing: the engine closes its bundles 8 ahead. An order given after 8 steps is
// answered at the 9th step call (8 full steps after the first one due)
const LEAD = 8;
function settled(c, env) {
  c.netSetLead(LEAD);
  for (let i = 0; i < LEAD; i++) step(c, env);
}

test('real core: an ordered house is pale at its place until its answer; its price is held, and the sand shown does not jump', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());     // the war goes through net/, as the page starts it
  const env = setup(c);
  settled(c, env);
  const [[x, y]] = spotsFor(c, BK('hive'), 1);
  const sand0 = c.g_sand[0];
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  press(env, x, y);
  assert.equal(env.ui.waiting(), 1, 'the house waits for its answer');
  assert.deepEqual(env.view.pale, [{ k: BK('hive'), x, y }], 'pale at its place');
  assert.equal(shownSand(env), sand0 - 150, 'its price is held back from the sand shown');
  for (let i = 0; i < LEAD; i++) step(c, env);
  assert.equal(env.view.pale.length, 1, 'still pale after 8 steps');
  assert.equal(hivesAt(c, x, y), 0, 'not begun yet');
  const gBefore = c.g_sand[0], shownBefore = shownSand(env);
  step(c, env);                 // the 9th call: the core takes the price and begins the house; the answer comes in it
  assert.equal(env.view.pale.length, 0, 'no longer pale after its answer');
  assert.equal(env.ui.waiting(), 0);
  assert.equal(hivesAt(c, x, y), 1, 'the house stands');
  assert.equal(shownBefore, gBefore - 150, 'the held price was not shown before the answer');
  const gAfter = c.g_sand[0];
  assert.ok(gAfter - (gBefore - 150) >= 0 && gAfter - (gBefore - 150) <= 5, 'the core took the price (and any sand that came in that step)');
  assert.equal(shownSand(env), gAfter, 'the sand shown is the core\'s after the answer: it does not jump');
});

test('real core: three quick clicks on a unit with sand for two: two are ordered, the third says too little sand at the click', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());
  const env = setup(c);
  const [x, y] = openTile(c, 6, 6);
  const b = c.putBuilding(BK('hive'), x, y);
  press(env, x, y);
  step(c, env);
  assert.equal(env.ui.building, b);
  const sand = ROSTER.units[UK('mote')].sand;
  c.g_sand[0] = 2 * sand;       // sand for two
  env.ui.frame();
  const item = itemsWith(env.panel, 'Mote')[0];
  item.dispatch('click');
  item.dispatch('click');
  item.dispatch('click');       // no frame between: the reason is read at each click
  env.ui.frame();               // the messages are drawn at the picture
  assert.equal(env.ui.waiting(), 2, 'two are ordered');
  assert.ok(msgTexts(env).some((m) => m.includes('too little sand')), msgTexts(env).join('|'));
  assert.equal(shownSand(env), 0, 'the sand shown is what is left after the two');
  step(c, env);
  assert.equal(c.b_qn[b], 2, 'the house has two in its queue');
  assert.equal(env.ui.waiting(), 0);
  assert.equal(shownSand(env), c.g_sand[0], 'the sand shown is the core\'s');
});

test('real core: two quick houses with sand for one: the second says too little sand at the click, and is not placed', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());
  const env = setup(c);
  settled(c, env);
  const [[x1, y1], [x2, y2]] = spotsFor(c, BK('hive'), 2);
  c.g_sand[0] = 150 + 2 * LEAD;  // sand for one hive, with the sand of the steps before it
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  press(env, x1, y1);
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  assert.equal(env.ui.placing, null, 'the second click does not take a place');
  press(env, x2, y2);
  assert.equal(env.ui.waiting(), 1, 'one house is ordered');
  assert.deepEqual(env.view.pale, [{ k: BK('hive'), x: x1, y: y1 }]);
  assert.ok(msgTexts(env).some((m) => m.includes('too little sand')), msgTexts(env).join('|'));
  for (let i = 0; i < LEAD + 1; i++) step(c, env);
  assert.equal(hivesAt(c, x1, y1), 1);
  assert.equal(hivesAt(c, x2, y2), 0);
});

test('real core: two pale houses at once, both held, both begun at their answers', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());
  const env = setup(c);
  settled(c, env);
  const [[x1, y1], [x2, y2]] = spotsFor(c, BK('hive'), 2);
  const sand0 = c.g_sand[0];
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  press(env, x1, y1);
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  press(env, x2, y2);
  assert.equal(env.view.pale.length, 2, 'both pale');
  assert.equal(shownSand(env), sand0 - 300, 'both prices held');
  for (let i = 0; i < LEAD + 1; i++) step(c, env);
  assert.equal(env.view.pale.length, 0);
  assert.equal(hivesAt(c, x1, y1) + hivesAt(c, x2, y2), 2, 'both stand');
  assert.equal(shownSand(env), c.g_sand[0]);
});

test('real core: a refused house goes away, the reason is said then, and the money is back', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());
  const env = setup(c);
  settled(c, env);
  const [[x, y]] = spotsFor(c, BK('hive'), 1);
  const sand0 = c.g_sand[0];
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  press(env, x, y);
  assert.equal(env.view.pale.length, 1);
  assert.equal(shownSand(env), sand0 - 150);
  c.putUnit(UK('trooper'), x, y);   // somebody else's unit steps on the place meanwhile
  for (let i = 0; i < LEAD + 1; i++) step(c, env);
  assert.equal(env.view.pale.length, 0, 'the pale house goes away');
  assert.equal(hivesAt(c, x, y), 0, 'no house stands there');
  assert.equal(shownSand(env), c.g_sand[0], 'the money is back: nothing is held');
  assert.ok(c.g_sand[0] - sand0 <= 5, 'and only the sand that came in is more');
  assert.ok(msgTexts(env).some((m) => m.includes('no room here') || m.includes('cannot be built here')), msgTexts(env).join('|'));
});

test('real core: a load with orders waiting carries none of them into the loaded war', async () => {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());
  const war = c.save(null);
  const sandSaved = c.g_sand[0];
  const env = setup(c);
  const [[x, y]] = spotsFor(c, BK('hive'), 1);
  itemsWith(env.panel, 'Hive')[0].dispatch('click');
  press(env, x, y);
  assert.equal(env.ui.waiting(), 1);
  assert.equal(c.load(war, null), 0, 'the saved war loads');
  c.netAlone(0, c.front());     // the page starts the loaded war through net/, as it does at a start
  const env2 = setup(c);
  assert.equal(env2.ui.waiting(), 0, 'no order waits in the loaded war');
  assert.deepEqual(env2.view.pale, [], 'no pale house');
  assert.equal(shownSand(env2), sandSaved, 'no price held');
  for (let i = 0; i < 12; i++) step(c, env2);
  assert.equal(hivesAt(c, x, y), 0, 'the order given before the load is not carried out');
  assert.equal(shownSand(env2), c.g_sand[0]);
});

test('a full waiting room refuses the order: the player is told in both languages, nothing is marked done or held', () => {
  for (const lang of ['en', 'da']) {
    const core = fakeCore();
    core.refuse = true;
    const env = setup(core, { lang });
    itemsWith(env.panel, lang === 'en' ? 'Hive' : 'Bistade')[0].dispatch('click');
    press(env, 5, 5);
    const want = lang === 'en' ? 'Too many orders at once' : 'For mange ordrer på én gang';
    assert.ok(msgTexts(env).some((m) => m.includes(want)), msgTexts(env).join('|'));
    assert.equal(env.ui.waiting(), 0, 'nothing waits');
    assert.deepEqual(env.view.pale, [], 'nothing pale');
    assert.equal(env.view.groundChanges, undefined, 'nothing was marked done');
    assert.equal(core.g_sand[0], 400, 'no sand held');
  }
});

// ---- 300 random clicks and keys through ui.js on the real core, at lead 0 and lead 8 (three fixed seeds each). A model of the
// orders in flight is built from the calls the core really gets (netOrder taken, netEvents answers). After every click and
// every step: the sand and helium shown are the core's minus the held price (never below 0), the pale houses are the ordered
// houses, waiting() is the model's count, and no order waits more than 9 steps. At the end, all answered; answers = orders given.
const LINK_BUILD = 4, LINK_MAKE = 5;       // core/link.h codes
function trackOrders(c) {
  const T = { flight: [], steps: 0, given: 0, refused: 0, answers: 0, bad: [] };
  const givenOrder = c.netOrder;
  c.netOrder = (o) => {
    const ok = givenOrder(o);
    if (!ok) { T.refused++; return ok; }
    T.given++;
    const f = { code: o.code, at: T.steps, sand: 0, he: 0, house: null };
    if (o.code === LINK_BUILD) {
      const e = ROSTER.buildings[o.kind];
      Object.assign(f, { sand: e.sand, he: e.helium * 4, house: { k: o.kind, x: o.x, y: o.y } });
    } else if (o.code === LINK_MAKE) {
      const e = ROSTER.units[o.made];
      Object.assign(f, { sand: e.sand, he: e.helium * 4 });
    }
    T.flight.push(f);
    return ok;
  };
  const events = c.netEvents;
  c.netEvents = () => {
    const out = events();
    for (const e of out) {
      if (e.type !== 1) continue;
      const f = T.flight.shift();
      T.answers++;
      if (!f || f.code !== e.code) T.bad.push('answer for code ' + e.code + ', the model has ' + (f ? f.code : 'none'));
    }
    return out;
  };
  return T;
}
function checkOrders(c, env, T, where) {
  const held = T.flight.reduce((n, f) => n + f.sand, 0), heldHe = T.flight.reduce((n, f) => n + f.he, 0);
  const sand = shownSand(env);
  const he = Number(byClass(env.root, 'mn-he').textContent.replace(/\D+/g, ''));
  assert.equal(sand, Math.max(0, c.g_sand[0] - held), where + ': sand shown = core sand minus the held price');
  assert.equal(he, Math.floor(Math.max(0, c.g_he4[0] - heldHe) / 4), where + ': helium shown = core helium minus the held price');
  assert.equal(env.ui.waiting(), T.flight.length, where + ': the orders waiting are the model\'s');
  const want = T.flight.filter((f) => f.house).map((f) => [f.house.k, f.house.x, f.house.y].join()).sort();
  const got = env.view.pale.map((p) => [p.k, p.x, p.y].join()).sort();
  assert.deepEqual(got, want, where + ': the pale houses are the ordered houses');
  for (const f of T.flight) assert.ok(T.steps - f.at <= 9, where + ': an order waits at most 9 steps');
  assert.deepEqual(T.bad, [], where + ': answers come in the order of the orders');
}
async function randomOrders(lead, seed) {
  const c = await loadCore();
  c.trial({ a: 0, b: 1, map: 0, seed: 1 });
  c.netAlone(0, c.front());
  c.netSetLead(lead);
  const env = setup(c);
  const T = trackOrders(c);
  let s = seed;
  const rnd = (n) => { s = (Math.imul(s, 1103515245) + 12345) & 0x7fffffff; return Math.floor((s / 0x80000000) * n); };
  const KEYS = ['p', 's', 'a', 'm', 'Escape', ' ', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'w', 'ArrowLeft'];
  const doStep = () => { T.steps++; c.netStep(0); env.ui.tick(); env.ui.frame(); };
  // a few of our units, all chosen by a box over the whole map: the clicks on the ground then give orders
  for (const [x, y] of [openTile(c, 6, 6), openTile(c, 9, 6), openTile(c, 6, 9), openTile(c, 10, 10)]) c.putUnit(UK('spark'), x, y);
  const boxAll = () => drag(env, [0, 0], [29, 29]);
  boxAll();
  for (let i = 0; i < 300; i++) {
    const r = rnd(10), where = 'lead ' + lead + ' seed ' + seed + ' action ' + i;
    if (i % 10 === 9) boxAll();     // Escape and the clicks can take the choice away: chosen again
    if (r < 4) {
      const items = findAll(env.panel, (e) => e.classes.has('mn-item'));
      if (items.length) items[rnd(items.length)].dispatch('click');
    } else if (r < 7) {
      press(env, rnd(30), rnd(30), rnd(2) ? 2 : 0);     // the right button orders the chosen; a left click on a unit or building chooses it
    } else if (r < 9) {
      env.win.dispatch('keydown', { key: KEYS[rnd(KEYS.length)] });
    } else {
      drag(env, [rnd(30), rnd(30)], [rnd(30), rnd(30)]);
    }
    checkOrders(c, env, T, where + ' (after the click)');
    if (rnd(2)) {
      doStep();
      checkOrders(c, env, T, where + ' (after a step)');
    }
    if (c.winner() !== null) break;   // a war that is over takes no more orders (the page finishes it)
  }
  for (let i = 0; i < 12; i++) doStep();     // the last orders are answered
  checkOrders(c, env, T, 'lead ' + lead + ' seed ' + seed + ' at the end');
  assert.equal(T.flight.length, 0, 'every order is answered');
  assert.equal(T.answers, T.given, 'answers = orders given');
  assert.ok(T.given > 20, 'the run gave orders: ' + T.given + ', refused ' + T.refused + ', steps ' + T.steps + ', ticks ' + c.ticks() + ', winner ' + c.winner() + ', chosen ' + env.ui.selected.size);
  return { given: T.given, refused: T.refused, steps: T.steps, ticks: c.ticks() };
}
for (const lead of [0, 8]) {
  for (const seed of [11, 22, 33]) {
    test('real core: 300 random clicks and keys at lead ' + lead + ', seed ' + seed + ': held sand, pale houses and answers agree after every click and step', async () => {
      const r = await randomOrders(lead, seed);
      console.log('lead ' + lead + ' seed ' + seed + ': orders ' + r.given + ', refused ' + r.refused + ', steps ' + r.steps + ', ticks ' + r.ticks);
    });
  }
}

// ---- me = 1 on the panel and the hand: the war has the player on slot 1 (the computer on slot 0). The sand shown is slot 1's,
// a click chooses our unit (slot 1), a right click moves it, and the panel does not show slot 0's units as ours.
test('real core, me 1: the sand shown is slot 1\'s, a click chooses our unit, an order moves it', async () => {
  const c = await loadCore();
  assert.equal(c.trial({ a: 0, b: 1, map: 0, front: 7, seed: 7921, watch: false, me: 1 }), 0, 'the war starts');
  c.netAlone(1, c.front());
  const env = setup(c, { me: 1 });
  assert.equal(shownSand(env), c.g_sand[1], 'the sand shown is slot 1\'s');
  const kind = UK('trooper');              // a fighter of the side slot 1 plays (the mandate)
  assert.equal(c.roster.units[kind].side_index, c.g_side[1], 'the trooper is that side\'s');
  let u = -1;
  for (let y = 8; y < 28 && u < 0; y++) for (let x = 8; x < 28 && u < 0; x++) {
    const got = c.putUnit(kind, x, y);
    if (got !== NONE) { u = got; env.ux = x; env.uy = y; }
  }
  assert.ok(u >= c.UPS, 'our unit is in slot 1: ' + u);
  press(env, env.ux, env.uy);                       // a left click on our unit chooses it
  assert.ok(env.ui.selected.has(u), 'the click chose our unit');
  const [tx, ty] = [env.ux + 4, env.uy + 4];   // a tile of ours, a few tiles on
  press(env, tx, ty);                               // a click on the ground orders the chosen unit
  assert.equal(env.ui.waiting(), 1, 'the order waits for its answer');
  step(c, env);
  assert.equal(c.u_mode[u], ORDER.MOVE, 'the order moved our unit');
  assert.equal(env.ui.waiting(), 0, 'its answer came in the step');
  const kindsShown = findAll(env.panel, (e) => e.classes.has('mn-item')).length;
  assert.ok(kindsShown > 0, 'the panel lists our build and make items');
});
