'use strict';
// Rooms and the people in them. The relay knows a room's kind, its people, its state and the head of each
// bundle; never the orders. It does not touch sockets: a line is anything with these methods:
//   send(body)        one message (the type byte first); say(num) and refuse(num) send a refusal,
//                     refuse() also closes the line; end() closes it after what is sent;
//   stream(iterable)  sends the bodies one at a time, as the line can take them (the journal).
// Every function here takes the time from the registry's clock, so the tests can run a day in a second.
//
// Two kinds of room:
//   turns  Mare Nox: two seats, ordered bundles, a start, seats kept for coming back, a journal.
//   host   Salt & Glow: a host and up to three guests; the host's bytes go to the guest named, the
//          guests' bytes go to the host. Nothing is kept.

const crypto = require('crypto');
const P = require('./proto');

const { T, GAME, MODE, ROOM_OVER } = P;
const ZERO_SECRET = Buffer.alloc(P.SECRET_LEN);
const SOFT_REFUSALS = new Set([15, 17]); // refusals that leave the line open
const HOUR = 3600e3;
const MINUTE = 60e3;

// The address a limit counts. An IPv6 address counts as its network (the first 64 bits): one customer may
// have a whole network of them, and each would otherwise get its own allowance. An IPv4 address, also in
// its IPv6 form (::ffff:1.2.3.4), counts as itself.
function addrKey(addr) {
  const s = String(addr || '');
  if (s.indexOf(':') < 0) return s;
  if (s.startsWith('::ffff:') && s.indexOf('.') > 0) return s.slice(7);
  const halves = s.split('::');
  const head = halves[0] ? halves[0].split(':') : [];
  const tail = halves.length > 1 && halves[1] ? halves[1].split(':') : [];
  const fill = halves.length > 1 ? Math.max(8 - head.length - tail.length, 0) : 0;
  const groups = head.concat(new Array(fill).fill('0'), tail);
  return groups.slice(0, 4).map((g) => (parseInt(g, 16) || 0).toString(16)).join(':');
}

class Seat {
  constructor(index, line, pace, now) {
    this.index = index;
    this.line = line;
    this.pace = pace;
    this.secret = null;     // kept while the seat may be come back to; a closed seat keeps it too
    this.ready = false;
    this.goneAt = 0;        // when the line was lost (0 while there is one)
    this.closed = false;
    this.nextStep = 0;      // the step the relay expects from this seat next
    this.lastBundle = null; // the last bundle the relay passed on from this seat
    this.lastSeen = now;    // the last message from this seat
  }
}

class Room {
  constructor(id, code, game, fingerprint, maker, now) {
    this.id = id;           // a number for the log; the code is never logged
    this.code = code;
    this.game = game;
    this.fingerprint = fingerprint;
    this.maker = maker;     // the address that made it, for the limit on open rooms
    this.kind = game === GAME.SALT_GLOW ? 'host' : 'turns';
    this.state = 'open';    // open, full, playing, over (turns); open, over (host)
    this.seats = [];
    this.createdAt = now;
    this.openedAt = now;    // since when the room waits for a second person (turns)
    this.fullAt = 0;        // when both seats were in (a full room must start within the open-room time)
    this.emptySince = 0;
    this.warStart = 0;
    this.start = null;
    this.journal = [];      // blocks { buf, used } of whole records: the start, then every bundle with orders
    this.journalBytes = 0;  // the memory the blocks take, not only what is written in them
  }

  sendAll(body, except) {
    for (const s of this.seats) if (s && s.line && s.line !== except) s.line.send(body);
  }
}

