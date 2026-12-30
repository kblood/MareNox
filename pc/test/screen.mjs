// The war together's screen on the PC (docs/MULTIPLAYER.md, step 3): node pc/test/screen.mjs [head program]
//
// Two head programs play one war through a relay on 127.0.0.1 (closed at the end). Seat 0 makes the room, seat 1 joins it. Seat 1 is the
// second slot: its first building must be on its window when the war begins (point 1). Seat 0 opens the war menu with Esc, pauses, goes on,
// opens the menu again and gives up (asks first, Yes). Seat 1 looks at the middle of the map with Alt held and a click (point 5). The
// lines the screen prints (OTHER, LOOK, RESULT) must show that each thing happened on both seats, and the sums must agree every tenth step.
// Pictures are written to test-results/pc (read them by eye). Every process is ended by this script. Exit 0 only when every check holds.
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
const SHOTS = path.join(ROOT, 'test-results', 'pc');
fs.mkdirSync(SHOTS, { recursive: true });

const kids = [];
process.on('exit', () => { for (const k of kids) if (k.exitCode === null && k.signalCode === null) k.kill(); });

let failures = 0;
function check(name, ok, detail = '') {
  if (!ok) failures++;
  console.log((ok ? 'ok   ' : 'FAIL ') + name + (detail ? ': ' + detail : ''));
}

// the head program: its lines go to a list; the test waits for words in them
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

// waits until a line matching the pattern is in the output (or the program ends first); returns the match or null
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

// the sums a program printed every tenth step: step -> hex
function sums(run) {
  const m = new Map();
  for (const l of run.lines) {
    const t = l.match(/^T (\d+) ([0-9a-f]{8})$/);
    if (t) m.set(Number(t[1]), t[2]);
  }
  return m;
}

// the screen's lines: the words that came, in order
function has(run, pattern) {
  return run.lines.some((l) => pattern.test(l));
}

// the host: makes the room; the war menu opens with Esc, pauses, goes on, opens again and gives up (asks: Yes is one step up from No)
function hostScript() {
  return [
    'until war',
    'wait 20',
    `shot ${SHOTS}/screen-host-war.png`,
    'move 0 0',                           // the pointer off the menu: a hover would pick its row
    'key ESC',                            // the war menu (nothing chosen)
    'wait 5',
    `shot ${SHOTS}/screen-host-menu.png`,
    'key ENTER',                          // the first row: Pause
    'wait 150',                           // three seconds: a war that went on would have given three sums
    'key ESC',                            // paused: the first row is Go on
    'wait 5',
    'key ENTER',
    'wait 150',
    'key ESC',                            // menu again: rows Pause, Offer a draw, Speed x1, Speed x2, Give up, Leave, Back
    'wait 5',
    'key DOWN',
    'key DOWN',
    'key DOWN',
    'key DOWN',                           // Give up
    'wait 3',
    'key ENTER',                          // asks: No is highlighted
    'wait 3',
    `shot ${SHOTS}/screen-host-ask.png`,
    'key UP',                             // Yes
    'key ENTER',
    'wait 30',
    `shot ${SHOTS}/screen-host-end.png`,
    'key ENTER',                          // the end's box: back
    'wait 5',
    'quit',
  ].join('\n') + '\n';
}

// the guest: its own core must be on its window when the war begins (slot 1, point 1); then Alt held and a click on the middle of the map
function guestScript() {
  return [
    'until war',
    'wait 10',
    'check view own 8',                   // our main building (the Mandate's landing, kind 8) is on the window: slot 1 is the Mandate here
    `shot ${SHOTS}/screen-guest-start.png`,
    'hold ALT',
    'click 120 104',                      // the middle of the map window: a look
    'free ALT',
    'wait 20',
    `shot ${SHOTS}/screen-guest-look.png`,
    'wait 550',
    `shot ${SHOTS}/screen-guest-end.png`,
    'key ENTER',
    'wait 5',
    'quit',
  ].join('\n') + '\n';
}

