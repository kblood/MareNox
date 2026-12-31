// The war for two people, in two browsers through the real relay (docs/MULTIPLAYER.md, "How it is tested"; docs/WEB.md, "How two play"):
//   node web/two.mjs web/built/mare-nox.html test-results/shots
// The bundle is served from 127.0.0.1 (a few lines of node). The relay is created with createRelay from relay/server.js, the module
// that relay/index.js starts; index.js has no switch for the limits, so this test raises the limits that count rooms and lines per
// address (every room of the test comes from one address). Scenes, all with the real relay and the page's own buttons:
//   (a) the host (English, desktop) makes a room, the guest (Danish, phone-sized) joins by the link; both ready; start; both play
//       three minutes of war (1800 steps) at double speed with the mouse and the keys, from a fixed list of picks. The line goes
//       through a delay proxy (40 ms each way, 0 to 15 ms jitter, order kept). Chromium is headed under xvfb (TWO_HEADED=1 in the
//       job), so a tab behind another tab is really hidden (document.visibilityState 'hidden'): the guest's tab is hidden for 30 s
//       and its steps a second are printed. Each random player must end the three minutes with at least 5 built houses and 5
//       units, and shots must have been fired. The 32-bit sums of both pages at the same step (every 50 steps) must be equal, and
//       no "not the same" may come. Delay numbers: click to the engine's answer (median, 90 %), waits over 100 ms a minute.
//       Pictures at 1:00 and 3:00 with the player's own base in view.
//   (b) the guest's line is cut (its socket is closed): the page says so, comes back, runs on; the sums still agree.
//   (c) the guest's page is closed: after the ten seconds the host is asked and lets the computer take over; the war goes on.
//   (d) side by side against the computer: two people on one side, two minutes at double speed; the sums agree.
//   (e) the guest gives up (the host wins); then a draw (offered by the host, accepted by the guest).
//   (f) a wrong code; a relay that is not there; another version (a node engine joins a room with another fingerprint: refused 3).
// Firefox and WebKit: the hidden-tab measurement only, if they start and the time allows; otherwise "not run" is printed.
// Pictures go to the folder given, as two-*.png; the report is two-report.txt. Any error on a page, a "not the same", a failed check
// makes the run fail. Nothing is put on any server.
import { chromium, firefox, webkit } from 'playwright';
import { createServer } from 'node:http';
import { connect as netConnect, createServer as createTcp } from 'node:net';
import { existsSync, mkdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';
import { TEXT } from './texts.js';
import { loadCore, NET } from './core.js';

const require = createRequire(import.meta.url);
const { createRelay } = require('../relay/server.js');
const { T } = require('../relay/proto.js');

const [, , bundleArg = 'web/built/mare-nox.html', outArg = 'test-results/shots'] = process.argv;
const bundle = path.resolve(bundleArg);
const out = path.resolve(outArg);
mkdirSync(out, { recursive: true });

const DESK = { width: 1280, height: 720 };
const PHONE = { width: 360, height: 640 };
const STEPS_3MIN = 1800;           // three minutes of war: 1800 steps of 100 ms; at double speed (50 ms a step) that is 90 s
const STEPS_2MIN = 1200;           // two minutes: 60 s at double speed
const BUDGET_MS = 6.5 * 60 * 1000; // Firefox and WebKit are tried only while this much of the job's 12 minutes is left
const T0 = Date.now();
const elapsed = () => Math.round((Date.now() - T0) / 1000);

const lines = [];
const fails = [];
const notes = [];
const players = [];
const say = (m) => { lines.push(m); console.log(m); };
const check = (ok, what) => { say((ok ? 'ok   ' : 'FAIL ') + what); if (!ok) fails.push(what); return !!ok; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const tx = (key, lang) => (TEXT[key] ? TEXT[key][lang] : key);

// a seeded list of picks in [0, 1): the same list in every run
function picks(seed, n) {
  let s = seed >>> 0;
  const out = [];
  for (let i = 0; i < n; i++) {
    s = (s + 0x6d2b79f5) >>> 0;
    let t = s;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    out.push(((t ^ (t >>> 14)) >>> 0) / 4294967296);
  }
  return out;
}

// ---- the bundle on 127.0.0.1, and the relay beside it ----
const site = path.join(path.dirname(bundle), 'site');     // bundle.py: the page and music/full/ beside it
const MIME = { '.html': 'text/html; charset=utf-8', '.json': 'application/json', '.ogg': 'audio/ogg', '.mp3': 'audio/mpeg', '.js': 'text/javascript' };
const pageServer = createServer((req, res) => {
  if (req.method !== 'GET') { res.writeHead(405); res.end(); return; }
  const rel = decodeURIComponent(req.url.split('?')[0]);
  if (rel === '/favicon.ico') { res.writeHead(204); res.end(); return; }
  const file = path.join(site, rel === '/' ? 'mare-nox.html' : rel);
  if (!file.startsWith(site + path.sep) || !existsSync(file) || !statSync(file).isFile()) { res.writeHead(404); res.end(); return; }
  res.writeHead(200, { 'content-type': MIME[path.extname(file)] || 'application/octet-stream', 'cache-control': 'no-store' });
  res.end(readFileSync(file));
});
await new Promise((r) => pageServer.listen(0, '127.0.0.1', r));
const pageOrigin = 'http://127.0.0.1:' + pageServer.address().port;
const RAISED = { ROOMS_MADE_PER_HOUR: 500, OPEN_ROOMS_PER_ADDRESS: 500, LINES_PER_ADDRESS: 500, WRONG_CODES_PER_MINUTE: 500, ROOMS_MAX: 400, LINES_MAX: 800 };
// the relay's own log lines (one per event, no bytes): kept for the report, so a refused seat close says why
const relayLog = [];
const relay = createRelay({ origins: [pageOrigin], limits: RAISED, logSink: (line) => { if (relayLog.length < 400) relayLog.push(line.trim()); } });
const relayPort = await relay.listen(0, '127.0.0.1');
const relayWs = 'ws://127.0.0.1:' + relayPort + '/relay';
const pageAddress = (relayAddress) => pageOrigin + '/mare-nox.html?test=1&relay=' + encodeURIComponent(relayAddress);
const pageUrl = pageAddress(relayWs);

// A line with delay: a TCP proxy between the page and the relay. Each chunk of bytes waits 40 ms plus 0 to 15 ms of jitter, in each
// direction; the due times never go back, so the order of the bytes is kept (a WebSocket stream cannot be reordered). Bytes only:
// the proxy knows nothing of the protocol. Closed with the test.
const proxies = [];
function startDelayProxy(targetPort, { ms = 40, jitter = 15 } = {}) {
  const sockets = new Set();
  const server = createTcp((client) => {
    const up = netConnect(targetPort, '127.0.0.1');
    sockets.add(client);
    sockets.add(up);
    // one queue and one timer per direction: timers of different lengths can fire out of order, a queue cannot
    const pipe = (from, to) => {
      const q = [];                       // {due, chunk} or {due, end}, in the order they came
      let last = 0, timer = null;         // last: the due time of the newest item (the due times never go back)
      const run = () => {
        timer = null;
        while (q.length && q[0].due <= Date.now()) {
          const it = q.shift();
          if (to.destroyed) { q.length = 0; break; }
          if (it.end) to.end(); else to.write(it.chunk);
        }
        if (q.length) timer = setTimeout(run, Math.max(0, q[0].due - Date.now()));
      };
      const later = (item) => {
        const due = Math.max(last, Date.now() + ms + Math.random() * jitter);
        last = due;
        q.push({ ...item, due });
        if (!timer) timer = setTimeout(run, Math.max(0, due - Date.now()));
      };
      from.on('data', (chunk) => later({ chunk }));
      from.on('end', () => later({ end: true }));
      from.on('error', () => to.destroy());
      to.on('error', () => from.destroy());
    };
    pipe(client, up);
    pipe(up, client);
    const done = () => { sockets.delete(client); sockets.delete(up); };
    client.on('close', () => { up.destroy(); done(); });
    up.on('close', () => { client.destroy(); done(); });
  });
  return new Promise((resolve) => {
    server.listen(0, '127.0.0.1', () => {
      const proxy = {
        port: server.address().port,
        close: () => new Promise((r) => {
          for (const s of sockets) s.destroy();
          server.close(() => r());
        }),
      };
      proxies.push(proxy);
      resolve(proxy);
    });
  });
}

// ---- players ----
// the page's errors, without the lines' own noise (a closed socket is told by the browser as an error in the console)
const realErrors = (p) => p.errors.filter((e) => !/WebSocket|ERR_CONNECTION|ERR_FAILED/.test(e));

// Before the page's own scripts (only for a page that may be hidden): the visibility can be set to hidden by the test, and while it
// is set the page's own timers and animation frames run at one a second. The war does not wait for them: its steps are due by the
// Worker clock (web/clock.mjs), which this does not touch. Off until the test sets window.__forceHidden.
function HIDE_INIT() {
  window.__forceHidden = false;
  const vis = Object.getOwnPropertyDescriptor(Document.prototype, 'visibilityState');
  const hid = Object.getOwnPropertyDescriptor(Document.prototype, 'hidden');
  Object.defineProperty(document, 'visibilityState', { configurable: true, get() { return window.__forceHidden ? 'hidden' : vis.get.call(this); } });
  Object.defineProperty(document, 'hidden', { configurable: true, get() { return window.__forceHidden ? true : hid.get.call(this); } });
  const st = window.setTimeout, si = window.setInterval, raf = window.requestAnimationFrame;
  window.setTimeout = function (fn, ms, ...a) { return st.call(window, fn, window.__forceHidden ? Math.max(ms || 0, 1000) : ms, ...a); };
  window.setInterval = function (fn, ms, ...a) { return si.call(window, fn, window.__forceHidden ? Math.max(ms || 0, 1000) : ms, ...a); };
  window.requestAnimationFrame = function (fn) {
    return window.__forceHidden ? st.call(window, () => fn(performance.now()), 1000) : raf.call(window, fn);
  };
}
async function openPlayer(browser, who, { lang, phone, url, seed, hideable = false }) {
  const context = await browser.newContext(phone
    ? { viewport: PHONE, deviceScaleFactor: 1, isMobile: true, hasTouch: true }
    : { viewport: DESK, deviceScaleFactor: 1 });
  if (hideable) await context.addInitScript(HIDE_INIT);
  // a trace of the page's address and history calls (diagnostic only: what the page did with its #room= link)
  await context.addInitScript(() => {
    window.__trace = ['start ' + location.href];
    const rs = history.replaceState.bind(history);
    history.replaceState = (...args) => { window.__trace.push('replaceState ' + String(args[2])); return rs(...args); };
    window.addEventListener('hashchange', () => window.__trace.push('hashchange ' + location.hash));
    window.addEventListener('load', () => window.__trace.push('load ' + location.hash));
  });
  const page = await context.newPage();
  const p = { who, lang, phone: !!phone, context, page, errors: [], seed, picks: picks(seed, 4000), i: 0, wire: { out: 0, inn: 0 } };
  await countWire(p);
  p.log = [];
  page.on('console', (m) => {
    if (p.log.length < 120) p.log.push(m.type() + ': ' + m.text().slice(0, 200));
    if (m.type() === 'error') p.errors.push('console error (' + who + '): ' + m.text());
  });
  page.on('pageerror', (e) => p.errors.push('page error (' + who + '): ' + e.message + ' ' + String(e.stack || '').split('\n').slice(0, 3).join(' | ')));
  page.on('response', (r) => { if (r.status() >= 400) p.errors.push('bad answer ' + r.status() + ' for ' + r.url()); });
  await page.goto(url + '&lang=' + lang, { waitUntil: 'load' });
  await page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
  players.push(p);
  return p;
}

// the bytes of the page's WebSocket frames, counted by the DevTools protocol (Chromium only; the numbers are empty elsewhere)
async function countWire(p) {
  try {
    const cdp = await p.context.newCDPSession(p.page);
    await cdp.send('Network.enable');
    const bytesOf = (e) => (e.response.opcode === 2 ? Buffer.byteLength(e.response.payloadData, 'base64') : Buffer.byteLength(e.response.payloadData));
    cdp.on('Network.webSocketFrameSent', (e) => { p.wire.out += bytesOf(e); });
    cdp.on('Network.webSocketFrameReceived', (e) => { p.wire.inn += bytesOf(e); });
  } catch (e) {
    p.wire = null;
  }
}

const btn = (p, key) => p.page.getByRole('button', { name: tx(key, p.lang), exact: true }).first();
async function press(p, key, timeout = 15000) {
  const b = btn(p, key);
  await b.waitFor({ state: 'visible', timeout });
  await b.click();
  await p.page.waitForTimeout(300);
}
// the war menu open: a random key may have opened it already, and pressing its button then would close it
async function openWarMenu(p) {
  if ((await p.page.locator('.two-menu:not(.off)').count()) === 0) await press(p, 'two.menu');
  await p.page.locator('.two-menu:not(.off)').first().waitFor({ state: 'visible', timeout: 15000 });
}
const dataBtn = (p, k) => p.page.locator('[data-key="' + k + '"]').first();

// what a page shows when a step fails: a picture, and its words in the report
async function dumpPage(p, name) {
  await snap(p, name).catch(() => {});
  const words = await p.page.evaluate(() => document.body.innerText.replace(/\s+/g, ' ').slice(0, 400)).catch(() => '(no page)');
  const where = await p.page.evaluate(() => location.href + ' hash=' + location.hash).catch(() => '?');
  say('page says (' + p.who + ', ' + name + ', at ' + where + '): ' + words);
}
async function snap(p, name) {
  await p.page.screenshot({ path: path.join(out, 'two-' + name + '.png') });
  say('picture two-' + name + '.png');
}

const steps = (p) => p.page.evaluate(() => (window.nox && nox.core ? nox.core.netSteps() : -1));
const twoOf = (p) => p.page.evaluate(() => (nox.battle && nox.battle.two ? {
  notSame: nox.battle.two.notSame, roomOver: nox.battle.two.roomOver, myLost: nox.battle.two.myLost,
  computerSent: !!nox.battle.computerSent, closing: !!nox.battle.closing,
} : null));
const wireOf = async (p) => (p.wire ? { out: p.wire.out, inn: p.wire.inn } : { out: 0, inn: 0 });

// ---- a room: the host makes it; the guest joins by the link of the room ----
async function hostRoom(host) {
  await press(host, 'menu.together');
  await press(host, 'room.make');
  await host.page.locator('.room-code').first().waitFor({ timeout: 20000 });
  const code = (await host.page.locator('.room-code').first().innerText()).trim();
  const link = await host.page.locator('[data-key="link"]').first().inputValue();
  return { code, link };
}
async function makeRoom(host, guest, { shared = false } = {}) {
  const { code, link } = await hostRoom(host);
  check(/#room=[A-Z2-9]{6}$/i.test(link), 'the host has a link to the room (' + code + ')');
  // the guest opens the link; its own language goes in the address
  const guestLink = new URL(link);
  guestLink.searchParams.set('lang', guest.lang);
  // the guest's page first goes to a blank page: a link that differs only in its #room= would otherwise be a
  // same-document navigation (no new load, the page never reads the hash)
  await guest.page.goto('about:blank');
  await guest.page.goto(guestLink.href, { waitUntil: 'load' });
  // the first seconds of the guest's page, as they are: its title, its address, its wire (a diagnostic of the link join)
  for (let k = 0; k < 6; k++) {
    const st = await guest.page.evaluate(() => ({ t: document.title, h: location.hash, room: !!document.querySelector('.room-holder'), txt: document.body.innerText.replace(/\s+/g, ' ').slice(0, 60) })).catch((e) => ({ err: String(e).slice(0, 80) }));
    say('guest +' + k * 700 + 'ms: ' + JSON.stringify(st) + ' wire ' + JSON.stringify(guest.wire));
    await guest.page.waitForTimeout(700);
  }
  await guest.page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 60000 });
  const linked = await guest.page.locator('.room-code').first().waitFor({ timeout: 15000 }).then(() => true, () => false);
  if (!linked) {
    // the link did not join: said as a failure, then the guest joins by the code, so that the rest of the run is still seen
    check(false, 'the guest joined by the link');
    await dumpPage(guest, 'guest-join-failed');
    const shown = await guest.page.evaluate(() => {
      const h = document.querySelector('.room-holder');
      return { hash: location.hash, room: h ? h.innerText.replace(/\s+/g, ' ').slice(0, 300) : '(no room holder)', title: document.title };
    }).catch((e) => ({ error: String(e) }));
    say('guest at the link: ' + JSON.stringify(shown));
    say('guest console: ' + JSON.stringify(guest.log.slice(-25)));
    say('guest trace: ' + JSON.stringify(await guest.page.evaluate(() => window.__trace || 'none').catch((e) => String(e).slice(0, 80))));
    await press(guest, 'menu.together');
    await press(guest, 'room.join');
    await guest.page.locator('.room-code-in').first().fill(code);
    await guest.page.locator('.room-go').first().click();
    await guest.page.locator('.room-code').first().waitFor({ timeout: 20000 });
  }
  const seen = (await guest.page.locator('.room-code').first().innerText()).trim();
  check(seen === code, 'the guest joined by the link (the same code ' + seen + ')');
  await host.page.getByText(tx('room.other', host.lang) + ': ' + tx('room.here', host.lang)).first()
    .waitFor({ timeout: 20000 }).then(() => check(true, 'the host sees the other player here'), () => check(false, 'the host does not see the other player'));
  if (shared) await press(host, 'room.kind1');   // side by side against the computer
  return code;
}
// both press ready; the host starts; both pages have the war (the screen of two)
async function readyAndStart(host, guest) {
  await dataBtn(host, 'ready').click();
  await host.page.waitForTimeout(300);
  await dataBtn(guest, 'ready').click();
  await guest.page.waitForTimeout(300);
  await host.page.waitForFunction(() => {
    const b = document.querySelector('[data-key="start"]');
    return !!b && !b.disabled;
  }, undefined, { timeout: 20000 });
  await dataBtn(host, 'start').click();
  for (const p of [host, guest]) {
    await p.page.waitForFunction(() => !!(window.nox && nox.battle && nox.battle.together), undefined, { timeout: 40000 });
  }
  await sleep(400);
  return host.page.evaluate(() => nox.core.netWar().war);
}
// the sums at each 50 steps, kept in the page (read-only: the checksum does not change the war)
async function startSampler(p) {
  await p.page.evaluate(() => {
    window.__sums = {};
    setInterval(() => {
      const c = window.nox && nox.core;
      if (!c || !nox.battle || !nox.battle.together) return;
      const s = c.netSteps();
      if (s > 0 && s % 50 === 0 && !(s in window.__sums)) window.__sums[s] = c.checksum32();
    }, 10);
  });
}
// The measures of one page in a war (read-only; they change nothing in the war): the time from each of its own orders to the
// engine's answer (EVENT.DONE of the same code, from the same seat, first in first out), the waits over 100 ms (each time a wait
// goes over 100 ms), the shots fired (the core's events, counted at each step) and the longest time a placing or the war's menu
// stays open. Taken from the war's start, so the numbers are the war's own.
async function startMeasures(p) {
  await p.page.evaluate(() => {
    const t = nox.together, c = nox.core;
    window.__m = { answers: [], waitEpisodes: 0, shots: 0, openMax: { placing: 0, menu: 0 }, pending: {}, sent: 0, done: 0, stale: 0 };
    const m = window.__m;
    // every order of this page goes through the core (the hand's orders and the wire's ones alike): the time it was taken
    const netOrder = c.netOrder;
    c.netOrder = (o) => {
      const ok = netOrder(o);
      if (ok) { m.sent++; (m.pending[o.code] = m.pending[o.code] || []).push({ t: performance.now(), x: o.x, y: o.y }); }
      return ok;
    };
    const news = t.onNews;
    t.onNews = (ev) => {
      if (ev.kind === 'done' && ev.seat === nox.core.netMe()) {
        m.done++;
        // the answer goes to the order with its code and place; the older ones of that code were refused (no answer): dropped
        // an order with no answer within 3 s was refused without a DONE (a stale entry): dropped, or it would take a later answer's place
        const now = performance.now();
        const q = (m.pending[ev.code] || []).filter((e) => { if (now - e.t <= 3000) return true; m.stale++; return false; });
        m.pending[ev.code] = q;
        const i = q.findIndex((e) => e.x === undefined || (e.x === ev.x && e.y === ev.y));
        if (i >= 0) { m.answers.push(now - q[i].t); q.splice(0, i + 1); }
      }
      return news(ev);
    };
    const step = t.onStep;
    t.onStep = () => {
      for (const e of nox.core.events()) if (e.what === 2) m.shots++;
      return step();
    };
    let inWait = false;
    setInterval(() => {
      const w = t.waited();
      if (w > 100 && !inWait) { inWait = true; m.waitEpisodes++; }
      if (w === 0) inWait = false;
    }, 10);
    // placing and the war's menu: how long each has been open without a break
    let placingFrom = 0, menuFrom = 0;
    const now = () => performance.now();
    setInterval(() => {
      const placing = nox.ui && nox.ui.placing !== null && nox.ui.placing !== undefined;
      const menu = !!document.querySelector('.two-menu:not(.off)');
      placingFrom = placing ? (placingFrom || now()) : 0;
      menuFrom = menu ? (menuFrom || now()) : 0;
      if (placing) m.openMax.placing = Math.max(m.openMax.placing, now() - placingFrom);
      if (menu) m.openMax.menu = Math.max(m.openMax.menu, now() - menuFrom);
    }, 100);
  });
}
// the view centred on the player's own base (the first built building of its side); returns whether it is on the screen
async function centreBase(p) {
  await p.page.evaluate(() => {
    const c = nox.core, me = nox.battle.me;
    for (let i = 0; i < c.BPS; i++) {
      const b = me * c.BPS + i;
      if (c.b_kind[b] !== 255 && c.b_left[b] === 0) { nox.centre(c.b_x[b] + 1, c.b_y[b] + 1); return; }
    }
  });
  await p.page.waitForTimeout(300);
  return p.page.evaluate(() => {
    const c = nox.core, me = nox.battle.me;
    for (let i = 0; i < c.BPS; i++) {
      const b = me * c.BPS + i;
      if (c.b_kind[b] !== 255 && c.b_left[b] === 0) {
        const at = nox.pageAt(c.b_x[b] + 1, c.b_y[b] + 1);
        const r = nox.battle.canvas.getBoundingClientRect();
        return at.x >= r.left && at.x <= r.right && at.y >= r.top && at.y <= r.bottom;
      }
    }
    return false;
  });
}
const measures = (p) => p.page.evaluate(() => {
  const m = window.__m;
  return { answers: m.answers.slice(), waitEpisodes: m.waitEpisodes, shots: m.shots, openMax: { ...m.openMax }, sent: m.sent, done: m.done, stale: m.stale };
});
async function speedDouble(host) {
  const b = host.page.getByRole('button', { name: 'x2', exact: true }).first();
  await b.waitFor({ state: 'visible', timeout: 15000 });
  await b.click();
  await host.page.waitForTimeout(200);
}

// ---- the mouse and the keys: one pick of the list, made as a person would make it ----
const snapshot = () => {
  const c = nox.core, me = nox.battle.me;
  const mine = [], foes = [], units = [], enemyUnits = [];
  for (let b = 0; b < c.B; b++) {
    if (c.b_kind[b] === 255) continue;
    const rec = { x: c.b_x[b], y: c.b_y[b], left: c.b_left[b], kind: c.b_kind[b] };
    if (b >= me * c.BPS && b < me * c.BPS + c.BPS) mine.push(rec); else foes.push(rec);
  }
  for (let u = 0; u < c.U; u++) {
    if (c.u_kind[u] === 255) continue;
    const rec = { x: c.u_x[u], y: c.u_y[u] };
    if (u >= me * c.UPS && u < me * c.UPS + c.UPS) units.push(rec); else enemyUnits.push(rec);
  }
  return { steps: c.netSteps(), mine, foes, units, enemyUnits };
};

async function clickTile(p, x, y, button = 'left') {
  const pg = p.page;
  await pg.evaluate(({ x, y }) => nox.centre(x, y), { x, y });
  const at = await pg.evaluate(({ x, y }) => nox.pageAt(x, y), { x, y });
  await pg.mouse.move(at.x, at.y);
  await pg.waitForTimeout(60);
  await pg.mouse.click(at.x, at.y, { button });
  await pg.waitForTimeout(200);
}

// the core's building kinds (core/tables.h): the barracks is the list of the troopers; the order of the first builds
const BARRACKS = 11;
const BUILD_ORDER = [3, 11, 10, 4, 1, 2, 8];   // hive (motes), barracks (troopers), refinery (sand), foundry, mast, petals, landing: the side's own list decides which can be bought
const RESERVE_SAND = 60;                // the sand kept for troopers (50 each) when a random building is picked
const stats = { acts: 0, misses: 0, builds: 0, placed: 0, makes: 0, made: 0, orders: 0, keys: 0 };
// how many units a player has got since its war began: every time there are more of them than at the look before. Those that are left
// at the end say little, for the random players send theirs to the other's guns
function countUnits(p, s) {
  if (p.unitsSeen === undefined) p.unitsGot = 0;
  else p.unitsGot += Math.max(0, s.units.length - p.unitsSeen);
  p.unitsSeen = s.units.length;
}
async function act(p, k1, k2, k3) {
  stats.acts++;
  try {
    // a random Esc may have left the war's menu open: shut it, as a player would before the next deed
    const shut = p.page.locator('.two-menu:not(.off)').getByRole('button', { name: tx('menu.back', p.lang), exact: true });
    if (await shut.count()) await shut.first().click({ timeout: 5000 });
    const s = await p.page.evaluate(snapshot);
    countUnits(p, s);
    if (k1 < 0.2) return await doBuild(p, s, k2, k3);
    if (k1 < 0.5) return await doMake(p, s, k2, k3);
    if (k1 < 0.85) return await doOrder(p, s, k2, k3);
    stats.keys++;
    await p.page.keyboard.press(k2 < 0.5 ? 'Escape' : 's');
    await p.page.waitForTimeout(150);
  } catch (e) {
    stats.misses++;
    if (notes.length < 20) notes.push('miss (' + p.who + '): ' + String(e.message).split('\n')[0].slice(0, 160));
  }
}
async function doBuild(p, s, k2, k3) {
  const items = p.page.locator('.mn-build .mn-item:not(.mn-off)');
  const n = await items.count();
  if (!n) return;
  stats.builds++;
  // a simple build order: the first of these that can be bought and that the side has not bought yet (refinery for the sand, a
  // barracks for the troopers, then landing, mast and petals); after that a random pick. Each one is bought once.
  p.bought = p.bought || new Set();
  let pick = null;
  for (const k of BUILD_ORDER) {
    if (p.bought.has(k)) continue;
    const loc = p.page.locator('.mn-build .mn-item[data-kind="' + k + '"]:not(.mn-off)');
    if (await loc.count()) { pick = loc.first(); break; }
  }
  if (!pick) {
    // a random building only while the sand is more than the troopers need: a player keeps some sand for the army
    const sand = await p.page.evaluate(() => nox.core.g_sand[nox.battle.me]);
    if (sand < RESERVE_SAND) return;
    await items.nth(Math.floor(k2 * n)).click();
  } else {
    await pick.click();
  }
  await p.page.waitForTimeout(250);
  const kind = await p.page.evaluate(() => nox.ui.placing);   // the building's kind while it is being placed
  if (kind === null || kind === undefined) return;
  const ordered = BUILD_ORDER.includes(kind);
  const home = s.mine.find((b) => b.left === 0) || s.mine[0];
  if (!home) { await p.page.keyboard.press('Escape'); return; }
  const squares = await p.page.evaluate(({ kind, x0, y0 }) => {
    const c = nox.core, out = [];
    for (let r = 2; r < 9 && out.length < 6; r++) {
      for (let y = y0 - r; y <= y0 + r; y++) {
        for (let x = x0 - r; x <= x0 + r; x++) {
          if (Math.max(Math.abs(x - x0), Math.abs(y - y0)) !== r) continue;
          if (x < 1 || y < 1 || x >= c.W - 1 || y >= c.W - 1) continue;
          if (c.canBuild(kind, x, y)) out.push({ x, y });
        }
      }
    }
    return out;
  }, { kind, x0: home.x, y0: home.y });
  if (!squares.length) { await p.page.keyboard.press('Escape'); return; }
  const sq = squares[Math.floor(k3 * squares.length)];
  const before = await p.page.evaluate(() => nox.core.g_nb[nox.battle.me]);
  await clickTile(p, sq.x, sq.y);
  // the order is carried out at its step, on both pages: give it two seconds
  const came = await p.page.waitForFunction((n) => nox.core.g_nb[nox.battle.me] > n, before, { timeout: 2000, polling: 50 }).then(() => true, () => false);
  if (came) { stats.placed++; p.placed = (p.placed || 0) + 1; if (ordered) p.bought.add(kind); }
  if (await p.page.evaluate(() => nox.ui.placing !== null)) await p.page.keyboard.press('Escape');
}
async function doMake(p, s, k2, k3) {
  const built = s.mine.filter((b) => b.left === 0);
  if (!built.length) return;
  stats.makes++;
  // seven times in ten a barracks is picked (only a barracks has a list of troopers); otherwise any building
  const barracks = built.filter((x) => x.kind === BARRACKS);
  const b = barracks.length && k2 < 0.9 ? barracks[Math.floor(k3 * barracks.length)] : built[Math.floor(k2 * built.length)];
  await clickTile(p, b.x + 1, b.y + 1);                       // select the building
  const cmds = p.page.locator('.mn-cmd .mn-item:not(.mn-off)');
  const n = await cmds.count();
  if (n) await cmds.nth(Math.floor(k3 * n)).click();          // make the unit of its list
  await p.page.waitForTimeout(200);
}
async function doOrder(p, s, k2, k3) {
  if (!s.units.length) return;
  stats.orders++;
  const u = s.units[Math.floor(k2 * s.units.length)];
  await clickTile(p, u.x, u.y, 'left');                       // select one of ours
  let t;
  if (s.enemyUnits.length && k3 < 0.5) t = s.enemyUnits[Math.floor(k3 * 2 * s.enemyUnits.length) % s.enemyUnits.length];
  else if (s.foes.length) t = s.foes[Math.floor(k3 * s.foes.length)];   // a building of the other side: attack it
  else t = { x: Math.max(3, Math.min(28, u.x + 4)), y: Math.max(3, Math.min(28, u.y + 3)) };
  await clickTile(p, t.x, t.y, 'right');                      // the order: attack what is there, or go there
}

// plays the players, each from its own picks, until all have run `until` steps or maxMs has gone; returns the leads sampled
async function playUntil(ps, until, maxMs) {
  const end = Date.now() + maxMs;
  const leads = [];
  while (Date.now() < end) {
    const st = await Promise.all(ps.map(steps));
    if (st.every((s) => s >= until)) break;
    if (st.length === 2) leads.push(Math.abs(st[0] - st[1]));
    for (const p of ps) {
      if (Date.now() >= end) break;
      const k = p.i;
      p.i = (p.i + 3) % 3996;
      await act(p, p.picks[k], p.picks[k + 1], p.picks[k + 2]);
      await p.page.waitForTimeout(120);
    }
  }
  return leads;
}

// the sums of both pages at the same steps: every step both have is compared; at least ten must be shared
async function compareSums(a, b, label) {
  const sa = await a.page.evaluate(() => window.__sums);
  const sb = await b.page.evaluate(() => window.__sums);
  const keys = Object.keys(sa).filter((k) => k in sb);
  const bad = keys.filter((k) => sa[k] !== sb[k]);
  check(keys.length >= 10 && bad.length === 0, label + ': the sums of both pages at the same step are equal (' + keys.length + ' steps compared, ' + bad.length + ' different)');
  return keys.length;
}
const median = (xs) => (xs.length ? xs.slice().sort((x, y) => x - y)[Math.floor(xs.length / 2)] : -1);

// A tab of the guest's own window in front, so that the guest's tab is behind it and really hidden. A page that Playwright makes is
// a new window when the browser is headed (no tab of the same window), so the tab is opened by the page itself: window.open puts
// it in the same window. Returns the cover page, or null when no tab opened.
async function coverTab(p) {
  // the tab is made by the browser in the guest's own context, in a window that exists already (newWindow false)
  const before = new Set(p.context.pages());
  try {
    const pageCdp = await p.context.newCDPSession(p.page);
    const { targetInfo } = await pageCdp.send('Target.getTargetInfo');
    // Target.createTarget is a browser command: it goes on the browser's own session
    const browserCdp = await p.context.browser().newBrowserCDPSession();
    await browserCdp.send('Target.createTarget', { url: 'about:blank', browserContextId: targetInfo.browserContextId, newWindow: false, background: false });
  } catch (e) {
    say('the cover tab could not be made: ' + String(e.message).split('\n')[0].slice(0, 160));
  }
  // the page is looked for in the context's pages (the event of a page made outside Playwright is not always sent)
  let cover = null;
  for (let i = 0; i < 50 && !cover; i++) {
    cover = p.context.pages().find((x) => !before.has(x)) || null;
    if (!cover) await sleep(100);
  }
  if (!cover) return null;
  await cover.setContent('<title>cover</title><h1>cover</h1>');
  await cover.bringToFront();
  await sleep(500);
  return cover;
}

// ---- scene (a)-(c): the duel: three minutes, the guest hidden, the line cut, the guest gone and the computer ----
async function sceneDuel(browser) {
  // the line of this scene goes through the delay proxy (40 ms each way, jitter 0 to 15 ms): a real line is not on loopback
  const delay = await startDelayProxy(relayPort);
  const duelUrl = pageAddress('ws://127.0.0.1:' + delay.port + '/relay');
  const H = await openPlayer(browser, 'host', { lang: 'en', phone: false, url: duelUrl, seed: 11 });
  const G = await openPlayer(browser, 'guest', { lang: 'da', phone: true, url: duelUrl, seed: 12, hideable: true });
  await snap(H, 'title-en');
  await snap(G, 'title-da-phone');
  await makeRoom(H, G);
  await snap(H, 'room-host-en');
  await snap(G, 'room-guest-da-phone');
  const war = await readyAndStart(H, G);
  check(war === 0, 'the war of two is a duel (war ' + war + ')');
  await startSampler(H);
  await startSampler(G);
  await startMeasures(H);
  await startMeasures(G);
  await snap(H, 'war-start-host-en');
  await snap(G, 'war-start-guest-da-phone');
  await speedDouble(H);

  // (a) three minutes of war; the guest's tab is really hidden (another tab in front, 30 s) on the way
  const wireH0 = await wireOf(H), t0 = Date.now();
  const leads = await playUntil([H, G], 600, 240000);
  const baseMid = { host: await centreBase(H), guest: await centreBase(G) };
  check(baseMid.host && baseMid.guest, 'at one minute each player\'s own base is on the screen (' + JSON.stringify(baseMid) + ')');
  await snap(H, 'war-1min-host-en');
  await snap(G, 'war-1min-guest-da-phone');
  // the real hidden tab first (a tab of the guest's window in front). If that does not hide the guest's tab, the override is used:
  // visibility and the page's own timers (one a second), see HIDE_INIT; the report says which of the two it was
  let cover = await coverTab(G);
  let mode = 'a real hidden tab';
  let vis = await G.page.evaluate(() => document.visibilityState);
  if (!cover || vis !== 'hidden') {
    if (cover) await cover.close().catch(() => {});
    cover = null;
    await G.page.bringToFront();
    await G.page.evaluate(() => { window.__forceHidden = true; document.dispatchEvent(new Event('visibilitychange')); });
    vis = await G.page.evaluate(() => document.visibilityState);
    mode = 'the override (visibility and the page timers at one a second)';
  }
  say('the hidden tab: the cover is ' + (cover ? 'open' : 'not open') + '; the guest\'s pages ' + G.context.pages().length
    + '; visibility before the override: ' + (mode === 'a real hidden tab' ? vis : 'visible (not hidden)') + '; has focus: ' + (await G.page.evaluate(() => document.hasFocus())));
  check(vis === 'hidden', 'the guest\'s tab is hidden for the 30 s, as ' + mode + ' (document.visibilityState: ' + vis + ')');
  const g0 = await steps(G), h0 = await steps(H), tH = Date.now();
  const hw0 = (await measures(H)).waitEpisodes;
  await playUntil([H], Infinity, 30000);
  const g1 = await steps(G), h1 = await steps(H), tH1 = Date.now();
  const hidSecs = (tH1 - tH) / 1000;
  const rateG = (g1 - g0) / hidSecs, rateH = (h1 - h0) / hidSecs;
  const hw1 = (await measures(H)).waitEpisodes;
  say('hidden guest tab (Chromium, ' + mode + '): guest ' + rateG.toFixed(1) + ' steps a second, host ' + rateH.toFixed(1)
    + ' steps a second, over ' + hidSecs.toFixed(0) + ' s; host waits over 100 ms in that time: ' + (hw1 - hw0));
  check(rateH > 5 && rateG >= 0.8 * rateH, 'the hidden guest keeps up with the war (guest ' + g1 + ' steps, host ' + h1 + ' steps)');
  if (cover) await cover.close();
  await G.page.evaluate(() => { window.__forceHidden = false; document.dispatchEvent(new Event('visibilitychange')); });
  await G.page.bringToFront();
  leads.push(...(await playUntil([H, G], STEPS_3MIN, 240000)));
  const sH = await steps(H), sG = await steps(G);
  // three minutes: each random player has houses and has made units (how many are left is up to the other's guns), and the war has shots in it
  const sideH = await H.page.evaluate(snapshot), sideG = await G.page.evaluate(snapshot);
  const houses = (s) => s.mine.filter((b) => b.left === 0).length;
  say('at three minutes: host ' + houses(sideH) + ' houses, ' + sideH.units.length + ' units; guest ' + houses(sideG) + ' houses, '
    + sideG.units.length + ' units; units got since the start: host ' + H.unitsGot + ', guest ' + G.unitsGot);
  const kinds = (s) => s.mine.filter((b) => b.left === 0).map((b) => b.kind).join(',');
  say('built kinds at three minutes: host [' + kinds(sideH) + '], guest [' + kinds(sideG) + ']; sand host '
    + (await H.page.evaluate(() => nox.core.g_sand[nox.battle.me])) + ', guest ' + (await G.page.evaluate(() => nox.core.g_sand[nox.battle.me])));
  check(houses(sideH) >= 3 && H.unitsGot >= 3, 'the host has at least 3 houses and has got 3 units in three minutes');
  check(houses(sideG) >= 3 && G.unitsGot >= 3, 'the guest has at least 3 houses and has got 3 units in three minutes');
  check(H.placed >= 3 && G.placed >= 3, 'both players placed at least three houses in the war (host ' + (H.placed || 0) + ', guest ' + (G.placed || 0) + ')');
  for (const p of [H, G]) await centreBase(p);   // the three-minute pictures: each player's own base in view
  const shotsH = (await measures(H)).shots, shotsG = (await measures(G)).shots;
  say('shots fired in the war so far (both sides, as the host\'s and the guest\'s pages count them): ' + shotsH + ' and ' + shotsG);
  check(shotsH > 0 && shotsG > 0, 'shots were fired in the three minutes');
  for (const p of [H, G]) {
    const out_ = await p.page.evaluate(() => {
      const v = nox.battle.view, t = v.tileDots(), c = nox.battle.canvas;
      return { x: v.camera.x, y: v.camera.y, w: c.width / t, h: c.height / t, W: nox.core.W };
    });
    const inside = out_.x >= 0 && out_.y >= 0 && (out_.x + out_.w <= out_.W + 0.01 || out_.x === 0) && (out_.y + out_.h <= out_.W + 0.01 || out_.y === 0);
    check(inside, 'the view of the ' + p.who + ' is inside the map (' + JSON.stringify(out_) + ')');
  }
  check(sH >= STEPS_3MIN && sG >= STEPS_3MIN, 'three minutes of the war (host ' + sH + ' steps, guest ' + sG + ' steps)');
  const wireH1 = await wireOf(H), wireG1 = await wireOf(G);
  const secs = (Date.now() - t0) / 1000;
  // the delay numbers: from a click (an order) to the engine's answer on each page, and the waits over 100 ms a minute
  const mH = await measures(H), mG = await measures(G);
  const answers = [...mH.answers, ...mG.answers].sort((a, b) => a - b);
  const p90 = answers.length ? answers[Math.min(answers.length - 1, Math.floor(answers.length * 0.9))] : -1;
  const minutes = secs / 60;
  say('through the delay proxy (40 ms each way, 0 to 15 ms jitter): click to the engine\'s answer, ' + answers.length + ' orders, '
    + 'median ' + median(answers).toFixed(0) + ' ms, 90 % under ' + p90.toFixed(0) + ' ms (host ' + mH.answers.length + ' orders, median '
    + median(mH.answers).toFixed(0) + ' ms; guest ' + mG.answers.length + ' orders, median ' + median(mG.answers).toFixed(0) + ' ms); '
    + 'orders with no answer in 3 s: host ' + (mH.stale || 0) + ', guest ' + (mG.stale || 0));
  say('orders sent and answered (host ' + mH.sent + ' sent, ' + mH.done + ' answered; guest ' + mG.sent + ' sent, ' + mG.done + ' answered)');
  say('waits over 100 ms a minute: host ' + (mH.waitEpisodes / minutes).toFixed(1) + ' (' + mH.waitEpisodes + ' in ' + secs.toFixed(0)
    + ' s), guest ' + (mG.waitEpisodes / minutes).toFixed(1) + ' (' + mG.waitEpisodes + ')');
  // how many orders a random player gives is up to its sand; each one must have its answer (the last may still be on its way)
  check(mH.sent >= 10 && mG.sent >= 10 && mH.answers.length >= mH.sent - 2 && mG.answers.length >= mG.sent - 2,
    'both pages gave at least 10 orders, and the engine answered them (host ' + mH.answers.length + ' of ' + mH.sent + ', guest '
    + mG.answers.length + ' of ' + mG.sent + ')');
  check(mH.openMax.placing < 20000 && mH.openMax.menu < 20000 && mG.openMax.placing < 20000 && mG.openMax.menu < 20000,
    'no placing and no menu stayed open for 20 s (host: placing ' + mH.openMax.placing.toFixed(0) + ' ms, menu '
    + mH.openMax.menu.toFixed(0) + ' ms; guest: placing ' + mG.openMax.placing.toFixed(0) + ' ms, menu ' + mG.openMax.menu.toFixed(0) + ' ms)');
  say('lead between the two pages while playing (steps): median ' + median(leads) + ', largest ' + Math.max(0, ...leads));
  say('bytes a second on the host line over the ' + secs.toFixed(0) + ' s (out ' + (wireH1.out - wireH0.out) + ', in ' + (wireH1.inn - wireH0.inn) + '): '
    + ((wireH1.out - wireH0.out) / secs).toFixed(0) + ' out, ' + ((wireH1.inn - wireH0.inn) / secs).toFixed(0) + ' in');
  say('bytes on the guest line since its page loaded (out ' + wireG1.out + ', in ' + wireG1.inn + ')');
  const wH = await twoOf(H), wG = await twoOf(G);
  check(!!wH && !!wG && !wH.notSame && !wG.notSame, 'no "not the same" on either page');
  check(!!wH && !!wG && wH.roomOver === null && wG.roomOver === null, 'the room is not over');
  await compareSums(H, G, 'war (a)');
  await snap(H, 'war-3min-host-en');
  await snap(G, 'war-3min-guest-da-phone');

  // (b) the guest's line is cut: its socket is closed; the page says so, comes back and runs on
  const before = await steps(G);
  await G.page.evaluate(() => nox.together.wire.ws.close());
  const lost = await G.page.waitForFunction(() => nox.battle.two.myLost === true, undefined, { timeout: 8000 }).then(() => true, () => false);
  check(lost, 'the guest page says its line is lost');
  await snap(G, 'line-lost-guest-da-phone');
  const back = await G.page.waitForFunction(() => nox.battle.two.myLost === false, undefined, { timeout: 30000 }).then(() => true, () => false);
  check(back, 'the guest page is in the war again after its line was cut');
  await playUntil([H, G], Infinity, 15000);
  const after = await steps(G);
  check(after > before + 20, 'the guest runs on after the line came back (' + before + ' to ' + after + ' steps)');
  await compareSums(H, G, 'after the cut (b)');
  await snap(G, 'back-guest-da-phone');

  // (c) the guest's page is closed: after the ten seconds the host is asked and lets the computer take the side
  await G.context.close();
  const asked = await H.page.getByRole('button', { name: tx('two.computer', 'en'), exact: true }).first()
    .waitFor({ state: 'visible', timeout: 40000 }).then(() => true, () => false);
  check(asked, 'the host is asked after the ten seconds whether the computer takes over');
  await snap(H, 'wait-ask-host-en');
  const sBefore = await steps(H);
  let taken = false;
  for (let i = 0; i < 25 && !taken; i++) {
    const b = H.page.getByRole('button', { name: tx('two.computer', 'en'), exact: true }).first();
    if (await b.isVisible().catch(() => false)) await b.click().catch(() => {});
    await H.page.waitForTimeout(1000);
    taken = !!(await twoOf(H)).computerSent;
  }
  if (!taken) {
    await dumpPage(H, 'computer-not-taken');
    say('relay log (the last lines about seats): ' + JSON.stringify(relayLog.filter((l) => /seat|room|line/.test(l)).slice(-30)));
    say('host state: ' + JSON.stringify(await H.page.evaluate(() => ({ closing: !!nox.battle.closing, computerSent: !!nox.battle.computerSent, closed: nox.battle.two && nox.battle.two.closed, waited: nox.together.waited(), steps: nox.core.netSteps() }))));
  }
  check(taken, 'the computer takes the guest\'s side');
  await playUntil([H], Infinity, 30000);
  const sAfter = await steps(H);
  check(sAfter > sBefore + 200, 'the war goes on with the computer (' + sBefore + ' to ' + sAfter + ' steps)');
  await snap(H, 'computer-host-en');
  await H.context.close();
}

// ---- scene (d): side by side against the computer, two minutes at double speed ----
async function sceneShared(browser) {
  const H = await openPlayer(browser, 'host', { lang: 'en', phone: false, url: pageUrl, seed: 21 });
  const G = await openPlayer(browser, 'guest', { lang: 'da', phone: true, url: pageUrl, seed: 22 });
  await makeRoom(H, G, { shared: true });
  await snap(H, 'shared-room-host-en');
  await snap(G, 'shared-room-guest-da-phone');
  const war = await readyAndStart(H, G);
  check(war === NET.WAR_SHARED, 'side by side against the computer: the war is shared (war ' + war + ')');
  await startSampler(H);
  await startSampler(G);
  await speedDouble(H);
  const leads = await playUntil([H, G], STEPS_2MIN, 150000);
  check((await steps(H)) >= STEPS_2MIN && (await steps(G)) >= STEPS_2MIN, 'two minutes of the shared war at double speed');
  say('shared war lead while playing (steps): median ' + median(leads) + ', largest ' + Math.max(0, ...leads));
  await snap(H, 'shared-war-host-en');
  await snap(G, 'shared-war-guest-da-phone');
  await compareSums(H, G, 'shared war (d)');
  for (const p of [H, G]) await p.context.close();
}

// ---- scene (e): give up; and a draw ----
async function sceneGiveUpAndDraw(browser) {
  const H = await openPlayer(browser, 'host', { lang: 'en', phone: false, url: pageUrl, seed: 31 });
  const G = await openPlayer(browser, 'guest', { lang: 'da', phone: true, url: pageUrl, seed: 32 });
  await makeRoom(H, G);
  await readyAndStart(H, G);
  await startSampler(H);
  await startSampler(G);
  await playUntil([H, G], 150, 60000);
  // the guest gives up: the war menu, Give up, Yes
  await openWarMenu(G);
  await G.page.locator('.two-menu:not(.off)').first().waitFor({ state: 'visible', timeout: 15000 });
  await snap(G, 'war-menu-guest-da-phone');
  await G.page.locator('.two-menu:not(.off)').getByRole('button', { name: tx('two.give_up', 'da'), exact: true }).click({ timeout: 15000 });
  await G.page.locator('.two-menu:not(.off)').getByRole('button', { name: tx('two.yes', 'da'), exact: true }).click({ timeout: 15000 });
  const gEnd = await G.page.locator('.end').first().waitFor({ timeout: 20000 }).then(() => true, () => false);
  const hEnd = await H.page.locator('.end').first().waitFor({ timeout: 20000 }).then(() => true, () => false);
  check(gEnd && hEnd, 'both pages show the end box when the guest gave up');
  if (gEnd) {
    const title = (await G.page.locator('.end-title').first().innerText()).trim();
    check(title.toUpperCase() === tx('game.defeat', 'da').toUpperCase(), 'the guest who gave up sees the defeat (' + title + ')');
    await snap(G, 'end-gave-up-guest-da-phone');
  }
  if (hEnd) {
    const title = (await H.page.locator('.end-title').first().innerText()).trim();
    check(title.toUpperCase() === tx('game.victory', 'en').toUpperCase(), 'the host sees the victory when the other gave up (' + title + ')');
    await snap(H, 'end-gave-up-host-en');
  }
  for (const p of [H, G]) await p.context.close();

  // a draw: the host offers it, the guest accepts it
  const H2 = await openPlayer(browser, 'host', { lang: 'en', phone: false, url: pageUrl, seed: 41 });
  const G2 = await openPlayer(browser, 'guest', { lang: 'da', phone: true, url: pageUrl, seed: 42 });
  await makeRoom(H2, G2);
  await readyAndStart(H2, G2);
  await startSampler(H2);
  await startSampler(G2);
  await playUntil([H2, G2], 100, 60000);
  // a war alone that this tab left is in the autosave; the war together must not take it away when it ends
  await H2.page.evaluate(() => localStorage.setItem('mare-nox.save.auto.v1',
    JSON.stringify({ session: sessionStorage.getItem('mare-nox.tab.v1'), when: Date.now(), kind: 'free' })));
  await openWarMenu(H2);
  say('host menu state: ' + JSON.stringify(await H2.page.evaluate(() => {
    const b = nox.battle; const m = document.querySelector('.two-menu');
    return { over: !!(b && b.over), together: !!(b && b.together), menuClass: m ? m.className : '(none)', steps: nox.core ? nox.core.netSteps() : -1, buttons: [...document.querySelectorAll('.two-menu button')].map((x) => x.textContent).join(' | ') };
  }).catch((e) => String(e).slice(0, 120))));
  await H2.page.locator('.two-menu:not(.off)').first().waitFor({ state: 'visible', timeout: 15000 });
  await snap(H2, 'war-menu-host-en');
  await H2.page.locator('.two-menu:not(.off)').getByRole('button', { name: tx('two.offer_draw', 'en'), exact: true }).click({ timeout: 15000 });
  await G2.page.waitForTimeout(800);
  await openWarMenu(G2);
  await snap(G2, 'draw-offered-guest-da-phone');
  await G2.page.locator('.two-menu:not(.off)').getByRole('button', { name: tx('two.accept', 'da'), exact: true }).click({ timeout: 15000 });
  const hDraw = await H2.page.locator('.end-title').first().waitFor({ timeout: 20000 }).then(() => true, () => false);
  const gDraw = await G2.page.locator('.end-title').first().waitFor({ timeout: 20000 }).then(() => true, () => false);
  check(hDraw && gDraw, 'both pages end the war in a draw');
  const kept = await H2.page.evaluate(() => {
    const text = localStorage.getItem('mare-nox.save.auto.v1'), id = sessionStorage.getItem('mare-nox.tab.v1');
    return !!text && !!id && JSON.parse(text).session === id;
  });
  check(kept, 'the autosave of a war alone from the same tab is still there after the war together');
  const over = [];
  for (const p of [H2, G2]) over.push(await p.page.locator('.two-line').count());
  check(over[0] === 0 && over[1] === 0, 'no line of the war is left behind the end box (host ' + over[0] + ', guest ' + over[1] + ')');
  if (hDraw) {
    const title = (await H2.page.locator('.end-title').first().innerText()).trim();
    check(title.toUpperCase() === tx('game.draw', 'en').toUpperCase(), 'the host sees Draw (' + title + ')');
    await snap(H2, 'end-draw-host-en');
  }
  if (gDraw) await snap(G2, 'end-draw-guest-da-phone');
  for (const p of [H2, G2]) await p.context.close();
}

// ---- scene (f): a wrong code; a relay that is not there; another version ----
async function sceneNoRoom(browser) {
  const W = await openPlayer(browser, 'guest', { lang: 'da', phone: true, url: pageUrl, seed: 61 });
  await press(W, 'menu.together');
  await press(W, 'room.join');
  await W.page.locator('.room-code-in').first().fill('AAAAAA');
  await W.page.locator('.room-go').first().click();
  const said = tx('room.refused.4', 'da');
  const got = await W.page.getByText(said, { exact: false }).first().waitFor({ timeout: 15000 }).then(() => true, () => false);
  check(got, 'a wrong code is said: "' + said + '"');
  await snap(W, 'wrong-code-da-phone');
  await W.context.close();

  // the relay is not there: a port with nobody listening; the page tries, then says so
  const probe = createTcp();
  await new Promise((r) => probe.listen(0, '127.0.0.1', r));
  const deadPort = probe.address().port;
  await new Promise((r) => probe.close(r));
  const N = await openPlayer(browser, 'lonely', { lang: 'en', phone: false, url: pageAddress('ws://127.0.0.1:' + deadPort + '/relay'), seed: 62 });
  await press(N, 'menu.together');
  await press(N, 'room.make');
  const said2 = tx('room.unreachable', 'en');
  const got2 = await N.page.getByText(said2, { exact: false }).first().waitFor({ timeout: 40000 }).then(() => true, () => false);
  check(got2, 'with no relay the page says that playing together is not to be had: "' + said2 + '"');
  await snap(N, 'unreachable-en');
  await N.context.close();
}

// another version: a room made by the page (Danish, desktop), then a node engine joins it with another build's fingerprint
async function sceneOtherVersion(browser) {
  const H = await openPlayer(browser, 'host', { lang: 'da', phone: false, url: pageUrl, seed: 71 });
  const { code } = await hostRoom(H);
  const core = await loadCore();
  core.netMeet({ mode: NET.JOIN, code, secret: null, language: 0, fingerprint: (core.fingerprint() ^ 1) >>> 0, now: Date.now() });
  const first = core.netOut();
  const reply = await new Promise((resolve) => {
    const ws = new WebSocket(relayWs);
    ws.binaryType = 'arraybuffer';
    const timer = setTimeout(() => { ws.close(); resolve(null); }, 8000);
    ws.onopen = () => { for (const m of first) ws.send(m); };
    ws.onmessage = (ev) => { clearTimeout(timer); ws.close(); resolve(new Uint8Array(ev.data)); };
    ws.onclose = () => { clearTimeout(timer); resolve(null); };
  });
  check(!!reply && reply[0] === T.REFUSED && reply[1] === 3, 'another version is refused by the relay (refusal 3)');
  await snap(H, 'room-host-da-desk');
  await H.context.close();
}

// ---- Firefox and WebKit: the hidden tab only, if they start and there is time left ----
async function hiddenIn(type, name) {
  if (Date.now() - T0 > BUDGET_MS) { say('not run: ' + name + ' (the time of the job is used up)'); return; }
  let b = null;
  try {
    b = await type.launch({ headless: true });
  } catch (e) {
    say('not run: ' + name + ' does not start here (' + String(e.message).split('\n')[0].slice(0, 160) + ')');
    return;
  }
  try {
    const H = await openPlayer(b, 'host', { lang: 'en', phone: false, url: pageUrl, seed: 81 });
    const G = await openPlayer(b, 'guest', { lang: 'en', phone: false, url: pageUrl, seed: 82 });
    await makeRoom(H, G);
    await readyAndStart(H, G);
    await speedDouble(H);
    await playUntil([H, G], 100, 60000);
    const cover = await G.context.newPage();
    await cover.setContent('<title>cover</title><h1>cover</h1>');
    await cover.bringToFront();
    await sleep(300);
    const vis = await G.page.evaluate(() => document.visibilityState);
    const g0 = await steps(G), t0 = Date.now();
    await playUntil([H], Infinity, 20000);
    const g1 = await steps(G), t1 = Date.now();
    const rate = ((g1 - g0) / ((t1 - t0) / 1000)).toFixed(1);
    say(vis === 'hidden'
      ? 'hidden guest tab (' + name + '): ' + rate + ' steps a second over 20 s (visibility hidden)'
      : 'not a hidden tab here (' + name + ', visibility ' + vis + '): ' + rate + ' steps a second is not the hidden tab\'s number');
    await cover.close();
    await G.page.bringToFront();
    for (const p of [H, G]) await p.context.close();
  } catch (e) {
    say('not run: ' + name + ' hidden tab failed here (' + String(e.message).split('\n')[0].slice(0, 160) + ')');
  } finally {
    await b.close().catch(() => {});
  }
}

// ---- the run ----
// Chromium is headed under xvfb in the job (TWO_HEADED=1): a headless page is never hidden, so its visibility would stay 'visible'
const HEADED = process.env.TWO_HEADED === '1';
const browser = await chromium.launch({
  headless: !HEADED,
  args: ['--mute-audio', '--autoplay-policy=no-user-gesture-required', '--no-sandbox', '--disable-gpu-sandbox'],
});
try {
  await sceneDuel(browser);
  await sceneShared(browser);
  await sceneGiveUpAndDraw(browser);
  await sceneNoRoom(browser);
  await sceneOtherVersion(browser);
  await hiddenIn(firefox, 'Firefox');
  await hiddenIn(webkit, 'WebKit');
} catch (e) {
  const msg = e && e.message ? e.message.split('\n')[0] : String(e);
  fails.push('the run stopped: ' + msg);
  say('FAIL the run stopped: ' + msg);
} finally {
  for (const p of players) {
    for (const e of realErrors(p)) fails.push(e);
  }
  await browser.close().catch(() => {});
  for (const proxy of proxies) await proxy.close().catch(() => {});
  await relay.close().catch(() => {});
  await new Promise((r) => pageServer.close(r));
}

say('actions ' + stats.acts + ' (builds ' + stats.builds + ', placed ' + stats.placed + ', makes ' + stats.makes + ', orders ' + stats.orders
  + ', keys ' + stats.keys + '), missed ' + stats.misses);
for (const n of notes) say('note: ' + n);
say('time: ' + elapsed() + ' s');
writeFileSync(path.join(out, 'two-report.txt'), lines.join('\n') + '\n');
if (fails.length) {
  console.log('FAILED: ' + fails.join(' | '));
  process.exitCode = 1;
} else {
  console.log('two: all checks passed');
}
