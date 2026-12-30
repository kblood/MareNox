// The wire's tests (pc/wire*.c): node pc/test/wire/run.mjs <folder of the built programs> [--tls]
//
// The programs are built by pc/build.py wire: wire_test, wire_fuzz and wire_war in that folder. This script starts what they talk to and
// nothing else: the relay (relay/server.js, on a free port of 127.0.0.1, closed at the end), echo and nonsense servers on 127.0.0.1, and,
// with --tls, servers with certificates made here (openssl) for wss://localhost: a certificate that is trusted, one that is not, and one
// for another name. Every child process is ended by this script when it ends or fails. Nothing is put on disk but a temporary folder for
// the certificates, which is removed at the end. Exit 0 only when every step holds. The relay test is a node WebSocket client (the guest).
import { createRequire } from 'node:module';
import { spawn, spawnSync } from 'node:child_process';
import http from 'node:http';
import https from 'node:https';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

const require = createRequire(import.meta.url);
const ws = require('../../../relay/ws.js');
const { createRelay } = require('../../../relay/server.js');

const args = process.argv.slice(2);
const dir = args.find((a) => !a.startsWith('--'));
const withTls = args.includes('--tls');
if (!dir) {
  console.error('usage: node pc/test/wire/run.mjs <folder with wire_test, wire_fuzz, wire_war> [--tls]');
  process.exit(2);
}
const exe = (name) => path.join(dir, name + (process.platform === 'win32' ? '.exe' : ''));

const kids = [];
process.on('exit', () => { for (const k of kids) if (k.exitCode === null && k.signalCode === null) k.kill(); });

let failures = 0;
const results = [];
function report(name, ok, detail = '') {
  results.push([name, ok]);
  if (!ok) failures++;
  console.log((ok ? 'ok   ' : 'FAIL ') + name + (detail ? ': ' + detail : ''));
}

// runs one wire_test (or other program) to its end: its output, and its exit code
function run(program, argv, env = {}, timeoutMs = 240000) {
  return new Promise((resolve) => {
    const child = spawn(exe(program), argv, { env: { ...process.env, ...env }, stdio: ['ignore', 'pipe', 'pipe'] });
    kids.push(child);
    let out = '';
    child.stdout.on('data', (d) => { out += d; });
    child.stderr.on('data', (d) => { out += d; });
    const timer = setTimeout(() => child.kill(), timeoutMs);
    child.on('exit', (code) => {
      clearTimeout(timer);
      resolve({ code, out });
    });
  });
}

// ---- servers that talk the WebSocket protocol on 127.0.0.1 (or https with a certificate) ----
// mode: echo (every binary message back), or one of the nonsense modes the wire must refuse
function frameText(text) {
  return Buffer.concat([Buffer.from([0x81, text.length]), Buffer.from(text)]);
}

// one frame from the server, unmasked, with its FIN bit as asked (payloads under 126 bytes)
function rawFrame(fin, op, payload) {
  return Buffer.concat([Buffer.from([(fin ? 0x80 : 0) | op, payload.length]), payload]);
}