// The journal for a seat coming back, as messages of at most JOURNAL_PIECE_MAX bytes. The records and the
// progress of the seats are taken now, so bundles that come later are not in it twice.
function journalBodies(room, limits) {
  // The view of a block ends where it is written to now: what is added later goes to the seat as it happens.
  const recs = room.journal.map((k) => k.buf.subarray(0, k.used));
  recs.push(P.recProgress([0, 1].map((i) => (room.seats[i] ? room.seats[i].nextStep : 0))));   // always two seats, also before the second has come
  recs.push(P.REC_END);
  const cap = limits.JOURNAL_PIECE_MAX - 4;
  return (function* pieces() {
    let piece = [];
    let size = 0;
    let no = 0;
    for (const r of recs) {
      if (size > 0 && size + r.length > cap) {
        yield P.msg(T.JOURNAL, P.u16(no++), P.u8(0), ...piece);
        piece = [];
        size = 0;
      }
      piece.push(r);
      size += r.length;
    }
    yield P.msg(T.JOURNAL, P.u16(no), P.u8(1), ...piece);
  })();
}

class Registry {
  constructor(opts) {
    this.L = opts.limits;
    // the seed and the draw of a start; a test may give its own through createRelay({ rand }), so that it knows the corners
    this.rand = opts.rand || (() => ({ seed: crypto.randomInt(65536), draw: crypto.randomInt(4294967296) }));
    this.now = opts.now;
    this.log = opts.log || (() => {});
    this.rooms = new Map();   // code -> Room
    this.addrs = new Map();   // address (addrKey) -> { made: [times], wrong: [times] }
    this.wrongAll = [];       // times of all wrong codes in the last minute, from every address
    this.nextId = 1;
    this.ordersTotal = 0;     // bytes of journal in all rooms
  }

  stats() {
    return { rooms: this.rooms.size, ordersBytes: this.ordersTotal };
  }

  // The record of an address. A crowd of addresses must not fill the memory, nor keep new ones out: when the table is full the oldest goes.
  _rec(addr) {
    const key = addrKey(addr);
    let r = this.addrs.get(key);
    if (!r) {
      if (this.addrs.size >= this.L.ADDRESSES_MAX) this.addrs.delete(this.addrs.keys().next().value);
      r = { made: [], wrong: [] };
      this.addrs.set(key, r);
    }
    return r;
  }

  // A wrong code or seat secret, counted for its address and for all of them together.
  _wrong(rec, now) {
    this.wrongAll.push(now);
    rec.wrong.push(now);
  }

  // Drops the times older than ms from a list kept in order; returns how many are left.
  _recent(list, now, ms) {
    let i = 0;
    while (i < list.length && now - list[i] >= ms) i++;
    if (i) list.splice(0, i);
    return list.length;
  }

  // The hello. Returns null when the line is in a room, or the refusal number.
  hello(line, h) {
    const now = this.now();
    if (h.protocol !== P.PROTOCOL) return 2;
    if (h.mode < MODE.MAKE || h.mode > MODE.BACK || h.game > GAME.SALT_GLOW || h.pace < 1) return 1;
    if (h.mode === MODE.MAKE) return this._make(line, h, now);
    return this._enter(line, h, now);
  }

  _make(line, h, now) {
    const L = this.L;
    const rec = this._rec(line.addr);
    if (this._recent(rec.made, now, HOUR) >= L.ROOMS_MADE_PER_HOUR) return 9;
    const key = addrKey(line.addr);
    let open = 0;
    for (const r of this.rooms.values()) if (r.maker === key && r.state === 'open' && r.seats[0].line) open++;   // one whose host is away does not count
    if (open >= L.OPEN_ROOMS_PER_ADDRESS) return 8;
    if (this.rooms.size >= L.ROOMS_MAX) {
      // no room is free: one that waits for its war with nobody in it gives way, the oldest first
      const empty = [...this.rooms.values()].find((r) => (r.state === 'open' || r.state === 'full') && !r.seats.some((s) => s && s.line));
      if (!empty) return 10;
      this._end(empty, ROOM_OVER.HOST_LEFT);
    }
    let code;
    do code = P.newCode(); while (this.rooms.has(code));
    const room = new Room(this.nextId++, code, h.game, h.fingerprint, key, now);
    this.rooms.set(code, room);
    rec.made.push(now);
    const secret = room.kind === 'turns' ? crypto.randomBytes(P.SECRET_LEN) : ZERO_SECRET;
    const seat = new Seat(0, line, h.pace, now);
    seat.secret = secret;
    room.seats[0] = seat;
    this._bind(line, room, 0);
    line.send(P.welcome(P.PROTOCOL, 0, code, secret));
    this.log('room made', { room: room.id, game: h.game });
    return null;
  }

