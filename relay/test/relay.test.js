'use strict';
// The relay over real sockets on the loopback address: every test starts its own relay on a free port and
// stops it at the end. The limits are cut down where a test would otherwise wait minutes.
const test = require('node:test');
const assert = require('node:assert/strict');
const http = require('http');
const { createRelay, Line, Bucket } = require('../server');
const ws = require('../ws');
const P = require('../proto');
const { T } = P;
const { Client, helloBody, bundleBody, welcomeOf } = require('./client');

const FAST = { HELLO_MS: 1500, IDLE_MS: 6000 };

async function setup(extra = {}) {
  const logs = [];
  const relay = createRelay(Object.assign({
    tickMs: 50,
    logSink: (s) => logs.push(s),
    origins: ['https://site.test'],
  }, extra, { limits: Object.assign({}, FAST, extra.limits || {}) }));
  const port = await relay.listen(0);
  const made = [];
  const client = (name) => {
    const c = new Client(port, name);
    made.push(c);
    return c;
  };
  const stop = async () => {
    for (const c of made) c.end();
    await relay.close();
  };
  return { relay, port, logs, client, stop };
}

function startBody(settings = 'mission one') {
  return P.msg(T.START, P.u8(0), P.u16(0), P.u32(0), P.u8(0), settings);
}

// Waits for a people message with an event (and a seat, when given).
async function people(c, event, seat) {
  for (;;) {
    const m = await c.type(T.PEOPLE);
    if (m[1] === event && (seat === undefined || m[2] === seat)) return m;
  }
}

// Two people in a Mare Nox room, both ready, war started.
async function mnWar(s, opts = {}) {
  const a = s.client('a');
  await a.open(opts.headers);
  a.send(helloBody({ mode: P.MODE.MAKE }));
  const wa = welcomeOf(await a.type(T.WELCOME));
  const b = s.client('b');
  await b.open(opts.headers);
  b.send(helloBody({ mode: P.MODE.JOIN, code: wa.code }));
  const wb = welcomeOf(await b.type(T.WELCOME));
  await people(a, P.PEOPLE.JOINED, 1);
  a.send(Buffer.from([T.READY, 1]));
  b.send(Buffer.from([T.READY, 1]));
  await people(a, P.PEOPLE.READY, 1);
  a.send(startBody());
  await a.type(T.START_OUT);
  await b.type(T.START_OUT);
  return { a, b, wa, wb };
}

test('health answers with the counts and no address', async () => {
  const s = await setup();
  try {
    await mnWar(s);
    const body = await new Promise((resolve, reject) => {
      http.get('http://127.0.0.1:' + s.port + '/health', (res) => {
        let text = '';
        res.on('data', (d) => { text += d; });
        res.on('end', () => resolve({ status: res.statusCode, text }));
      }).on('error', reject);
    });
    assert.equal(body.status, 200);
    const j = JSON.parse(body.text);
    assert.equal(j.ok, true);
    assert.equal(j.rooms, 1);
    assert.equal(j.lines, 2);
    assert.ok(!/127\.0\.0\.1|::1/.test(body.text));
  } finally {
    await s.stop();
  }
});

test('two people in a Mare Nox room: the bundles of both reach both, in the same order', async () => {
  const s = await setup();
  try {
    const { a, b } = await mnWar(s);
    a.send(bundleBody(0, Buffer.from([1, 2])));
    b.send(bundleBody(0, Buffer.from([3])));
    a.send(bundleBody(1));
    b.send(bundleBody(1));
    const seqA = [];
    const seqB = [];
    for (let i = 0; i < 4; i++) seqA.push(await a.type(T.BUNDLE_OUT));
    for (let i = 0; i < 4; i++) seqB.push(await b.type(T.BUNDLE_OUT));
    assert.deepEqual(seqA.map((m) => m[1]), seqB.map((m) => m[1]), 'the same seat order');
    assert.ok(seqA.every((m, i) => m.equals(seqB[i])), 'the same bytes');
    } finally {
    await s.stop();
  }
});

