'use strict';
// The relay's network side: the HTTP answer (health), the WebSocket upgrade, the lines, their limits and the
// clock. The rooms are in rooms.js; the words in proto.js. Nothing here reads an order.

const http = require('http');
const ws = require('./ws');
const P = require('./proto');
const { Registry, addrKey } = require('./rooms');
const DEFAULT_LIMITS = require('./limits');
const { makeLog } = require('./log');

class Bucket {
  constructor(size, perSecond, now) {
    this.size = size;
    this.rate = perSecond;
    this.level = size;
    this.at = now;
  }

  take(n, now) {
    this.level = Math.min(this.size, this.level + (Math.max(0, now - this.at) / 1000) * this.rate);
    this.at = now;
    if (n > this.level) return false;
    this.level -= n;
    return true;
  }
}

// One connection. The registry sees it through send, say, refuse, end and stream.
class Line {
  constructor(relay, socket, addr, id) {
    this.relay = relay;
    this.socket = socket;
    this.addr = addr;
    this.id = id;
    const now = relay.now();
    this.parser = new ws.FrameParser(relay.limits.PASS_MESSAGE_MAX, true);
    this.hello = false;
    this.kind = null;      // 'turns', 'host' or 'guest', set by the registry
    this.room = null;
    this.seat = null;
    this.connectedAt = now;
    this.lastFrame = now;
    this.msgs = new Bucket(relay.limits.TURNS_MESSAGES_PER_SECOND, relay.limits.TURNS_MESSAGES_PER_SECOND, now);
    this.bytes = new Bucket(relay.limits.TURNS_BYTES_PER_SECOND, relay.limits.TURNS_BYTES_PER_SECOND, now);
    this.inflight = 0;     // bytes given to the socket and not yet flushed
    this.heldBytes = 0;    // frames waiting until a journal has been sent
    this.held = [];
    this.iter = null;      // the journal being streamed, if any
    this.dead = false;
    this.closing = false;
    this.timer = null;
  }

  setLimits() {
    const L = this.relay.limits;
    const now = this.relay.now();
    if (this.kind === 'turns') {
      this.msgs = new Bucket(L.TURNS_MESSAGES_PER_SECOND, L.TURNS_MESSAGES_PER_SECOND, now);
      this.bytes = new Bucket(L.TURNS_BYTES_PER_SECOND, L.TURNS_BYTES_PER_SECOND, now);
    } else {
      this.msgs = new Bucket(L.PASS_MESSAGES_PER_SECOND, L.PASS_MESSAGES_PER_SECOND, now);
      this.bytes = this.kind === 'host'
        ? new Bucket(L.PASS_HOST_BURST, L.PASS_HOST_BYTES_PER_SECOND, now)
        : new Bucket(L.PASS_GUEST_BURST, L.PASS_GUEST_BYTES_PER_SECOND, now);
    }
  }

  // What a kept frame counts in the memory: its bytes and the piece of memory around them.
  cost(n) {
    return n + this.relay.limits.ITEM_COST;
  }

  // Sends one message body (type byte first) to the other end.
  send(body) {
    if (this.dead || this.closing) return;
    this._queue(ws.encodeFrame(ws.OP.BINARY, body));
  }

  say(num, text) {
    this.send(P.refused(num, text));
  }

  refuse(num, text) {
    this.say(num, text);
    this.end();
  }

  // Sends the bodies of an iterable one at a time, as the socket takes them. Other messages wait behind them.
  stream(iterable) {
    if (this.dead || this.closing) return;
    this.iter = iterable[Symbol.iterator]();
    this._pump();
  }

  // Closes after what is sent. The journal, if one is still going, is dropped; what waits behind it is sent.
  end(code = ws.CLOSE.NORMAL) {
    if (this.dead || this.closing) return;
    this.iter = null;
    this._flushHeld();
    this.closing = true;
    const payload = Buffer.alloc(2);
    payload.writeUInt16BE(code, 0);
    this.socket.end(ws.encodeFrame(ws.OP.CLOSE, payload));
    this.timer = setTimeout(() => this.kill(), 1000);
    this.timer.unref();
  }

