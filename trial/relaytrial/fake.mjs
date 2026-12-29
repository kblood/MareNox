// Fake traffic for the relay's load test: R rooms, two fake players each, 10 order batches a second (a checksum every
// 10 ticks) for --secs seconds. Nothing is simulated; the messages only have the shape of the real ones.
//   node fake.mjs --port P --rooms R --secs S
import { writeSync } from 'node:fs';

const arg = (name, dflt) => { const i = process.argv.indexOf('--' + name); return i >= 0 ? process.argv[i + 1] : dflt; };
const PORT = +arg('port', 0), ROOMS = +arg('rooms', 1), SECS = +arg('secs', 3);
let sent = 0, open = 0;
const clients = [];

for (let r = 0; r < ROOMS; r++) {
  for (let s = 0; s < 2; s++) {
    const ws = new WebSocket(`ws://127.0.0.1:${PORT}/ws`);
    const c = { ws, timer: null, tick: 0 };
    clients.push(c);
    ws.onopen = () => {
      open++;
      ws.send(JSON.stringify({ t: 'join', room: 'fake' + r, slot: s }));
      if (open === 2 * ROOMS) startAll();     // the window starts when every socket is open
    };
    c.start = () => {
      c.timer = setInterval(() => {
        c.tick++;
        const orders = [[s * 40 + (c.tick % 40), 1, (c.tick * 7) % 32, (c.tick * 3) % 32], [s * 40 + ((c.tick + 9) % 40), 2, 12, 14]];
        const msg = c.tick % 10 === 0 ? { t: 'c', tick: c.tick, sum: 0x1234 } : { t: 'o', tick: c.tick, orders };
        ws.send(JSON.stringify(msg));
        sent++;
      }, 100);
    };
    ws.onmessage = () => {};
  }
}

function startAll() {
  for (const c of clients) c.start();
  setTimeout(stop, SECS * 1000);
}
function stop() {
  for (const c of clients) { clearInterval(c.timer); c.ws.close(); }
  writeSync(1, JSON.stringify({ rooms: ROOMS, clients: open, sent, secs: SECS }) + '\n');
  process.exit(0);
}