  // Join and come back. Wrong codes and wrong secrets are counted per address.
  _enter(line, h, now) {
    const room = P.validCode(h.code) ? this.rooms.get(h.code) : undefined;
    const rec = this._rec(line.addr);
    // Who shows a seat's secret is not guessing: other people's wrong codes do not keep it out of its war.
    if (!(room && h.mode === MODE.BACK && this._seatOf(room, h.secret))) {
      if (this._recent(this.wrongAll, now, MINUTE) >= this.L.WRONG_CODES_ALL_PER_MINUTE) return 5;
      if (this._recent(rec.wrong, now, MINUTE) >= this.L.WRONG_CODES_PER_MINUTE) return 5;
    }
    if (!room) {
      this._wrong(rec, now);
      return 4;
    }
    if (room.game !== h.game) return 7;
    if (room.fingerprint !== h.fingerprint) return 3;
    return h.mode === MODE.BACK ? this._back(line, room, h, now) : this._join(line, room, h, now);
  }

  _join(line, room, h, now) {
    if (room.kind === 'turns') {
      if (room.state !== 'open') return 6;
      // a guest that lost its line may still have the place: whoever comes first has it, so nobody waits for somebody who is not coming
      const seat = new Seat(1, line, h.pace, now);
      seat.secret = crypto.randomBytes(P.SECRET_LEN);
      room.seats[1] = seat;
      room.state = 'full';
      room.fullAt = now;
      this._bind(line, room, 1);
      line.send(P.welcome(P.PROTOCOL, 1, room.code, seat.secret));
      if (!room.seats[0].line) line.send(P.peopleGone(0));   // the host is away just now, and may come back
      room.sendAll(P.peopleJoined(1), line);
      this.log('room joined', { room: room.id });
      return null;
    }
    let idx = -1;
    for (let i = 1; i < 4; i++) {
      if (!room.seats[i]) {
        idx = i;
        break;
      }
    }
    if (idx < 0) return 6;
    room.seats[idx] = new Seat(idx, line, h.pace, now);
    room.emptySince = 0;
    this._bind(line, room, idx);
    line.send(P.welcome(P.PROTOCOL, idx, room.code, ZERO_SECRET));
    room.sendAll(P.peopleJoined(idx), line);
    this.log('guest joined', { room: room.id, seat: idx });
    return null;
  }

  // The seat this secret belongs to, or null.
  _seatOf(room, secret) {
    if (room.kind !== 'turns') return null;
    return room.seats.find((s) => s && s.secret && crypto.timingSafeEqual(s.secret, secret)) || null;
  }

  _back(line, room, h, now) {
    if (room.kind !== 'turns') return 13;
    const seat = this._seatOf(room, h.secret);
    if (!seat) {
      this._wrong(this._rec(line.addr), now);
      return 13;
    }
    if (seat.closed) return 14;
    if (seat.line) this._drop(seat.line); // the old line is still there: it is replaced
    seat.line = line;
    seat.goneAt = 0;
    seat.lastSeen = now;
    this._bind(line, room, seat.index);
    if (seat.index === 1 && room.state === 'open') {   // the guest is in its room again
      room.state = 'full';
      room.fullAt = now;
    }
    line.send(P.welcome(P.PROTOCOL, seat.index, room.code, seat.secret));
    line.stream(journalBodies(room, this.L));
    // Before the war: who came, left or said ready while the line was gone is told after the journal.
    const waits = room.state === 'open' || room.state === 'full';
    if (waits) {
      // The ready states first: a host says its own again when it hears "joined", and must know it by then.
      for (const s of room.seats) if (s && s.line) line.send(P.peopleReady(s.index, s.ready));
      for (const s of room.seats) if (s && s !== seat) line.send(s.line ? P.peopleJoined(s.index) : P.peopleGone(s.index));
    }
    room.sendAll(P.peopleBack(seat.index), line);
    if (waits) room.sendAll(P.peopleReady(seat.index, seat.ready), line);   // "gone" took its ready away from the others
    this.log('seat back', { room: room.id, seat: seat.index });
    return null;
  }

