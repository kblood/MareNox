'use strict';
// The rooms, with fake lines and a fake clock: the time limits run in a blink.
const test = require('node:test');
const assert = require('node:assert/strict');
const P = require('../proto');
const LIMITS = require('../limits');
const { Registry, journalBodies } = require('../rooms');

const { T } = P;
const MINUTE = 60e3;
const HOUR = 3600e3;

// Welcome body: type 1, protocol 2, seat 1, code 6, secret 16. So the code is at 4 and the secret at 10.
const codeOf = (line) => line.welcome.subarray(4, 10).toString('latin1');
const secretOf = (line) => Buffer.from(line.welcome.subarray(10, 26));

function makeWorld(overrides = {}) {
  const clock = { t: 1e12 };
  const reg = new Registry({ limits: Object.assign({}, LIMITS, overrides), now: () => clock.t, log: () => {} });
  return { clock, reg };
}

// A line that keeps what it is sent (all of it when keep is set; only the count otherwise).
function fakeLine(addr, keep = true) {
  return {
    addr,
    keep,
    count: 0,
    sent: [],
    said: [],
    refusals: [],
    ended: false,
    room: null,
    seat: null,
    kind: null,
    welcome: null,
    send(body) {
      this.count++;
      if (body[0] === T.WELCOME) this.welcome = body;
      if (this.keep) this.sent.push(body);
    },
    say(num) {
      this.said.push(num);
      this.send(P.refused(num));
    },
    refuse(num) {
      this.refusals.push(num);
      this.say(num);
      this.ended = true;
    },
    end() {
      this.ended = true;
    },
    stream(iterable) {
      for (const body of iterable) this.send(body);
    },
    take() {
      const out = this.sent;
      this.sent = [];
      return out;
    },
  };
}

function hello({ mode, code = '', secret = Buffer.alloc(16), game, fp = 7, pace = 10, protocol = 1, machine = 1 }) {
  const parts = [P.u16(protocol), P.u32(fp), P.u8(mode), Buffer.from(code.padEnd(6, '\0'), 'latin1'), secret,
    P.u8(machine), P.u8(0), P.u8(pace)];
  if (game !== undefined) parts.push(P.u8(game));
  return P.parseHello(Buffer.concat(parts));
}

const MAKE = (o = {}) => hello(Object.assign({ mode: P.MODE.MAKE }, o));
const JOIN = (code, o = {}) => hello(Object.assign({ mode: P.MODE.JOIN, code }, o));
const BACK = (code, secret, o = {}) => hello(Object.assign({ mode: P.MODE.BACK, code, secret }, o));

function bundle(step, orders = Buffer.alloc(0), flags = 0) {
  return Buffer.concat([P.u32(step), P.u8(flags), P.u16(orders.length), orders]);
}

function startBody(flags = 0, seed = 0, draw = 0, pace = 0, settings = Buffer.from('mission 1 easy')) {
  return Buffer.concat([P.u8(flags), P.u16(seed), P.u32(draw), P.u8(pace), settings]);
}

// Makes a room with two people, both ready. Returns the code and both seats' secrets.
function fullRoom(reg, a, b, opts = {}) {
  assert.equal(reg.hello(a, MAKE(opts.make)), null);
  const code = codeOf(a);
  const secretA = secretOf(a);
  assert.equal(reg.hello(b, JOIN(code, opts.join)), null);
  const secretB = secretOf(b);
  reg.message(a, T.READY, Buffer.from([1]));
  reg.message(b, T.READY, Buffer.from([1]));
  a.take();
  b.take();
  return { code, secretA, secretB };
}

// A full room, started. Both lines are emptied after the start.
function startedRoom(reg, a, b, opts = {}) {
  const r = fullRoom(reg, a, b, opts);
  reg.message(a, T.START, startBody());
  a.take();
  b.take();
  return r;
}

// The records of a journal piece (the bytes after the piece number and the last flag).
function readRecords(buf) {
  const out = [];
  let p = 0;
  while (p < buf.length) {
    const type = buf[p++];
    if (type === 1) {
      const n = buf.readUInt16LE(p);
      out.push({ type, body: buf.subarray(p + 2, p + 2 + n) });
      p += 2 + n;
    } else if (type === 2) {
      const n = buf.readUInt16LE(p + 1);
      out.push({ type, seat: buf[p], body: buf.subarray(p + 3, p + 3 + n) });
      p += 3 + n;
    } else if (type === 3) {
      const count = buf[p++];
      const steps = [];
      for (let i = 0; i < count; i++) {
        steps.push(buf.readUInt32LE(p));
        p += 4;
      }
      out.push({ type, steps });
    } else {
      out.push({ type });
      if (type !== 4) throw new Error('unknown record ' + type);
    }
  }
  return out;
}