test('four people in a Salt and Glow room: guests reach the host, the host reaches the guest it names or all', async () => {
  const s = await setup();
  try {
    const host = s.client('host');
    await host.open();
    host.send(helloBody({ mode: P.MODE.MAKE, game: P.GAME.SALT_GLOW }));
    const w = welcomeOf(await host.type(T.WELCOME));
    const guests = [];
    for (let i = 0; i < 3; i++) {
      const g = s.client('g' + i);
      await g.open();
      g.send(helloBody({ mode: P.MODE.JOIN, code: w.code, game: P.GAME.SALT_GLOW }));
      guests.push(g);
    }
    const seats = [];
    for (const g of guests) seats.push(welcomeOf(await g.type(T.WELCOME)).seat);
    assert.deepEqual(seats, [1, 2, 3]);
    const fifth = s.client('g4');
    await fifth.open();
    fifth.send(helloBody({ mode: P.MODE.JOIN, code: w.code, game: P.GAME.SALT_GLOW }));
    assert.equal((await fifth.type(T.REFUSED))[1], 6, 'the room is full');
    guests[0].send(P.msg(T.PASS, P.u8(0), Buffer.from('hi')));
    const toHost = await host.type(T.PASS_OUT);
    assert.deepEqual([...toHost], [T.PASS_OUT, 1, ...Buffer.from('hi')]);
    host.send(P.msg(T.PASS, P.u8(2), Buffer.from('yo')));
    const toGuest = await guests[1].type(T.PASS_OUT);
    assert.deepEqual([...toGuest], [T.PASS_OUT, 0, ...Buffer.from('yo')]);
    host.send(P.msg(T.PASS, P.u8(0xff), Buffer.from('all')));
    for (const g of guests) assert.deepEqual([...(await g.type(T.PASS_OUT))], [T.PASS_OUT, 0, ...Buffer.from('all')]);
  } finally {
    await s.stop();
  }
});

test('a person falls out and comes back: the other is told, the journal brings the orders, the war goes on', async () => {
  const s = await setup();
  try {
    const { a, b, wb } = await mnWar(s);
    a.send(bundleBody(0, Buffer.from([7, 7, 7])));
    await b.type(T.BUNDLE_OUT);
    await a.type(T.BUNDLE_OUT);
    b.end();
    await people(a, P.PEOPLE.GONE, 1);
    const b2 = s.client('b again');
    await b2.open();
    b2.send(helloBody({ mode: P.MODE.BACK, code: wb.code, secret: wb.secret }));
    const back = welcomeOf(await b2.type(T.WELCOME));
    assert.equal(back.seat, 1);
    const records = [];
    let last = 0;
    while (!last) {
      const piece = await b2.type(T.JOURNAL);
      last = piece[3];
      const body = piece.subarray(4);
      let p = 0;
      while (p < body.length) {
        const type = body[p++];
        if (type === 1) { p += 2 + body.readUInt16LE(p); records.push(1); }
        else if (type === 2) { const n = body.readUInt16LE(p + 1); records.push(2); p += 3 + n; }
        else if (type === 3) { records.push(3); p += 1 + 4 * body[p]; }
        else if (type === 4) records.push(4);
        else throw new Error('bad record ' + type);
      }
    }
    assert.deepEqual(records, [1, 2, 3, 4]);
    await people(a, P.PEOPLE.BACK, 1);
    b2.send(bundleBody(0)); // the journal said this seat's next step is 0
    assert.equal((await a.type(T.BUNDLE_OUT))[1], 1, 'the seat plays on from its step');
  } finally {
    await s.stop();
  }
});

// The records of a journal, read from its pieces: each piece is one message (type 134, piece number, last flag, records).
// Returns the pieces' numbers and the records, each as its bytes.
async function journalOf(c) {
  const pieces = [];
  const records = [];
  let last = 0;
  while (!last) {
    const piece = await c.type(T.JOURNAL);
    last = piece[3];
    pieces.push(piece.readUInt16LE(1));
    const body = piece.subarray(4);
    let p = 0;
    while (p < body.length) {
      const t = body[p];
      const size = t === 1 ? 3 + body.readUInt16LE(p + 1) : t === 2 ? 4 + body.readUInt16LE(p + 2)
        : t === 3 ? 2 + 4 * body[p + 1] : t === 4 ? 1 : t === 6 ? 6 : 0;
      if (!size) throw new Error('bad record ' + t);
      records.push(body.subarray(p, p + size));
      p += size;
    }
  }
  return { pieces, records };
}

