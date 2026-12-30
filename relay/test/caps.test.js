'use strict';
// Two limits of docs/RELAY.md that no other test reached: the open lines in all (503), and the bytes a Mare Nox
// seat may send in a second (refused 18). The helpers are the ones of relay.test.js, copied: that file exports nothing.
const test = require('node:test');
const assert = require('node:assert/strict');
const { createRelay } = require('../server');
const P = require('../proto');
const { T } = P;
const { Client, helloBody, bundleBody, welcomeOf } = require('./client');

const FAST = { HELLO_MS: 1500, IDLE_MS: 6000 };

async function setup(extra = {}) {
  const relay = createRelay(Object.assign({
    tickMs: 50,
    logSink: () => {},
    origins: ['https://site.test'],
  }, extra, { limits: Object.assign({}, FAST, extra.limits || {}) }));
  const port = await relay.listen(0);
  const made = [];
  const client = (name) => {
    const c = new Client(port, name);
    made.push(c);
    return c;
  };
  const stop = async () => {
    for (const c of made) c.end();
    await relay.close();
  };
  return { relay, port, client, stop };
}

async function people(c, event, seat) {
  for (;;) {
    const m = await c.type(T.PEOPLE);
    if (m[1] === event && (seat === undefined || m[2] === seat)) return m;
  }
}

async function mnWar(s) {
  const a = s.client('a');
  await a.open();
  a.send(helloBody({ mode: P.MODE.MAKE }));
  const wa = welcomeOf(await a.type(T.WELCOME));
  const b = s.client('b');
  await b.open();
  b.send(helloBody({ mode: P.MODE.JOIN, code: wa.code }));
  welcomeOf(await b.type(T.WELCOME));
  await people(a, P.PEOPLE.JOINED, 1);
  a.send(Buffer.from([T.READY, 1]));
  b.send(Buffer.from([T.READY, 1]));
  await people(a, P.PEOPLE.READY, 1);
  a.send(P.msg(T.START, P.u8(0), P.u16(0), P.u32(0), P.u8(0), 'mission one'));
  await a.type(T.START_OUT);
  await b.type(T.START_OUT);
  return { a, b };
}

test('the relay holds LINES_MAX lines and no more: the next one is 503, and a closed line frees its place', async () => {
  const s = await setup({ limits: { LINES_MAX: 3, LINES_PER_ADDRESS: 10 } });
  try {
    const held = [];
    for (let i = 0; i < 3; i++) {
      const c = s.client('l' + i);
      assert.equal(await c.open(), '101');
      held.push(c);
    }
    assert.equal(await s.client('fourth').open(), '503', 'the fourth line is refused with 503 Service Unavailable');
    held[0].end();
    let again = '503';
    for (let i = 0; i < 40 && again !== '101'; i++) {
      await new Promise((r) => setTimeout(r, 50));
      again = await s.client('retry' + i).open();
    }
    assert.equal(again, '101', 'once a line is closed another one gets in');
  } finally {
    await s.stop();
  }
});

test('a Mare Nox seat may send 4 KB in a second: the bundle that goes past it is refused 18', async () => {
  const s = await setup();
  try {
    const { a } = await mnWar(s);
    // Each bundle is 512 bytes (8 of header, 504 of orders). Eight fill the 4 KB bucket; the ninth is refused.
    const frames = [];
    for (let i = 0; i < 9; i++) frames.push(bundleBody(i, Buffer.alloc(504)));
    for (const body of frames) {
      assert.equal(body.length, 512);
      a.socket.write(require('../ws').encodeFrame(require('../ws').OP.BINARY, body, true));
    }
    const refusal = await a.type(T.REFUSED);
    assert.equal(refusal[1], 18, 'the bytes rule refuses the seat');
    await a.closedSoon();
  } finally {
    await s.stop();
  }
});
