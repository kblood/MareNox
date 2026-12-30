// The real relay (relay/server.js on a free port of 127.0.0.1) with two engine processes (net/test/peer.c) joined through it
// over WebSockets. Run by net/test/run.py: node net/test/relay_two.mjs <built peer program>.
// The story: a room is made and joined by its code, both ready, the war starts; some hundred steps with random orders at
// the pace of 10 a second; then seat 1's process is killed and it comes back in a NEW process, through the journal; then
// seat 1 goes away for good: after the silence time seat 0 closes it and orders the computer, and the war goes on; then seat 0's
// process dies too and a NEW process of seat 0 comes back through the journal: it runs the same war, the same hashes, the computer.
// Every step both engines ran has the same hash of the war. Any NOT_SAME, refusal or bad message fails the test. All the
// processes end when it ends, and also when it fails (the exit hook and the finally block).
import { createRequire } from 'node:module';
import { spawn } from 'node:child_process';

const require = createRequire(import.meta.url);
const { createRelay } = require('../../relay/server.js');

const PEER = process.argv[2];
if (!PEER) {
  console.error('usage: node net/test/relay_two.mjs <peer program>');
  process.exit(2);
}
const T0 = Date.now();
const now = () => Date.now() - T0;                  // the time every engine is given, in milliseconds
const NEWS = { WELCOME: 1, REFUSED: 2, JOINED: 3, READY: 4, GONE: 5, BACK: 6, CLOSED: 7, ROOM_OVER: 8, STARTED: 9, COMPUTER: 14, NOT_SAME: 15, BAD_MESSAGE: 16, CAUGHT_UP: 17 };
const PACE = 10;                                    // steps a second
const START_BYTES = 18;