  _drop(line) {
    line.room = null;
    line.end();
  }

  _bind(line, room, index) {
    line.room = room;
    line.seat = index;
    line.kind = room.kind === 'turns' ? 'turns' : index === 0 ? 'host' : 'guest';
  }

  // A message after the hello. Refusals go to the line; a violation closes it.
  message(line, type, body) {
    const now = this.now();
    const room = line.room;
    const seat = room ? room.seats[line.seat] : null;
    if (seat) seat.lastSeen = now;
    let r = null;
    switch (type) {
      case T.READY: r = this._ready(room, seat, body); break;
      case T.LEAVE:
        this.lineGone(line, true);
        line.end();
        return;
      case T.CLOSE_SEAT: r = this._closeSeat(line, room, body, now); break;
      case T.PASS: r = this._pass(line, room, body); break;
      case T.START: r = this._start(line, room, body, now); break;
      case T.BUNDLE: r = this._bundle(line, room, body, now); break;
      case T.PING:
        line.send(P.msg(T.PONG));
        return;
      default: r = 16;
    }
    if (r) {
      if (SOFT_REFUSALS.has(r)) line.say(r);
      else line.refuse(r);
    }
  }

  _ready(room, seat, body) {
    if (!room || room.kind !== 'turns' || !seat || body.length !== 1) return 16;
    if (room.state !== 'open' && room.state !== 'full') return null;
    seat.ready = body[0] === 1;
    room.sendAll(P.peopleReady(seat.index, seat.ready));
    return null;
  }

  _start(line, room, body, now) {
    if (!room || room.kind !== 'turns') return 16;
    const st = P.parseStart(body);
    if (!st) return 16;
    if (line.seat !== 0 || room.state !== 'full') return 15;
    const a = room.seats[0];
    const b = room.seats[1];
    if (!a || !b || !a.line || !b.line || !a.ready || !b.ready) return 15;
    const rand = st.flags & 1 ? this.rand() : null;
    const start = P.fillStart(body, rand, Math.min(a.pace, b.pace));
    room.start = start;
    room.warStart = now;
    room.state = 'playing';
    if (!this._addOrders(room, P.recStart(start))) {
      this._end(room, ROOM_OVER.ORDERS_TOO_MANY);
      return null;
    }
    room.sendAll(P.msg(T.START_OUT, start));
    this.log('war started', { room: room.id });
    return null;
  }

  _bundle(line, room, body, now) {
    if (!room || room.kind !== 'turns' || room.state !== 'playing') return 16;
    const b = P.parseBundle(body);
    if (!b) return 16;
    const seat = room.seats[line.seat];
    if (seat.closed) return null;           // all of a closed seat's bundles count as empty
    if (b.step < seat.nextStep) return null; // late or doubled: dropped
    if (b.step > seat.nextStep) return 23;
    seat.nextStep = b.step + 1;
    seat.lastBundle = body;
    if (b.ordersLength > 0 && !this._addOrders(room, P.recBundle(seat.index, body))) {
      this._end(room, ROOM_OVER.ORDERS_TOO_MANY);
      return null;
    }
    room.sendAll(P.msg(T.BUNDLE_OUT, P.u8(seat.index), body));
    return null;
  }