test('a room is made and a second person joins it; a third is refused', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  const c = fakeLine('c');
  assert.equal(reg.hello(a, MAKE()), null);
  assert.equal(a.sent[0][0], T.WELCOME);
  assert.equal(a.sent[0].length, 1 + 2 + 1 + 6 + 16);
  const code = codeOf(a);
  assert.ok(P.validCode(code));
  assert.equal(reg.hello(b, JOIN(code)), null);
  assert.equal(a.sent.at(-1)[0], T.PEOPLE);
  assert.equal(a.sent.at(-1)[1], P.PEOPLE.JOINED);
  assert.equal(reg.hello(c, JOIN(code)), 6);
  assert.equal(reg.rooms.get(code).state, 'full');
});

test('a wrong code is refused and counted; codes come from the 32 signs only', () => {
  const { reg } = makeWorld();
  reg.hello(fakeLine('a'), MAKE());
  assert.equal(reg.hello(fakeLine('x'), JOIN('ZZZZZZ')), 4);
  assert.equal(reg.hello(fakeLine('x'), JOIN('0OIL10')), 4);
  assert.equal(reg.hello(fakeLine('x'), JOIN('')), 4);
  for (const ch of P.CODE_CHARS) assert.ok(!'01IO'.includes(ch));
  assert.equal(P.CODE_CHARS.length, 32);
});

test('wrong codes one after the other: ten a minute, then refused even with the right one', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  reg.hello(a, MAKE());
  const code = codeOf(a);
  const bad = fakeLine('evil');
  const refused = [];
  for (let i = 0; i < 12; i++) refused.push(reg.hello(bad, JOIN('ABCDEF')));
  assert.deepEqual(refused.slice(0, 10), Array(10).fill(4));
  assert.deepEqual(refused.slice(10), [5, 5]);
  assert.equal(reg.hello(fakeLine('evil'), JOIN(code)), 5);
  assert.equal(reg.hello(fakeLine('good'), JOIN(code)), null, 'another address is not held back');
  clock.t += MINUTE;
  assert.equal(reg.hello(fakeLine('evil'), JOIN('ABCDEF')), 4, 'after a minute the tries are forgotten');
});

test('wrong codes of others, or of the same address, do not keep a player with a seat\'s secret out of its war', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  const { code, secretB } = startedRoom(reg, a, b);
  for (let i = 0; i < 40; i++) for (let k = 0; k < 10; k++) reg.hello(fakeLine('crowd' + i), JOIN('ZZZZZZ'));
  for (let k = 0; k < 12; k++) reg.hello(fakeLine('b'), JOIN('ZZZZZZ'));
  reg.lineGone(b);
  assert.equal(reg.hello(fakeLine('c'), BACK(code, Buffer.alloc(16, 7))), 5, 'a wrong secret is held back');
  assert.equal(reg.hello(fakeLine('b'), BACK(code, secretB)), null, 'the right one is not');
});

test('a room for another game or another version is refused', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  reg.hello(a, MAKE({ fp: 99 }));
  const code = codeOf(a);
  assert.equal(reg.hello(fakeLine('b'), JOIN(code, { fp: 98 })), 3);
  assert.equal(reg.hello(fakeLine('b'), JOIN(code, { game: P.GAME.SALT_GLOW, fp: 99 })), 7);
  assert.equal(reg.hello(fakeLine('b'), JOIN(code, { protocol: 2, fp: 99 })), 2);
  assert.equal(reg.hello(fakeLine('b'), hello({ mode: 9 })), 1);
  assert.equal(reg.hello(fakeLine('b'), hello({ mode: 1, game: 5 })), 1);
  assert.equal(reg.hello(fakeLine('b'), hello({ mode: 1, pace: 0 })), 1);
});

