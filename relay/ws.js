'use strict';
// WebSocket (RFC 6455) as the relay needs it: the handshake key, a frame reader that checks what the RFC
// asks of it, and a frame writer. Written here, so that nothing is installed from npm.
//
// The reader takes bytes as they come and returns events:
//   { type: 'message', data }   a whole binary message (fragments joined)
//   { type: 'ping', data }      a ping, to be answered with a pong of the same data
//   { type: 'pong' }
//   { type: 'close', code }     the other end closes; the reader is then done
//   { type: 'error', code, text } the frame is wrong or too long; the reader is then done
// Text messages are refused (code 1003): the relay speaks binary only. Memory is bounded: a message
// never holds more than maxMessage bytes, and a frame larger than that is refused before its payload
// is read.

const crypto = require('crypto');

const GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11';
const OP = { CONT: 0x0, TEXT: 0x1, BINARY: 0x2, CLOSE: 0x8, PING: 0x9, PONG: 0xa };
const CLOSE = { NORMAL: 1000, GOING_AWAY: 1001, PROTOCOL: 1002, UNSUPPORTED: 1003, TOO_BIG: 1009, POLICY: 1008 };
const EMPTY = Buffer.alloc(0);

function acceptKey(key) {
  return crypto.createHash('sha1').update(key + GUID).digest('base64');
}

// A key is 16 random bytes in base64: 24 characters ending in "==".
function validKey(key) {
  return typeof key === 'string' && /^[A-Za-z0-9+/]{22}==$/.test(key);
}

function validCloseCode(code) {
  return (code >= 1000 && code <= 1003) || (code >= 1007 && code <= 1011) || (code >= 3000 && code <= 4999);
}

// Writes one frame. A client masks its frames (mask = true); the server does not.
function encodeFrame(opcode, payload, mask) {
  payload = payload || EMPTY;
  const n = payload.length;
  const maskBit = mask ? 0x80 : 0;
  const head = Buffer.alloc(2 + (n < 126 ? 0 : n < 65536 ? 2 : 8) + (mask ? 4 : 0));
  head[0] = 0x80 | opcode;
  if (n < 126) {
    head[1] = maskBit | n;
  } else if (n < 65536) {
    head[1] = maskBit | 126;
    head.writeUInt16BE(n, 2);
  } else {
    head[1] = maskBit | 127;
    head.writeBigUInt64BE(BigInt(n), 2);
  }
  if (!mask) return Buffer.concat([head, payload]);
  const key = crypto.randomBytes(4);
  key.copy(head, head.length - 4);
  const out = Buffer.allocUnsafe(n);
  for (let i = 0; i < n; i++) out[i] = payload[i] ^ key[i & 3];
  return Buffer.concat([head, out]);
}

class FrameParser {
  // maxMessage: most bytes one message may have (counted over its fragments).
  // fromClient: true reads a client's frames (masked); false reads a server's (not masked).
  constructor(maxMessage, fromClient = true) {
    this.maxMessage = maxMessage;
    this.fromClient = fromClient;
    this.dead = false;
    this.hb = [];           // header bytes of the frame being read
    this.frame = null;      // header of the frame whose payload is being read
    this.got = 0;           // payload bytes of that frame read so far
    this.ctl = null;        // payload of a control frame (at most 125 bytes)
    this.acc = null;        // payload of the message being read: one buffer of maxMessage bytes, made on first use
    this.partsLen = 0;      // bytes of that payload so far
    this.inMessage = false; // a fragmented binary message is under way
  }

  push(chunk) {
    const ev = [];
    let pos = 0;
    while (pos < chunk.length && !this.dead) {
      if (!this.frame) {
        this.hb.push(chunk[pos++]);
        if (this.hb.length === 2 && this.fromClient !== !!(this.hb[1] & 0x80)) {
          this._fail(ev, CLOSE.PROTOCOL, this.fromClient ? 'A frame from a client must be masked.' : 'A frame from the server must not be masked.');
        }
        if (!this.dead && this.hb.length >= 2 && this.hb.length === this._headLen()) this._header(ev);
        continue;
      }
      const f = this.frame;
      const take = Math.min(f.len - this.got, chunk.length - pos);
      if (f.control) {
        const piece = Buffer.allocUnsafe(take);
        for (let i = 0; i < take; i++) piece[i] = chunk[pos + i] ^ f.mask[(this.got + i) & 3];
        this.ctl = this.ctl ? Buffer.concat([this.ctl, piece]) : piece;
      } else {
        // One buffer for the whole message: a piece for each fragment cost about 300 bytes each.
        if (!this.acc) this.acc = Buffer.allocUnsafe(this.maxMessage);
        const base = this.partsLen;
        for (let i = 0; i < take; i++) this.acc[base + i] = chunk[pos + i] ^ f.mask[(this.got + i) & 3];
        this.partsLen += take;
      }
      pos += take;
      this.got += take;
      if (this.got === f.len) this._frameEnd(ev);
    }
    return ev;
  }

