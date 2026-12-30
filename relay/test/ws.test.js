'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('crypto');
const ws = require('../ws');

const { OP, CLOSE, FrameParser, encodeFrame } = ws;

// Feeds the bytes in the pieces given (or all at once) and collects the events.
function feed(parser, buf, pieces) {
  const events = [];
  if (!pieces) return parser.push(buf);
  let pos = 0;
  for (const n of pieces) {
    if (pos >= buf.length) break;
    events.push(...parser.push(buf.subarray(pos, pos + n)));
    pos += n;
  }
  if (pos < buf.length) events.push(...parser.push(buf.subarray(pos)));
  return events;
}

// A frame written as a client would write it, with the bytes of its mask.
function clientFrame(fin, op, payload, key) {
  const n = payload.length;
  const head = [];
  head.push((fin ? 0x80 : 0) | op);
  if (n < 126) head.push(0x80 | n);
  else if (n < 65536) head.push(0x80 | 126, n >> 8, n & 255);
  else {
    head.push(0x80 | 127);
    const b = Buffer.alloc(8);
    b.writeBigUInt64BE(BigInt(n));
    head.push(...b);
  }
  const out = Buffer.alloc(n);
  for (let i = 0; i < n; i++) out[i] = payload[i] ^ key[i & 3];
  return Buffer.concat([Buffer.from(head), key, out]);
}

test('the accept key of the RFC example', () => {
  assert.equal(ws.acceptKey('dGhlIHNhbXBsZSBub25jZQ=='), 's3pPLMBiTxaQ9kYGzzhZRbK+xOo=');
  assert.equal(ws.validKey('dGhlIHNhbXBsZSBub25jZQ=='), true);
  assert.equal(ws.validKey('short'), false);
  assert.equal(ws.validKey(undefined), false);
});

test('a masked frame of every length class reads back equal', () => {
  for (const n of [0, 1, 125, 126, 127, 65535, 65536, 70000]) {
    const payload = crypto.randomBytes(n);
    const p = new FrameParser(1 << 20, true);
    const ev = p.push(encodeFrame(OP.BINARY, payload, true));
    assert.equal(ev.length, 1, 'one event for length ' + n);
    assert.equal(ev[0].type, 'message');
    assert.ok(ev[0].data.equals(payload), 'same bytes for length ' + n);
  }
});

test('a server frame is not masked and reads back with a client parser', () => {
  const payload = Buffer.from('hello');
  const frame = encodeFrame(OP.BINARY, payload, false);
  assert.equal(frame[1], 5);
  const ev = new FrameParser(100, false).push(frame);
  assert.deepEqual(ev.map((e) => e.type), ['message']);
  assert.ok(ev[0].data.equals(payload));
});

test('fragments are joined, and a ping between them is answered at once', () => {
  const key = crypto.randomBytes(4);
  const p = new FrameParser(100, true);
  const bytes = Buffer.concat([
    clientFrame(false, OP.BINARY, Buffer.from('ab'), key),
    clientFrame(true, OP.PING, Buffer.from('p'), key),
    clientFrame(false, OP.CONT, Buffer.from('cd'), key),
    clientFrame(true, OP.CONT, Buffer.from('ef'), key),
  ]);
  const ev = p.push(bytes);
  assert.deepEqual(ev.map((e) => e.type), ['ping', 'message']);
  assert.equal(ev[0].data.toString(), 'p');
  assert.equal(ev[1].data.toString(), 'abcdef');
});

test('a pong, and a close with a code, and a close with none', () => {
  const key = crypto.randomBytes(4);
  const pong = new FrameParser(100).push(clientFrame(true, OP.PONG, Buffer.from('x'), key));
  assert.deepEqual(pong.map((e) => e.type), ['pong']);
  const close = new FrameParser(100).push(clientFrame(true, OP.CLOSE, Buffer.from([0x03, 0xe8, 0x61]), key));
  assert.deepEqual(close, [{ type: 'close', code: 1000 }]);
  const bare = new FrameParser(100).push(clientFrame(true, OP.CLOSE, Buffer.alloc(0), key));
  assert.deepEqual(bare, [{ type: 'close', code: 1000 }]);
});

