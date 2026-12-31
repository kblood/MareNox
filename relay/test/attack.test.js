'use strict';
// Attacks on the relay, one test each. Every one of them failed on the first version of the relay and
// was mended after that (see the commit messages). Real sockets where the thing is the socket; a fake
// clock and fake lines where only the rooms or the table of addresses are at stake.
const test = require('node:test');
const assert = require('node:assert/strict');
const net = require('net');
const { createRelay, Line } = require('../server');
const { Registry } = require('../rooms');
const { FrameParser } = require('../ws');
const P = require('../proto');
const LIMITS = require('../limits');
const { T } = P;

const MB = 1024 * 1024;
const MINUTE = 60e3;
const wait = (ms) => new Promise((r) => setTimeout(r, ms));

function world(overrides = {}) {
  const clock = { t: 1e12 };
  const reg = new Registry({ limits: Object.assign({}, LIMITS, overrides), now: () => clock.t, log: () => {} });
  return { clock, reg };
}

// A line the registry can talk to: it keeps the welcome (for the code) and the refusals it is given.
function fake(addr) {
  return {
    addr, room: null, seat: null, kind: null, welcome: null, ended: false, refusals: [],
    send(body) { if (body[0] === T.WELCOME) this.welcome = body; },
    say(n) { this.refusals.push(n); },
    refuse(n) { this.refusals.push(n); this.ended = true; },
    end() { this.ended = true; },
    stream() {},
  };
}

function hello(o) {
  return {
    protocol: 1, fingerprint: 7, mode: o.mode, code: o.code || '', secret: Buffer.alloc(16),
    machine: 1, language: 0, pace: 10, game: o.game || 0,
  };
}

const codeOf = (line) => line.welcome.subarray(4, 10).toString('latin1');

// Makes a room with a and joins it with b. Returns the code.
function makeRoom(reg, a, b, game = 0) {
  assert.equal(reg.hello(a, hello({ mode: P.MODE.MAKE, game })), null);
  const code = codeOf(a);
  assert.equal(reg.hello(b, hello({ mode: P.MODE.JOIN, code, game })), null);
  return code;
}

// Frames of a client, as the parser reads them: masked, one piece each.
function clientFrame(op, fin, payload) {
  const key = Buffer.from([1, 2, 3, 4]);
  const head = Buffer.from([(fin ? 0x80 : 0) | op, 0x80 | payload.length, ...key]);
  const out = Buffer.alloc(payload.length);
  for (let i = 0; i < payload.length; i++) out[i] = payload[i] ^ key[i & 3];
  return Buffer.concat([head, out]);
}

test('connections that never say anything are capped, and cut in a few seconds', async () => {
  const relay = createRelay({ logSink: () => {}, tickMs: 50, limits: { HELLO_MS: 3000, PENDING_MAX: 40 } });
  const port = await relay.listen(0);
  const socks = [];
  let closed = 0;
  try {
    for (let i = 0; i < 300; i++) {
      const s = net.connect(port, '127.0.0.1');
      s.on('error', () => {});
      s.on('close', () => closed++);
      socks.push(s);
    }
    await wait(1000);
    const open = 300 - closed;
    assert.ok(open <= 40, 'at most 40 silent connections at once, had ' + open);
    await wait(3500);
    assert.equal(300 - closed, 0, 'silent connections are cut after the hello time');
  } finally {
    for (const s of socks) s.destroy();
    await relay.close();
  }
});

test('connections that keep asking for the health page do not hold the places of the players', async () => {
  const relay = createRelay({ logSink: () => {}, tickMs: 50, limits: { HELLO_MS: 1000, PENDING_MAX: 5 } });
  const port = await relay.listen(0);
  const socks = [];
  const ask = (s) => { if (!s.destroyed) s.write('GET /health HTTP/1.1\r\nHost: x\r\n'); };   // never whole, never silent
  let timer = null;
  try {
    for (let i = 0; i < 5; i++) {
      const s = net.connect(port, '127.0.0.1');
      s.on('error', () => {});
      socks.push(s);
    }
    await wait(100);
    assert.equal(relay.pending, 5);
    socks.forEach(ask);
    timer = setInterval(() => socks.forEach((s) => { if (!s.destroyed) s.write('X-A: b\r\n'); }), 200);
    await wait(1300);
    assert.equal(relay.pending, 0, 'cut after the hello time');
  } finally {
    clearInterval(timer);
    for (const s of socks) s.destroy();
    await relay.close();
  }
});

test('small orders are packed: what a room counts is the memory its blocks take, and it ends when that is used', () => {
  const { reg } = world();
  const a = fake('a');
  const b = fake('b');
  makeRoom(reg, a, b);
  reg.message(a, T.READY, Buffer.from([1]));
  reg.message(b, T.READY, Buffer.from([1]));
  reg.message(a, T.START, Buffer.alloc(8));
  let bundles = 0;
  for (let step = 0; step < 100000 && reg.rooms.size === 1; step++) {
    const body = Buffer.concat([P.u32(step), Buffer.from([0]), P.u16(1), Buffer.from([7])]);
    reg.message(a, T.BUNDLE, body);
    if (reg.rooms.size === 1) reg.message(b, T.BUNDLE, body);
    bundles++;
    if (reg.rooms.size === 1 && step % 1000 === 0) {
      const room = [...reg.rooms.values()][0];
      const taken = room.journal.reduce((n, k) => n + k.buf.buffer.byteLength + LIMITS.ITEM_COST, 0);
      assert.equal(room.journalBytes, taken, 'the room counts something else than its blocks take');
      assert.ok(room.journal.length <= 2 + bundles * 2 * 12 / (LIMITS.ORDERS_BLOCK - 12), 'the blocks are not filled');
    }
  }
  assert.equal(reg.rooms.size, 0, 'the room ended when its space was used');
});

