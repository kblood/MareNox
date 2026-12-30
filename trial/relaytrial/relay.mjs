// The relay: rooms of two slots. It keeps a journal per room (every order batch and checksum, in arrival order),
// sends the journal to whoever joins, says "go" once both slots are in, and forwards live messages to the other slot
// after --delay ms plus up to --jitter ms (in order, as TCP would). WebSocket framing is done here by hand.
// Listens on 127.0.0.1 only, on a free port it prints as {"port":n}. GET /stats gives its CPU and memory; GET /quit ends it.
//   node relay.mjs [--delay ms] [--jitter ms] [--ttl seconds]
import http from 'node:http';
import crypto from 'node:crypto';

const arg = (name, dflt) => { const i = process.argv.indexOf('--' + name); return i >= 0 ? process.argv[i + 1] : dflt; };
const DELAY = +arg('delay', 0), JITTER = +arg('jitter', 0), TTL = +arg('ttl', 300);
const GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11';
const rooms = new Map();
const totals = { joins: 0, msgsIn: 0, msgsOut: 0, bytesOut: 0 };
const started = performance.now();

function frame(text) {
  const payload = Buffer.from(text, 'utf8');
  const n = payload.length;
  let h;
  if (n < 126) { h = Buffer.from([0x81, n]); }
  else if (n < 65536) { h = Buffer.alloc(4); h[0] = 0x81; h[1] = 126; h.writeUInt16BE(n, 2); }
  else { h = Buffer.alloc(10); h[0] = 0x81; h[1] = 127; h.writeBigUInt64BE(BigInt(n), 2); }
  return Buffer.concat([h, payload]);
}

function sendNow(c, text) {
  if (!c.open) return;
  const f = frame(text);
  c.sock.write(f);
  totals.msgsOut++;
  totals.bytesOut += f.length;
}

// in order per receiver: a message is never due before the one sent before it
function schedule(dst, text) {
  if (DELAY === 0 && JITTER === 0) { sendNow(dst, text); return; }
  const now = performance.now();
  const due = Math.max(now + DELAY + (JITTER ? Math.random() * JITTER : 0), dst.lastDue);
  dst.lastDue = due;
  setTimeout(() => sendNow(dst, text), due - now);
}

function drop(c) {
  if (!c.open) return;
  c.open = false;
  if (c.room && c.room.members[c.slot] === c) c.room.members[c.slot] = null;
}

function onText(c, text) {
  const m = JSON.parse(text);
  if (m.t === 'join') {
    const slot = m.slot | 0;
    if (slot !== 0 && slot !== 1) return;
    let room = rooms.get(m.room);
    if (!room) { room = { journal: [], members: [null, null], started: false }; rooms.set(m.room, room); }
    if (room.members[slot] && room.members[slot].open) { sendNow(c, JSON.stringify({ t: 'error', why: 'slot taken' })); return; }
    room.members[slot] = c;
    c.room = room;
    c.slot = slot;
    totals.joins++;
    // the journal goes out in one piece, synchronously, so nothing is missed or sent twice
    const parts = [frame(JSON.stringify({ t: 'welcome', slot }))];
    for (const e of room.journal) parts.push(frame(e));
    parts.push(frame(JSON.stringify({ t: 'journal-end', n: room.journal.length })));
    c.sock.write(Buffer.concat(parts));
    totals.msgsOut += room.journal.length + 2;
    if (!room.started && room.members[0] && room.members[1]) {
      room.started = true;
      for (const p of room.members) sendNow(p, '{"t":"go"}');
    }
  } else if ((m.t === 'o' || m.t === 'c') && c.room) {
    totals.msgsIn++;
    const entry = JSON.stringify(Object.assign(m, { slot: c.slot }));
    c.room.journal.push(entry);
    const peer = c.room.members[1 - c.slot];
    if (peer && peer.open) schedule(peer, entry);
  }
}

// WebSocket frames from a client (always masked, never fragmented here)
function onData(c, chunk) {
  c.buf = c.buf.length ? Buffer.concat([c.buf, chunk]) : chunk;
  for (;;) {
    if (c.buf.length < 2) return;
    const b0 = c.buf[0], b1 = c.buf[1];
    const op = b0 & 15, masked = (b1 & 128) !== 0;
    let len = b1 & 127, off = 2;
    if (len === 126) { if (c.buf.length < 4) return; len = c.buf.readUInt16BE(2); off = 4; }
    else if (len === 127) { if (c.buf.length < 10) return; len = Number(c.buf.readBigUInt64BE(2)); off = 10; }
    let mask = null;
    if (masked) { if (c.buf.length < off + 4) return; mask = c.buf.subarray(off, off + 4); off += 4; }
    if (c.buf.length < off + len) return;
    const payload = Buffer.from(c.buf.subarray(off, off + len));
    c.buf = c.buf.subarray(off + len);
    if (mask) for (let i = 0; i < len; i++) payload[i] ^= mask[i & 3];
    if (!(b0 & 128)) { c.sock.end(); drop(c); return; }      // fragments: not used by the measurement
    if (op === 1) onText(c, payload.toString('utf8'));
    else if (op === 8) { c.sock.end(); drop(c); return; }
    else if (op === 9) c.sock.write(Buffer.from([0x8a, 0]));  // ping: pong
  }
}

const server = http.createServer((req, res) => {
  if (req.url === '/stats') {
    const m = process.memoryUsage();
    const cpu = process.cpuUsage();
    let live = 0;
    for (const r of rooms.values()) for (const p of r.members) if (p && p.open) live++;
    res.setHeader('content-type', 'application/json');
    res.end(JSON.stringify({ cpuMs: (cpu.user + cpu.system) / 1000, rssMB: m.rss / 1048576, heapMB: m.heapUsed / 1048576,
      rooms: rooms.size, liveClients: live, journalEntries: [...rooms.values()].reduce((a, r) => a + r.journal.length, 0),
      wallMs: performance.now() - started, ...totals }));
    return;
  }
  if (req.url === '/quit') { res.end('bye'); setTimeout(() => process.exit(0), 20); return; }
  res.statusCode = 404;
  res.end();
});

server.on('upgrade', (req, sock, head) => {
  const key = req.headers['sec-websocket-key'];
  if (!key || req.url !== '/ws') { sock.destroy(); return; }
  const accept = crypto.createHash('sha1').update(key + GUID).digest('base64');
  sock.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ' + accept + '\r\n\r\n');
  const c = { sock, buf: Buffer.alloc(0), room: null, slot: -1, open: true, lastDue: 0 };
  sock.on('data', (d) => onData(c, d));
  sock.on('close', () => drop(c));
  sock.on('error', () => drop(c));
  if (head && head.length) onData(c, head);
});

server.listen(0, '127.0.0.1', () => {
  console.log(JSON.stringify({ port: server.address().port, delay: DELAY, jitter: JITTER }));
});
setTimeout(() => process.exit(0), TTL * 1000);