  // The header is 2 bytes, then 0, 2 or 8 bytes of length, then the 4-byte mask.
  _headLen() {
    const l7 = this.hb[1] & 0x7f;
    return 2 + (l7 === 126 ? 2 : l7 === 127 ? 8 : 0) + (this.fromClient ? 4 : 0);
  }

  _fail(ev, code, text) {
    this.dead = true;
    ev.push({ type: 'error', code, text });
  }

  _header(ev) {
    const h = this.hb;
    this.hb = [];
    const b0 = h[0];
    const fin = (b0 & 0x80) !== 0;
    const op = b0 & 0x0f;
    if (b0 & 0x70) return this._fail(ev, CLOSE.PROTOCOL, 'Reserved bits are set.');
    if (op !== OP.CONT && op !== OP.TEXT && op !== OP.BINARY && op !== OP.CLOSE && op !== OP.PING && op !== OP.PONG) {
      return this._fail(ev, CLOSE.PROTOCOL, 'Unknown frame type.');
    }
    let len = h[1] & 0x7f;
    let p = 2;
    if (len === 126) {
      len = (h[2] << 8) | h[3];
      p = 4;
      if (len < 126) return this._fail(ev, CLOSE.PROTOCOL, 'Length not in its shortest form.');
    } else if (len === 127) {
      if (h[2] & 0x80) return this._fail(ev, CLOSE.PROTOCOL, 'Length has its top bit set.');
      const hi = ((h[2] << 24) | (h[3] << 16) | (h[4] << 8) | h[5]) >>> 0;
      const lo = ((h[6] << 24) | (h[7] << 16) | (h[8] << 8) | h[9]) >>> 0;
      if (hi >= 0x200000) return this._fail(ev, CLOSE.TOO_BIG, 'Message too long.');
      len = hi * 4294967296 + lo;
      p = 10;
      if (len < 65536) return this._fail(ev, CLOSE.PROTOCOL, 'Length not in its shortest form.');
    }
    const mask = this.fromClient ? Buffer.from(h.slice(p, p + 4)) : Buffer.alloc(4);
    const control = op >= 0x8;
    if (control) {
      if (!fin) return this._fail(ev, CLOSE.PROTOCOL, 'Control frames may not be fragmented.');
      if (len > 125) return this._fail(ev, CLOSE.PROTOCOL, 'Control frame too long.');
    } else if (op === OP.TEXT) {
      return this._fail(ev, CLOSE.UNSUPPORTED, 'Text is not used; send binary.');
    } else if (op === OP.CONT) {
      if (!this.inMessage) return this._fail(ev, CLOSE.PROTOCOL, 'Continuation without a message.');
    } else {
      if (this.inMessage) return this._fail(ev, CLOSE.PROTOCOL, 'A new message began before the last one ended.');
      this.inMessage = true;
    }
    if (!control && this.partsLen + len > this.maxMessage) {
      return this._fail(ev, CLOSE.TOO_BIG, 'Message too long.');
    }
    this.frame = { fin, op, len, mask, control };
    this.got = 0;
    if (len === 0) this._frameEnd(ev);
  }

  _frameEnd(ev) {
    const f = this.frame;
    this.frame = null;
    if (f.control) {
      const data = this.ctl || EMPTY;
      this.ctl = null;
      if (f.op === OP.PING) {
        ev.push({ type: 'ping', data });
      } else if (f.op === OP.PONG) {
        ev.push({ type: 'pong' });
      } else {
        if (data.length === 1) return this._fail(ev, CLOSE.PROTOCOL, 'Close frame of one byte.');
        const code = data.length >= 2 ? data.readUInt16BE(0) : CLOSE.NORMAL;
        if (data.length >= 2 && !validCloseCode(code)) return this._fail(ev, CLOSE.PROTOCOL, 'Close code not allowed.');
        this.dead = true;
        ev.push({ type: 'close', code });
      }
      return;
    }
    if (!f.fin) return;
    const data = this.partsLen ? Buffer.from(this.acc.subarray(0, this.partsLen)) : EMPTY;
    this.partsLen = 0;
    this.inMessage = false;
    ev.push({ type: 'message', data });
  }
}

module.exports = { GUID, OP, CLOSE, acceptKey, validKey, encodeFrame, FrameParser };
