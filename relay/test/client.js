'use strict';
// A test client: a socket that speaks the relay's WebSocket with masked frames, and reads what it is sent.
const net = require('net');
const crypto = require('crypto');
const ws = require('../ws');
const P = require('../proto');

class Client {
  constructor(port, name) {
    this.port = port;
    this.name = name || 'client';
    this.socket = null;
    this.parser = new ws.FrameParser(1 << 20, false);
    this.msgs = [];
    this.waiting = [];
    this.closed = false;
    this.closeCode = null;
    this.onClose = [];
  }

  // Connects and asks for the upgrade. Resolves with the status line's code ('101' when accepted).
  open(headers = {}, path = '/relay') {
    return new Promise((resolve, reject) => {
      const s = net.connect(this.port, '127.0.0.1');
      this.socket = s;
      const key = crypto.randomBytes(16).toString('base64');
      let head = Buffer.alloc(0);
      let upgraded = false;
      s.on('error', (err) => {
        if (!upgraded) reject(err);
      });
      s.on('connect', () => {
        let req = 'GET ' + path + ' HTTP/1.1\r\nHost: relay.test\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
          + 'Sec-WebSocket-Key: ' + key + '\r\nSec-WebSocket-Version: 13\r\n';
        for (const [k, v] of Object.entries(headers)) req += k + ': ' + v + '\r\n';
        s.write(req + '\r\n');
      });
      s.on('data', (chunk) => {
        if (upgraded) return this._frames(chunk);
        head = Buffer.concat([head, chunk]);
        const end = head.indexOf('\r\n\r\n');
        if (end < 0) return;
        const text = head.subarray(0, end).toString('latin1');
        const status = text.split(' ')[1];
        upgraded = true;
        if (status === '101') {
          const accept = /Sec-WebSocket-Accept: (\S+)/.exec(text)[1];
          if (accept !== ws.acceptKey(key)) return reject(new Error('wrong accept key'));
          this.ready = true;
          const rest = head.subarray(end + 4);
          if (rest.length) this._frames(rest);
        }
        this.status = status;
        resolve(status);
      });
      s.on('close', () => {
        this.closed = true;
        for (const f of this.onClose) f();
        for (const w of this.waiting) w.reject(new Error('closed'));
        this.waiting = [];
      });
    });
  }

  _frames(chunk) {
    for (const ev of this.parser.push(chunk)) {
      if (ev.type === 'message') this._got(ev.data);
      else if (ev.type === 'close') this.closeCode = ev.code;
      else if (ev.type === 'error') this.protocolError = ev.code;
    }
  }

  _got(data) {
    const w = this.waiting.shift();
    if (w) w.resolve(data);
    else this.msgs.push(data);
  }

  // The next message from the relay, or a rejection after ms.
  next(ms = 4000) {
    if (this.msgs.length) return Promise.resolve(this.msgs.shift());
    return new Promise((resolve, reject) => {
      const w = { resolve: (d) => { clearTimeout(t); resolve(d); }, reject: (e) => { clearTimeout(t); reject(e); } };
      const t = setTimeout(() => {
        this.waiting = this.waiting.filter((x) => x !== w);
        reject(new Error(this.name + ': no message in ' + ms + ' ms'));
      }, ms);
      this.waiting.push(w);
    });
  }

  // Waits for a message of a given type, skipping others (they stay in order for later).
  async type(t, ms = 4000) {
    const skipped = [];
    for (;;) {
      const m = await this.next(ms);
      if (m[0] === t) {
        this.msgs.unshift(...skipped);
        return m;
      }
      skipped.push(m);
    }
  }

  // Sends a message body (type byte first) as a masked binary frame.
  send(body) {
    this.socket.write(ws.encodeFrame(ws.OP.BINARY, Buffer.from(body), true));
  }

  sendRaw(buf) {
    this.socket.write(buf);
  }

  closedSoon(ms = 4000) {
    if (this.closed) return Promise.resolve();
    return new Promise((resolve, reject) => {
      const t = setTimeout(() => reject(new Error(this.name + ': still open')), ms);
      this.onClose.push(() => { clearTimeout(t); resolve(); });
    });
  }

  end() {
    if (this.socket && !this.closed) this.socket.destroy();
  }
}

function helloBody({ mode, code = '', secret = Buffer.alloc(16), game, fp = 7, pace = 10, protocol = 1, machine = 1 }) {
  const parts = [P.u16(protocol), P.u32(fp), P.u8(mode), Buffer.from(code.padEnd(6, '\0'), 'latin1'), secret,
    P.u8(machine), P.u8(0), P.u8(pace)];
  if (game !== undefined) parts.push(P.u8(game));
  return Buffer.concat([P.u8(P.T.HELLO), ...parts]);
}

function bundleBody(step, orders = Buffer.alloc(0)) {
  return Buffer.concat([P.u8(P.T.BUNDLE), P.u32(step), P.u8(0), P.u16(orders.length), orders]);
}

// The code and the secret of a welcome message (type 129).
function welcomeOf(msg) {
  return { seat: msg[3], code: msg.subarray(4, 10).toString('latin1'), secret: Buffer.from(msg.subarray(10, 26)) };
}

module.exports = { Client, helloBody, bundleBody, welcomeOf };