// Mare Nox war in which seat 1 falls silent after its first bundle. Seat 0 closes it, then loses its own line
// before the answer comes: the closing is then in the journal only, and seat 0 comes back to read it.
async function closedWar(limits) {
  const s = await setup({ limits: Object.assign({ SEAT_SILENT_CLOSE_MS: 200 }, limits) });
  const { a, b, wa } = await mnWar(s);
  a.send(bundleBody(0, Buffer.from([7, 7, 7])));
  b.send(bundleBody(0, Buffer.from([1])));
  a.send(bundleBody(1, Buffer.from([9])));
  a.send(bundleBody(2));
  await new Promise((r) => setTimeout(r, 300));  // seat 1 has sent nothing for 300 ms: more than the 200 ms of the limit
  a.send(Buffer.from([T.CLOSE_SEAT, 1]));
  const closed = await people(a, P.PEOPLE.CLOSED, 1);
  assert.equal(closed[3], 1, 'the closed seat\'s last bundle comes with the message');
  a.end();
  return { s, wa };
}

// Pieces are cut at the edges of the journal's blocks, so small blocks make small pieces in the test.
// The journal the closed seat's partner reads when it comes back: start, the bundles with orders, the closing, progress, end.
const CLOSED_RECORDS = [1, 2, 2, 2, 6, 3, 4];

test('a seat closed in a running war is a journal record 6 at its place, with its seat and its next step', async () => {
  const { s, wa } = await closedWar({});
  try {
    const a2 = s.client('a again');
    await a2.open();
    a2.send(helloBody({ mode: P.MODE.BACK, code: wa.code, secret: wa.secret }));
    assert.equal(welcomeOf(await a2.type(T.WELCOME)).seat, 0);
    const j = await journalOf(a2);
    assert.deepEqual(j.records.map((r) => r[0]), CLOSED_RECORDS);
    assert.deepEqual([...j.records[4]], [6, 1, 1, 0, 0, 0], 'seat 1, from its step 1 on');
    assert.deepEqual([...j.records[5]], [3, 2, 3, 0, 0, 0, 1, 0, 0, 0], 'progress: seat 0 at step 3, seat 1 at step 1');
  } finally {
    await s.stop();
  }
});

test('the closing record stays at its place when the journal is cut into small pieces', async () => {
  const { s, wa } = await closedWar({ JOURNAL_PIECE_MAX: 24, ORDERS_BLOCK: 24 });
  try {
    const a2 = s.client('a again');
    await a2.open();
    a2.send(helloBody({ mode: P.MODE.BACK, code: wa.code, secret: wa.secret }));
    await a2.type(T.WELCOME);
    const j = await journalOf(a2);
    assert.ok(j.pieces.length > 2, 'more than two pieces: ' + j.pieces.length);
    assert.deepEqual(j.pieces, j.pieces.map((_, i) => i), 'the pieces come in order');
    assert.deepEqual(j.records.map((r) => r[0]), CLOSED_RECORDS, 'the same records, cut or not');
    assert.deepEqual([...j.records[4]], [6, 1, 1, 0, 0, 0]);
  } finally {
    await s.stop();
  }
});

test('a secret that is not right is refused, and the line is closed', async () => {
  const s = await setup();
  try {
    const { wa } = await mnWar(s);
    const evil = s.client('evil');
    await evil.open();
    evil.send(helloBody({ mode: P.MODE.BACK, code: wa.code, secret: Buffer.alloc(16, 9) }));
    assert.equal((await evil.type(T.REFUSED))[1], 13);
    await evil.closedSoon();
  } finally {
    await s.stop();
  }
});

test('wrong codes tried one after the other: four, ten times, then five, even with the right one', async () => {
  const s = await setup();
  try {
    const host = s.client('host');
    await host.open();
    host.send(helloBody({ mode: P.MODE.MAKE }));
    const w = welcomeOf(await host.type(T.WELCOME));
    const nums = [];
    for (let i = 0; i < 11; i++) {
      const c = s.client('guess' + i);
      await c.open();
      c.send(helloBody({ mode: P.MODE.JOIN, code: 'ABCDEF' }));
      nums.push((await c.type(T.REFUSED))[1]);
      await c.closedSoon();
    }
    assert.deepEqual(nums, [4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5]);
    const right = s.client('right');
    await right.open();
    right.send(helloBody({ mode: P.MODE.JOIN, code: w.code }));
    assert.equal((await right.type(T.REFUSED))[1], 5);
  } finally {
    await s.stop();
  }
});

