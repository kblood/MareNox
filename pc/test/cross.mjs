// Every machine against every machine (docs/MULTIPLAYER.md, "How it is tested"): the PC program (pc/built/head) and the page's engine in
// node (web/core.js, web/together.mjs, as web/live-relay.mjs plays it) play one war through one local relay (relay/server.js on 127.0.0.1).
// Four scenarios: the PC makes the room and the page joins, and the other way round; each as a duel (Quorum against Mandate) and as the
// shared side (both seats on Quorum against the computer). 1000 steps at double speed each (fewer when a side is beaten before); the four are played at the same time,
// each in its own room.
//   node pc/test/cross.mjs [head program] [scenario ...]     scenario: pc-duel, web-duel, pc-shared, web-shared (default: all four)
// Needs pc/built/head (python pc/build.py head) and web/built/core.wasm and data.js (python web/build.py). Exit 0 only when every check
// holds. Checks per scenario: both ends finish; the sums of the two ends are equal at every tenth step (and enough of them are compared);
// each side has built houses, made units and given orders, and the war had shots on both ends; no refusal, no "not the same" news.
// Nothing goes to the web server: the relay is local. The programs and the relay are closed at the end.
import { createRequire } from 'node:module';
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCore, NET, NONE, EV } from '../../web/core.js';
import { Together } from '../../web/together.mjs';

const require = createRequire(import.meta.url);
const { createRelay } = require('../../relay/server.js');

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '..', '..');
const exe = process.argv[2] && !/^(pc|web)-/.test(process.argv[2]) ? process.argv[2]
  : path.join(ROOT, 'pc', 'built', 'head' + (process.platform === 'win32' ? '.exe' : ''));
const asked = process.argv.slice(2).filter((a) => /^(pc|web)-/.test(a));
const ALL = ['pc-duel', 'web-duel', 'pc-shared', 'web-shared'];
const scenarios = asked.length ? asked : ALL;
const STEPS = 1000;                        // 50 s at double speed: the page's units have marched to the other end and met the enemy
const MARCH = 450;                         // from this step on all of the page's units attack the other side's main building
const MAP = 5;                             // the map of a war begun by the head (pc/meet.c MEET_MAP): the scripts know its places

const N = NET.NEWS;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const kids = [];
process.on('exit', () => { for (const k of kids) if (k.exitCode === null && k.signalCode === null) k.kill(); });

let failures = 0;
function check(name, ok, detail = '') {
  if (!ok) failures++;
  console.log((ok ? 'ok   ' : 'FAIL ') + name + (detail ? ': ' + detail : ''));
}

// ---- the PC program: its lines are kept; the test waits for words in them ----
function headRun(args, label) {
  const child = spawn(exe, args, { stdio: ['ignore', 'pipe', 'pipe'] });
  kids.push(child);
  const run = { label, child, out: '', lines: [], exit: null };
  const take = (d) => {
    run.out += d;
    const parts = run.out.split(/\r?\n/);
    run.out = parts.pop();
    run.lines.push(...parts);
  };
  child.stdout.on('data', (d) => take(String(d)));
  child.stderr.on('data', (d) => take(String(d)));
  run.done = new Promise((resolve) => child.on('exit', (code) => {
    if (run.out) run.lines.push(run.out);
    run.out = '';
    run.exit = code;
    resolve(code);
  }));
  return run;
}
function waitFor(run, pattern, ms = 90000) {
  return new Promise((resolve) => {
    const t0 = Date.now();
    const tick = () => {
      const hit = run.lines.map((l) => l.match(pattern)).find((m) => m);
      if (hit) return resolve(hit);
      if (run.exit !== null || Date.now() - t0 > ms) return resolve(null);
      setTimeout(tick, 50);
    };
    tick();
  });
}
function timeout(ms, what) {
  return new Promise((_, reject) => setTimeout(() => reject(new Error(what + ' took longer than ' + ms + ' ms')), ms));
}
function pcSums(run) {
  const m = new Map();
  for (const l of run.lines) {
    const t = l.match(/^T (\d+) ([0-9a-f]{8})$/);
    if (t) m.set(Number(t[1]), t[2]);
  }
  return m;
}
function pcShow(run) {
  const show = run.lines.map((l) => l.match(/^SHOW houses (\d+) units (\d+) sand (\d+)$/)).find((m) => m);
  const ord = run.lines.map((l) => l.match(/^ORDERS (\d+) shots (\d+) deaths (\d+)$/)).find((m) => m);
  if (!show || !ord) return null;
  return { houses: Number(show[1]), units: Number(show[2]), orders: Number(ord[1]), shots: Number(ord[2]), deaths: Number(ord[3]) };
}

