// The war's clock per frame (web/pace.mjs), in node: node --test web/test/pace.test.mjs
// Nothing is lost below the backlog, a hidden tab pauses the war, and the first frame back does not jump.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { paceFrame, MAX_FRAME_TICKS, BACKLOG_TICKS, MAX_FRAME_S, TICKS_A_SECOND } from '../pace.mjs';

// runs frames of the given lengths (ms) and gives the ticks each one runs
function run(frames, speed, start = { acc: 0, last: 0 }, paused = false) {
  let { acc, last } = start;
  let now = last;
  const out = [];
  for (const dt of frames) {
    now += dt;
    const p = paceFrame({ acc, last, now, speed, paused: typeof paused === 'function' ? paused(now) : paused });
    out.push(p.ticks);
    acc = p.acc;
    last = p.last;
  }
  return { ticks: out, acc };
}

test('at speed 1 a second of 60 frames runs 10 ticks; nothing is lost', () => {
  const frames = Array(60).fill(1000 / 60);
  const { ticks, acc } = run(frames, 1);
  const sum = ticks.reduce((a, b) => a + b, 0);
  assert.ok(Math.abs(sum - TICKS_A_SECOND) <= 1, `about 10 ticks in a second, got ${sum}`);
  assert.ok(Math.abs(sum + acc - TICKS_A_SECOND) < 1e-9, 'the ticks run and the ticks owed make the time');
});

test('at speed 4 the frames of 100 ms run exactly what the time owes, over and over', () => {
  const frames = Array(50).fill(100);                 // five seconds: 200 ticks at speed 4
  const { ticks } = run(frames, 4);
  assert.equal(ticks.reduce((a, b) => a + b, 0), 200);
});

test('a hidden tab stands still: the first frame back runs at most a quarter second of ticks', () => {
  const back = paceFrame({ acc: 0.5, last: 1000, now: 1000 + 3600000, speed: 4, paused: false });
  assert.equal(back.ticks, MAX_FRAME_S * TICKS_A_SECOND * 4, 'a quarter second at speed 4: 10 ticks, no more');
  assert.ok(back.ticks <= MAX_FRAME_TICKS);
  assert.equal(back.last, 1000 + 3600000, 'the frame\'s time is kept for the next one');
});

test('a paused war runs no tick, owes none, and does not owe the time of the pause after it', () => {
  // ten frames paused (one second), then running again at 60 fps
  const frames = [...Array(10).fill(100), ...Array(60).fill(1000 / 60)];
  const { ticks } = run(frames, 1, { acc: 0, last: 0 }, (now) => now <= 1000);
  const paused = ticks.slice(0, 10).reduce((a, b) => a + b, 0);
  assert.equal(paused, 0, 'no tick while paused');
  const after = ticks.slice(10).reduce((a, b) => a + b, 0);
  assert.ok(after <= 10 + 1, `after the pause only a second of ticks, got ${after}`);
});

test('ticks above one frame\'s limit wait for the next frame: none is dropped', () => {
  // speed 20 with a quarter second: 50 ticks owed; a frame runs 40, the next one the other 10
  const first = paceFrame({ acc: 0, last: 0, now: 250, speed: 20, paused: false });
  assert.equal(first.ticks, MAX_FRAME_TICKS);
  const next = paceFrame({ acc: first.acc, last: first.last, now: 250, speed: 20, paused: false });
  assert.equal(first.ticks + next.ticks, 50, 'all 50 owed ticks run');
  assert.equal(next.acc, 0);
});

test('a backlog past the limit is cut to the limit, and only then', () => {
  const p = paceFrame({ acc: 200, last: 0, now: 0, speed: 1, paused: false });
  assert.equal(p.ticks, MAX_FRAME_TICKS);
  assert.equal(p.acc, BACKLOG_TICKS, 'the owed ticks are kept up to the backlog, the rest is cut');
  const small = paceFrame({ acc: 30, last: 0, now: 0, speed: 1, paused: false });
  assert.equal(small.acc, 0, 'below the limit nothing is cut: 30 ticks run');
  assert.equal(small.ticks, 30);
});

test('the picture is drawn between two ticks: alpha is 0 to 1', () => {
  for (let i = 1; i < 200; i++) {
    const p = paceFrame({ acc: 0, last: 0, now: i * 7.3, speed: 2, paused: false });
    assert.ok(p.alpha >= 0 && p.alpha <= 1, `alpha ${p.alpha}`);
  }
});