test('a message in a thousand fragments keeps one buffer, not a piece for each fragment', () => {
  const p = new FrameParser(16 * 1024, true);
  p.push(clientFrame(2, false, Buffer.from([7])));
  for (let i = 0; i < 8000; i++) p.push(clientFrame(0, false, Buffer.from([7])));
  assert.ok(!p.parts || p.parts.length <= 1, 'pieces kept for one message: ' + (p.parts && p.parts.length));
  const ev = p.push(clientFrame(0, true, Buffer.from([9])));
  assert.equal(ev.length, 1);
  assert.equal(ev[0].type, 'message');
  assert.equal(ev[0].data.length, 8002, 'and the whole message still reads back in order');
  assert.equal(ev[0].data[0], 7);
  assert.equal(ev[0].data[8001], 9);
});

test('the table of addresses stays small when a crowd of addresses guesses codes', () => {
  const { reg } = world({ WRONG_CODES_ALL_PER_MINUTE: 1e9 });
  for (let i = 0; i < 30000; i++) {
    const line = fake(`10.${(i >> 16) & 255}.${(i >> 8) & 255}.${i & 255}`);
    reg.hello(line, hello({ mode: P.MODE.JOIN, code: 'ZZZZZZ' }));
  }
  assert.ok(reg.addrs.size <= 10000, 'addresses kept: ' + reg.addrs.size);
  assert.equal(reg.hello(fake('192.0.2.1'), hello({ mode: P.MODE.MAKE })), null, 'a new address can still make a room');
});

test('addresses of one IPv6 network (/64) share one allowance of wrong codes', () => {
  const { reg } = world();
  let answered = 0;
  for (let i = 1; i <= 20; i++) {
    const line = fake('2001:db8:1:2::' + i.toString(16));
    if (reg.hello(line, hello({ mode: P.MODE.JOIN, code: 'ZZZZZZ' })) === 4) answered++;
  }
  assert.ok(answered <= LIMITS.WRONG_CODES_PER_MINUTE, 'wrong codes answered from one network: ' + answered);
});

test('wrong codes from a crowd of addresses are capped for everybody in a minute', () => {
  const { reg } = world();
  let answered = 0;
  for (let i = 0; i < 400; i++) {
    const line = fake(`172.16.${i >> 8}.${i & 255}`);
    if (reg.hello(line, hello({ mode: P.MODE.JOIN, code: 'ZZZZZZ' })) === 4) answered++;
  }
  assert.ok(answered <= 300, 'wrong codes answered in one minute: ' + answered);
});

test('two people who never start a war do not hold their room for ever', () => {
  const { reg, clock } = world();
  const a = fake('a');
  const b = fake('b');
  makeRoom(reg, a, b);
  for (let m = 0; m < 60; m++) {
    clock.t += MINUTE;
    reg.tick(clock.t);
  }
  assert.equal(reg.rooms.size, 0, 'the room is still there after an hour');
  assert.equal(a.ended, true);
  assert.equal(b.ended, true);
});

test('a Salt and Glow room with its guests stops after three hours, as a war does', () => {
  const { reg, clock } = world();
  const host = fake('h');
  const guest = fake('g');
  makeRoom(reg, host, guest, 1);
  for (let m = 0; m < 4 * 60; m++) {
    clock.t += MINUTE;
    reg.tick(clock.t);
  }
  assert.equal(reg.rooms.size, 0, 'the room is still there after four hours');
});

test('the queues and the orders together leave room in 150 MB for Node itself (about 57 MB)', () => {
  assert.ok(LIMITS.QUEUE_TOTAL_MAX + LIMITS.ORDERS_TOTAL_MAX <= 40 * MB,
    'queues ' + LIMITS.QUEUE_TOTAL_MAX + ' plus orders ' + LIMITS.ORDERS_TOTAL_MAX);
});

test('small frames to a reader that does not read are cut after a few thousand, not after 250 KB of bytes', () => {
  const sockets = [];
  const fakeSocket = () => {
    const s = { pending: [], frames: 0, write(frame, cb) { s.pending.push(cb); s.frames++; }, end() {}, destroy() {}, setNoDelay() {} };
    sockets.push(s);
    return s;
  };
  const relay = createRelay({ limits: {}, logSink: () => {} });
  const line = new Line(relay, fakeSocket(), 'a', 1);
  const body = Buffer.alloc(10, 3);
  for (let i = 0; i < 50000 && !line.dead && !line.closing; i++) line.send(body);
  assert.ok(sockets[0].frames <= 2500, 'frames held before the line was cut: ' + sockets[0].frames);
});