// ---- the PC's script: the same primitives as pc/test/two.mjs (Quorum's mast and hive; Mandate's panels and barracks) ----
const PANEL = (i) => [260 + 40 * (i % 2), 136 + 42 * Math.floor(i / 2)];
// it waits for what it needs (the house stands, the unit is made), never for a number of pictures
function quorumScript(steps) {
  const [mx, my] = PANEL(1);
  const [hx, hy] = PANEL(3);
  return [
    'until war', 'wait 10', 'key +', 'wait 3', `limit ${Math.round(steps / 10) - 10}`,
    `click ${hx} ${hy}`, 'wait 3', 'tile 9 4', 'until own 1 3',
    `click ${mx} ${my}`, 'wait 3', 'tile 6 6', 'until own 1 1',
    'tile 9 4', 'wait 3', 'click 260 136', 'wait 5', 'click 260 136', 'until made 4 0',
    `click ${mx} ${my}`, 'wait 3', 'tile 6 8', 'until own 2 1',
    'key ESC', 'wait 3',
    `until time ${Math.round(steps / 10)}`, 'show', 'quit',
  ].join('\n') + '\n';
}
function mandateScript(steps) {
  const [px, py] = PANEL(1);
  const [bx, by] = PANEL(3);
  return [
    'until war', 'wait 10', 'key +', 'wait 3', `limit ${Math.round(steps / 10) - 10}`,
    `click ${bx} ${by}`, 'wait 3', 'tile 22 25', 'until own 1 11',
    `click ${px} ${py}`, 'wait 3', 'tile 24 24', 'until own 1 9',
    'tile 22 25', 'wait 3', 'click 260 136', 'until made 1 7', 'click 260 136', 'until made 2 7',
    'key ESC', 'wait 3',
    `until time ${Math.round(steps / 10)}`, 'show', 'quit',
  ].join('\n') + '\n';
}

// ---- the page's engine in node: its own core, Together, and what the page would have been told ----
const memStore = () => {
  const m = new Map();
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k) };
};
async function webPlayer(url) {
  const core = await loadCore();
  const p = { core, news: [], code: null, events: [], sums: new Map(), orders: 0, shots: 0, deaths: 0, houseTries: 0, spotsFound: 0, mostHouses: 0, mostUnits: 0 };
  p.t = new Together({
    core, url, store: memStore(), now: () => performance.now(), wireNow: () => performance.now(), WebSocket: globalThis.WebSocket,
    beat: () => ({ stop() {} }),
    onNews: (e) => {
      if (e.kind === 'news') p.news.push(e);
      else if (e.kind === 'welcome') { p.code = e.code; p.events.push(e); }
      else if (e.kind !== 'done') p.events.push(e);
    },
  });
  return p;
}
const has = (p, n, seat) => p.news.some((e) => e.news === n && (seat === undefined || e.seat === seat));
const sleepUntil = async (pred, ms, what, pumps) => {
  const end = Date.now() + ms;
  while (!pred()) {
    if (Date.now() > end) throw new Error('timeout: ' + what);
    for (const p of pumps) p.t.pump();
    await sleep(5);
  }
};