test('two rooms waiting per address at most; six made in an hour', () => {
  const { reg } = makeWorld();
  assert.equal(reg.hello(fakeLine('p'), MAKE()), null);
  assert.equal(reg.hello(fakeLine('p'), MAKE()), null);
  assert.equal(reg.hello(fakeLine('p'), MAKE()), 8);
  assert.equal(reg.hello(fakeLine('q'), MAKE()), null, 'another address may make its own');
  const open = [...reg.rooms.values()].find((r) => r.maker === 'p');
  reg.hello(fakeLine('r'), JOIN(open.code));
  assert.equal(reg.hello(fakeLine('p'), MAKE()), null, 'a full room is not waiting any more');

  const w = makeWorld();
  for (let i = 0; i < 6; i++) {
    const l = fakeLine('one');
    assert.equal(w.reg.hello(l, MAKE()), null);
    w.reg.lineGone(l);
    w.clock.t += 1000;
  }
  assert.equal(w.reg.hello(fakeLine('one'), MAKE()), 9);
  w.clock.t += HOUR;
  assert.equal(w.reg.hello(fakeLine('one'), MAKE()), null, 'an hour later the count starts again');
});

test('forty rooms at most; a forty-first is refused; a thousand rooms come and go', () => {
  const { reg, clock } = makeWorld();
  const made = [];
  for (let i = 0; i < 40; i++) {
    const l = fakeLine('addr' + i);
    assert.equal(reg.hello(l, MAKE()), null);
    made.push(l);
  }
  assert.equal(reg.rooms.size, 40);
  assert.equal(reg.hello(fakeLine('extra'), MAKE()), 10);
  const code = codeOf(made[1]);
  reg.lineGone(made[1]);
  reg.lineGone(made[2]);
  assert.equal(reg.rooms.size, 40, 'their places are kept');
  assert.equal(reg.hello(fakeLine('extra'), MAKE()), null, 'a waiting room with nobody in it gives way when no room is free');
  assert.equal(reg.rooms.size, 40);
  assert.equal(reg.rooms.has(code), false, 'the oldest of them');
  for (const l of made) reg.lineGone(l);
  clock.t += 5 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 1, 'rooms with nobody in them before the war are gone after five minutes');
  reg.closeAll();
  let most = 0;
  for (let i = 0; i < 1000; i++) {
    const l = fakeLine('many' + i);
    assert.equal(reg.hello(l, MAKE()), null);
    most = Math.max(most, reg.rooms.size);
    reg.message(l, T.LEAVE, Buffer.alloc(0));
  }
  assert.equal(most, 1);
  assert.equal(reg.rooms.size, 0);
  assert.equal(reg.stats().ordersBytes, 0);
});

test('a start needs the host, a full room and both ready; the seed is drawn and the pace is the lower', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  assert.equal(reg.hello(a, MAKE({ pace: 10 })), null);
  const code = codeOf(a);
  reg.hello(b, JOIN(code, { pace: 5 }));
  reg.message(a, T.START, startBody());
  assert.deepEqual(a.said, [15], 'not full yet');
  reg.message(a, T.READY, Buffer.from([1]));
  reg.message(b, T.READY, Buffer.from([1]));
  a.take();
  b.take();
  reg.message(b, T.START, startBody());
  assert.deepEqual(b.said, [15], 'the second person cannot start it');
  b.take();
  reg.message(a, T.START, startBody(1, 0, 0, 0));
  assert.equal(reg.rooms.get(code).state, 'playing');
  const out = a.take();
  assert.equal(out.length, 1);
  assert.equal(out[0][0], T.START_OUT);
  assert.ok(b.take()[0].equals(out[0]), 'the same bytes to both');
  const body = out[0].subarray(1);
  assert.equal(body[7], 5, 'the pace is the lower of 10 and 5');
  assert.ok(body.subarray(8).equals(Buffer.from('mission 1 easy')), 'the settings go through untouched');
  reg.message(a, T.START, startBody());
  assert.deepEqual(a.said.slice(1), [15], 'a war starts once');
});

test('bundles go to both in order; a doubled one is dropped; a gap closes the line', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  startedRoom(reg, a, b);
  reg.message(a, T.BUNDLE, bundle(0));
  assert.deepEqual(a.take().map((x) => x[0]), [T.BUNDLE_OUT]);
  assert.equal(b.take()[0][1], 0, 'the seat comes first');
  reg.message(b, T.BUNDLE, bundle(0, Buffer.from([1, 2, 3])));
  assert.equal(a.take().length, 1);
  b.take();
  reg.message(a, T.BUNDLE, bundle(0));
  assert.equal(a.sent.length, 0, 'a doubled bundle is dropped');
  reg.message(a, T.BUNDLE, bundle(5));
  assert.deepEqual(a.refusals, [23]);
  assert.equal(a.ended, true);
});