function answer(mode, req, sock) {
  if (mode === 'silent') return;                                          // never answers: the wire must give up
  if (mode === 'noupgrade') { sock.end('HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nhi'); return; }
  if (mode === 'redirect') { sock.end('HTTP/1.1 302 Found\r\nLocation: ws://127.0.0.1:9/\r\nContent-Length: 0\r\n\r\n'); return; }   // never followed
  if (mode === 'endless') {                                              // a header that never ends
    sock.write('HTTP/1.1 101 Switching Protocols\r\n');
    sock.write('X-Pad: ' + 'a'.repeat(8192) + '\r\n');
    return;
  }
  const key = req.headers['sec-websocket-key'];
  const accept = mode === 'badaccept' ? 'AAAAAAAAAAAAAAAAAAAAAAAAAAA=' : ws.acceptKey(key);
  sock.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ' + accept + '\r\n\r\n');
  if (mode === 'fragment') {                                             // a message in three frames, a ping between them; then our echo
    sock.write(rawFrame(false, 2, Buffer.alloc(50, 0x41)));
    const fp = new ws.FrameParser(1 << 20, true);
    let answered = false;
    sock.on('data', (chunk) => {
      for (const e of fp.push(chunk)) {
        if (e.type === 'message' && !answered) {
          answered = true;
          sock.write(rawFrame(false, 0, Buffer.alloc(30, 0x42)));
          sock.write(rawFrame(true, 9, Buffer.from('p')));
          sock.write(rawFrame(true, 0, Buffer.alloc(20, 0x43)));
          sock.write(ws.encodeFrame(ws.OP.BINARY, e.data, false));
        } else if (e.type === 'close' || e.type === 'error') sock.end();
      }
    });
    sock.on('error', () => {});
    return;
  }
  if (mode === 'masked') { sock.write(ws.encodeFrame(ws.OP.BINARY, Buffer.from('hello'), true)); return; }
  if (mode === 'longframe') { sock.write(Buffer.from([0x82, 0x7f, 0, 0, 1, 0, 0, 0, 0, 0])); return; }  // claims 2^40 bytes
  if (mode === 'text') { sock.write(frameText('hi')); return; }
  if (mode === 'bigmsg') { sock.write(ws.encodeFrame(ws.OP.BINARY, Buffer.alloc(20000, 1), false)); return; }
  if (mode === 'badclose') { sock.write(Buffer.from([0x88, 0x01, 0x41])); return; }   // a close frame of one byte
  if (mode === 'cut') {                                                  // three messages, then the line is just cut (no answer needed)
    for (let i = 0; i < 3; i++) sock.write(ws.encodeFrame(ws.OP.BINARY, Buffer.from('cut ' + i), false));
    setTimeout(() => sock.destroy(), 100);
    sock.on('error', () => {});
    return;
  }
  // echo: every message back, every ping answered
  const parser = new ws.FrameParser(1 << 20, true);
  sock.on('data', (chunk) => {
    for (const e of parser.push(chunk)) {
      if (e.type === 'message') sock.write(ws.encodeFrame(ws.OP.BINARY, e.data, false));
      else if (e.type === 'ping') sock.write(ws.encodeFrame(ws.OP.PONG, e.data, false));
      else if (e.type === 'close' || e.type === 'error') sock.end();
    }
  });
  sock.on('error', () => {});
}

function serve(mode, tls = null) {
  return new Promise((resolve) => {
    const server = tls ? https.createServer(tls, () => {}) : http.createServer((req, res) => { res.writeHead(404); res.end(); });
    // an upgraded socket is no longer the server's own connection: keep them here, so that close ends them all
    const socks = new Set();
    server.on('upgrade', (req, sock) => {
      socks.add(sock);
      sock.on('close', () => socks.delete(sock));
      sock.on('error', () => {});             // the wire may close first: that is the test, not an error here
      answer(mode, req, sock);
    });
    server.on('clientError', (e, sock) => { try { sock.destroy(); } catch (_) { /* gone */ } });
    server.listen(0, '127.0.0.1', () => {
      const port = server.address().port;
      resolve({
        port,
        close: () => new Promise((r) => {
          for (const sock of socks) sock.destroy();
          server.closeAllConnections?.();
          server.close(() => r());
        }),
      });
    });
  });
}

// ---- the relay: a Salt & Glow room; the C host makes it, this script joins as the guest and echoes every pass ----
function readUntil(stream, pattern, ms = 60000) {
  return new Promise((resolve, reject) => {
    let buf = '';
    const timer = setTimeout(() => reject(new Error('no line matching ' + pattern + ' in ' + ms + ' ms')), ms);
    const on = (d) => {
      buf += d;
      const m = buf.match(pattern);
      if (m) { clearTimeout(timer); stream.off('data', on); resolve(m); }
    };
    stream.on('data', on);
  });
}

function openSocket(url) {
  return new Promise((resolve, reject) => {
    const s = new WebSocket(url);
    s.binaryType = 'arraybuffer';
    s.onopen = () => resolve(s);
    s.onerror = () => reject(new Error('the guest could not join the relay'));
  });
}

