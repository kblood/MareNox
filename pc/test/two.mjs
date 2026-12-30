// A war for two in the head program over the real line and a relay (docs/MULTIPLAYER.md, step 0.3.0): node pc/test/two.mjs [head program]
//
// Starts relay/server.js on 127.0.0.1 (closed at the end), and a TCP proxy in front of it, so that a test can cut one seat's line. Seat 0
// makes the room with pc/built/head "make", seat 1 joins it with "join CODE"; both play a war of 300 steps at double speed by a script
// (houses, units, the + key), and the sums that both print every tenth step must be equal. Then: a second war in which seat 1's line is cut
// and comes back; and two refusals (a wrong fingerprint, a wrong code). Every process is ended by this script, and the scripts it wrote
// are removed. Exit 0 only when every check holds. Nothing goes to the web server: the relay is local.
import { createRequire } from 'node:module';
import { spawn } from 'node:child_process';
import net from 'node:net';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const { createRelay } = require('../../relay/server.js');

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '..', '..');
const exe = process.argv[2] || path.join(ROOT, 'pc', 'built', 'head' + (process.platform === 'win32' ? '.exe' : ''));
const STEPS = 300;

const kids = [];
process.on('exit', () => { for (const k of kids) if (k.exitCode === null && k.signalCode === null) k.kill(); });

let failures = 0;
function check(name, ok, detail = '') {
  if (!ok) failures++;
  console.log((ok ? 'ok   ' : 'FAIL ') + name + (detail ? ': ' + detail : ''));
}

// ---- a TCP proxy in front of the relay: a test can cut the line of one connection (the pair is closed, the next connect is taken) ----
function proxyTo(port) {
  const pairs = [];
  const server = net.createServer((client) => {
    const up = net.connect(port, '127.0.0.1');
    const pair = { client, up };
    pairs.push(pair);
    client.on('error', () => {});
    up.on('error', () => {});
    client.pipe(up);
    up.pipe(client);
    const end = () => { client.destroy(); up.destroy(); };
    client.on('close', end);
    up.on('close', end);
  });
  return new Promise((resolve) => {
    server.listen(0, '127.0.0.1', () => resolve({
      port: server.address().port,
      pairs,
      cut(i) { pairs[i].client.destroy(); pairs[i].up.destroy(); },
      close: () => new Promise((r) => { for (const p of pairs) { p.client.destroy(); p.up.destroy(); } server.close(() => r()); }),
    }));
  });
}

// ---- the head program: its lines go to a list, the test waits for words in them ----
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

// waits until a line matching the pattern is in the program's output (or the program ends first); returns the match or null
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

// the sums of a program's output: step -> sum hex (every tenth step), and the last T line
function sums(run) {
  const m = new Map();
  for (const l of run.lines) {
    const t = l.match(/^T (\d+) ([0-9a-f]{8})$/);
    if (t) m.set(Number(t[1]), t[2]);
  }
  return m;
}