test('wrong and cut frames: the first message, the hello, its version, a frame not masked, a text frame, a cut frame', async () => {
  const s = await setup();
  try {
    const first = s.client('first');
    await first.open();
    first.send(bundleBody(0));
    assert.equal((await first.type(T.REFUSED))[1], 16);
    await first.closedSoon();

    const short = s.client('short');
    await short.open();
    short.send(Buffer.concat([P.u8(T.HELLO), Buffer.alloc(31)]));
    assert.equal((await short.type(T.REFUSED))[1], 1);
    await short.closedSoon();

    const old = s.client('old');
    await old.open();
    old.send(helloBody({ mode: P.MODE.MAKE, protocol: 9 }));
    assert.equal((await old.type(T.REFUSED))[1], 2);
    await old.closedSoon();

    const unmasked = s.client('unmasked');
    await unmasked.open();
    unmasked.send(helloBody({ mode: P.MODE.MAKE }));
    await unmasked.type(T.WELCOME);
    unmasked.sendRaw(Buffer.from([0x82, 0x02, 0x00, 0x05]));
    assert.equal((await unmasked.type(T.REFUSED))[1], 16);
    await unmasked.closedSoon();
    assert.equal(unmasked.closeCode, 1002);

    const text = s.client('text');
    await text.open();
    text.sendRaw(ws.encodeFrame(ws.OP.TEXT, Buffer.from('hello'), true));
    await text.closedSoon();
    assert.equal(text.closeCode, 1003);

    const cut = s.client('cut');
    await cut.open();
    cut.sendRaw(Buffer.from([0x82, 0xfe, 0x02]));
    cut.end();
    await new Promise((r) => setTimeout(r, 100));
    const h = await fetchHealth(s.port);
    assert.equal(h.ok, true, 'the relay goes on after a cut frame');
  } finally {
    await s.stop();
  }
});

async function fetchHealth(port) {
  return new Promise((resolve, reject) => {
    http.get('http://127.0.0.1:' + port + '/health', (res) => {
      let text = '';
      res.on('data', (d) => { text += d; });
      res.on('end', () => resolve(JSON.parse(text)));
    }).on('error', reject);
  });
}

test('a flood is cut off, and so is a message too long for a Mare Nox line', async () => {
  const s = await setup();
  try {
    const { a } = await mnWar(s);
    const flood = [];
    for (let i = 0; i < 300; i++) flood.push(ws.encodeFrame(ws.OP.PING, Buffer.alloc(0), true));
    a.socket.write(Buffer.concat(flood));
    const refusal = await a.type(T.REFUSED);
    assert.equal(refusal[1], 18);
    await a.closedSoon();
  } finally {
    await s.stop();
  }
  const t = await setup();
  try {
    const { a } = await mnWar(t);
    a.send(Buffer.concat([P.u8(T.BUNDLE), P.u32(0), P.u8(0), P.u16(600), Buffer.alloc(600)]));
    assert.equal((await a.type(T.REFUSED))[1], 19);
    await a.closedSoon();
  } finally {
    await t.stop();
  }
});

test('a line that sends nothing is closed; a line that never says hello is refused', async () => {
  const s = await setup({ limits: { IDLE_MS: 1000 } });
  try {
    const quiet = s.client('quiet');
    await quiet.open();
    quiet.send(helloBody({ mode: P.MODE.MAKE }));
    await quiet.type(T.WELCOME);
    await quiet.closedSoon(4000);
    const mute = s.client('mute');
    await mute.open();
    assert.equal((await mute.type(T.REFUSED, 4000))[1], 11);
    await mute.closedSoon();
  } finally {
    await s.stop();
  }
});

test('a line that keeps itself alive with pings stays, and a Mare Nox room waits for it', async () => {
  const s = await setup();
  try {
    const c = s.client('pinger');
    await c.open();
    c.send(helloBody({ mode: P.MODE.MAKE }));
    await c.type(T.WELCOME);
    for (let i = 0; i < 6; i++) {
      await new Promise((r) => setTimeout(r, 400));
      c.send(Buffer.from([T.PING]));
      assert.equal((await c.type(T.PONG))[0], T.PONG);
    }
    assert.equal(c.closed, false);
  } finally {
    await s.stop();
  }
});