  // Records are packed into blocks. A record kept alone takes about 100 bytes more than its own 20, and two
  // busy people would fill the room's space in half an hour. A block counts in full when it is made.
  _addOrders(room, rec) {
    const last = room.journal[room.journal.length - 1];
    if (last && last.used + rec.length <= last.buf.length) {
      rec.copy(last.buf, last.used);
      last.used += rec.length;
      return true;
    }
    const size = Math.max(this.L.ORDERS_BLOCK, rec.length);
    const cost = size + this.L.ITEM_COST;
    if (room.journalBytes + cost > this.L.ORDERS_MAX_PER_ROOM) return false;
    // All rooms together are full: the room that keeps most ends, not the one that happens to speak next.
    while (this.ordersTotal + cost > this.L.ORDERS_TOTAL_MAX) {
      let most = room;
      for (const r of this.rooms.values()) if (r.journalBytes > most.journalBytes) most = r;
      if (most === room) return false;
      this._end(most, ROOM_OVER.ORDERS_TOO_MANY);
    }
    const buf = Buffer.alloc(size);
    rec.copy(buf, 0);
    room.journal.push({ buf, used: rec.length });
    room.journalBytes += cost;
    this.ordersTotal += cost;
    return true;
  }

  _closeSeat(line, room, body, now) {
    if (!room || room.kind !== 'turns' || room.state !== 'playing' || body.length !== 1) return 16;
    const t = body[0];
    if (t > 1 || t === line.seat) return 16;
    const s = room.seats[t];
    if (!s || s.closed) return 17;
    if (s.line) {
      if (now - s.lastSeen < this.L.SEAT_SILENT_CLOSE_MS) return 17;
    } else if (now - s.goneAt < this.L.SEAT_SILENT_CLOSE_MS) {
      return 17;
    }
    s.closed = true;
    // A seat that comes back later reads this in the journal: from its step on, every bundle of the seat is empty.
    if (!this._addOrders(room, P.recClosed(t, s.nextStep))) {
      this._end(room, ROOM_OVER.ORDERS_TOO_MANY);
      return null;
    }
    if (s.line) {
      const l = s.line;
      s.line = null;
      l.room = null;
      l.say(14);
      l.end();
    }
    room.sendAll(P.peopleClosed(t, s.lastBundle));
    this.log('seat closed', { room: room.id, seat: t });
    return null;
  }

  _pass(line, room, body) {
    if (!room || room.kind !== 'host' || body.length < 1) return 16;
    const payload = body.subarray(1);
    if (line.seat === 0) {
      const target = body[0];
      if (target === 0xff) {
        for (let i = 1; i < room.seats.length; i++) {
          const s = room.seats[i];
          if (s && s.line) s.line.send(P.msg(T.PASS_OUT, P.u8(0), payload));
        }
      } else if (target >= 1 && target <= 3 && room.seats[target] && room.seats[target].line) {
        room.seats[target].line.send(P.msg(T.PASS_OUT, P.u8(0), payload));
      }
      return null;
    }
    const host = room.seats[0];
    if (host && host.line) host.line.send(P.msg(T.PASS_OUT, P.u8(line.seat), payload));
    return null;
  }

  // A line is gone. The seat of a "turns" room is kept for coming back, in the war and before it; only a player who leaves (`left`)
  // before the war gives the seat up at once.
  lineGone(line, left = false) {
    const room = line.room;
    if (!room) return;
    line.room = null;
    const seat = room.seats[line.seat];
    if (!seat || seat.line !== line) return;
    seat.line = null;
    if (room.state === 'over') return;
    const now = this.now();
    if (room.kind === 'host') {
      if (seat.index === 0) return this._end(room, ROOM_OVER.HOST_LEFT);
      room.seats[seat.index] = null;
      room.emptySince = now;
      room.sendAll(P.peopleGone(seat.index));
      this.log('guest left', { room: room.id, seat: seat.index });
      return;
    }
    if (room.state !== 'playing') {
      if (left && seat.index === 0) return this._end(room, ROOM_OVER.HOST_LEFT);
      if (left) room.seats[1] = null;
      if (seat.index === 1) {               // the room waits for a second person again: this one, or another
        room.state = 'open';
        room.openedAt = now;
      }
    }
    seat.goneAt = now;
    room.sendAll(P.peopleGone(seat.index));
    this.log('seat gone', { room: room.id, seat: seat.index });
  }

