'use strict';
// Every limit of the relay is in this file, and nowhere else. The numbers come from docs/MULTIPLAYER.md
// ("A second kind of room" and "Limits"). Tests may change some of them through createRelay({ limits }).
// A number marked "ours" is not in the plan: it was set when the relay was attacked on paper (see docs/RELAY.md).

const KB = 1024;
const MB = 1024 * KB;

module.exports = Object.freeze({
  // Rooms and people
  ROOMS_MAX: 40,                    // rooms at the same time, all games
  OPEN_ROOMS_PER_ADDRESS: 2,        // rooms waiting for a second person, per address
  ROOMS_MADE_PER_HOUR: 6,           // new rooms per address in one hour
  LINES_MAX: 200,                   // open connections in all
  LINES_PER_ADDRESS: 8,             // open connections per address (not in the plan: a guess, see docs/RELAY.md)
  PENDING_MAX: 40,                  // connections that have not upgraded to WebSocket yet, all addresses (ours)
  WRONG_CODES_PER_MINUTE: 10,       // wrong codes or seat secrets per address (IPv6: per /64) in one minute
  WRONG_CODES_ALL_PER_MINUTE: 300,  // wrong codes or seat secrets from all addresses in one minute (ours)
  ADDRESSES_MAX: 10000,             // addresses remembered at once (ours: a crowd must not fill the memory)
  ADDRESS_MEMORY_MS: 60 * 60e3,     // addresses are forgotten an hour after their last try

  // Time
  HELLO_MS: 5000,                   // from connecting to hello; also how long a connection may stay silent
  IDLE_MS: 30000,                   // a line with no frame for this long is closed (pings come every 2 s)
  OPEN_ROOM_MS: 30 * 60e3,          // a room without a second person ends; so does a full one not started (ours)
  NOBODY_LEFT_MS: 5 * 60e3,         // a room where nobody is connected ends
  SEAT_HOLD_MS: 5 * 60e3,           // a seat that lost its line can be come back to this long
  SEAT_SILENT_CLOSE_MS: 10e3,       // a seat may be closed only after this much silence
  WAR_MAX_MS: 3 * 60 * 60e3,        // a war stops after three hours, without a result (also a Salt and Glow room, ours)

  // Mare Nox ("turns" rooms): ordered bundles
  TURNS_MESSAGE_MAX: 512,           // bytes in one message to the relay
  TURNS_MESSAGES_PER_SECOND: 60,    // per seat
  TURNS_BYTES_PER_SECOND: 4 * KB,   // per seat
  ORDERS_MAX_PER_ROOM: 1.5 * MB,    // the orders a room keeps for coming back, in memory only (three busy hours are 1.1 MB)
  ORDERS_BLOCK: 4 * KB,             // the orders are packed in blocks of this size (ours)
  ORDERS_TOTAL_MAX: 20 * MB,        // the same for all rooms together (was 40: the server has 549 MB in all)

  // Salt & Glow ("host" rooms): passed bytes
  PASS_MESSAGE_MAX: 16 * KB,        // bytes in one message, counted all together
  PASS_HOST_BYTES_PER_SECOND: 64 * KB,
  PASS_HOST_BURST: 256 * KB,
  PASS_GUEST_BYTES_PER_SECOND: 16 * KB,
  PASS_GUEST_BURST: 16 * KB,
  PASS_MESSAGES_PER_SECOND: 60,     // per line, both ends

  // Memory of the lines: what a slow reader has not taken yet
  ITEM_COST: 128,                   // memory a kept piece takes besides its bytes (measured: about 100 bytes)
  LINE_QUEUE_MAX: 256 * KB,         // per line
  QUEUE_TOTAL_MAX: 20 * MB,         // all lines together (was 60, then 40; Node itself takes about 57 MB, see docs/RELAY.md)
  JOURNAL_WINDOW: 64 * KB,          // how much of a coming-back journal is sent ahead of its reading
  JOURNAL_PIECE_MAX: 16 * KB,       // one message of the journal
});