test('the journal: a seat that falls out comes back to the start, the orders and each seat\'s step', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  const { code, secretB } = startedRoom(reg, a, b);
  reg.message(a, T.BUNDLE, bundle(0, Buffer.from([9, 9])));
  reg.message(b, T.BUNDLE, bundle(0));
  reg.message(a, T.BUNDLE, bundle(1));
  b.take();
  reg.lineGone(b);
  const gone = a.take().at(-1);
  assert.equal(gone[0], T.PEOPLE);
  assert.equal(gone[1], P.PEOPLE.GONE);
  const again = fakeLine('b2');
  assert.equal(reg.hello(again, BACK(code, secretB)), null);
  assert.equal(again.sent[0][0], T.WELCOME);
  assert.equal(again.sent[0][3], 1, 'the same seat');
  const pieces = again.sent.slice(1);
  assert.ok(pieces.every((x) => x[0] === T.JOURNAL));
  assert.equal(pieces.at(-1)[3], 1, 'the last piece says so');
  const recs = [];
  for (const piece of pieces) recs.push(...readRecords(piece.subarray(4)));
  assert.deepEqual(recs.map((r) => r.type), [1, 2, 3, 4], 'only bundles with orders are kept');
  assert.equal(recs[0].body.length, 8 + 'mission 1 easy'.length);
  assert.equal(recs[1].seat, 0);
  assert.ok(recs[1].body.equals(bundle(0, Buffer.from([9, 9]))));
  assert.deepEqual(recs[2].steps, [2, 1], "each seat's next step");
  assert.equal(a.sent.at(-1)[0], T.PEOPLE, 'the one who stayed is told of the return');
  assert.equal(a.sent.at(-1)[1], P.PEOPLE.BACK);
});

test('a secret that is not right is refused; a seat is kept five minutes and then not', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  const { code, secretB } = startedRoom(reg, a, b);
  reg.lineGone(b);
  assert.equal(reg.hello(fakeLine('evil'), BACK(code, Buffer.alloc(16, 7))), 13);
  clock.t += 4 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.hello(fakeLine('back'), BACK(code, secretB)), null, 'back within five minutes');
  reg.lineGone(reg.rooms.get(code).seats[1].line);
  clock.t += 6 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.hello(fakeLine('late'), BACK(code, secretB)), 13, 'after five minutes it is not kept');
});

test('a seat is closed after ten silent seconds: the other is told its last bundle; a closed seat cannot come back', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  const { code, secretB } = startedRoom(reg, a, b);
  reg.message(b, T.BUNDLE, bundle(0, Buffer.from([4])));
  a.take();
  b.take();
  reg.lineGone(b);
  reg.message(a, T.CLOSE_SEAT, Buffer.from([1]));
  assert.deepEqual(a.said, [17], 'too soon');
  assert.equal(a.ended, false, 'a refused close leaves the line open');
  clock.t += 10e3;
  reg.message(a, T.CLOSE_SEAT, Buffer.from([1]));
  const closed = a.take().find((x) => x[0] === T.PEOPLE && x[1] === P.PEOPLE.CLOSED);
  assert.ok(closed, 'the closing is told');
  assert.equal(closed[2], 1, 'the seat');
  assert.equal(closed[3], 1, 'with its last bundle');
  assert.equal(closed.readUInt16LE(4), bundle(0, Buffer.from([4])).length);
  assert.ok(closed.subarray(6).equals(bundle(0, Buffer.from([4]))));
  assert.equal(reg.hello(fakeLine('back'), BACK(code, secretB)), 14);
  reg.message(a, T.BUNDLE, bundle(0));
  assert.equal(a.refusals.length, 0, 'the other seat still plays on');
});