test('the machine\'s wall clock set back or forward an hour closes no line and gives no line more than its rate', async () => {
  const s = await setup();
  const real = Date.now;
  try {
    const { a, b } = await mnWar(s);
    for (const hour of [3600e3, -3600e3]) {
      Date.now = () => real() + hour;
      await new Promise((r) => setTimeout(r, 200));      // several turns of the relay's clock
      a.send(Buffer.from([T.PING]));
      b.send(Buffer.from([T.PING]));
      await a.type(T.PONG);
      await b.type(T.PONG);
    }
    assert.equal(a.closed || b.closed, false);
  } finally {
    Date.now = real;
    await s.stop();
  }
  const bucket = new Bucket(10, 10, 5000);
  assert.equal(bucket.take(10, 5000), true);
  assert.equal(bucket.take(1, 1000), false, 'a clock that goes back gives nothing');
  assert.equal(bucket.take(1, 1100), true, 'and takes nothing: the rate goes on from there');
});

test('origins: a page from another site is refused; ours and the programs (no page) are let in', async () => {
  const s = await setup();
  try {
    assert.equal(await s.client('evil').open({ Origin: 'https://evil.test' }), '403');
    assert.equal(await s.client('ours').open({ Origin: 'https://site.test' }), '101');
    assert.equal(await s.client('program').open(), '101');
  } finally {
    await s.stop();
  }
});

test('the address of a player is taken from the proxy only when the proxy is trusted', async () => {
  const s = await setup({ trustProxy: true });
  try {
    const held = [];
    for (let i = 0; i < 8; i++) {
      const c = s.client('x' + i);
      assert.equal(await c.open({ 'X-Forwarded-For': '203.0.113.7' }), '101');
      held.push(c);
    }
    assert.equal(await s.client('ninth').open({ 'X-Forwarded-For': '203.0.113.7' }), '429');
    assert.equal(await s.client('other').open({ 'X-Forwarded-For': '203.0.113.8' }), '101');
    const spoof = s.client('spoof');
    assert.equal(await spoof.open({ 'X-Forwarded-For': '198.51.100.1, 203.0.113.7' }), '429', 'the last address is the one Apache wrote');
    for (let i = 0; i < 8; i++) {
      assert.equal(await s.client('six' + i).open({ 'X-Forwarded-For': '2001:db8:1:2::' + (i + 1) }), '101');
    }
    assert.equal(await s.client('six9').open({ 'X-Forwarded-For': '2001:db8:1:2:9::9' }), '429', 'one IPv6 /64 is one address behind Apache too');
    assert.equal(await s.client('six10').open({ 'X-Forwarded-For': '2001:db8:1:3::1' }), '101', 'another /64 is another address');
  } finally {
    await s.stop();
  }
  const t = await setup({ trustProxy: false });
  try {
    for (let i = 0; i < 8; i++) assert.equal(await t.client('y' + i).open({ 'X-Forwarded-For': '10.0.0.' + i }), '101');
    assert.equal(await t.client('z').open({ 'X-Forwarded-For': '10.0.0.99' }), '429', 'without trust every line is the same address');
  } finally {
    await t.stop();
  }
});

test('a thousand rooms over real sockets: each made and left; the count never passes forty', async () => {
  const s = await setup({ trustProxy: true, limits: { HELLO_MS: 3000 } });
  try {
    let most = 0;
    for (let i = 0; i < 1000; i++) {
      const c = s.client('r' + i);
      assert.equal(await c.open({ 'X-Forwarded-For': '10.1.' + (i >> 8) + '.' + (i & 255) }), '101');
      c.send(helloBody({ mode: P.MODE.MAKE }));
      await c.type(T.WELCOME);
      most = Math.max(most, s.relay.registry.rooms.size);
      c.send(Buffer.from([T.LEAVE]));
      await c.closedSoon();
    }
    assert.equal(most, 1);
    assert.equal(s.relay.registry.rooms.size, 0);
  } finally {
    await s.stop();
  }
});

test('nonsense for a while: a random sender in its own room does not reach the others', async () => {
  const s = await setup();
  try {
    const { a, b } = await mnWar(s);
    const junk = s.client('junk');
    await junk.open();
    junk.send(helloBody({ mode: P.MODE.MAKE }));
    await junk.type(T.WELCOME);
    let seed = 99;
    const rnd = (n) => {
      seed = (seed * 1103515245 + 12345) & 0x7fffffff;
      return seed % n;
    };
    for (let i = 0; i < 300; i++) {
      const body = Buffer.alloc(rnd(40));
      for (let k = 0; k < body.length; k++) body[k] = rnd(256);
      junk.send(Buffer.concat([P.u8(rnd(20)), body]));
    }
    await new Promise((r) => setTimeout(r, 300));
    a.send(bundleBody(0, Buffer.from([5])));
    b.send(bundleBody(0));
    assert.equal((await a.type(T.BUNDLE_OUT))[1], 0);
    assert.equal((await b.type(T.BUNDLE_OUT))[1], 0);
    const h = await fetchHealth(s.port);
    assert.equal(h.ok, true);
  } finally {
    await s.stop();
  }
});