// ---- the scripts: the same primitives as pc/test/play.py (panel cells, tiles); the panel's cells are 40 dots apart, 42 a row ----
const PANEL = (i) => [260 + 40 * (i % 2), 136 + 42 * Math.floor(i / 2)];
function quorumScript(steps) {
  const [mx, my] = PANEL(1);             // Quorum's mast (kind 1) is the second cell
  const [hx, hy] = PANEL(3);             // its hive (kind 3) the fourth
  return [
    'until war',
    'wait 10',
    'key +',                              // double speed: the most a war for two runs
    'wait 3',
    `click ${hx} ${hy}`,
    'wait 3',
    'tile 9 4',                           // the hive on the ground
    'wait 150',
    `click ${mx} ${my}`,
    'wait 3',
    'tile 6 6',                           // a mast: a house
    'wait 150',
    'tile 9 4',                           // the hive: its motes (its first cell)
    'wait 3',
    'click 260 136',
    'wait 60',
    'click 260 136',
    'wait 60',
    'key ESC',
    'wait 3',
    `until time ${Math.round(steps / 10)}`,
    'show',
    'quit',
  ].join('\n') + '\n';
}
function mandateScript(steps) {
  const [px, py] = PANEL(1);             // Mandate's panels (kind 9) is the second cell of its list (kinds 8 to 15)
  const [bx, by] = PANEL(3);             // its barracks (kind 11) the fourth: its trooper (kind 7) is made there
  return [
    'until war',
    'wait 10',
    'key +',                              // the same double speed as seat 0 (seat 0 orders it; this one only shows it)
    'wait 3',
    `click ${bx} ${by}`,
    'wait 3',
    'tile 22 25',                         // the barracks first: it takes longer than the rest to stand
    'wait 20',
    `click ${px} ${py}`,
    'wait 3',
    'tile 24 24',                         // panels
    'wait 500',                           // 10 s: the barracks stands
    'tile 22 25',                         // the barracks: its units
    'wait 3',
    'click 260 136',
    'wait 60',
    'click 260 136',
    'wait 60',
    'key ESC',
    'wait 3',
    `until time ${Math.round(steps / 10)}`,
    'show',
    'quit',
  ].join('\n') + '\n';
}
// ---- the relay's refusal of a join with a wrong fingerprint: a node client speaks the relay's bytes (docs/RELAY.md). The room is made with the
// rules' fingerprint (pc/gen/rules.h, made at the build), then joined with another one: refused with number 3 ----
function rulesFingerprint() {
  const text = fs.readFileSync(path.join(ROOT, 'pc', 'gen', 'rules.h'), 'utf8');
  const m = text.match(/#define NOX_RULES (0x[0-9A-Fa-f]+)/);
  if (!m) throw new Error('no NOX_RULES in pc/gen/rules.h: run python pc/build.py head first');
  return Number(m[1]);
}
function openRaw(port) {
  const sock = new WebSocket(`ws://127.0.0.1:${port}/relay`);
  sock.binaryType = 'arraybuffer';
  return new Promise((resolve, reject) => {
    const t = setTimeout(() => reject(new Error('no line to the relay')), 8000);
    sock.onopen = () => { clearTimeout(t); resolve(sock); };
    sock.onerror = () => { clearTimeout(t); reject(new Error('no line to the relay')); };
  });
}
function nextMessage(sock) {
  return new Promise((resolve, reject) => {
    const t = setTimeout(() => reject(new Error('no message from the relay')), 8000);
    sock.onmessage = (e) => { clearTimeout(t); resolve(Buffer.from(e.data)); };
  });
}
// hello: protocol 1, fingerprint, mode (1 make, 2 join), code 6, secret 16, machine 2 (pc), language 0, pace 20 (docs/RELAY.md)
function helloBytes(fp, mode, code) {
  const h = Buffer.alloc(33);
  h[0] = 1;
  h.writeUInt16LE(1, 1);
  h.writeUInt32LE(fp >>> 0, 3);
  h[7] = mode;
  if (code) Buffer.from(code, 'latin1').copy(h, 8);
  h[30] = 2;
  h[32] = 20;
  return h;
}
async function refusedFingerprint(port) {
  const a = await openRaw(port);
  a.send(helloBytes(rulesFingerprint(), 1, null));
  const welcome = await nextMessage(a);
  if (welcome[0] !== 129) throw new Error('the room was not made (' + welcome[0] + ')');
  const code = welcome.subarray(4, 10).toString('latin1');
  const b = await openRaw(port);
  b.send(helloBytes(0x12345678, 2, code));
  const reply = await nextMessage(b);
  a.close();
  b.close();
  return { type: reply[0], num: reply[1], words: reply.subarray(2).toString('latin1') };
}

// the room by the pages (the title's Together row, Make a room, C copies the code, both ready, Start), then the war by the same
// scripts as the command line's: the host's page script and the guest's join by typed letters (the code of the room)
// the pictures of the room pages are kept in test-results/pc (checked by eye: nothing runs over the frame)
const SHOTS = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../test-results/pc').replace(/\\/g, '/');
fs.mkdirSync(SHOTS, { recursive: true });
function pageHost() {
  return [
    'wait 5',
    'click 100 177',                       // title: Together (row 9)
    'wait 3',
    'click 100 54',                        // Make a room (row 0)
    'wait 3',
    'until room seated',
    'key C',                               // the code is copied (COPIED line)
    'wait 3',
    `shot ${SHOTS}/room-host-alone.png`,
    'until room here',                     // the guest is in the room
    'wait 3',
    `shot ${SHOTS}/room-host-guest-in.png`,
    'click 100 73',                        // I am ready (row 5)
    'wait 3',
    'until room both',                     // both are ready
    'wait 3',
    `shot ${SHOTS}/room-host-both.png`,
    'click 100 118',                       // Start the war (row 10)
    'wait 3',
  ].join('\n') + '\n';
}
function pageGuest(code) {
  return [
    'wait 5',
    'click 100 177',                       // title: Together (row 9)
    'wait 3',
    'click 100 70',                        // Join with a code (row 1)
    'wait 3',
    ...code.split('').map((c) => `key ${c}`),
    'wait 3',
    'key ENTER',                           // Join: the row under the pointer is Join
    'wait 3',
    'until room seated',
    'wait 3',
    `shot ${SHOTS}/room-guest-in.png`,
    'click 100 73',                        // I am ready (row 5)
    'wait 3',
    'until room both',
    'wait 3',
    `shot ${SHOTS}/room-guest-both.png`,
  ].join('\n') + '\n';
}
async function duel(relayPort, steps, cutAt, pages = false) {
  const proxy = await proxyTo(relayPort);
  const url = `ws://127.0.0.1:${proxy.port}/relay`;
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-two-'));
  try {
    const s0 = path.join(dir, 'seat0.txt');
    const s1 = path.join(dir, 'seat1.txt');
    if (pages) fs.writeFileSync(s0, pageHost() + quorumScript(steps));
    else {
      fs.writeFileSync(s0, quorumScript(steps));
      fs.writeFileSync(s1, mandateScript(steps));
    }
    const a = pages ? headRun(['--relay', url, s0], 'make') : headRun(['make', url, s0], 'make');
    const code = await Promise.race([waitFor(a, /^CODE ([A-Za-z2-9]{6})$/), timeout(20000, 'the room')]);
    if (!code) return { ok: false, why: 'the first seat did not get a room code' };
    if (pages) fs.writeFileSync(s1, pageGuest(code[1]) + mandateScript(steps));
    const b = pages ? headRun(['--relay', url, s1], 'join') : headRun(['join', url, code[1], s1], 'join');
    let cut = null;
    if (cutAt) {
      // seat 1's line is cut once both play: its second connection (the first is the join's own)
      const seen = await Promise.race([waitFor(b, /^T (\d+) /), timeout(60000, 'the war')]);
      void seen;
      await waitFor(b, new RegExp(`^T ${cutAt} `), 60000);
      cut = b.lines.filter((l) => /^T \d+ /.test(l)).length;
      proxy.cut(1);
    }
    const [ea, eb] = await Promise.all([
      Promise.race([a.done, timeout(120000, 'seat 0 ends')]),
      Promise.race([b.done, timeout(120000, 'seat 1 ends')]),
    ]);
    const sa = sums(a), sb = sums(b);
    let same = 0, diff = 0;
    for (const [k, v] of sa) {
      if (!sb.has(k)) continue;
      if (sb.get(k) === v) same++; else diff++;
    }
    const houses = (r) => r.lines.map((l) => l.match(/^SHOW houses (\d+) units (\d+) sand (\d+)$/)).find((m) => m);
    const ha = houses(a), hb = houses(b);
    const lostB = b.lines.some((l) => /^LOST /.test(l));
    const backB = b.lines.some((l) => /^BACK$/.test(l));
    return { ok: true, ea, eb, same, diff, sa, sb, ha, hb, lostB, backB, cutAt: cut, lines: [a.lines, b.lines] };
  } finally {
    await proxy.close();
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

async function main() {
  if (!fs.existsSync(exe)) {
    console.log('no head program at ' + exe + ': run python pc/build.py head first');
    return 2;
  }
  const relay = createRelay({ origins: [] });
  const port = await relay.listen(0);
  try {
    // 1. the duel: both build, both make units, double speed, 300 steps; the sums agree every tenth step
    const pd = await duel(port, STEPS, 0, true);
    if (!pd.ok) check('pages: the room by the pages and a war', false, pd.why);
    else {
      const copied = pd.lines[0].some((l) => /^COPIED [A-Z2-9]{6}$/.test(l));
      check('pages: the room by the pages and a war', pd.ea === 0 && pd.eb === 0 && pd.same > 0 && pd.diff === 0 && copied,
        `${pd.same} sums compared, ${pd.diff} different, exits ${pd.ea} and ${pd.eb}, code copied ${copied}`);
    }
    const d = await duel(port, STEPS, 0);
    if (!d.ok) check('duel', false, d.why);
    else {
      const last = (m) => Math.max(...m.keys());
      check('duel: both seats end with their lines', d.ea === 0 && d.eb === 0, `exit ${d.ea} and ${d.eb}`);
      check('duel: the sums of both seats are equal at every tenth step', d.same > 0 && d.diff === 0,
        `${d.same} compared, ${d.diff} different, last step ${last(d.sa)} and ${last(d.sb)}`);
      check('duel: seat 0 has houses and units', !!d.ha && Number(d.ha[1]) > 0 && Number(d.ha[2]) > 0,
        d.ha ? `houses ${d.ha[1]}, units ${d.ha[2]}, sand ${d.ha[3]}` : 'no SHOW line');
      check('duel: seat 1 has houses and units', !!d.hb && Number(d.hb[1]) > 0 && Number(d.hb[2]) > 0,
        d.hb ? `houses ${d.hb[1]}, units ${d.hb[2]}, sand ${d.hb[3]}` : 'no SHOW line');
      check('duel: the war reached step ' + (STEPS - 10), last(d.sa) >= STEPS - 10 && last(d.sb) >= STEPS - 10,
        `${last(d.sa)} and ${last(d.sb)}`);
    }
    // 2. a line cut in the middle and back: seat 1 is cut after 100 steps, comes back, and the sums still agree
    const c = await duel(port, STEPS, 100);
    if (!c.ok) check('cut: a war with a line cut', false, c.why);
    else {
      check('cut: seat 1 saw its line lost and back', c.lostB && c.backB, `lost ${c.lostB}, back ${c.backB}`);
      check('cut: both seats end, sums still equal', c.ea === 0 && c.eb === 0 && c.same > 0 && c.diff === 0,
        `${c.same} compared, ${c.diff} different, exits ${c.ea} and ${c.eb}`);
    }
    // 3. the refusals: a wrong fingerprint (the relay's words, number 3) and a wrong code (number 4)
    const f = await refusedFingerprint(port);
    check('refused: a wrong fingerprint is refused with number 3', f.type === 130 && f.num === 3, `${f.type} ${f.num} ${f.words}`);
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-two-'));
    try {
      const s = path.join(dir, 'join.txt');
      fs.writeFileSync(s, 'wait 100\nquit\n');
      const url = `ws://127.0.0.1:${port}/relay`;
      const w = headRun(['join', url, 'ZZZZZZ', s], 'wrong code');
      const hit = await Promise.race([waitFor(w, /^REFUSED 4 /), timeout(30000, 'the refusal')]);
      await Promise.race([w.done, timeout(30000, 'the wrong-code program')]);
      check('refused: a wrong code is refused with number 4', !!hit && w.exit === 0, hit ? hit[0] : 'no refusal line');
    } finally {
      fs.rmSync(dir, { recursive: true, force: true });
    }
  } catch (e) {
    check('two', false, e.message);
  } finally {
    await relay.close();
  }
  console.log(failures === 0 ? 'PASS two' : `FAIL two (${failures} checks)`);
  return failures === 0 ? 0 : 1;
}

main().then((code) => process.exit(code), (e) => { console.log('FAIL two: ' + e.message); process.exit(1); });
