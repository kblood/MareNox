// A war for two in the head program over the real line and a relay (docs/MULTIPLAYER.md, step 0.3.0): node pc/test/two.mjs [head program]
//
// Starts relay/server.js on 127.0.0.1 (closed at the end), and a TCP proxy in front of it, so that a test can cut one seat's line. Seat 0
// makes the room with pc/built/head "make", seat 1 joins it with "join CODE"; both play a war of 600 steps at double speed by a script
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
const exe = process.argv.slice(2).find((a) => !a.startsWith('--')) || path.join(ROOT, 'pc', 'built', 'head' + (process.platform === 'win32' ? '.exe' : ''));
const STEPS = 600;                         // 30 s at double speed: both sides have built and made their units by then

const kids = [], runs = [];
process.on('exit', () => { for (const k of kids) if (k.exitCode === null && k.signalCode === null) k.kill(); });

let failures = 0;
// a folder a program still uses (the test failed and it was not ended yet) cannot be removed on Windows: that must not hide the failure
function drop(dir) { try { fs.rmSync(dir, { recursive: true, force: true }); } catch { /* left for the system's own cleaning */ } }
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
      // the program's end of the line goes and the relay is not told (a net that changed): the relay still has the old line when the new one comes
      cutUnseen(i) { pairs[i].client.removeAllListeners('close'); pairs[i].client.unpipe(pairs[i].up); pairs[i].client.destroy(); },
      close: () => new Promise((r) => { for (const p of pairs) { p.client.destroy(); p.up.destroy(); } server.close(() => r()); }),
    }));
  });
}