async function relayHostAndGuest() {
  const relay = createRelay({ origins: [] });
  const port = await relay.listen(0);
  const url = `ws://127.0.0.1:${port}/relay`;
  const host = spawn(exe('wire_test'), ['relay', url], { stdio: ['ignore', 'pipe', 'pipe'] });
  kids.push(host);
  let hostOut = '';
  host.stdout.on('data', (d) => { hostOut += d; });
  host.stderr.on('data', (d) => { hostOut += d; });
  try {
    const [, code] = await readUntil(host.stdout, /CODE ([A-Za-z2-9]{6})\r?\n/);
    const guest = await openSocket(url);
    // hello: protocol 1, fingerprint (as the C program), mode 2 join, code, secret (zero: a new seat), machine, language, pace, game 1
    const hello = Buffer.alloc(34);
    hello[0] = 1;
    hello.writeUInt16LE(1, 1);
    hello.writeUInt32LE(0x4E4F5831, 3);
    hello[7] = 2;
    Buffer.from(code, 'latin1').copy(hello, 8);
    hello[30] = 2;
    hello[31] = 0;
    hello[32] = 10;
    hello[33] = 1;
    guest.send(hello);
    const welcome = await new Promise((resolve, reject) => {
      const t = setTimeout(() => reject(new Error('no welcome for the guest')), 10000);
      guest.onmessage = (e) => { clearTimeout(t); resolve(Buffer.from(e.data)); };
    });
    if (welcome[0] !== 129) throw new Error('the relay did not welcome the guest (' + welcome[0] + ')');
    // JOIN lets the host start: a pass from seat 1 (the guest) to the host (seat 0)
    guest.send(Buffer.concat([Buffer.from([8, 0]), Buffer.from('JOIN')]));
    guest.onmessage = (e) => {
      const m = Buffer.from(e.data);
      if (m[0] !== 136) return;                                          // the relay's other news
      const back = Buffer.concat([Buffer.from([8, 0]), m.subarray(2)]);  // echo the host's bytes unchanged
      guest.send(back);
    };
    const [, status] = await new Promise((resolve, reject) => {
      const t = setTimeout(() => reject(new Error('the host did not end')), 200000);
      host.on('exit', (code) => { clearTimeout(t); resolve([null, code]); });
    });
    guest.close();
    return { ok: status === 0 && /PASS relay/.test(hostOut), detail: hostOut.trim().split('\n').slice(-2).join(' | ') };
  } catch (e) {
    host.kill();
    return { ok: false, detail: e.message + ' | host: ' + hostOut.trim().split('\n').slice(-2).join(' | ') };
  } finally {
    await relay.close();
  }
}

async function relayGone() {
  const relay = createRelay({ origins: [] });
  const port = await relay.listen(0);
  const host = spawn(exe('wire_test'), ['gone', `ws://127.0.0.1:${port}/relay`], { stdio: ['ignore', 'pipe', 'pipe'] });
  kids.push(host);
  let out = '';
  host.stdout.on('data', (d) => { out += d; });
  try {
    await readUntil(host.stdout, /CODE [A-Za-z2-9]{6}\r?\n/);
    await relay.close();                                                  // the relay goes away
    const [code] = await new Promise((resolve) => host.on('exit', (c) => resolve([c])));
    return { ok: code === 0 && /LOST \S/.test(out), detail: out.trim().split('\n').pop() };
  } catch (e) {
    host.kill();
    return { ok: false, detail: e.message };
  }
}

// ---- two seats of a war over the real wire and the real relay: one engine process each (wire_war.c). Seat 0 makes the room, seat 1
// joins by its code; both print the sum of every step, and the sums of the two must be the same at every step they both ran ----
function exitOf(child) {
  return new Promise((resolve) => child.on('exit', (code) => resolve(code)));
}

function sumsOf(out) {
  const m = new Map();
  let end = null;
  for (const line of out.split(/\r?\n/)) {
    const t = line.match(/^T (\d+) ([0-9a-f]{8})$/);
    if (t) m.set(Number(t[1]), t[2]);
    const e = line.match(/^END (\d+) ([0-9a-f]{8})$/);
    if (e) end = e;
  }
  return { m, end };
}