// the page's orders, as a war goes: moves and attacks (fights), a build of a kind near its own main building, and a unit made in one
// of its buildings. The core decides; orders it does not take are counted as not taken.
function ownSlice(core, slot) {
  return { b0: slot * core.BPS, b1: slot * core.BPS + core.BPS, u0: slot * core.UPS, u1: slot * core.UPS + core.UPS };
}
function giveOrders(p, r) {
  const c = p.core;
  const slot = c.netMySlot();
  const mySide = slot ? 1 : 0;        // the sides of the scripted wars: Quorum 0 on slot 0, Mandate 1 on slot 1
  const { b0, b1 } = ownSlice(c, slot);
  // the first part of the war: random moves; then all units go at the other side's main building, again every 60 steps (the new ones too)
  const step = c.netSteps();
  if (step >= MARCH) {
    if (step >= (p.marchAt || 0)) {
      p.marchAt = step + 60;
      const { b0: e0, b1: e1 } = ownSlice(c, slot ? 0 : 1);
      let target = -1;
      for (let bi = e0; bi < e1 && target < 0; bi++) if (c.b_kind[bi] !== NONE && c.b_left[bi] === 0) target = bi;
      if (target >= 0 && p.t.order({ code: 2, mask: [0xff, 0xff, 0xff, 0xff, 0xff], x: c.b_x[target], y: c.b_y[target] })) p.orders++;
    }
  } else if (r() < 0.02) {
    const mask = [0, 0, 0, 0, 0].map(() => Math.floor(r() * 256));
    const x = 2 + Math.floor(r() * 27), y = 2 + Math.floor(r() * 27);
    if (p.t.order({ code: 1, mask, x, y })) p.orders++;
  }
  // a build: the first kind the side may build with a free tile near its main building (the core's own check, then the order)
  if (r() < 0.02 && p.houseTries < 400) {
    p.houseTries++;
    let main = -1;
    for (let bi = b0; bi < b1 && main < 0; bi++) if (c.b_kind[bi] !== NONE && c.b_left[bi] === 0) main = bi;
    if (main >= 0) {
      // the kinds in a random order: the first one that has a free tile near the main building (some need another building first)
      const kinds = [];
      // one of each maker kind: the sand goes to a new maker or a collector, not to a second barracks; houses of any kind
      const makers = new Set(c.roster.units.filter((un) => un.side_index === mySide).map((un) => un.made_at_index));
      const has = new Set();
      for (let bi = b0; bi < b1; bi++) if (c.b_kind[bi] !== NONE) has.add(c.b_kind[bi]);
      for (let k = 0; k < c.NBLDS && k < 32; k++) if (c.mayBuild(k) && !(has.has(k) && makers.has(k))) kinds.push(k);
      for (let i = kinds.length - 1; i > 0; i--) { const j = Math.floor(r() * (i + 1)); [kinds[i], kinds[j]] = [kinds[j], kinds[i]]; }
      // the makers of this side's units first (a barracks or a hive makes them; without one the army stays at home)
      kinds.sort((x, y) => (makers.has(y) ? 1 : 0) - (makers.has(x) ? 1 : 0));
      // until a maker stands, only makers are built: the first collectors' sand is what pays for the rest
      const standing = (k) => { for (let bi = b0; bi < b1; bi++) if (c.b_kind[bi] === k && c.b_left[bi] === 0) return true; return false; };
      const anyMaker = [...makers].some((k) => standing(k));
      if (!anyMaker) kinds.splice(0, kinds.length, ...kinds.filter((k) => makers.has(k)));
      for (const k of kinds) {
        const spots = [];
        for (let dy = -10; dy <= 10; dy++) for (let dx = -10; dx <= 10; dx++) {
          const x = c.b_x[main] + dx, y = c.b_y[main] + dy;
          if (x >= 0 && y >= 0 && x < c.W && y < c.W && c.canBuild(k, x, y)) spots.push([x, y]);
        }
        if (!spots.length) continue;
        const [x, y] = spots[Math.floor(r() * spots.length)];
        p.spotsFound++;
        if (p.t.order({ code: 4, kind: k, x, y })) p.orders++;
        break;
      }
    }
  }
  // a unit made in one of the side's finished buildings (the unit kinds it may make)
  if (r() < 0.06) {
    const built = [];
    for (let bi = b0; bi < b1; bi++) if (c.b_kind[bi] !== NONE && c.b_left[bi] === 0) built.push(bi);
    if (built.length) {
      // the units this building makes for this side (the roster: made_at_index is the building's kind, side_index the side)
      const bi = built[Math.floor(r() * built.length)];
      for (let u = 0; u < c.roster.units.length; u++) {
        const un = c.roster.units[u];
        if (un.made_at_index === c.b_kind[bi] && un.side_index === mySide && c.mayMake(u) && c.g_sand[slot] >= un.sand) {
          if (p.t.order({ code: 5, what: bi, kind: c.b_kind[bi], made: u })) p.orders++;
        }
      }
    }
  }
}
function ownKinds(core, slot) {
  const { b0, b1 } = ownSlice(core, slot);
  const out = [];
  for (let bi = b0; bi < b1; bi++) if (core.b_kind[bi] !== NONE) out.push(core.b_kind[bi] + (core.b_left[bi] ? '*' : ''));
  return out.join(' ');
}
function countOwn(core, slot) {
  const { b0, b1, u0, u1 } = ownSlice(core, slot);
  let houses = 0, units = 0;
  for (let bi = b0; bi < b1; bi++) if (core.b_kind[bi] !== NONE && core.b_left[bi] === 0) houses++;
  for (let ui = u0; ui < u1; ui++) if (core.u_kind[ui] !== NONE) units++;
  return { houses, units };
}
function rng(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s + 0x6d2b79f5) >>> 0;
    let t = s;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