test('bytes after a close are not read', () => {
  const key = crypto.randomBytes(4);
  const p = new FrameParser(100);
  const ev = p.push(Buffer.concat([clientFrame(true, OP.CLOSE, Buffer.alloc(0), key), clientFrame(true, OP.BINARY, Buffer.from('x'), key)]));
  assert.deepEqual(ev.map((e) => e.type), ['close']);
});

function errorOf(buf, maxMessage = 1000, fromClient = true) {
  const ev = new FrameParser(maxMessage, fromClient).push(buf);
  const err = ev.find((e) => e.type === 'error');
  assert.ok(err, 'an error event');
  return err.code;
}

test('wrong frames are refused with the code the RFC gives', () => {
  const key = crypto.randomBytes(4);
  // not masked
  assert.equal(errorOf(Buffer.from([0x82, 0x01, 0x41])), CLOSE.PROTOCOL);
  // masked, but the server side reads it
  assert.equal(errorOf(encodeFrame(OP.BINARY, Buffer.from('a'), true), 100, false), CLOSE.PROTOCOL);
  // reserved bit
  assert.equal(errorOf(clientFrame(true, OP.BINARY, Buffer.from('a'), key).fill(0x40, 0, 1)), CLOSE.PROTOCOL);
  // reserved opcodes 3 and 11
  assert.equal(errorOf(clientFrame(true, 0x3, Buffer.from('a'), key)), CLOSE.PROTOCOL);
  assert.equal(errorOf(clientFrame(true, 0xb, Buffer.from('a'), key)), CLOSE.PROTOCOL);
  // text is not used
  assert.equal(errorOf(clientFrame(true, OP.TEXT, Buffer.from('a'), key)), CLOSE.UNSUPPORTED);
  // a continuation with no message before it
  assert.equal(errorOf(clientFrame(true, OP.CONT, Buffer.from('a'), key)), CLOSE.PROTOCOL);
  // a new message before the last one ended
  assert.equal(errorOf(Buffer.concat([clientFrame(false, OP.BINARY, Buffer.from('a'), key), clientFrame(true, OP.BINARY, Buffer.from('b'), key)])), CLOSE.PROTOCOL);
  // a control frame that is fragmented
  assert.equal(errorOf(clientFrame(false, OP.PING, Buffer.from('a'), key)), CLOSE.PROTOCOL);
  // a control frame longer than 125
  assert.equal(errorOf(clientFrame(true, OP.PING, Buffer.alloc(126), key)), CLOSE.PROTOCOL);
  // a close of one byte, and a close code that is not allowed
  assert.equal(errorOf(clientFrame(true, OP.CLOSE, Buffer.from([0x03]), key)), CLOSE.PROTOCOL);
  assert.equal(errorOf(clientFrame(true, OP.CLOSE, Buffer.from([0x03, 0xf5]), key)), CLOSE.PROTOCOL);
  // lengths that are not in their shortest form
  assert.equal(errorOf(Buffer.concat([Buffer.from([0x82, 0x80 | 126, 0, 5]), key])), CLOSE.PROTOCOL);
  assert.equal(errorOf(Buffer.concat([Buffer.from([0x82, 0x80 | 127, 0, 0, 0, 0, 0, 0, 0, 5]), key])), CLOSE.PROTOCOL);
  // a 64-bit length with its top bit set
  assert.equal(errorOf(Buffer.concat([Buffer.from([0x82, 0x80 | 127, 0x80, 0, 0, 0, 0, 0, 0, 0]), key])), CLOSE.PROTOCOL);
});

test('a frame longer than the message limit is refused before its payload comes', () => {
  const key = crypto.randomBytes(4);
  const header = Buffer.concat([Buffer.from([0x82, 0x80 | 126, 0x01, 0x00]), key]); // declares 256 bytes
  const ev = new FrameParser(100).push(header);
  assert.deepEqual(ev.map((e) => [e.type, e.code]), [['error', CLOSE.TOO_BIG]]);
  // a message in fragments adds up to the same limit
  const p = new FrameParser(10);
  const ev2 = p.push(Buffer.concat([clientFrame(false, OP.BINARY, Buffer.alloc(6, 1), key), clientFrame(true, OP.CONT, Buffer.alloc(6, 2), key)]));
  assert.deepEqual(ev2.map((e) => [e.type, e.code]), [['error', CLOSE.TOO_BIG]]);
  // the limit itself is fine
  const ok = new FrameParser(10).push(clientFrame(true, OP.BINARY, Buffer.alloc(10, 3), key));
  assert.equal(ok[0].type, 'message');
});