async function warTwo(steps) {
  const relay = createRelay({ origins: [] });
  const port = await relay.listen(0);
  const url = `ws://127.0.0.1:${port}/relay`;
  const a = spawn(exe('wire_war'), ['make', url, '1', String(steps)], { stdio: ['ignore', 'pipe', 'pipe'] });
  const b = { child: null };
  kids.push(a);
  const exitA = exitOf(a);                          // attached now: a seat that ends early must not be missed
  let outA = '';
  let outB = '';
  a.stdout.on('data', (d) => { outA += d; });
  a.stderr.on('data', (d) => { outA += d; });
  try {
    const [, code] = await readUntil(a.stdout, /CODE ([A-Za-z2-9]{6})\r?\n/, 20000);
    b.child = spawn(exe('wire_war'), ['join', url, code, '2', String(steps)], { stdio: ['ignore', 'pipe', 'pipe'] });
    kids.push(b.child);
    b.child.stdout.on('data', (d) => { outB += d; });
    b.child.stderr.on('data', (d) => { outB += d; });
    const exitB = exitOf(b.child);
    const exits = await Promise.race([
      Promise.all([exitA, exitB]),
      new Promise((_, reject) => setTimeout(() => reject(new Error('the two seats took too long')), 150000)),
    ]);
    const A = sumsOf(outA);
    const B = sumsOf(outB);
    let common = 0;
    let differ = null;
    for (const [st, h] of A.m) {
      if (!B.m.has(st)) continue;
      common++;
      if (B.m.get(st) !== h && differ === null) differ = st;
    }
    const ok = exits.every((c) => c === 0) && A.end && B.end && Number(A.end[1]) >= steps && Number(B.end[1]) >= steps &&
      differ === null && common >= steps;
    const detail = ok ? `${common} steps the same on both, end ${A.end[2]}` : `exits ${exits}, common ${common}, differ at ${differ}, ` +
      `${(outA + outB).trim().split('\n').filter((l) => /FAIL/.test(l)).join(' / ') || 'no FAIL line'}`;
    return { ok: !!ok, detail };
  } catch (e) {
    return { ok: false, detail: e.message + ' ' + outA.split('\n').slice(-3).join(' / ') };
  } finally {
    a.kill();
    if (b.child) b.child.kill();
    await relay.close();
  }
}

// ---- TLS: certificates made here: a CA (trusted through SSL_CERT_FILE), a server for localhost, one for another name ----
function makeCerts(tmp) {
  const sh = (cmd, argv) => {
    const r = spawnSync(cmd, argv, { cwd: tmp, encoding: 'utf8' });
    if (r.status !== 0) throw new Error(cmd + ' ' + argv.join(' ') + ': ' + (r.stderr || r.stdout));
  };
  sh('openssl', ['req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-keyout', 'ca.key', '-out', 'ca.pem', '-days', '2',
    '-subj', '/CN=wire-test-ca', '-addext', 'basicConstraints=critical,CA:TRUE', '-addext', 'keyUsage=critical,keyCertSign,cRLSign']);
  for (const [name, san] of [['srv', 'DNS:localhost'], ['bad', 'DNS:other.test']]) {
    fs.writeFileSync(path.join(tmp, name + '.ext'), 'subjectAltName=' + san + '\n');
    sh('openssl', ['req', '-newkey', 'rsa:2048', '-nodes', '-keyout', name + '.key', '-out', name + '.csr', '-subj', '/CN=' + san.slice(4)]);
    sh('openssl', ['x509', '-req', '-in', name + '.csr', '-CA', 'ca.pem', '-CAkey', 'ca.key', '-CAcreateserial', '-out', name + '.pem',
      '-days', '2', '-extfile', name + '.ext']);
  }
  fs.writeFileSync(path.join(tmp, 'empty.pem'), '');
  const read = (f) => fs.readFileSync(path.join(tmp, f));
  return {
    ca: path.join(tmp, 'ca.pem'),
    empty: path.join(tmp, 'empty.pem'),
    srv: { key: read('srv.key'), cert: read('srv.pem') },
    bad: { key: read('bad.key'), cert: read('bad.pem') },
  };
}