// ---- the head program: its lines go to a list, the test waits for words in them ----
// each has a folder of its own for its settings: they run at the same time and one of them changes the language
const homes = [];
process.on('exit', () => { for (const d of homes) try { fs.rmSync(d, { recursive: true, force: true }); } catch { /* the program is just ending */ } });
function headRun(args, label, lang = 'da') {
  const home = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-home-'));
  homes.push(home);
  fs.copyFileSync(path.join(path.dirname(exe), 'MARENOX.DAT'), path.join(home, 'MARENOX.DAT'));
  fs.writeFileSync(path.join(home, 'MARENOX.SAV'), `lang ${lang === 'da' ? 1 : 0}\nvol 0\nintro 1\n`);
  const child = spawn(exe, args, { stdio: ['ignore', 'pipe', 'pipe'], env: { ...process.env, NOX_DATA: home } });
  kids.push(child);
  const run = { label, child, out: '', lines: [], exit: null };
  runs.push(run);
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
  return new Promise((_, reject) => { setTimeout(() => reject(new Error(what + ' took longer than ' + ms + ' ms')), ms).unref(); });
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
// Each side builds two houses and makes two units. The script waits for what it needs (the house stands, the sand is there), never for a
// number of pictures that a slow machine may not have had; the war's end is a time both reach.
function quorumScript(steps) {
  const [mx, my] = PANEL(1);             // Quorum's mast (kind 1) is the second cell
  const [hx, hy] = PANEL(3);             // its hive (kind 3) the fourth
  return [
    'until war',
    'wait 10',
    'key +',                              // double speed: the most a war for two runs
    'wait 3',
    `limit ${Math.round(steps / 10) - 8}`,   // a click that missed must not hold the test up: the counts at the end tell it
    `click ${hx} ${hy}`,
    'wait 3',
    'tile 9 4',                           // the hive on the ground
    'until own 1 3',
    `click ${mx} ${my}`,
    'wait 3',
    'tile 6 6',                           // a mast: a house
    'until own 1 1',
    'tile 9 4',                           // the hive: its motes (its first cell)
    'wait 3',
    'click 260 136',
    'until made 1 0',
    'click 260 136',
    'until made 2 0',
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
    `limit ${Math.round(steps / 10) - 8}`,
    `click ${bx} ${by}`,
    'wait 3',
    'tile 22 25',                         // the barracks
    'until own 1 11',
    `click ${px} ${py}`,
    'wait 3',
    'tile 24 24',                         // panels
    'until own 1 9',
    'tile 22 25',                         // the barracks: its units
    'wait 3',
    'click 260 136',
    'until made 1 7',
    'click 260 136',
    'until made 2 7',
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
async function duel(relayPort, steps, cutAt, pages = false, cutBy = null) {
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
      if (cutBy) cutBy(code[1]); else proxy.cut(1);
    }
    const [ea, eb] = await Promise.all([
      Promise.race([a.done, timeout(120000, 'seat 0 ends')]),
      Promise.race([b.done, timeout(120000, 'seat 1 ends')]),
    ]);
    for (const x of [a, b]) if (x.exit !== 0) console.log(`   ${x.label} ended with ${x.exit}, its last lines: ${x.lines.slice(-6).join(' | ')}`);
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
    drop(dir);
  }
}

// side by side against the computer, by the pages: the host picks the kind, the guest pastes the room's link with Ctrl+V. Both are on the
// host's side (Quorum), whatever the relay draws: each of them uses a house of Quorum's. The guest has chosen a unit: the host sees its frame.
function sharedHost(steps) {
  return [
    ...pageHost().split('\n').filter((l) => l && !/^(shot|click 100 118)/.test(l)).flatMap((l) => (l === 'click 100 73' ? ['click 100 82', 'wait 3', l] : [l])),
    `shot ${SHOTS}/room-host-shared.png`,
    'click 100 127',                       // Start the war: one row lower than in a duel (the computer's level)
    ...quorumScript(steps).split('\n').filter((l) => l && l !== 'show' && l !== 'quit' && !/^until time/.test(l)),
    `limit ${Math.round(steps / 10) - 2}`, 'until room chosen', 'wait 3',         // the guest has chosen a unit: its frame is on our map too
    `shot ${SHOTS}/shared-host-partner.png`,
    `until time ${Math.round(steps / 10)}`, 'show', 'quit',
  ].join('\n') + '\n';
}
function sharedGuest(code, steps) {
  const page = pageGuest('').split('\n').filter((l) => l && !/^shot/.test(l));
  const at = page.indexOf('key ENTER');
  page.splice(at, 0, `clip https://example.org/play/#room=${code.toLowerCase()}`, 'hold CTRL', 'key V', 'free CTRL', 'wait 3', `shot ${SHOTS}/join-pasted.png`);
  return [
    ...page,
    'until war', 'wait 10',
    `limit ${Math.round(steps / 10) - 5}`,
    'until own 1 1',                       // the partner's mast stands: we build beside it
    'until sand 80', `click ${PANEL(1)[0]} ${PANEL(1)[1]}`, 'wait 3', 'tile 4 6', 'until own 2 1',   // a house by the guest on the same side
    'key ESC', 'wait 3',
    ...Array(4).fill(['own unit 0', 'wait 40']).flat(),   // it walks: a click may miss it, and a miss leaves the choice as it was
    `shot ${SHOTS}/shared-guest-chosen.png`,
    `until time ${Math.round(steps / 10)}`, 'show', 'quit',
  ].join('\n') + '\n';
}
async function shared(port) {
  const url = `ws://127.0.0.1:${port}/relay`;
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-two-'));
  try {
    const s0 = path.join(dir, 'seat0.txt'), s1 = path.join(dir, 'seat1.txt');
    fs.writeFileSync(s0, sharedHost(STEPS));
    const a = headRun(['--relay', url, s0], 'shared host');
    const code = await Promise.race([waitFor(a, /^CODE ([A-Za-z2-9]{6})$/), timeout(20000, 'the shared room')]);
    if (!code) { check('shared: the room', false, 'no code: ' + a.lines.slice(-4).join(' | ')); return; }
    fs.writeFileSync(s1, sharedGuest(code[1], STEPS));
    const b = headRun(['--relay', url, s1], 'shared guest');
    // a program that fails ends the other one too: nothing waits for a partner that is gone
    for (const [x, y] of [[a, b], [b, a]]) x.done.then((code) => { if (code !== 0 && y.exit === null) y.child.kill(); });
    const [ea, eb] = await Promise.all([a, b].map((x) => Promise.race([x.done, timeout(120000, x.label + ' ends')])));
    const show = (x) => x.lines.filter((l) => /^(SHOW|ORDERS) /.test(l)).join(', ');
    for (const x of [a, b]) if (x.exit !== 0) console.log(`   ${x.label} ended with ${x.exit}, its last lines: ${x.lines.slice(-6).join(' | ')}`);
    const sa = sums(a), sb = sums(b);
    let same = 0, diff = 0;
    for (const [k, v] of sa) if (sb.has(k)) { if (sb.get(k) === v) same++; else diff++; }
    check('shared: the host is told which unit the guest has chosen', a.lines.some((l) => /^PARTNER [1-9]/.test(l)), a.lines.filter((l) => /^PARTNER/.test(l)).join(', '));
    check('shared: both play the host\'s side by the pages, the sums are equal', ea === 0 && eb === 0 && same > 0 && diff === 0 && b.lines.some((l) => /^SHOW houses 4 /.test(l)),
      `${same} compared, ${diff} different; host ${show(a)}; guest ${show(b)}`);
  } finally {
    drop(dir);
  }
}

// the draw turns the corners round: the host (Quorum) begins in the second slot, the guest (Mandate) in the first; each of them has its own
// side's main building on its window when the war begins
async function turned() {
  const relay = createRelay({ origins: [], rand: () => ({ seed: 1234, draw: 0x80000005 }) });
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-two-'));
  try {
    const url = `ws://127.0.0.1:${await relay.listen(0)}/relay`;
    const s0 = path.join(dir, 'seat0.txt'), s1 = path.join(dir, 'seat1.txt');
    const end = (kind) => ['until war', 'wait 10', `check view own ${kind}`, 'until time 15', 'show', 'quit'].join('\n') + '\n';
    const noShots = (t) => t.split('\n').filter((l) => !/^shot/.test(l)).join('\n');
    fs.writeFileSync(s0, noShots(pageHost()) + end(0));
    const a = headRun(['--relay', url, s0], 'turned host');
    const code = await Promise.race([waitFor(a, /^CODE ([A-Za-z2-9]{6})$/), timeout(20000, 'the turned room')]);
    fs.writeFileSync(s1, noShots(pageGuest(code[1])) + end(8));
    const b = headRun(['--relay', url, s1], 'turned guest');
    for (const [x, y] of [[a, b], [b, a]]) x.done.then((c) => { if (c !== 0 && y.exit === null) y.child.kill(); });
    await Promise.all([a, b].map((x) => Promise.race([x.done, timeout(60000, x.label + ' ends')])));
    const sa = sums(a), sb = sums(b);
    const same = [...sa].filter(([k, v]) => sb.get(k) === v).length, diff = [...sa].filter(([k, v]) => sb.has(k) && sb.get(k) !== v).length;
    check('turned: with the corners turned round each has its own side', a.exit === 0 && b.exit === 0 && same > 5 && diff === 0,
      `exits ${a.exit} and ${b.exit}, ${same} sums equal, ${diff} different; ${a.lines.slice(-1)} | ${b.lines.slice(-1)}`);
  } finally {
    await relay.close();
    drop(dir);
  }
}

// a room that lives through what a room can meet: the host waits longer than the relay lets a line be silent; its line is lost twice without
// the relay seeing it (alone, and with a guest that is ready); it picks the guest's side, so the two change sides; and after the war's own
// box no page of words follows
async function roomLife() {
  const relay = createRelay({ origins: [], limits: { IDLE_MS: 3000 }, tickMs: 100, rand: () => ({ seed: 1234, draw: 5 }) });
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-two-'));
  let proxy = null;
  try {
    const port = await relay.listen(0);
    proxy = await proxyTo(port);
    const s0 = path.join(dir, 'seat0.txt'), s1 = path.join(dir, 'seat1.txt');
    const room = () => [...relay.registry.rooms.values()][0];
    const soon = async (f, what) => { for (let i = 0; i < 400; i++) { if (f()) return; await new Promise((ok) => setTimeout(ok, 50)); } throw new Error('never came: ' + what); };
    fs.writeFileSync(s0, ['wait 5', 'click 100 177', 'wait 3', 'click 100 54', 'until room here', 'wait 3',
      'click 100 73', 'until room both', 'wait 50',        // both ready: the line is cut in this second
      'until room both', 'wait 5',                         // back, and it knows that both are ready
      'click 100 100', 'wait 3', `shot ${SHOTS}/room-host-sides.png`,   // your side: the next one, which the guest had
      'click 100 118', 'until war', 'wait 10', 'check view own 8', 'move 0 0',
      'until over', 'wait 30', 'key ENTER', 'wait 30', 'quit'].join('\n') + '\n');
    const a = headRun(['--relay', `ws://127.0.0.1:${proxy.port}/relay`, s0], 'room host');
    const code = await Promise.race([waitFor(a, /^CODE ([A-Za-z2-9]{6})$/), timeout(20000, 'the room')]);
    await new Promise((ok) => setTimeout(ok, 4500));
    const waited = !!room() && a.exit === null && !a.lines.some((l) => /^(LOST|REFUSED|PAGE)/.test(l));
    check('room: a host that waits longer than a silent line may keeps its room', waited, a.lines.slice(-2).join(' | '));
    const first = waited ? room().seats[0].line : null;
    proxy.cutUnseen(0);
    await soon(() => room() && room().seats[0].line && room().seats[0].line !== first, 'the host back, alone');
    fs.writeFileSync(s1, ['wait 5', 'click 100 177', 'wait 3', 'click 100 70', 'wait 3', ...code[1].split('').map((c) => `key ${c}`), 'wait 3', 'key ENTER',
      'until room seated', 'wait 3', 'click 100 73', 'until war', 'wait 10', 'check view own 0', 'move 0 0', 'wait 50',
      'key ESC', 'wait 5', 'key DOWN', 'key DOWN', 'key DOWN', 'key DOWN', 'wait 3', 'key ENTER', 'wait 3', 'key UP', 'key ENTER',     // Give up, Yes
      'until over', 'wait 30', 'key ENTER', 'wait 30', 'quit'].join('\n') + '\n');
    const b = headRun(['--relay', `ws://127.0.0.1:${port}/relay`, s1], 'room guest');
    for (const [x, y] of [[a, b], [b, a]]) x.done.then((c) => { if (c !== 0 && y.exit === null) y.child.kill(); });
    await soon(() => room() && room().seats[0].ready && room().seats[1] && room().seats[1].ready, 'both ready');
    const second = room().seats[0].line;
    second.refuse(24);                   // the relay closes the host's line as silent, and sees it go
    await soon(() => !room() || room().state === 'playing' || (room().seats[0].line && room().seats[0].line !== second), 'the host back, with its guest');
    await Promise.all([a, b].map((x) => Promise.race([x.done, timeout(90000, x.label + ' ends')])));
    const tail = (x) => x.lines.filter((l) => !/^T /.test(l)).slice(-7).join(' | ');
    check('room: two lost lines in the room, the sides changed, and the war is played', a.exit === 0 && b.exit === 0 && a.lines.filter((l) => /^LOST/.test(l)).length === 2,
      `exits ${a.exit} and ${b.exit}; ${tail(a)} || ${tail(b)}`);
    check('room: what happened in the room is not told again in the war', ![a, b].some((x) => x.lines.some((l) => /^OTHER (gone|back)/.test(l))));
    check('room: a war that ended has no page after its box', [a, b].every((x) => x.lines.some((l) => /^END /.test(l)) && !x.lines.some((l) => /^PAGE over/.test(l))), `${tail(a)} || ${tail(b)}`);
  } finally {
    if (proxy) await proxy.close();
    await relay.close();
    drop(dir);
  }
}

// no relay there: the page says so in the player's language, with Back (pictures for the eye)
async function unreachable(lang) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-two-'));
  try {
    const s = path.join(dir, 'over.txt');
    fs.writeFileSync(s, ['wait 5', 'click 100 177', 'wait 3', 'click 100 54', 'until room over', 'wait 10',
      `shot ${SHOTS}/room-over-${lang}.png`, 'quit'].join('\n') + '\n');
    const r = headRun(['--relay', 'ws://127.0.0.1:9/relay', s], 'no relay', lang);
    await Promise.race([r.done, timeout(120000, 'the program without a relay')]);
    check(`no relay (${lang}): the page says so`, r.exit === 0, r.exit === 0 ? '' : r.lines.slice(-4).join(' | '));
  } finally {
    drop(dir);
  }
}