test('a seat still connected but silent can be closed; its line is told why and closed', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  const { code } = startedRoom(reg, a, b);
  clock.t += 5e3;
  reg.message(a, T.PING, Buffer.alloc(0));
  reg.message(a, T.CLOSE_SEAT, Buffer.from([1]));
  assert.deepEqual(a.said, [17], 'b has been silent for 5 s only');
  assert.equal(reg.rooms.get(code).seats[1].closed, false);
  clock.t += 6e3;
  reg.message(a, T.CLOSE_SEAT, Buffer.from([1]));
  assert.equal(reg.rooms.get(code).seats[1].closed, true);
  assert.equal(b.said.at(-1), 14);
  assert.equal(b.ended, true);
  reg.message(a, T.CLOSE_SEAT, Buffer.from([0]));
  assert.deepEqual(a.refusals, [16], 'a seat cannot close itself');
});

test('nobody left for five minutes ends the room', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  startedRoom(reg, a, b);
  reg.lineGone(a);
  reg.lineGone(b);
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 1);
  clock.t += 5 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 0);
  assert.equal(reg.stats().ordersBytes, 0);
});

test('a room with one person waits thirty minutes; a war stops after three hours', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  reg.hello(a, MAKE());
  clock.t += 29 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 1);
  clock.t += 2 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 0);
  assert.equal(a.ended, true);
  assert.equal(a.sent.at(-1)[0], T.PEOPLE);
  assert.equal(a.sent.at(-1)[2], P.ROOM_OVER.NOBODY_JOINED);

  const b1 = fakeLine('b1');
  const b2 = fakeLine('b2');
  startedRoom(reg, b1, b2);
  clock.t += 3 * HOUR;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 0, 'three hours is the end');
  assert.equal(b1.sent.at(-1)[2], P.ROOM_OVER.WAR_TOO_LONG);
});

test('the orders of one room are kept up to the limit; then the room ends and says why', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a', false);
  const b = fakeLine('b', false);
  startedRoom(reg, a, b);
  const orders = Buffer.alloc(400, 1);
  let step = 0;
  while (reg.rooms.size === 1 && step < 100000) {
    reg.message(a, T.BUNDLE, bundle(step, orders));
    if (reg.rooms.size === 1) reg.message(b, T.BUNDLE, bundle(step, orders));
    step++;
  }
  assert.equal(reg.rooms.size, 0, 'the room ended');
  assert.equal(reg.stats().ordersBytes, 0, 'the orders are let go');
  assert.equal(a.ended, true);
});

test('forty full rooms of orders stay under the memory limit', () => {
  const { reg } = makeWorld();
  const pairs = [];
  for (let r = 0; r < 40; r++) {
    const a = fakeLine('ra' + r, false);
    const b = fakeLine('rb' + r, false);
    pairs.push([a, b]);
    startedRoom(reg, a, b);
  }
  const orders = Buffer.alloc(300, 2);
  let peak = 0;
  for (let step = 0; step < 2000; step++) {
    for (const [a, b] of pairs) {
      if (a.ended) continue;
      reg.message(a, T.BUNDLE, bundle(step, orders));
      if (!b.ended) reg.message(b, T.BUNDLE, bundle(step, orders));
    }
    peak = Math.max(peak, reg.stats().ordersBytes);
  }
  assert.ok(peak <= LIMITS.ORDERS_TOTAL_MAX, 'peak ' + peak + ' over the limit');
  assert.ok(peak > 0.9 * LIMITS.ORDERS_TOTAL_MAX, 'the rooms did fill up: peak ' + peak);
  assert.ok(pairs.some(([a]) => a.ended), 'some rooms ended when the space was used');
  assert.equal(reg.rooms.size, pairs.filter(([a]) => !a.ended).length, 'the others go on');
});

test('three hours of two busy people fit in a room, and all of it comes back', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a', false);
  const b = fakeLine('b', false);
  startedRoom(reg, a, b);
  const room = [...reg.rooms.values()][0];
  const each = 3 * 60 * 150;              // 150 orders a minute from each, the plan's high guess
  for (let step = 0; step < each; step++) {
    const orders = Buffer.alloc(10, step & 255);
    reg.message(a, T.BUNDLE, bundle(step, orders));
    reg.message(b, T.BUNDLE, bundle(step, orders));
  }
  assert.equal(a.ended, false, 'the war was cut off');
  let no = 0;
  let last = 0;
  const next = [0, 0];
  for (const m of journalBodies(room, LIMITS)) {
    assert.ok(m.length <= LIMITS.JOURNAL_PIECE_MAX, 'a piece of ' + m.length);
    assert.equal(m.readUInt16LE(1), no++);
    last = m[3];
    for (const rec of readRecords(m.subarray(4))) {
      if (rec.type !== 2) continue;
      assert.equal(rec.body.readUInt32LE(0), next[rec.seat]++, 'the orders come in their order');
      assert.equal(rec.body.at(-1), (next[rec.seat] - 1) & 255);
    }
  }
  assert.equal(last, 1);
  assert.deepEqual(next, [each, each]);
});