// one scenario: who makes the room, and whether it is the shared side
async function scenario(name, url, workDir) {
  const [host, kind] = name.split('-');
  const shared = kind === 'shared';
  // the PC's script: Quorum on slot 0 (the maker's side, and both sides of the shared war); Mandate on slot 1 when the PC joins a duel
  const pcFile = path.join(workDir, name + '-pc.txt');
  fs.writeFileSync(pcFile, !shared && host === 'web' ? mandateScript(STEPS) : quorumScript(STEPS));
  const r = rng(name.length * 7919 + (shared ? 1 : 0));
  const web = await webPlayer(url);
  const war = { war: shared ? NET.WAR_SHARED : NET.WAR_DUEL, map: MAP, side0: 0, side1: 1, slot0: 0, slot1: shared ? 0 : 1, level: 1 };
  let pc;
  try {
    if (host === 'pc') {
      // the PC makes the room (the shared side with --shared), the page joins with the code and the war starts by the PC
      const args = shared ? ['--shared', 'make', url, pcFile] : ['make', url, pcFile];
      pc = headRun(args, 'pc make');
      const code = await Promise.race([waitFor(pc, /^CODE ([A-Za-z2-9]{6})$/), timeout(20000, 'the room')]);
      if (!code) throw new Error('the PC did not make a room');
      web.t.join(code[1]);
      await sleepUntil(() => web.code, 10000, 'the page joined', [web]);
      web.t.ready(true);                                // the PC is ready by itself and begins the war when both are
      await sleepUntil(() => has(web, N.STARTED), 20000, 'the page sees the start', [web]);
    } else {
      // the page makes the room; the PC joins with the code and is ready by itself; the page begins the war
      web.t.make();
      await sleepUntil(() => web.code, 10000, 'the room made', [web]);
      pc = headRun(['join', url, web.code, pcFile], 'pc join');
      await sleepUntil(() => has(web, N.JOINED, 1), 20000, 'the PC joins', [web]);
      web.t.ready(true);
      await sleepUntil(() => has(web, N.READY, 1), 10000, 'the PC is ready', [web]);
      if (!web.t.begin(war)) throw new Error('the war did not begin');
      await sleepUntil(() => has(web, N.STARTED), 20000, 'the war starts', [web]);
    }
    const mine = web.core.netMySlot();
    const pcMade = { houses: 0, units: 0 };
    const t0 = performance.now();
    web.t.speed(2);                                    // double speed: the most a war for two runs
    while (web.core.netSteps() < STEPS && web.core.winner() === null) {
      if (performance.now() - t0 > STEPS * 100 + 90000) throw new Error('too slow: the page is at step ' + web.core.netSteps());
      if (pc.exit !== null && pc.exit !== 0) throw new Error('the PC program ended with ' + pc.exit);
      if (r() < 0.6) giveOrders(web, r);
      const before = web.core.netSteps();
      web.t.pump();
      const s = web.core.netSteps();
      if (s !== before) {
        web.sums.set(s, web.core.checksum32() >>> 0);
        const now = countOwn(web.core, mine);            // the most at a time: a battle takes them again
        web.mostHouses = Math.max(web.mostHouses, now.houses);
        web.mostUnits = Math.max(web.mostUnits, now.units);
        const its = countOwn(web.core, shared ? mine : 1 - mine);   // the PC's side, as the page's core has it (the sums say it is the same)
        pcMade.houses = Math.max(pcMade.houses, its.houses);
        pcMade.units = Math.max(pcMade.units, its.units);
        // the shots and deaths of the step just run (an event list holds the last step only: a count of at least these)
        for (const e of web.core.events()) {
          if (e.what === EV.SHOT) web.shots++;
          if (e.what === EV.DIE) web.deaths++;
        }
      }
      await sleep(2);
    }
    // the PC program ends by its own script (until time, show, quit)
    const pcEnd = await Promise.race([pc.done, timeout(60000, 'the PC program ends')]);
    const sums = pcSums(pc);
    const same = [];
    let diff = 0;
    // the PC labels a sum with the index of the last step run (pc/game.c: netSteps() - 1); the page counts the steps run: so PC's k is the page's k + 1
    for (const [k, v] of sums) {
      if (!web.sums.has(k + 1)) continue;
      const w = web.sums.get(k + 1).toString(16).padStart(8, '0');
      if (w === v) same.push(k); else diff++;
    }
    // the sums as the two ends have them: the same step, the same sum (every tenth step only is printed by the PC)
    const pcShowLine = pcShow(pc);
    const own = countOwn(web.core, mine);
    const badNews = web.news.filter((e) => [N.NOT_SAME, N.BAD_MESSAGE, N.ROOM_OVER, N.REFUSED].includes(e.news));
    check(`${name}: the PC program ends with exit 0`, pcEnd === 0, `exit ${pcEnd}`);
    check(`${name}: the sums of both ends are equal at every tenth step`, same.length >= STEPS / 20 && diff === 0,
      `${same.length} steps compared, ${diff} different (the page reached step ${web.core.netSteps()}, the PC printed ${sums.size})`);
    check(`${name}: the page has houses, units and orders of its own`, web.mostHouses >= 2 && web.mostUnits >= 2 && web.orders >= 5,
      `at most ${web.mostHouses} houses and ${web.mostUnits} units at a time (${own.houses} and ${own.units} at the end), orders given ${web.orders} (build tries ${web.houseTries}, places found ${web.spotsFound}, sand ${web.core.g_sand[mine]}, kinds built ${ownKinds(web.core, mine)})`);
    check(`${name}: the PC has houses, units and orders of its own`, !!pcShowLine && pcMade.houses >= 2 && pcMade.units >= 2 && pcShowLine.orders >= (shared ? 2 : 3),
      pcShowLine ? `at most ${pcMade.houses} houses and ${pcMade.units} units at a time (${pcShowLine.houses} and ${pcShowLine.units} at the end), orders ${pcShowLine.orders}` : 'no SHOW and ORDERS lines');
    // on the shared side the enemy is the computer, whose army may not have come yet: the shots are told, not asked for
    check(`${name}: ` + (shared ? 'the shots of the war' : 'the war had shots on both ends'), shared || !!pcShowLine && pcShowLine.shots > 0 && web.shots > 0,
      `PC shots ${pcShowLine ? pcShowLine.shots : '?'} deaths ${pcShowLine ? pcShowLine.deaths : '?'}; page shots ${web.shots} deaths ${web.deaths}`);
    check(`${name}: no refusal, no "not the same" and no bad message from the relay`, badNews.length === 0,
      badNews.map((e) => 'news ' + e.news + ' value ' + e.value).join(', ') || 'none');
    return { ok: true };
  } catch (e) {
    check(name, false, e.message);
    if (pc) console.log('   PC output (last lines): ' + pc.lines.slice(-6).join(' | '));
    return { ok: false };
  } finally {
    web.t.leave();
    await sleep(100);
    web.t.halt();
    if (pc && pc.exit === null) pc.child.kill();
    await sleep(100);
  }
}