  // The line reads too slowly: what it holds is dropped. It is told why, if the socket still takes the sentence.
  _overflow() {
    if (this.dead || this.closing) return;
    this.iter = null;
    this.relay.queued -= this.heldBytes;
    this.heldBytes = 0;
    this.held = [];
    this.closing = true;
    const payload = Buffer.alloc(2);
    payload.writeUInt16BE(ws.CLOSE.POLICY, 0);
    this.socket.end(Buffer.concat([
      ws.encodeFrame(ws.OP.BINARY, P.refused(22)),
      ws.encodeFrame(ws.OP.CLOSE, payload),
    ]));
    this.timer = setTimeout(() => this.kill(), 1000);
    this.timer.unref();
  }

  // Cuts the line at once.
  kill() {
    if (this.dead) return;
    this._release();
    this.socket.destroy();
  }

  onData(chunk) {
    if (this.dead || this.closing) return;
    const relay = this.relay;
    this.lastFrame = relay.now();
    const events = this.parser.push(chunk);
    for (const ev of events) {
      if (this.dead || this.closing) return;
      if (ev.type === 'message') {
        relay.message(this, ev.data);
      } else if (ev.type === 'ping') {
        if (!this.msgs.take(1, relay.now())) return this.refuse(18);
        this._put(ws.encodeFrame(ws.OP.PONG, ev.data), false);
      } else if (ev.type === 'close') {
        return this.end(ev.code);
      } else if (ev.type === 'error') {
        const num = ev.code === ws.CLOSE.TOO_BIG ? 19 : 16;
        this.say(num);
        return this.end(ev.code);
      }
    }
  }

  onClosed() {
    if (this.timer) clearTimeout(this.timer);
    this._release();
  }

  _over(n) {
    return this.inflight + this.heldBytes + n > this.relay.limits.LINE_QUEUE_MAX
      || this.relay.queued + n > this.relay.limits.QUEUE_TOTAL_MAX;
  }

  _queue(frame) {
    if (this.iter) {
      const n = this.cost(frame.length);
      if (this._over(n)) return this._overflow();
      this.held.push(frame);
      this.heldBytes += n;
      this.relay.queued += n;
      return;
    }
    this._put(frame, false);
  }

  // counted: the frame's cost is already in the relay's count (it was held).
  _put(frame, counted) {
    const n = this.cost(frame.length);
    if (!counted) {
      if (this._over(n)) return this._overflow();
      this.relay.queued += n;
    }
    this.inflight += n;
    this.socket.write(frame, () => {
      if (this.dead) return;
      this.inflight -= n;
      this.relay.queued -= n;
      this._pump();
    });
  }

  _flushHeld() {
    const held = this.held;
    this.held = [];
    for (const f of held) {
      this.heldBytes -= this.cost(f.length);
      this._put(f, true);
    }
  }

  _pump() {
    if (!this.iter || this.dead || this.closing) return;
    while (this.iter && this.inflight < this.relay.limits.JOURNAL_WINDOW && !this.dead) {
      const r = this.iter.next();
      if (r.done) {
        this.iter = null;
        this._flushHeld();
        return;
      }
      this._put(ws.encodeFrame(ws.OP.BINARY, r.value), false);
    }
  }

  // Gives back what this line still holds in the relay's count.
  _release() {
    if (this.dead) return;
    this.dead = true;
    this.relay.queued -= this.inflight + this.heldBytes;
    this.inflight = 0;
    this.heldBytes = 0;
    this.held = [];
    this.iter = null;
  }
}