test('when all rooms together are full, the biggest room ends and a small war goes on', () => {
  const { reg } = makeWorld({ ORDERS_TOTAL_MAX: 200 * 1024 });
  const [a, b, c, d] = ['a', 'b', 'c', 'd'].map((n) => fakeLine(n, false));
  startedRoom(reg, a, b);
  startedRoom(reg, c, d);
  for (let step = 0; step < 20; step++) reg.message(c, T.BUNDLE, bundle(step, Buffer.alloc(300, 1)));
  let step = 0;
  while (reg.stats().ordersBytes < 196 * 1024) reg.message(a, T.BUNDLE, bundle(step++, Buffer.alloc(300, 2)));
  for (let s = 20; s < 60; s++) reg.message(c, T.BUNDLE, bundle(s, Buffer.alloc(300, 1)));
  assert.equal(a.ended, true, 'the big room ended');
  assert.equal(c.ended, false, 'the small one goes on');
  assert.equal(reg.rooms.size, 1);
});

test('a seat that comes back to a room before its war is told who is ready and who is there', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  assert.equal(reg.hello(a, MAKE()), null);
  const code = codeOf(a);
  const secret = secretOf(a);
  // alone in the room: the relay has not seen the old line go, so the new one takes its place
  const a2 = fakeLine('a');
  assert.equal(reg.hello(a2, BACK(code, secret)), null);
  assert.equal(a.ended, true, 'the old line is closed');
  let got = a2.take();
  assert.deepEqual(got.map((m) => m[0]), [T.WELCOME, T.JOURNAL, T.PEOPLE]);
  assert.deepEqual(readRecords(got[1].subarray(4)), [{ type: 3, steps: [0, 0] }, { type: 4 }], 'two seats in the progress, also when one has never come');
  assert.deepEqual([...got[2]], [T.PEOPLE, P.PEOPLE.READY, 0, 0]);
  // with a guest that is ready
  assert.equal(reg.hello(b, JOIN(code)), null);
  reg.message(b, T.READY, Buffer.from([1]));
  reg.message(a2, T.READY, Buffer.from([1]));
  const a3 = fakeLine('a');
  assert.equal(reg.hello(a3, BACK(code, secret)), null);
  got = a3.take();
  assert.deepEqual(got.slice(2).map((m) => [...m]), [[T.PEOPLE, P.PEOPLE.READY, 0, 1], [T.PEOPLE, P.PEOPLE.READY, 1, 1], [T.PEOPLE, P.PEOPLE.JOINED, 1]],
    'the ready states come before "joined"');
  reg.message(a3, T.START, startBody());
  assert.equal(b.sent.at(-1)[0], T.START_OUT, 'and the war can begin');
});

test('leaving before the war: the host leaving ends the room, a guest leaving frees its place', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  assert.equal(reg.hello(a, MAKE()), null);
  const code = codeOf(a);
  reg.hello(b, JOIN(code));
  a.take();
  reg.message(b, T.LEAVE, Buffer.alloc(0));
  assert.equal(reg.rooms.get(code).state, 'open', 'the room waits for another');
  assert.equal(reg.rooms.get(code).seats[1], null);
  const c = fakeLine('c');
  assert.equal(reg.hello(c, JOIN(code)), null, 'the place is free again');
  reg.message(a, T.LEAVE, Buffer.alloc(0));
  assert.equal(reg.rooms.size, 0, 'the host left before the war: the room is over');
  assert.equal(c.sent.at(-1)[2], P.ROOM_OVER.HOST_LEFT);
  assert.equal(c.ended, true);
});

