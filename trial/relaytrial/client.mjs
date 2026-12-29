// One player in lockstep through the relay. Its scripted person gives orders for tick t+D at tick t; a tick runs
// once both slots' orders for it are in (own ones included). Slot 0 applies first, then slot 1. A checksum is
// sent every 10 ticks, and every checksum seen for a tick (from either slot, live or in the journal) must agree.
//   node client.mjs --port P --room R --slot S [--D 3] [--ticks 6000] [--seed 4242] [--paced 1] [--cut K] [--pseed n]
// --paced 1: ten ticks a second from the relay's "go". --cut K: the process ends right after tick K (a cut-off).
// A client that joins late gets the whole journal, replays it as fast as it can, then goes live.
// Prints one JSON line at the end (or at the cut).
import { writeSync } from 'node:fs';
import { openWar, person, NONE } from './war.mjs';

// --name value, or --name=value, or a bare --name (1)
const A = {};
for (let i = 2; i < process.argv.length; i++) {
  const eq = process.argv[i].match(/^--([^=]+)=(.*)$/);
  if (eq) { A[eq[1]] = eq[2]; continue; }
  const name = process.argv[i].slice(2);
  const next = process.argv[i + 1];
  if (next !== undefined && !next.startsWith('--')) { A[name] = next; i++; } else A[name] = '1';
}
const SLOT = +A.slot, D = +(A.D ?? 3), N = +(A.ticks ?? 6000), SEED = +(A.seed ?? 4242);
const PACED = A.paced === '1', CUT = A.cut !== undefined ? +A.cut : -1, ROOM = A.room;
const PSEED = +(A.pseed ?? 1);
const out = (o) => writeSync(1, JSON.stringify(o) + '\n');

const w = await openWar(SEED);
const orders = person(w, SLOT, PSEED * 100 + SLOT + 1, A.peace === '1');
const now = () => performance.now();

const batches = new Map();          // tick -> [slot 0 orders, slot 1 orders]
const seen = new Map();             // tick -> checksum (first value seen; later ones must equal it)
let ownSent = -1, journalOwnMax = -1, t = 0, joined = false, J = 0, joinAt = 0, welcomeAt = 0, replayMs = null;
let epoch = null, pumpTimer = null, waiting = false, waitStart = 0, finished = false, winTick = -1;
const st = { stalls: 0, stallMs: 0, maxStallMs: 0, compared: 0, mismatches: 0, lateMax: 0, sentBatches: 0, sentChecks: 0 };

const put = (tick, slot, list) => { let b = batches.get(tick); if (!b) batches.set(tick, (b = [])); b[slot] = list; };
const have = (tick) => { const b = batches.get(tick); return !!b && b[0] !== undefined && b[1] !== undefined; };
function compare(tick, sum) {
  if (seen.has(tick)) { st.compared++; if (seen.get(tick) !== sum) st.mismatches++; }
  else seen.set(tick, sum);
}

const ws = new WebSocket(`ws://127.0.0.1:${A.port}/ws`);
const send = (m) => ws.send(JSON.stringify(m));

function report(kind) {
  out({ kind, slot: SLOT, room: ROOM, D: D, tick: t, N, cut: CUT, paced: PACED, J, replayMs, journalMs: joinAt && welcomeAt ? joinAt - welcomeAt : null,
    wallMs: now() - t0, ...st, final: w.checksum(), coreTicks: w.ticks(), winner: w.winner(), winTick, units: [w.ownCount(0), w.ownCount(1)], placed: w.placed });
}
const t0 = now();

function pump() {
  if (finished || !joined) return;
  if (PACED && epoch === null) return;
  while (t < N) {
    while (ownSent < t + D) {                       // own orders for tick k, sent before tick k-D runs
      const k = ++ownSent;
      if (k <= journalOwnMax) continue;             // sent before (the journal has it): nothing to do
      const list = k < D || k % 10 !== 0 ? [] : orders();
      put(k, SLOT, list);
      send({ t: 'o', tick: k, orders: list });
      st.sentBatches++;
    }
    if (!have(t)) { if (!waiting) { waiting = true; waitStart = now(); } return; }
    if (waiting) {
      waiting = false;
      const d = now() - waitStart;
      st.stalls++; st.stallMs += d; st.maxStallMs = Math.max(st.maxStallMs, d);
    }
    if (PACED) {
      const due = epoch + t * 100;
      if (now() < due) { if (!pumpTimer) pumpTimer = setTimeout(() => { pumpTimer = null; pump(); }, due - now()); return; }
      st.lateMax = Math.max(st.lateMax, now() - due);
    }
    const b = batches.get(t);
    w.applyOrders(b[0]);
    w.applyOrders(b[1]);
    w.tick();
    // checksums are keyed by the lockstep step (t+1), not the core's tick counter: the core does not count ticks after a
    // winner (nox_tick returns early), while orders still change the state
    const n = t + 1;
    if (winTick < 0 && w.winner() !== NONE) winTick = n;
    if (n % 10 === 0) {
      const sum = w.checksum();
      compare(n, sum);
      if (t >= J) { send({ t: 'c', tick: n, sum }); st.sentChecks++; }
    }
    t++;
    if (t === J && replayMs === null) replayMs = now() - welcomeAt;   // from the welcome: the journal arriving counts too
    if (CUT >= 0 && t === CUT) { report('cut'); process.exit(0); }
  }
  finished = true;
  report('done');
  ws.close();
}

ws.onopen = () => send({ t: 'join', room: ROOM, slot: SLOT });
ws.onmessage = (ev) => {
  const m = JSON.parse(ev.data);
  if (m.t === 'o') { put(m.tick, m.slot, m.orders); if (joined) pump(); }
  else if (m.t === 'c') compare(m.tick, m.sum);
  else if (m.t === 'welcome') welcomeAt = now();
  else if (m.t === 'journal-end') {
    joined = true;
    joinAt = now();
    // the journal's own batches are in place: own orders up to journalOwnMax are not sent again
    journalOwnMax = -1;
    for (let k = 0; batches.has(k) && batches.get(k)[SLOT] !== undefined; k++) journalOwnMax = k;
    J = 0;
    while (have(J)) J++;
    if (J === 0) replayMs = 0;
    pump();
  } else if (m.t === 'go') {
    if (PACED && epoch === null) { epoch = now(); pump(); }
  } else if (m.t === 'error') { out({ kind: 'error', why: m.why, slot: SLOT }); process.exit(2); }
};
ws.onerror = () => { out({ kind: 'socket-error', slot: SLOT, tick: t }); process.exit(3); };
