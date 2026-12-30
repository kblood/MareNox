'use strict';
// The words on the wire. Every message is one binary WebSocket message: one type byte, then the body.
// Numbers are low byte first. The relay reads only the head of a bundle, never its orders.
// The layouts here are the ones in docs/RELAY.md; the numbers never change.

const crypto = require('crypto');

const T = {
  HELLO: 1, START: 2, BUNDLE: 3, READY: 4, LEAVE: 5, CLOSE_SEAT: 6, PING: 7, PASS: 8,
  WELCOME: 129, REFUSED: 130, START_OUT: 131, BUNDLE_OUT: 132, PEOPLE: 133, JOURNAL: 134, PONG: 135, PASS_OUT: 136,
};
const PROTOCOL = 1;
const MODE = { MAKE: 1, JOIN: 2, BACK: 3 };
const GAME = { MARE_NOX: 0, SALT_GLOW: 1 };
const PEOPLE = { JOINED: 1, READY: 2, GONE: 3, BACK: 4, CLOSED: 5, OVER: 6 };
const ROOM_OVER = { NOBODY_LEFT: 1, NOBODY_JOINED: 2, WAR_TOO_LONG: 3, HOST_LEFT: 4, ORDERS_TOO_MANY: 5, RELAY_STOPPING: 6, NOT_STARTED: 7 };
const CODE_CHARS = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'; // no 0, O, 1 or I: 32 signs, 6 of them: 2^30 codes
const CODE_LEN = 6;
const SECRET_LEN = 16;
const MACHINES = [1, 2, 3, 4]; // web, pc, dos, amiga
const START_HEAD = 8;          // flags 1, seed 2, draw 4, pace 1
const START_MAX = 208;

// The refusal numbers (130). Plain English; the game shows its own words when it knows the number.
const REFUSAL = {
  1: 'The hello message is not right.',
  2: 'This game is not the same version as the relay. Load the page again.',
  3: 'The rules of the two games are not the same. Load the page again.',
  4: 'There is no room with that code.',
  5: 'Too many wrong codes. Wait a minute and try again.',
  6: 'The room is full.',
  7: 'That room is for another game.',
  8: 'Too many rooms are waiting for a second person from this place.',
  9: 'Too many rooms were made from this place in an hour.',
  10: 'The relay is full. Try again later.',
  11: 'No hello came in five seconds.',
  12: 'This site may not use the relay.',
  13: 'That seat cannot be come back to.',
  14: 'The seat was closed while you were away. The war went on without it.',
  15: 'The war cannot start now.',
  16: 'A message came that is not allowed here.',
  17: 'That seat has not been silent long enough to close.',
  18: 'Too many messages or bytes. The line is closed.',
  19: 'A message is too long for this line.',
  20: 'The room is over.',
  21: 'The relay is stopping.',
  22: 'The line is too slow to read. It is closed.',
  23: 'A bundle came out of order.',
  24: 'Nothing came from this line for too long, so it is closed.',
};

const ROOM_OVER_TEXT = {
  1: 'Nobody came back for five minutes. The war ends without a result.',
  2: 'Nobody joined for half an hour. The room is closed.',
  3: 'The war lasted three hours. It ends without a result.',
  4: 'The host left. The room is closed.',
  5: 'The orders of this war are too many to keep. It ends without a result.',
  6: 'The relay is stopping. The room is closed.',
  7: 'Nobody started the war for half an hour. The room is closed.',
};

// A room code from the system's crypto source.
function newCode() {
  let s = '';
  for (let i = 0; i < CODE_LEN; i++) s += CODE_CHARS[crypto.randomInt(CODE_CHARS.length)];
  return s;
}

function validCode(s) {
  if (typeof s !== 'string' || s.length !== CODE_LEN) return false;
  for (const c of s) if (CODE_CHARS.indexOf(c) < 0) return false;
  return true;
}

// hello: protocol 2, fingerprint 4, mode 1, code 6, seat secret 16, machine 1, language 1, pace 1, and
// from the Salt & Glow version on, game 1 at the end (a hello without it is Mare Nox).
function parseHello(body) {
  if (body.length !== 32 && body.length !== 33) return null;
  return {
    protocol: body.readUInt16LE(0),
    fingerprint: body.readUInt32LE(2),
    mode: body[6],
    code: body.toString('latin1', 7, 13),
    secret: Buffer.from(body.subarray(13, 29)),
    machine: body[29],
    language: body[30],
    pace: body[31],
    game: body.length === 33 ? body[32] : GAME.MARE_NOX,
  };
}