test('a line lost before the war: both seats are kept for five minutes, and the war can begin after', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  assert.equal(reg.hello(a, MAKE()), null);
  const code = codeOf(a);
  const secret = secretOf(a);
  // the host alone: its line closes, and it is back after four minutes
  reg.lineGone(a);
  clock.t += 4 * MINUTE;
  reg.tick(clock.t);
  const a2 = fakeLine('a');
  assert.equal(reg.hello(a2, BACK(code, secret)), null, 'the host is back in its room');
  // the friend comes while the host is away: it is told so, and then that the host is back
  reg.lineGone(a2);
  assert.equal(reg.hello(b, JOIN(code)), null);
  const secretB = secretOf(b);
  assert.deepEqual([...b.take().at(-1)], [T.PEOPLE, P.PEOPLE.GONE, 0]);
  const a3 = fakeLine('a');
  assert.equal(reg.hello(a3, BACK(code, secret)), null);
  assert.deepEqual(b.take().map((m) => [...m]), [[T.PEOPLE, P.PEOPLE.BACK, 0], [T.PEOPLE, P.PEOPLE.READY, 0, 0]]);
  reg.message(a3, T.READY, Buffer.from([1]));
  reg.message(b, T.READY, Buffer.from([1]));
  // the guest's line closes: no war without it; back again, both know that both are ready
  a3.take();
  reg.lineGone(b);
  assert.deepEqual([...a3.take().at(-1)], [T.PEOPLE, P.PEOPLE.GONE, 1]);
  reg.message(a3, T.START, startBody());
  assert.deepEqual(a3.said, [15], 'the war does not begin without its guest');
  a3.take();
  const b2 = fakeLine('b');
  assert.equal(reg.hello(b2, BACK(code, secretB)), null, 'the guest is back in its room');
  assert.deepEqual(a3.take().map((m) => [...m]), [[T.PEOPLE, P.PEOPLE.BACK, 1], [T.PEOPLE, P.PEOPLE.READY, 1, 1]]);
  assert.deepEqual(b2.take().slice(2).map((m) => [...m]), [[T.PEOPLE, P.PEOPLE.READY, 0, 1], [T.PEOPLE, P.PEOPLE.READY, 1, 1], [T.PEOPLE, P.PEOPLE.JOINED, 0]]);
  // both lines close, and they come back in the other order: the guest hears that the host is away
  reg.lineGone(a3);
  reg.lineGone(b2);
  const b3 = fakeLine('b');
  assert.equal(reg.hello(b3, BACK(code, secretB)), null);
  assert.deepEqual([...b3.take().at(-1)], [T.PEOPLE, P.PEOPLE.GONE, 0]);
  const a4 = fakeLine('a');
  assert.equal(reg.hello(a4, BACK(code, secret)), null);
  reg.message(a4, T.START, startBody());
  assert.equal(b3.sent.at(-1)[0], T.START_OUT, 'the war begins');
});

test('a place kept before the war: another may take it, and after five minutes it is not kept', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  const b = fakeLine('b');
  assert.equal(reg.hello(a, MAKE()), null);
  const code = codeOf(a);
  assert.equal(reg.hello(b, JOIN(code)), null);
  const secretB = secretOf(b);
  reg.lineGone(b);
  const c = fakeLine('c');
  assert.equal(reg.hello(c, JOIN(code)), null, 'another with the code takes the place');
  assert.equal(reg.hello(fakeLine('b'), BACK(code, secretB)), 13, 'the first is told that its place is gone');
  assert.equal(c.ended, false);
  const secretC = secretOf(c);
  reg.lineGone(c);
  clock.t += 5 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.rooms.get(code).seats[1], null);
  assert.equal(reg.hello(fakeLine('c'), BACK(code, secretC)), 13);
  const d = fakeLine('d');
  assert.equal(reg.hello(d, JOIN(code)), null);
  reg.lineGone(a);
  clock.t += 5 * MINUTE - 1;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 1);
  clock.t += 1;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 0, 'the host did not come back: the room is over');
  assert.equal(d.sent.at(-1)[2], P.ROOM_OVER.HOST_LEFT);
});

test('the half hour of an open room starts again when a guest goes, but no room waits for more than three hours', () => {
  const { reg, clock } = makeWorld();
  const a = fakeLine('a');
  assert.equal(reg.hello(a, MAKE()), null);
  const code = codeOf(a);
  for (let i = 0; i < 6; i++) {
    clock.t += 25 * MINUTE;
    reg.tick(clock.t);
    const b = fakeLine('b');
    assert.equal(reg.hello(b, JOIN(code)), null, 'round ' + i);
    clock.t += MINUTE;
    reg.message(b, T.LEAVE, Buffer.alloc(0));
    reg.tick(clock.t);
  }
  clock.t += 23 * MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 1, 'two hours and 59 minutes');
  clock.t += MINUTE;
  reg.tick(clock.t);
  assert.equal(reg.rooms.size, 0);
  assert.equal(a.sent.at(-1)[2], P.ROOM_OVER.NOT_STARTED);
});