test('frames fed one byte at a time read the same as all at once', () => {
  const key = crypto.randomBytes(4);
  const payload = crypto.randomBytes(300);
  const bytes = Buffer.concat([clientFrame(true, OP.BINARY, payload, key), clientFrame(true, OP.PING, Buffer.from('zz'), key)]);
  const ev = [];
  const p = new FrameParser(1000);
  for (let i = 0; i < bytes.length; i++) ev.push(...p.push(bytes.subarray(i, i + 1)));
  assert.deepEqual(ev.map((e) => e.type), ['message', 'ping']);
  assert.ok(ev[0].data.equals(payload));
});

// Random valid traffic must come back as it went in, however it is cut and fragmented.
test('random frames read back as they were written', () => {
  let seed = 12345;
  const rnd = (n) => {
    seed = (seed * 1103515245 + 12345) & 0x7fffffff;
    return seed % n;
  };
  for (let trial = 0; trial < 300; trial++) {
    const messages = [];
    const wire = [];
    const expect = [];
    const count = 1 + rnd(5);
    for (let m = 0; m < count; m++) {
      const size = rnd(4) === 0 ? 126 + rnd(70000) : rnd(300);
      const payload = crypto.randomBytes(size);
      const parts = [];
      let pos = 0;
      while (pos < size || parts.length === 0) {
        const take = Math.min(size - pos, 1 + rnd(Math.max(1, size)));
        parts.push(payload.subarray(pos, pos + take));
        pos += take;
        if (size === 0) break;
      }
      const after = [];
      for (let i = 0; i < parts.length; i++) {
        const key = crypto.randomBytes(4);
        const last = i === parts.length - 1;
        wire.push(clientFrame(last, i === 0 ? OP.BINARY : OP.CONT, parts[i], key));
        if (rnd(3) === 0) {
          // a ping between fragments comes before the message; one after the last fragment comes after it
          const pingData = crypto.randomBytes(rnd(20));
          wire.push(clientFrame(true, OP.PING, pingData, crypto.randomBytes(4)));
          if (last) after.push({ type: 'ping', data: pingData });
          else expect.push({ type: 'ping', data: pingData });
        }
      }
      expect.push({ type: 'message', data: payload }, ...after);
      messages.push(payload);
    }
    const all = Buffer.concat(wire);
    const ev = feed(new FrameParser(1 << 20), all, Array.from({ length: 50 }, () => 1 + rnd(9000)));
    assert.equal(ev.length, expect.length, 'trial ' + trial);
    for (let i = 0; i < ev.length; i++) {
      assert.equal(ev[i].type, expect[i].type, 'trial ' + trial + ' event ' + i);
      if (ev[i].type !== 'pong') assert.ok(ev[i].data.equals(expect[i].data), 'trial ' + trial + ' data ' + i);
    }
  }
});

// Random bytes are not frames. The reader must never throw, never hold more than its limit, and stop
// at the first wrong frame.
test('random bytes never throw, never hold more than the limit', () => {
  const limit = 500;
  for (let trial = 0; trial < 3000; trial++) {
    const p = new FrameParser(limit, trial % 2 === 0);
    const size = 1 + (trial * 37) % 2000;
    const junk = crypto.randomBytes(size);
    // bias the header bytes so that some frames get well formed
    if (trial % 3 === 0) junk[0] = 0x80 | (junk[0] & 0x0f);
    if (trial % 3 === 0 && trial % 2 === 0) junk[1] = 0x80 | ((junk[1] & 0x7f) % 126);
    let pos = 0;
    let dead = false;
    while (pos < junk.length && !dead) {
      const n = 1 + (trial % 7);
      const ev = p.push(junk.subarray(pos, pos + n));
      pos += n;
      assert.ok(p.partsLen <= limit, 'message held within the limit');
      assert.ok(p.hb.length <= 14, 'header held within 14 bytes');
      assert.ok((p.ctl ? p.ctl.length : 0) <= 125, 'control payload within 125');
      for (const e of ev) {
        if (e.type === 'message') assert.ok(e.data.length <= limit);
        if (e.type === 'error' || e.type === 'close') dead = true;
      }
    }
  }
});