class Relay {
  constructor(opts = {}) {
    this.limits = Object.assign({}, DEFAULT_LIMITS, opts.limits || {});
    // Every time limit is counted on a clock that only goes forward: the machine's wall clock may be set (and then every line would
    // look silent for an hour). Only the log's time stamps are the wall clock's.
    this.now = opts.now || (() => performance.now());
    this.tickMs = opts.tickMs || 1000;
    this.log = makeLog(opts.logSink || ((s) => process.stdout.write(s)), opts.now || (() => Date.now()));
    this.origins = new Set(opts.origins || []);
    this.trustProxy = !!opts.trustProxy;
    this.registry = new Registry({ limits: this.limits, rand: opts.rand, now: this.now, log: this.log });
    this.queued = 0;
    this.lines = new Set();
    this.perAddress = new Map();
    this.nextLine = 1;
    this.stopping = false;
    this.timer = null;
    this.onStopped = null;
    this.started = this.now();
    this.pending = 0;         // connections that have not upgraded yet
    this.server = http.createServer((req, res) => this._http(req, res));
    // A connection may take this long to send its head, and a silent one is cut at the same time.
    this.server.headersTimeout = this.limits.HELLO_MS;
    this.server.requestTimeout = 2 * this.limits.HELLO_MS;
    this.server.maxConnections = this.limits.LINES_MAX + this.limits.PENDING_MAX;
    this.server.on('connection', (socket) => this._connection(socket));
    this.server.on('upgrade', (req, socket, head) => this._upgrade(req, socket, head));
  }

  // A connection before its upgrade: at most PENDING_MAX of them, and one that has not upgraded in the hello time is cut, also when it
  // is not silent. The upgrade takes it out of that count.
  _connection(socket) {
    socket.on('error', () => {});
    if (this.pending >= this.limits.PENDING_MAX) {
      socket.destroy();
      return;
    }
    this.pending++;
    let counted = true;
    const life = setTimeout(() => socket.destroy(), this.limits.HELLO_MS);
    life.unref();
    socket._relayDone = () => {
      clearTimeout(life);
      if (counted) {
        counted = false;
        this.pending--;
      }
    };
    socket.once('close', () => socket._relayDone());
  }

  listen(port = 0, host = '127.0.0.1') {
    return new Promise((resolve, reject) => {
      this.server.once('error', reject);
      this.server.listen(port, host, () => {
        this.timer = setInterval(() => this._tick(), this.tickMs);
        this.timer.unref();
        this.log('relay listening', { port: this.server.address().port });
        resolve(this.server.address().port);
      });
    });
  }

  // Stops: rooms end with a reason, every line is closed, the port is given back.
  close() {
    return new Promise((resolve) => {
      this.stopping = true;
      clearInterval(this.timer);
      this.registry.closeAll();
      this.server.close();
      this.onStopped = resolve;
      for (const line of [...this.lines]) line.end(ws.CLOSE.GOING_AWAY);
      const force = setTimeout(() => {
        for (const line of [...this.lines]) line.kill();
      }, 2000);
      force.unref();
      this._checkStopped();
      this.log('relay stopped');
    });
  }

  memory() {
    return this.queued + this.registry.stats().ordersBytes;
  }

  health() {
    const s = this.registry.stats();
    return {
      ok: !this.stopping,
      rooms: s.rooms,
      lines: this.lines.size,
      queuedBytes: this.queued,
      ordersBytes: s.ordersBytes,
      uptimeSeconds: Math.floor((this.now() - this.started) / 1000),
    };
  }

  // The address of a player: the socket's own, or, when Apache is known to be in front, the last address in
  // its X-Forwarded-For (Apache adds the real one last). Only believed from a loopback peer.
  _address(req, socket) {
    const peer = socket.remoteAddress || '';
    if (this.trustProxy && /^(::1|127\.\d+\.\d+\.\d+|::ffff:127\.\d+\.\d+\.\d+)$/.test(peer)) {
      const xff = req.headers['x-forwarded-for'];
      if (xff) {
        const parts = String(xff).split(',');
        const last = parts[parts.length - 1].trim();
        if (last) return addrKey(last);   // an IPv6 player counts as the /64, behind Apache too
      }
    }
    return addrKey(peer);
  }