let failure = null;
const fail = (what) => {
  if (!failure) failure = what;
};
const u32 = (n) => { const b = Buffer.alloc(4); b.writeUInt32LE(n >>> 0, 0); return b; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function waitFor(pred, ms, label) {
  const until = Date.now() + ms;
  while (!pred()) {
    if (failure) throw new Error(failure);
    if (Date.now() > until) throw new Error('timeout: ' + label);
    await sleep(5);
  }
}

const all = [];                                     // every engine process ever started: all end at the end
process.on('exit', () => { for (const p of all) p.killChild(); });

class Peer {
  constructor(name, seed) {
    this.name = name;
    this.seed = seed;
    this.child = null;
    this.ws = null;
    this.buf = Buffer.alloc(0);
    this.events = [];
    this.acks = [];
    this.sums = new Map();                          // step -> hash, from the ticks
    this.maxStep = 0;
    this.stepsRun = 0;
    this.code = null;
    this.secret = null;
    this.inWar = false;
    this.pending = false;
    this.firstTry = true;
    this.due = 0;
    this.idleAt = 0;
    all.push(this);
  }

  start() {
    this.child = spawn(PEER, [String(this.seed)], { stdio: ['pipe', 'pipe', 'inherit'] });
    this.child.stdout.on('data', (chunk) => this.onBytes(chunk));
    this.child.on('error', (e) => fail(this.name + ': ' + e.message));
  }

  killChild() {
    if (this.child && this.child.exitCode === null && this.child.signalCode === null) {
      this.child.stdin.destroy();
      this.child.kill();
    }
  }

  // Kills this process (ours, by the handle we keep) and its line. Its war goes on without it, through the relay.
  kill() {
    this.inWar = false;
    this.killChild();
    if (this.ws) this.ws.close();
  }

  send(type, body = Buffer.alloc(0)) {
    if (!this.child || this.child.exitCode !== null) return;
    const head = Buffer.from([type.charCodeAt(0), body.length & 255, body.length >> 8]);
    this.child.stdin.write(Buffer.concat([head, body]));
  }

  // From the relay: forwarded to the engine as it came, with the time.
  fromRelay(data) {
    this.send('m', Buffer.concat([u32(now()), Buffer.from(data)]));
  }

  onBytes(chunk) {
    this.buf = Buffer.concat([this.buf, chunk]);
    while (this.buf.length >= 3) {
      const n = this.buf[1] | (this.buf[2] << 8);
      if (this.buf.length < 3 + n) break;
      const type = String.fromCharCode(this.buf[0]);
      const body = Buffer.from(this.buf.subarray(3, 3 + n));
      this.buf = this.buf.subarray(3 + n);
      this.onFrame(type, body);
    }
  }

  onFrame(type, b) {
    if (type === 's') {                             // a message for the relay
      if (this.ws) this.ws.send(b);
    } else if (type === 't') {                      // a tick: the step and the hash of the war after it
      const step = b.readUInt32LE(0);
      const sum = b.readUInt32LE(4);
      for (const other of all) {
        if (other === this || !other.sums.has(step)) continue;
        if (other.sums.get(step) !== sum) fail(`${this.name} and ${other.name} differ at step ${step}`);
        else compared++;
      }
      this.sums.set(step, sum);
      if (step + 1 > this.maxStep) this.maxStep = step + 1;
    } else if (type === 'r') {                      // the answer to a step command
      this.pending = false;
      if (b[0] === 1) {
        this.stepsRun++;
        this.firstTry = true;
        this.due = Math.max(this.due + 1000 / PACE, now());
      } else {
        this.firstTry = false;
      }
    } else if (type === 'e') {                      // the program's news
      const ev = { news: b[0], seat: b[1], value: b[2] | (b[3] << 8) };
      this.events.push(ev);
      if (ev.news === NEWS.NOT_SAME) fail(this.name + ': the two wars are not the same (NOT_SAME)');
      if (ev.news === NEWS.BAD_MESSAGE) fail(this.name + ': a bad message, value ' + ev.value);
      if (ev.news === NEWS.ROOM_OVER) fail(this.name + ': the room is over, reason ' + ev.value);
      if (ev.news === NEWS.REFUSED && ev.value !== 17) fail(this.name + ': refused ' + ev.value);
      if (ev.news === NEWS.STARTED) { this.inWar = true; this.due = now() + 1000 / PACE; }
      if (ev.news === NEWS.CAUGHT_UP) { this.inWar = true; this.due = now(); }
    } else if (type === 'w') {                      // the code of the room and this seat's secret
      this.code = Buffer.from(b.subarray(0, 6));
      this.secret = Buffer.from(b.subarray(6, 22));
    } else if (type === 'k') {                      // an ack: command, result
      this.acks.push({ cmd: String.fromCharCode(b[0]), res: b[1] });
    }
  }

  has(news, seat) {
    return this.events.some((e) => e.news === news && (seat === undefined || e.seat === seat));
  }

  async ack(cmd) {
    await waitFor(() => this.acks.some((a) => a.cmd === cmd), 4000, this.name + ' ack ' + cmd);
    const i = this.acks.findIndex((a) => a.cmd === cmd);
    return this.acks.splice(i, 1)[0].res;
  }
}

let compared = 0;
const peers = [];

function connect(port) {
  return new Promise((resolve, reject) => {
    const ws = new WebSocket('ws://127.0.0.1:' + port + '/relay');
    ws.binaryType = 'arraybuffer';
    ws.onopen = () => resolve(ws);
    ws.onerror = () => reject(new Error('the relay did not take the line'));
  });
}

// A peer on a new line: its messages from the relay go to the engine; a closed line is told to the engine.
async function line(port, p) {
  p.ws = await connect(port);
  p.ws.onmessage = (ev) => p.fromRelay(Buffer.from(ev.data));
  p.ws.onclose = () => { p.inWar = false; p.send('L', u32(now())); };
}

// Drives the wars: each engine that is in a war asks for its next step when it is due, one at a time, and once in a while
// gives a random order first (the first ask of a due step only). Its idle call keeps its bundles up to its lead on the wire.
function pump() {
  for (const p of peers) {
    if (!p.inWar || !p.child || p.child.exitCode !== null) continue;
    if (now() >= p.due && !p.pending) {
      p.pending = true;
      const want = p.firstTry && Math.random() < 0.4 ? 1 : 0;
      p.send('S', Buffer.concat([u32(now()), Buffer.from([want])]));
    }
    if (now() >= p.idleAt) {
      p.idleAt = now() + 200;
      p.send('I', u32(now()));
    }
  }
}

async function main() {
  const relay = createRelay({
    tickMs: 50,
    logSink: () => {},
    limits: { SEAT_SILENT_CLOSE_MS: 500 },        // the relay's silence time, short for the test (the engine's is 10 s)
  });
  const port = await relay.listen(0);
  const timer = setInterval(pump, 10);
  try {
    // A room: seat 0 makes it, seat 1 joins by its code
    const a = new Peer('seat 0', 1);
    peers.push(a);
    a.start();
    await line(port, a);
    a.send('H', Buffer.concat([Buffer.from([1]), Buffer.alloc(22), u32(now())]));
    await waitFor(() => a.code !== null, 5000, 'welcome of seat 0');

    const b = new Peer('seat 1', 2);
    peers.push(b);
    b.start();
    await line(port, b);
    b.send('H', Buffer.concat([Buffer.from([2]), a.code, Buffer.alloc(16), u32(now())]));
    await waitFor(() => b.code !== null, 5000, 'welcome of seat 1');
    await waitFor(() => a.has(NEWS.JOINED, 1), 5000, 'seat 1 joined');

    // both ready, then seat 0 starts the war with the relay drawing the seed
    a.send('R', Buffer.from([1]));
    b.send('R', Buffer.from([1]));
    await waitFor(() => a.has(NEWS.READY, 0) && a.has(NEWS.READY, 1) && b.has(NEWS.READY, 0) && b.has(NEWS.READY, 1), 5000, 'both ready');
    const start = Buffer.alloc(START_BYTES);
    start[0] = 1;                                 // the relay draws seed and draw
    start[7] = PACE;                              // pace
    start[8] = 0;                                 // duel
    start[10] = 0;
    start[11] = 1;
    start[12] = 0;                                // seat 0 on slot 0
    start[13] = 1;                                // seat 1 on slot 1
    start[15] = 0xFF;                             // first row from the draw
    start[16] = 10;                               // sums every 10 steps
    a.send('B', start);
    if ((await a.ack('B')) !== 1) fail('the war did not begin');
    await waitFor(() => a.inWar && b.inWar, 5000, 'war begun');

    // phase 1: the war at the pace of the relay
    await waitFor(() => a.stepsRun >= 60 && b.stepsRun >= 60, 30000, 'the first 60 steps');
    console.log('phase 1: 60 steps each, compared ' + compared + ' hashes so far');

    // phase 2: seat 1's line is cut and its process killed; it comes back in a new one, through the journal
    b.kill();
    await waitFor(() => a.has(NEWS.GONE, 1), 5000, 'seat 0 told that seat 1 is gone');
    await sleep(1500);
    const c = new Peer('seat 1 again', 3);
    peers.push(c);
    c.start();
    await line(port, c);
    c.send('H', Buffer.concat([Buffer.from([3]), b.code, b.secret, u32(now())]));
    await waitFor(() => c.has(NEWS.CAUGHT_UP), 10000, 'seat 1 caught up from the journal');
    await waitFor(() => a.has(NEWS.BACK, 1), 5000, 'seat 0 told that seat 1 is back');
    await waitFor(() => a.maxStep >= 120 && c.maxStep >= 120, 30000, 'steps 60 to 120 after the return');
    console.log('phase 2: back in a new process at step ' + c.maxStep + ', compared ' + compared + ' hashes');

    // phase 3: seat 1 goes away for good; seat 0 closes it when it has been silent (10 s) and orders the computer
    const seen = a.events.length;
    c.kill();
    await waitFor(() => a.events.slice(seen).some((e) => e.news === NEWS.GONE && e.seat === 1), 5000, 'seat 0 told that seat 1 is gone again');
    let closed = 0;
    const until = Date.now() + 25000;
    while (!a.has(NEWS.CLOSED, 1)) {
      if (failure) throw new Error(failure);
      if (Date.now() > until) throw new Error('the seat was never closed');
      a.send('C', Buffer.concat([Buffer.from([1]), u32(now())]));
      if ((await a.ack('C')) === 1) closed++;
      await sleep(500);
    }
    a.send('V', Buffer.from([1, 1]));              // the computer takes slot 1 at level 1
    if ((await a.ack('V')) !== 1) fail('the computer was not ordered for the closed slot');
    await waitFor(() => a.has(NEWS.COMPUTER), 5000, 'the computer took the slot');
    const at = a.maxStep;
    await waitFor(() => a.maxStep >= at + 40, 30000, 'the war goes on with the computer');
    console.log('phase 3: seat 1 closed after ' + closed + ' asks, the computer took slot 1, the war went on to step ' + a.maxStep);

    // phase 4: the survivor's process dies (its line goes with it) and a NEW process of seat 0 comes back from the journal; the
    // closed seat stays closed and the computer keeps its slot. The new process replays the steps: its hashes are compared with
    // the old process's (every process that ran a step is in the comparison), and it runs on past the old process's last step.
    const died = a.maxStep;
    const comparedBefore = compared;
    a.kill();
    await sleep(1500);
    const d = new Peer('seat 0 again', 4);
    peers.push(d);
    d.start();
    await line(port, d);
    d.send('H', Buffer.concat([Buffer.from([3]), a.code, a.secret, u32(now())]));
    await waitFor(() => d.has(NEWS.CAUGHT_UP), 10000, 'seat 0 caught up from the journal (new process)');
    await waitFor(() => d.maxStep >= died + 40, 30000, 'the new process runs on past the old one');
    if (compared - comparedBefore < died / 2) fail('the new process was not compared with the old one: ' + (compared - comparedBefore) + ' hashes');
    console.log('phase 4: seat 0 in a new process from step ' + died + ', ' + (compared - comparedBefore) + ' hashes compared with the old process, the war now at step ' + d.maxStep);
    if (compared < 100) fail('too few hashes compared: ' + compared);
    if (failure) throw new Error(failure);
    console.log('relay two: PASS, ' + compared + ' hashes of the two engines compared, the last step ' + a.maxStep);
  } finally {
    clearInterval(timer);
    for (const p of peers) {
      p.send('Q');
      if (p.ws) p.ws.close();
      p.killChild();
    }
    await relay.close();
  }
}

main().then(
  () => process.exit(0),
  (err) => {
    console.error('relay two: FAIL: ' + (failure || err.message));
    for (const p of peers) console.error(p.name + ': steps ' + p.maxStep + ', events ' + JSON.stringify(p.events.slice(-8)) + ', acks ' + JSON.stringify(p.acks.slice(-4)));
    process.exit(1);
  },
);