// bundle: step 4, flags 1 (bit 0 waited, bit 1 a checksum follows, the rest 0), then when bit 1 is set
// checksum step 4 and checksum 4, then orders length 2 and the orders.
function parseBundle(body) {
  if (body.length < 7) return null;
  const flags = body[4];
  if (flags & 0xfc) return null;
  let p = 5;
  if (flags & 2) p += 8;
  if (body.length < p + 2) return null;
  const ordersLength = body.readUInt16LE(p);
  p += 2;
  if (body.length !== p + ordersLength) return null;
  return { step: body.readUInt32LE(0), flags, checksum: (flags & 2) !== 0, ordersLength };
}

// start: flags 1 (bit 0: the relay draws the seed and the draw), seed 2, draw 4, pace 1, then the settings
// of the war, which the relay passes on without reading.
function parseStart(body) {
  if (body.length < START_HEAD || body.length > START_HEAD + START_MAX) return null;
  return { flags: body[0] };
}

// The start body with the seed and the draw (when the relay draws them) and the pace (the lower of the two).
function fillStart(body, rand, pace) {
  const out = Buffer.from(body);
  if ((out[0] & 1) && rand) {
    out.writeUInt16LE(rand.seed, 1);
    out.writeUInt32LE(rand.draw, 3);
  }
  out[7] = pace;
  return out;
}

function msg(type, ...parts) {
  return Buffer.concat([Buffer.from([type]), ...parts.map((p) => (Buffer.isBuffer(p) ? p : Buffer.from(p)))]);
}

function u8(n) { return Buffer.from([n & 255]); }
function u16(n) { const b = Buffer.alloc(2); b.writeUInt16LE(n, 0); return b; }
function u32(n) { const b = Buffer.alloc(4); b.writeUInt32LE(n >>> 0, 0); return b; }

function welcome(protocol, seat, code, secret) {
  return msg(T.WELCOME, u16(protocol), u8(seat), Buffer.from(code, 'latin1'), secret);
}

function refused(num, text) {
  return msg(T.REFUSED, u8(num), Buffer.from(text || REFUSAL[num] || '', 'latin1'));
}

// people: the event, then its data. closed carries the seat's last bundle (length 2, then the bundle).
function peopleJoined(seat) { return msg(T.PEOPLE, u8(PEOPLE.JOINED), u8(seat)); }
function peopleReady(seat, ready) { return msg(T.PEOPLE, u8(PEOPLE.READY), u8(seat), u8(ready ? 1 : 0)); }
function peopleGone(seat) { return msg(T.PEOPLE, u8(PEOPLE.GONE), u8(seat)); }
function peopleBack(seat) { return msg(T.PEOPLE, u8(PEOPLE.BACK), u8(seat)); }
function peopleClosed(seat, last) {
  if (!last) return msg(T.PEOPLE, u8(PEOPLE.CLOSED), u8(seat), u8(0));
  return msg(T.PEOPLE, u8(PEOPLE.CLOSED), u8(seat), u8(1), u16(last.length), last);
}
function peopleOver(reason) {
  const text = Buffer.from(ROOM_OVER_TEXT[reason] || '', 'latin1');
  return msg(T.PEOPLE, u8(PEOPLE.OVER), u8(reason), u8(text.length), text);
}

// Journal records, for coming back: 1 start (length 2, the start body); 2 bundle (seat 1, length 2, the
// bundle body); 3 progress (count 1, then each seat's next step, 4 each); 4 end.
function recStart(startBody) { return msg(1, u16(startBody.length), startBody); }
function recBundle(seat, body) { return msg(2, u8(seat), u16(body.length), body); }
function recProgress(steps) {
  const parts = [u8(3), u8(steps.length)];
  for (const s of steps) parts.push(u32(s));
  return Buffer.concat(parts);
}
// 6 closed: the seat, then the step from which on every bundle of it is empty (its next step when it was closed).
function recClosed(seat, step) { return msg(6, u8(seat), u32(step)); }
const REC_END = Buffer.from([4]);

module.exports = {
  T, PROTOCOL, MODE, GAME, PEOPLE, ROOM_OVER, CODE_CHARS, CODE_LEN, SECRET_LEN, MACHINES, START_HEAD, START_MAX,
  REFUSAL, ROOM_OVER_TEXT, newCode, validCode, parseHello, parseBundle, parseStart, fillStart, msg,
  welcome, refused, peopleJoined, peopleReady, peopleGone, peopleBack, peopleClosed, peopleOver,
  recStart, recBundle, recProgress, recClosed, REC_END, u8, u16, u32,
};
