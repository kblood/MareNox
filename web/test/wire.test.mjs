// The line's address, its tries and the step clock's due count (web/wire.js, web/pace.mjs), in node: node --test web/test/wire.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { relayUrl, retryDelayMs, RETRY_FOR_MS, Wire, CONNECT_MS } from '../wire.js';
import { stepsDue, stepMsAt, STEP_MS } from '../pace.mjs';

test('the relay is beside the game, with wss on https', () => {
  const loc = (protocol, host, pathname) => ({ protocol, host, pathname });
  assert.equal(relayUrl(loc('https:', 'www.dionysus.dk', '/bevy/marenox/play/')), 'wss://www.dionysus.dk/bevy/marenox/relay');
  assert.equal(relayUrl(loc('https:', 'www.dionysus.dk', '/bevy/marenox/play/index.html')), 'wss://www.dionysus.dk/bevy/marenox/relay');
  assert.equal(relayUrl(loc('http:', 'localhost:8000', '/play/')), 'ws://localhost:8000/relay');
  assert.equal(relayUrl(loc('file:', '', '/C:/game/mare-nox.html')), null, 'a file has no relay');
});

test('the page takes ?relay= only when it names this machine', () => {
  const here = { protocol: 'https:', host: 'www.dionysus.dk', pathname: '/bevy/marenox/play/' };
  assert.equal(relayUrl(here, 'ws://127.0.0.1:9999/relay'), 'ws://127.0.0.1:9999/relay');
  assert.equal(relayUrl(here, 'wss://evil.example/relay'), 'wss://www.dionysus.dk/bevy/marenox/relay');
});

test('a lost line is tried after 1, 2, 4, 8, 8 ... seconds, for five minutes from the first loss', () => {
  assert.deepEqual([0, 1, 2, 3, 4, 9].map((k) => retryDelayMs(k) / 1000), [1, 2, 4, 8, 8, 8]);
  assert.equal(RETRY_FOR_MS, 300000);
});

test('a wire that is stopped never tries again, and gives up after five minutes without a line', () => {
  const timers = [];
  let t = 0;
  const w = new Wire({ url: 'ws://x/relay', WebSocket: class { constructor() { throw new Error('no line in this test'); } },
    setTimeout: (f, ms) => { timers.push({ f, ms }); return timers.length; }, clearTimeout: () => {}, now: () => t });
  w.lostAt = 0;
  w.retry();
  assert.equal(timers.at(-1).ms, 1000, 'the first try is after a second');
  t = RETRY_FOR_MS + 1;
  let gave = 0;
  w.onGaveUp = () => gave++;
  w.retry();
  assert.equal(gave, 1, 'given up after five minutes');
  assert.equal(w.stopped, true);
  const n = timers.length;
  w.retry();
  assert.equal(timers.length, n, 'nothing after giving up');
});

test('the steps due by time: step k at k times 100 ms, 50 ms at double speed, a step that waits stays due', () => {
  assert.equal(STEP_MS, 100);
  assert.equal(stepMsAt(1), 100);
  assert.equal(stepMsAt(2), 50);
  assert.equal(stepsDue(0, 1), 1, 'step 0 is due at once');
  assert.equal(stepsDue(99, 1), 1);
  assert.equal(stepsDue(100, 1), 2);
  assert.equal(stepsDue(1000, 1), 11);
  assert.equal(stepsDue(1000, 2), 21);
  assert.equal(stepsDue(-5, 1), 0);
});

test('a try to open that never opens is given up after 8 seconds and said at once; the next try is timed as after a failure', () => {
  const timers = [];
  const sockets = [];
  class Fake {
    constructor(url) { this.url = url; this.closed = false; sockets.push(this); }
    close() { this.closed = true; }
  }
  const why = [];
  const w = new Wire({ url: 'ws://x/relay', WebSocket: Fake, setTimeout: (f, ms) => { timers.push({ f, ms }); return timers.length; },
    clearTimeout: () => {}, onFailed: (x) => why.push(x) });
  w.open();
  assert.equal(CONNECT_MS, 8000, 'the plan: eight seconds');
  const give = timers.find((t) => t.ms === CONNECT_MS);
  assert.ok(give, 'a give-up timer for the try');
  give.f();
  assert.deepEqual(why, ['timeout']);
  assert.equal(sockets[0].closed, true, 'the line that never opened is closed');
  assert.equal(timers.at(-1).ms, 1000, 'the next try is timed');
});