// ---- the run ----
async function main() {
  console.log('wire tests: ' + dir);
  // 1. the framing and the handshake against known answers and 200000 mutated streams (no sockets)
  const fuzz = await run('wire_fuzz', ['200000']);
  report('fuzz: ws framing and the handshake, 200000 mutated streams', fuzz.code === 0, fuzz.out.trim().split('\n').pop());

  // 2. the wire's own rules: refused addresses, nothing opened
  const refused = await run('wire_test', ['refused']);
  report('refused: a plain ws:// to another host, a bad address', refused.code === 0, refused.out.trim());

  // 3. echo: every size and 1000 random ones, byte for byte, on a plain line to 127.0.0.1
  const echo = await serve('echo');
  const e = await run('wire_test', ['echo', `ws://127.0.0.1:${echo.port}/`]);
  report('echo: every size up to the largest, and 1000 random sizes', e.code === 0, e.out.trim().split('\n').pop());
  await echo.close();

  // 3b. a message in three frames with a ping between, and our own message sent while it is read: joined, then the echo
  const frag = await serve('fragment');
  const fr = await run('wire_test', ['fragment', `ws://127.0.0.1:${frag.port}/`]);
  report('fragment: a message in three frames, a ping between, our message sent meanwhile', fr.code === 0 && /PASS fragment/.test(fr.out), fr.out.trim().split('\n').pop());
  await frag.close();

  // 4. nonsense from the server: each one ends the line with a reason, and nothing else happens
  for (const mode of ['badaccept', 'masked', 'longframe', 'text', 'bigmsg', 'badclose', 'endless', 'noupgrade', 'redirect', 'silent']) {
    const s = await serve(mode);
    const r = await run('wire_test', ['lost', `ws://127.0.0.1:${s.port}/`]);
    report('nonsense (' + mode + '): the line is refused with a reason', r.code === 0 && /LOST \S/.test(r.out), r.out.trim().split('\n').pop());
    await s.close();
  }

  // 5. a line cut by the other end, in the middle of the echo
  const cut = await serve('cut');
  const c = await run('wire_test', ['lost', `ws://127.0.0.1:${cut.port}/`]);
  report('cut: a line cut after three messages is lost with a reason', c.code === 0 && /LOST \S/.test(c.out), c.out.trim().split('\n').pop());
  await cut.close();

  // 6. the relay: a Salt & Glow room, pass messages of many sizes each way, and a guest that echoes them
  if (!args.includes('--no-relay')) {
    const r = await relayHostAndGuest();
    report('relay: pass messages of all sizes through the real relay, 1000 in a row', r.ok, r.detail);
    const g = await relayGone();
    report('relay gone: the line is lost with a reason when the relay goes away', g.ok, g.detail);
  }

  // 7. TLS (Linux, with OpenSSL): a trusted certificate, an untrusted one, a certificate for another name
  if (withTls) {
    const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'wire-tls-'));
    try {
      const certs = makeCerts(tmp);
      const trusted = await serve('echo', certs.srv);
      const wrongName = await serve('echo', certs.bad);
      const env = { SSL_CERT_FILE: certs.ca };
      const t1 = await run('wire_test', ['echo', `wss://localhost:${trusted.port}/`], env);
      report('tls: a certificate the store trusts, for the name asked: echo works', t1.code === 0, t1.out.trim().split('\n').pop());
      const t2 = await run('wire_test', ['lost', `wss://localhost:${trusted.port}/`], { SSL_CERT_FILE: certs.empty });
      report('tls: a certificate the store does not trust is refused', t2.code === 0 && /LOST \S/.test(t2.out), t2.out.trim().split('\n').pop());
      const t3 = await run('wire_test', ['lost', `wss://localhost:${wrongName.port}/`], env);
      report('tls: a certificate for another name is refused', t3.code === 0 && /LOST \S/.test(t3.out), t3.out.trim().split('\n').pop());
      await trusted.close();
      await wrongName.close();
    } finally {
      fs.rmSync(tmp, { recursive: true, force: true });
    }
  }

  // 8. two seats of a war, two wires, one real relay: the sums of every step are the same on both
  const war = await warTwo(120);
  report('war: two seats, two wires, one relay: the sums of every step are the same', war.ok, war.detail);

  const failed = results.filter(([, ok]) => !ok).map(([n]) => n);
  console.log('verdict: ' + (failures ? 'FAIL (' + failed.length + ' of ' + results.length + ')' : 'PASS, ' + results.length + ' checks'));
  process.exitCode = failures ? 1 : 0;
}

process.on('uncaughtException', (e) => { console.error('wire tests: FAIL ' + e.message); process.exit(1); });
main().catch((e) => {
  console.error('wire tests: FAIL ' + e.message);
  process.exitCode = 1;
});