  _http(req, res) {
    const path = (req.url || '').split('?')[0];
    if (req.method === 'GET' && path === '/health') {
      res.writeHead(200, { 'content-type': 'application/json', 'cache-control': 'no-store', connection: 'close' });
      res.end(JSON.stringify(this.health()));
      return;
    }
    res.writeHead(404, { 'content-length': '0', connection: 'close' });
    res.end();
  }

  _upgrade(req, socket, head) {
    socket.on('error', () => {});
    const L = this.limits;
    const reject = (status) => socket.end(`HTTP/1.1 ${status}\r\nConnection: close\r\nContent-Length: 0\r\n\r\n`);
    const key = req.headers['sec-websocket-key'];
    const connection = String(req.headers.connection || '');
    const upgrade = String(req.headers.upgrade || '').toLowerCase() === 'websocket' && /(^|,)\s*upgrade\s*(,|$)/i.test(connection);
    if (!upgrade || req.headers['sec-websocket-version'] !== '13' || !ws.validKey(key)) return reject('400 Bad Request');
    if (this.stopping || this.lines.size >= L.LINES_MAX) return reject('503 Service Unavailable');
    if (req.headers.origin !== undefined && !this.origins.has(String(req.headers.origin))) return reject('403 Forbidden');
    const addr = this._address(req, socket);
    if ((this.perAddress.get(addr) || 0) >= L.LINES_PER_ADDRESS) return reject('429 Too Many Requests');
    if (socket._relayDone) socket._relayDone();   // from here the line is timed by the hello and idle rules
    socket.setTimeout(0);
    socket.setNoDelay(true);
    socket.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
      + 'Sec-WebSocket-Accept: ' + ws.acceptKey(key) + '\r\n\r\n');
    const line = new Line(this, socket, addr, this.nextLine++);
    this.lines.add(line);
    this.perAddress.set(addr, (this.perAddress.get(addr) || 0) + 1);
    socket.on('data', (chunk) => line.onData(chunk));
    socket.on('end', () => socket.end());
    socket.resume();
    socket.on('close', () => this._lineClosed(line));
    if (head && head.length) line.onData(head);
  }

  _lineClosed(line) {
    if (!this.lines.delete(line)) return;
    const n = (this.perAddress.get(line.addr) || 1) - 1;
    if (n > 0) this.perAddress.set(line.addr, n);
    else this.perAddress.delete(line.addr);
    line.onClosed();
    this.registry.lineGone(line);
    this._checkStopped();
  }

  _checkStopped() {
    if (this.stopping && this.lines.size === 0 && this.onStopped) {
      const done = this.onStopped;
      this.onStopped = null;
      done();
    }
  }

  // A message from a line: the size, the rate, the hello, then the registry.
  message(line, data) {
    const L = this.limits;
    const now = this.now();
    const max = !line.hello || line.kind === 'turns' ? L.TURNS_MESSAGE_MAX : L.PASS_MESSAGE_MAX;
    if (data.length > max) return line.refuse(19);
    if (!line.msgs.take(1, now) || !line.bytes.take(data.length, now)) return line.refuse(18);
    if (!line.hello) {
      if (data[0] !== P.T.HELLO) return line.refuse(16);
      const h = P.parseHello(data.subarray(1));
      if (!h) return line.refuse(1);
      const r = this.registry.hello(line, h);
      if (r) return line.refuse(r);
      line.hello = true;
      line.setLimits();
      return undefined;
    }
    return this.registry.message(line, data[0], data.subarray(1));
  }

  _tick() {
    const now = this.now();
    for (const line of [...this.lines]) {
      if (line.dead || line.closing) continue;
      if (!line.hello && now - line.connectedAt >= this.limits.HELLO_MS) line.refuse(11);
      else if (line.hello && now - line.lastFrame >= this.limits.IDLE_MS) line.refuse(24);
    }
    this.registry.tick(now);
  }
}

function createRelay(opts) {
  return new Relay(opts);
}

module.exports = { createRelay, Relay, Line, Bucket };