test('a clean stop: the rooms end with a reason, the lines close, the port is given back', async () => {
  const s = await setup();
  const { a, b, wa } = await mnWar(s);
  const stopped = s.relay.close();
  const news = await a.type(T.PEOPLE, 4000);
  assert.equal(news[1], P.PEOPLE.OVER);
  assert.equal(news[2], P.ROOM_OVER.RELAY_STOPPING);
  await stopped;
  await a.closedSoon();
  await b.closedSoon();
  await assert.rejects(fetchHealth(s.port));
  void wa;
  for (const c of [a, b]) c.end();
});

test('the log has no address and no room code', async () => {
  const s = await setup();
  let code = null;
  try {
    const { a, b, wa } = await mnWar(s);
    code = wa.code;
    a.send(bundleBody(0));
    await b.type(T.BUNDLE_OUT);
    b.end();
    await people(a, P.PEOPLE.GONE, 1);
    const evil = s.client('evil');
    await evil.open();
    evil.send(helloBody({ mode: P.MODE.JOIN, code: 'ZZZZZZ' }));
    await evil.type(T.REFUSED);
  } finally {
    await s.stop();
  }
  const text = s.logs.join('');
  assert.ok(text.length > 0, 'the log has lines');
  assert.ok(!/\d+\.\d+\.\d+\.\d+/.test(text), 'no address');
  assert.ok(!/::/.test(text), 'no IPv6 address');
  assert.ok(!text.includes(code), 'no room code');
  assert.ok(!text.includes('127.0.0.1'));
});

test('the memory of the lines stays under its limit when a reader does not read (fake socket)', () => {
  const sockets = [];
  const fakeSocket = () => {
    const s = {
      pending: [],
      writes: 0,
      write(frame, cb) { s.pending.push(cb); s.writes++; },
      end(buf) { s.ended = buf; },
      destroy() { s.destroyed = true; },
      setNoDelay() {},
    };
    sockets.push(s);
    return s;
  };
  const relay = createRelay({ limits: { LINE_QUEUE_MAX: 256 * 1024, QUEUE_TOTAL_MAX: 1024 * 1024 }, logSink: () => {} });
  const lines = [];
  for (let i = 0; i < 5; i++) lines.push(new Line(relay, fakeSocket(), 'a' + i, i + 1));
  const body = Buffer.alloc(16 * 1024, 1);
  for (let round = 0; round < 100; round++) {
    for (const l of lines) l.send(body);
  }
  const alive = lines.filter((l) => !l.dead && !l.closing).length;
  assert.ok(relay.queued <= 1024 * 1024, 'all lines together stay under their limit: ' + relay.queued);
  assert.ok(alive < lines.length, 'a line that does not read is cut');
  assert.ok(sockets.some((s) => s.ended && s.ended.includes(Buffer.from([130, 22]))), 'and told why: refusal 22 is sent before the close');
  assert.ok(lines.every((l) => l.inflight + l.heldBytes <= 256 * 1024), 'and no line holds more than its own limit');
  for (const l of lines) l.kill();
  assert.equal(relay.queued, 0, 'and everything is given back when the lines go');
  assert.ok(sockets.some((s) => s.destroyed));
});

test('a reader that reads again is not cut: its bytes are given back as they are written', () => {
  const pendingCbs = [];
  const fake = {
    write(frame, cb) { pendingCbs.push(cb); },
    end() {},
    destroy() {},
    setNoDelay() {},
  };
  const relay = createRelay({ limits: {}, logSink: () => {} });
  const line = new Line(relay, fake, 'a', 1);
  for (let i = 0; i < 40; i++) {
    line.send(Buffer.alloc(8 * 1024, 2));
    while (pendingCbs.length) pendingCbs.shift()();
  }
  assert.equal(line.dead, false);
  assert.equal(relay.queued, 0);
});