async function main() {
  if (!fs.existsSync(exe)) {
    console.log('no head program at ' + exe + ': run python pc/build.py head first');
    return 2;
  }
  const relay = createRelay({ origins: [], limits: { OPEN_ROOMS_PER_ADDRESS: 20, LINES_PER_ADDRESS: 40 }, rand: () => ({ seed: 1234, draw: 5 }) });
  const port = await relay.listen(0);
  try {
    // 1. the duel: both build, both make units, double speed, 300 steps; the sums agree every tenth step
    //    (the wars are played at the same time, each in its own room of the one relay)
    if (process.argv.includes('--shared-only')) { await shared(port); return failures ? 1 : 0; }
    if (process.argv.includes('--room-only')) { await roomLife(); return failures ? 1 : 0; }
    const [pd, d, c, z] = await Promise.all([duel(port, STEPS, 0, true), duel(port, STEPS, 0), duel(port, STEPS, 100),
      duel(port, STEPS, 100, false, (code) => relay.registry.rooms.get(code).seats[1].line.refuse(24)),
      shared(port), turned(), unreachable('da'), unreachable('en'), roomLife()]);
    if (!pd.ok) check('pages: the room by the pages and a war', false, pd.why);
    else {
      const copied = pd.lines[0].some((l) => /^COPIED [A-Z2-9]{6}$/.test(l));
      check('pages: the room by the pages and a war', pd.ea === 0 && pd.eb === 0 && pd.same > 0 && pd.diff === 0 && copied,
        `${pd.same} sums compared, ${pd.diff} different, exits ${pd.ea} and ${pd.eb}, code copied ${copied}`);
    }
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
    if (!c.ok) check('cut: a war with a line cut', false, c.why);
    else {
      check('cut: seat 1 saw its line lost and back', c.lostB && c.backB, `lost ${c.lostB}, back ${c.backB}`);
      check('cut: both seats end, sums still equal', c.ea === 0 && c.eb === 0 && c.same > 0 && c.diff === 0,
        `${c.same} compared, ${c.diff} different, exits ${c.ea} and ${c.eb}`);
    }
    // a line the relay closes because it was silent too long (24: a computer that slept) is a lost line, not the end of the war
    check('silent: a seat whose line the relay has closed as silent comes back', z.ok && z.lostB && z.backB && z.ea === 0 && z.eb === 0 && z.same > 0 && z.diff === 0,
      z.ok ? `${z.same} compared, ${z.diff} different, exits ${z.ea} and ${z.eb}` : z.why);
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
      drop(dir);
    }
  } catch (e) {
    check('two', false, e.message);
    for (const r of runs) if (r.exit === null) console.log(`   ${r.label} still runs, its last lines: ${r.lines.slice(-6).join(' | ')}`);
  } finally {
    await relay.close();
  }
  console.log(failures === 0 ? 'PASS two' : `FAIL two (${failures} checks)`);
  return failures === 0 ? 0 : 1;
}

main().then((code) => process.exit(code), (e) => { console.log('FAIL two: ' + e.message); process.exit(1); });