  // A "turns" room before its war: how long it waits, and how long the seats of lost lines are kept.
  _tickWaiting(room, now) {
    const L = this.L;
    const host = room.seats[0];
    const guest = room.seats[1];
    if (!host.line && now - host.goneAt >= L.SEAT_HOLD_MS) return this._end(room, ROOM_OVER.HOST_LEFT);
    if (guest && !guest.line && now - guest.goneAt >= L.SEAT_HOLD_MS) room.seats[1] = null;
    if (room.state === 'full' && now - room.fullAt >= L.OPEN_ROOM_MS) return this._end(room, ROOM_OVER.NOT_STARTED);
    if (room.state === 'open' && now - room.openedAt >= L.OPEN_ROOM_MS) return this._end(room, ROOM_OVER.NOBODY_JOINED);
    // people who come and go do not keep a room for ever
    if (now - room.createdAt >= L.WAR_MAX_MS) this._end(room, ROOM_OVER.NOT_STARTED);
  }

  // The clock: the time limits of the rooms and the addresses. Called once a second.
  tick(now) {
    const L = this.L;
    this._recent(this.wrongAll, now, MINUTE);
    for (const room of [...this.rooms.values()]) {
      if (room.state === 'over') continue;
      if (room.kind === 'host') {
        if (now - room.createdAt >= L.WAR_MAX_MS) {
          this._end(room, ROOM_OVER.WAR_TOO_LONG);
          continue;
        }
        const guests = room.seats.some((s, i) => i > 0 && s);
        if (guests) {
          room.emptySince = 0;
        } else {
          if (!room.emptySince) room.emptySince = now;
          if (now - room.emptySince >= L.OPEN_ROOM_MS) this._end(room, ROOM_OVER.NOBODY_JOINED);
        }
        continue;
      }
      if (room.state !== 'playing') {
        this._tickWaiting(room, now);
        continue;
      }
      let anyone = false;
      for (const s of room.seats) {
        if (!s || s.closed) continue;
        if (s.line) anyone = true;
        else if (s.secret && now - s.goneAt >= L.SEAT_HOLD_MS) s.secret = null;
      }
      if (anyone) {
        room.emptySince = 0;
      } else {
        if (!room.emptySince) room.emptySince = now;
        if (now - room.emptySince >= L.NOBODY_LEFT_MS) {
          this._end(room, ROOM_OVER.NOBODY_LEFT);
          continue;
        }
      }
      if (now - room.warStart >= L.WAR_MAX_MS) this._end(room, ROOM_OVER.WAR_TOO_LONG);
    }
    for (const [addr, rec] of this.addrs) {
      this._recent(rec.made, now, L.ADDRESS_MEMORY_MS);
      this._recent(rec.wrong, now, L.ADDRESS_MEMORY_MS);
      if (!rec.made.length && !rec.wrong.length) this.addrs.delete(addr);
    }
  }

  // The room ends: its people are told why, their lines close, and nothing is kept.
  _end(room, reason) {
    if (room.state === 'over') return;
    room.state = 'over';
    if (this.rooms.get(room.code) === room) this.rooms.delete(room.code);
    this.ordersTotal -= room.journalBytes;
    room.journal = [];
    room.journalBytes = 0;
    room.start = null;
    const over = P.peopleOver(reason);
    for (const s of room.seats) {
      if (!s || !s.line) continue;
      const l = s.line;
      s.line = null;
      l.room = null;
      l.send(over);
      l.end();
    }
    this.log('room ended', { room: room.id, reason });
  }

  closeAll() {
    for (const room of [...this.rooms.values()]) this._end(room, ROOM_OVER.RELAY_STOPPING);
  }
}

module.exports = { Registry, Room, Seat, journalBodies, addrKey };