async function main() {
  if (!fs.existsSync(exe)) {
    console.log('no head program at ' + exe + ': run python pc/build.py head first');
    return 2;
  }
  if (!fs.existsSync(path.join(ROOT, 'web', 'built', 'core.wasm'))) {
    console.log('no web/built/core.wasm: run python web/build.py first');
    return 2;
  }
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-cross-'));
  const relay = createRelay({ origins: [], limits: { OPEN_ROOMS_PER_ADDRESS: 20 }, rand: () => ({ seed: 1234, draw: 5 }) });   // the four rooms wait at the same time
  const port = await relay.listen(0);
  const url = `ws://127.0.0.1:${port}/relay`;
  try {
    const t0 = Date.now();
    await Promise.all(scenarios.map((name) => scenario(name, url, dir)));
    console.log('   (' + ((Date.now() - t0) / 1000).toFixed(1) + ' s)');
  } finally {
    await relay.close();
    fs.rmSync(dir, { recursive: true, force: true });
  }
  console.log(failures === 0 ? 'PASS cross (' + scenarios.length + ' scenarios)' : `FAIL cross (${failures} checks)`);
  return failures === 0 ? 0 : 1;
}

main().then((code) => process.exit(code), (e) => { console.log('FAIL cross: ' + e.message); process.exit(1); });