// a TCP proxy in front of the relay: the guest's line can be cut, and no new connection is let through for some milliseconds
function proxyTo(port) {
  const pairs = [];
  let blockedUntil = 0;
  const server = net.createServer((client) => {
    if (Date.now() < blockedUntil) { client.destroy(); return; }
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
      cutLast(ms) {
        const p = pairs[pairs.length - 1];
        blockedUntil = Date.now() + ms;
        if (p) { p.client.destroy(); p.up.destroy(); }
      },
      close: () => new Promise((r) => { for (const p of pairs) { p.client.destroy(); p.up.destroy(); } server.close(() => r()); }),
    }));
  });
}

// the host of the wait: the war stands still after the guest's line is cut; the host waits for the choice box (its test word), keeps the
// first row (go on waiting), sees the guest back, and gives up at the end
function waitHostScript() {
  return [
    'until war',
    'wait 20',
    'move 0 0',
    'until waitbox',                       // the box after ten seconds of standing still
    `shot ${SHOTS}/screen-host-choices.png`,
    'key ENTER',                           // Go on waiting (the first row)
    'until room here',                     // the guest's line is back
    'wait 60',
    `shot ${SHOTS}/screen-host-back.png`,
    'quit',
  ].join('\n') + '\n';
}
function waitGuestScript() {
  return [
    'until war',
    'wait 1100',                           // 22 s: longer than the cut and the host's last look
    'key ENTER',
    'wait 5',
    'quit',
  ].join('\n') + '\n';
}

