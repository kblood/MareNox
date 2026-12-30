// Two real cores of the page (web/core.js, web/together.mjs) play a war through a relay that already runs, for the check after it
// is put on the web server (docs/RELAY.md): the way through the web server's TLS and proxy, the origin, the line's time.
//   node web/live-relay.mjs wss://host/path [steps, 300] [origin]
// Needs web/built/core.wasm (python web/build.py). Prints the time from an order to its answer, the steps compared; exit 1 on a fault.
// It says nothing about who plays: no name, no address; the room ends with the script.
import { loadCore, NET } from './core.js';
import { Together } from './together.mjs';

const [url, stepsArg, originArg] = process.argv.slice(2);
if (!/^wss?:\/\//.test(url || '')) {
  console.error('usage: node web/live-relay.mjs wss://host/path [steps] [origin]');
  process.exit(2);
}
const target = Number(stepsArg) || 300;
const origin = originArg || url.replace(/^ws/, 'http').replace(/^(https?:\/\/[^/]+).*/, '$1');
class WS extends globalThis.WebSocket {
  constructor(u) { super(u, { headers: { origin } }); }
}
const N = NET.NEWS;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const fails = [];
let seed = 7;
const rnd = () => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return (seed >>> 8) / 16777216; };

async function player() {
  const core = await loadCore();
  const m = new Map();
  const store = { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k) };
  const p = { core, news: [], answers: 0, clicks: [], times: [], events: [], sums: new Map(), code: null };
  p.t = new Together({
    core, url, store, now: () => performance.now(), wireNow: () => performance.now(), WebSocket: WS, beat: () => ({ stop() {} }),
    onNews: (e) => {
      if (e.kind === 'news') p.news.push(e);
      else if (e.kind === 'done') {
        if (e.seat === core.netMe()) { const at = p.clicks[p.answers++]; if (at !== undefined) p.times.push(performance.now() - at); }
      } else { p.events.push(e); if (e.kind === 'welcome') p.code = e.code; }
    },
  });
  return p;
}
async function until(pred, ms, what, ps) {
  const end = Date.now() + ms;
  while (!pred()) {
    if (Date.now() > end) throw new Error('no answer in time: ' + what + ' ' + JSON.stringify(ps.map((p) => p.events.slice(-3))));
    for (const p of ps) p.t.pump();
    await sleep(5);
  }
}

const a = await player(), b = await player(), both = [a, b];
const has = (p, n, seat, value) => p.news.some((e) => e.news === n && (seat === undefined || e.seat === seat) && (value === undefined || e.value === value));
try {
  a.t.make();
  await until(() => a.code, 10000, 'the room', both);
  b.t.join(a.code);
  await until(() => has(a, N.JOINED, 1), 10000, 'the other joins', both);
  a.t.ready(true);
  b.t.ready(true);
  await until(() => has(a, N.READY, 1, 1) && has(b, N.READY, 0, 1), 10000, 'both ready', both);
  a.t.begin({ war: NET.WAR_DUEL, map: 0, side0: 0, side1: 2, slot0: 0, slot1: 1, level: 1 });
  await until(() => has(a, N.STARTED) && has(b, N.STARTED), 10000, 'the start', both);
  const t0 = performance.now();
  let worst = 0;
  while (both.some((p) => p.core.netSteps() < target)) {
    if (performance.now() - t0 > target * 100 + 60000) throw new Error('too slow: ' + both.map((p) => p.core.netSteps()));
    for (const p of both) {
      if (rnd() < 0.04) {
        const mask = [0, 0, 0, 0, 0].map(() => Math.floor(rnd() * 256));
        if (p.t.order({ code: 1, mask, x: 2 + Math.floor(rnd() * 27), y: 2 + Math.floor(rnd() * 27) })) p.clicks.push(performance.now());
      }
      const before = p.core.netSteps();
      p.t.pump();
      const s = p.core.netSteps();
      if (s !== before) p.sums.set(s, p.core.checksum32());
      worst = Math.max(worst, p.t.waited());
    }
    await sleep(5);
  }
  const secs = (performance.now() - t0) / 1000;
  const shared = [...a.sums.keys()].filter((s) => b.sums.has(s));
  const diff = shared.filter((s) => a.sums.get(s) !== b.sums.get(s));
  if (shared.length < target / 2) fails.push('too few steps compared: ' + shared.length);
  if (diff.length) fails.push('the wars differ from step ' + diff[0]);
  for (const p of both) for (const e of p.news) {
    if ([N.NOT_SAME, N.BAD_MESSAGE, N.ROOM_OVER].includes(e.news)) fails.push('news ' + e.news + ' value ' + e.value);
  }
  const ts = [...a.times, ...b.times].sort((x, y) => x - y), at = (q) => Math.round(ts[Math.floor(ts.length * q)] ?? -1);
  console.log(target + ' steps in ' + secs.toFixed(1) + ' s; ' + shared.length + ' steps compared, ' + diff.length + ' different');
  console.log('order to answer: ' + ts.length + ' orders, median ' + at(0.5) + ' ms, 90 % ' + at(0.9) + ' ms; the longest wait ' + Math.round(worst) + ' ms');
} catch (e) {
  fails.push(e.message);
} finally {
  a.t.leave();
  b.t.leave();
  await sleep(200);
  for (const p of both) p.t.halt();
}
console.log(fails.length ? 'FAILED: ' + fails.join(' | ') : 'live relay: all checks passed');
process.exit(fails.length ? 1 : 0);