test('rooms whose host is away do not count as open rooms of their address', () => {
  const { reg } = makeWorld();
  for (let i = 0; i < LIMITS.OPEN_ROOMS_PER_ADDRESS; i++) {
    const l = fakeLine('same');
    assert.equal(reg.hello(l, MAKE()), null);
    reg.lineGone(l);
  }
  assert.equal(reg.hello(fakeLine('same'), MAKE()), null);
});

test('a host room: guests send to the host; the host to the guest it names, or to all', () => {
  const { reg } = makeWorld();
  const host = fakeLine('host');
  assert.equal(reg.hello(host, MAKE({ game: P.GAME.SALT_GLOW })), null);
  const code = codeOf(host);
  const guests = [];
  for (let i = 0; i < 3; i++) {
    const g = fakeLine('g' + i);
    assert.equal(reg.hello(g, JOIN(code, { game: P.GAME.SALT_GLOW })), null);
    guests.push(g);
  }
  assert.equal(guests[0].sent[0][0], T.WELCOME);
  assert.equal(reg.hello(fakeLine('g4'), JOIN(code, { game: P.GAME.SALT_GLOW })), 6);
  host.take();
  guests.forEach((g) => g.take());
  reg.message(guests[1], T.PASS, Buffer.from([0x02, 7, 8]));
  const toHost = host.take();
  assert.equal(toHost.length, 1);
  assert.deepEqual([...toHost[0]], [T.PASS_OUT, 2, 7, 8], 'the guest\'s seat is put in front; the seat it names is ignored');
  reg.message(host, T.PASS, Buffer.from([3, 9]));
  assert.deepEqual([...guests[2].take()[0]], [T.PASS_OUT, 0, 9]);
  assert.equal(guests[0].sent.length, 0);
  reg.message(host, T.PASS, Buffer.from([0xff, 5]));
  assert.equal(guests[0].take().length, 1);
  assert.equal(guests[1].take().length, 1);
  assert.equal(guests[2].take().length, 1);
  reg.message(host, T.BUNDLE, bundle(0));
  assert.deepEqual(host.refusals, [16], 'a bundle is not a message of this kind');
  reg.message(guests[0], T.LEAVE, Buffer.alloc(0));
  assert.equal(host.take().at(-1)[1], P.PEOPLE.GONE);
  reg.lineGone(host);
  assert.equal(reg.rooms.size, 0, 'the host leaves: the room ends');
  assert.equal(guests[1].sent.at(-1)[2], P.ROOM_OVER.HOST_LEFT);
  assert.equal(guests[1].ended, true);
});

test('a turns room does not take the bytes of a host room', () => {
  const { reg } = makeWorld();
  const a = fakeLine('a');
  fullRoom(reg, a, fakeLine('b'));
  reg.message(a, T.PASS, Buffer.from([0, 1]));
  assert.deepEqual(a.refusals, [16]);
});

test('the refusals keep their numbers and have their sentences', () => {
  assert.equal(P.refused(4)[0], T.REFUSED);
  assert.equal(P.refused(4)[1], 4);
  assert.equal(P.refused(4).subarray(2).toString(), P.REFUSAL[4]);
  for (let n = 1; n <= 23; n++) assert.ok(P.REFUSAL[n], 'a sentence for ' + n);
});

test('a bundle with a checksum has its own head length', () => {
  const body = Buffer.concat([P.u32(10), P.u8(3), P.u32(10), P.u32(0xabcdef), P.u16(2), Buffer.from([1, 2])]);
  const b = P.parseBundle(body);
  assert.deepEqual([b.step, b.checksum, b.ordersLength], [10, true, 2]);
  assert.equal(P.parseBundle(Buffer.concat([P.u32(1), P.u8(0), P.u16(3), Buffer.from([1])])), null);
  assert.equal(P.parseBundle(Buffer.concat([P.u32(1), P.u8(0x04), P.u16(0)])), null, 'unknown flags');
});