// a war in which the guest's line is cut at step 20 and held shut for 14 s: the host shows the wait line, the choices after ten seconds,
// goes on waiting, sees the guest back and the war goes on to the host's give up
async function waitScenario(relayPort) {
  const proxy = await proxyTo(relayPort);
  let a = null, b = null;
  const url = `ws://127.0.0.1:${proxy.port}/relay`;
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-wait-'));
  try {
    const s0 = path.join(dir, 'host.txt');
    const s1 = path.join(dir, 'guest.txt');
    fs.writeFileSync(s0, waitHostScript());
    fs.writeFileSync(s1, waitGuestScript());
    a = headRun(['make', url, s0], 'host');
    const code = await Promise.race([waitFor(a, /^CODE ([A-Za-z2-9]{6})$/), timeout(20000, 'the room')]);
    if (!code) throw new Error('the host got no room code');
    b = headRun(['join', url, code[1], s1], 'guest');
    const cut = await Promise.race([waitFor(a, /^T 20 /), timeout(60000, 'step 20')]);
    if (!cut) throw new Error('no step 20 on the host');
    proxy.cutLast(14000);
    const [ea, eb] = await Promise.all([
      Promise.race([a.done, timeout(150000, 'the host ends')]),
      Promise.race([b.done, timeout(150000, 'the guest ends')]),
    ]);
    check('wait: the host ends with exit 0 (it quits after its wait)', ea === 0, `exit ${ea}`);
    const gone = a.lines.findIndex((l) => l === 'OTHER gone');
    const box = a.lines.findIndex((l) => l === 'WAIT box');
    const back = a.lines.findIndex((l) => l === 'OTHER back');
    check('point 2: the host saw the other gone, then the choices, then the other back',
      gone >= 0 && box > gone && back > box, `gone ${gone}, box ${box}, back ${back}`);
    check('point 2: going on waiting was chosen (no computer, no leave)', has(a, /^WAIT go_on$/) && !has(a, /^WAIT (computer|leave)$/));
    const sa = sums(a), sb = sums(b);
    let same = 0, diff = 0;
    for (const [k, v] of sa) {
      if (!sb.has(k)) continue;
      if (sb.get(k) === v) same++; else diff++;
    }
    check('wait: the sums agree after the guest came back', same > 0 && diff === 0, `${same} compared, ${diff} different`);
  } catch (e) {
    check('wait', false, e.message);
    for (const r of [a, b]) if (r) console.log(`  ${r.label} tail: ${r.lines.filter((l) => !/^\d{4}-/.test(l)).slice(-25).join(' | ')}`);
    for (const r of [a, b]) if (r && r.exit === null) r.child.kill();
  } finally {
    await proxy.close();
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

async function main() {
  const relay = createRelay({ origins: [] });
  const port = await relay.listen(0);
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'mn-screen-'));
  try {
    const url = `ws://127.0.0.1:${port}/relay`;
    const s0 = path.join(dir, 'host.txt');
    const s1 = path.join(dir, 'guest.txt');
    fs.writeFileSync(s0, hostScript());
    fs.writeFileSync(s1, guestScript());
    const a = headRun(['make', url, s0], 'host');
    const code = await Promise.race([waitFor(a, /^CODE ([A-Za-z2-9]{6})$/), timeout(20000, 'the room')]);
    if (!code) throw new Error('the host got no room code');
    const b = headRun(['join', url, code[1], s1], 'guest');
    const [ea, eb] = await Promise.all([
      Promise.race([a.done, timeout(150000, 'the host ends')]),
      Promise.race([b.done, timeout(150000, 'the guest ends')]),
    ]);
    check('screen: both programs end with exit 0', ea === 0 && eb === 0, `exits ${ea} and ${eb}`);
    if (ea !== 0 || eb !== 0 || process.env.SCREEN_LOG) {       // the last lines of each program: what it said before it ended
      for (const r of [a, b]) console.log(`  ${r.label} tail: ${r.lines.filter((l) => !/^\d{4}-/.test(l)).slice(-40).join(' | ')}`);
    }
    check('point 1: slot 1 starts with its main building on the window (check view own 8 passed)', eb === 0, `guest exit ${eb}`);

    const sa = sums(a), sb = sums(b);
    let same = 0, diff = 0;
    for (const [k, v] of sa) {
      if (!sb.has(k)) continue;
      if (sb.get(k) === v) same++; else diff++;
    }
    check('screen: the sums agree every tenth step', same > 0 && diff === 0, `${same} compared, ${diff} different`);

    // point 3: the menu's pause reached the other seat (it prints the other's pause), and the resume after it
    check('point 3: the menu\'s pause reached the other seat', has(b, /^OTHER paused$/), 'guest lines with OTHER');
    check('point 3: going on after the pause reached the other seat', has(b, /^OTHER resumed$/));
    // the pause holds the war: no sum is printed between the other's pause and its going on (the engine prints none while paused; the step of the pause itself may be a tenth one)
    const pi = b.lines.findIndex((l) => l === 'OTHER paused'), ri = b.lines.findIndex((l) => l === 'OTHER resumed');
    const held = pi >= 0 && ri > pi ? b.lines.slice(pi, ri).filter((l) => /^T \d+ /.test(l)).length : -1;
    check('point 3: the war stood still while paused', pi >= 0 && ri > pi && held >= 0 && held <= 1, `sums between pause and go on: ${held}`);
    // point 4 (gave up): the other seat's end is "you win", the giver's is "you gave up"
    check('point 3: give up (asked, Yes) reached the other seat', has(b, /^OTHER gave up$/));
    check('point 4: the giver\'s end is "I gave up"', has(a, /^RESULT i_gave_up$/));
    check('point 4: the other\'s end is "the other gave up"', has(b, /^RESULT other_gave_up$/));
    // point 5: a look of one seat is shown on both (the same tile in both lines)
    const la = a.lines.find((l) => /^LOOK \d+ \d+$/.test(l));
    const lb = b.lines.find((l) => /^LOOK \d+ \d+$/.test(l));
    check('point 5: a look (Alt and a click) is seen on both seats', !!la && la === lb, `host "${la}", guest "${lb}"`);
    await waitScenario(port);
  } catch (e) {
    check('screen', false, e.message);
  } finally {
    await relay.close();
    fs.rmSync(dir, { recursive: true, force: true });
  }
  console.log(failures === 0 ? 'PASS screen' : `FAIL screen (${failures} checks)`);
  return failures === 0 ? 0 : 1;
}

main().then((code) => process.exit(code), (e) => { console.log('FAIL screen: ' + e.message); process.exit(1); });
