// The recorded tunes on the page, in node: node --test web/test/fullmusic.test.mjs
// The loop arithmetic of the contract (music/full/README.md), the manifest and the files (a stand-in for fetch and for the
// browser's decoder), and the switch from the notes to the file and back.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { checkEntry, loopPlan, playOrder, FullMusic } from '../fullmusic.js';
import { createSound } from '../sound.js';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const tuneText = (name) => readFileSync(fileURLToPath(new URL(`../../music/${name}.mus`, import.meta.url)), 'utf8');

const PILOT = { start: 2.39, loop: 53.77941, seconds: 56.66941 };   // music/full/music.json, quorum-battle

// a context with what the sound needs: gains, buffer sources (with the loop fields), a clock, a decoder
function fakeCtx(decodeDuration = null) {
  const ctx = {
    sampleRate: 44100, currentTime: 0, state: 'running', destination: {}, started: [], sources: [], decoded: 0,
    createGain() {
      return { gain: { value: 1, setValueAtTime() {}, linearRampToValueAtTime() {}, cancelScheduledValues() {} }, connect() {}, disconnect() {} };
    },
    createBuffer(channels, n, rate) {
      const data = new Float32Array(n);
      return { duration: n / rate, length: n, getChannelData: () => data };
    },
    createBufferSource() {
      const s = {
        buffer: null, loop: false, loopStart: 0, loopEnd: 0, stopped: false,
        connect() {}, disconnect() {},
        start(t) { ctx.started.push({ t, loop: s.loop, loopStart: s.loopStart, loopEnd: s.loopEnd, buffer: s.buffer }); },
        stop() { s.stopped = true; },
      };
      ctx.sources.push(s);
      return s;
    },
    async decodeAudioData(bytes) {
      ctx.decoded++;
      return { duration: decodeDuration === null ? bytes.byteLength / 1000 : decodeDuration, bytes: bytes.byteLength };
    },
  };
  return ctx;
}

// a folder of files for the stand-in fetch: name -> body (object: JSON; ArrayBuffer: a tune)
function folder(files) {
  const asked = [];
  const fetchFn = async (url) => {
    asked.push(url);
    const name = url.split('/').pop();
    if (!(name in files)) return { ok: false, status: 404 };
    const body = files[name];
    return {
      ok: true,
      json: async () => body,
      arrayBuffer: async () => body,
    };
  };
  return { fetchFn, asked };
}

const BASE = 'http://example.test/music/full/';
const MP3 = new ArrayBuffer(56669);       // 56.669 s by the fake decoder (duration = bytes / 1000)
const JSON_OK = { 'quorum-battle': PILOT, 'quorum-calm': { start: 1, loop: 40, seconds: 41.5 } };

test('the contract: a loop has at least 0.5 s before S and 0.5 s after S+L; the pilot keeps it', () => {
  assert.equal(checkEntry(PILOT), null);
  assert.equal(checkEntry({ start: 0.3, loop: 10, seconds: 11 }), 'less than 0.5 s before the loop');
  assert.equal(checkEntry({ start: 1, loop: 10, seconds: 11.2 }), 'less than 0.5 s after the loop');
  assert.equal(checkEntry({ start: 1, loop: 10, seconds: 11.5 }), null, 'exactly 0.5 s after is fine');
  assert.equal(checkEntry({ start: 0, loop: 0, seconds: 10 }), null, 'played once: no margins');
  assert.equal(checkEntry({ start: 0, loop: 0, seconds: 0 }), 'out of range');
  assert.equal(checkEntry({ start: NaN, loop: 1, seconds: 3 }), 'not numbers');
  assert.equal(checkEntry(null), 'not an object');
});

test('the loop arithmetic: the jump is from S+L back to S; 0.5 s stand on both sides', () => {
  const p = loopPlan(PILOT);
  assert.ok(Math.abs(p.from - 56.16941) < 1e-9, 'the jump begins at S+L');
  assert.equal(p.to, 2.39, 'and goes back to S');
  assert.ok(Math.abs(p.lead - 2.39) < 1e-9);
  assert.ok(Math.abs(p.tail - 0.5) < 1e-9, 'half a second of the loop beginning after S+L');
  assert.deepEqual(playOrder(PILOT), [{ from: 0, to: 56.16941, then: 2.39 }], 'played from 0, then the loop again and again');
  assert.deepEqual(playOrder({ start: 0, loop: 0, seconds: 9 }), [{ from: 0, to: 9 }], 'played once');
});

test('the folder: the manifest and the file are read once; a bad entry is dropped, the others play', async () => {
  const ctx = fakeCtx();
  const logs = [];
  const { fetchFn, asked } = folder({ 'music.json': { ...JSON_OK, bad: { start: 0.1, loop: 5, seconds: 5.2 } }, 'quorum-battle.mp3': MP3 });
  const full = new FullMusic({ ctx, base: BASE, fetchFn, log: (m) => logs.push(m) });
  const e = await full.load('quorum-battle');
  assert.ok(e, 'the tune is decoded');
  assert.equal(e.start, 2.39);
  assert.equal(e.loop, 53.77941);
  assert.equal(full.cached('quorum-battle'), e, 'at once after it is loaded');
  assert.equal(await full.load('quorum-battle'), e, 'the same entry, not read again');
  assert.equal(asked.filter((u) => u.endsWith('music.json')).length, 1, 'the manifest is read once');
  assert.equal(asked.filter((u) => u.endsWith('quorum-battle.mp3')).length, 1, 'the file is read once');
  assert.equal(await full.load('bad'), null, 'a bad entry is not played');
  assert.ok(logs.some((m) => m.includes('bad')), 'and it is said');
});

test('no folder, a missing file, a file of another length: null, and the notes play', async () => {
  const offline = new FullMusic({ ctx: fakeCtx(), base: BASE, fetchFn: async () => { throw new TypeError('file: not supported'); } });
  assert.equal(await offline.load('quorum-battle'), null, 'file:// refuses: nothing is played from the file');
  const none = new FullMusic({ ctx: fakeCtx(), base: BASE, fetchFn: null });
  assert.equal(await none.load('quorum-battle'), null);
  const { fetchFn } = folder({ 'music.json': JSON_OK });            // no mp3
  const missing = new FullMusic({ ctx: fakeCtx(), base: BASE, fetchFn });
  assert.equal(await missing.load('quorum-battle'), null, 'the file is not there');
  const { fetchFn: f2 } = folder({ 'music.json': JSON_OK, 'quorum-battle.mp3': MP3 });
  const short = new FullMusic({ ctx: fakeCtx(12), base: BASE, fetchFn: f2 });   // the decoder says 12 s, the json 56.7 s
  assert.equal(await short.load('quorum-battle'), null, 'a file that does not match its json is not played');
});

test('at most two tunes are kept decoded: the others are let go', async () => {
  const { fetchFn } = folder({ 'music.json': { a: PILOT, b: PILOT, c: PILOT }, 'a.mp3': MP3, 'b.mp3': MP3, 'c.mp3': MP3 });
  const full = new FullMusic({ ctx: fakeCtx(), base: BASE, fetchFn });
  await full.load('a');
  await full.load('b');
  await full.load('c');
  assert.equal(full.cached('a'), undefined, 'the oldest is dropped');
  assert.ok(full.cached('b') && full.cached('c'));
});

test('the tune asked for is kept: a load that finishes later does not let it go, and unmute plays it again', async () => {
  const ctx = fakeCtx();
  const tunes = { alpha: tuneText('quorum-battle'), beta: tuneText('quorum-battle'), gamma: tuneText('quorum-battle') };
  const { fetchFn } = folder({
    'music.json': { alpha: PILOT, beta: PILOT, gamma: PILOT }, 'alpha.mp3': MP3, 'beta.mp3': MP3, 'gamma.mp3': MP3,
  });
  const sound = await createSound({ ctx, search: '', tunes, base: BASE, fetchFn, log: () => {} });
  const settle = () => new Promise((r) => setTimeout(r, 30));
  sound.music('beta', { fade: 0.05 });
  await settle();                                   // beta is loaded first
  sound.music('alpha', { fade: 0.05 });
  await settle();                                   // then alpha: both are kept
  sound.music('gamma', { fade: 0.05 });             // gamma is asked for and is still loading
  sound.music('beta', { fade: 0.05 });              // beta is asked for again: from memory, it is the tune now
  await settle();                                   // gamma arrives: the memory keeps two, beta among them
  assert.ok(sound.full.cached('beta'), 'the tune that plays is not let go');
  sound.muted = true;
  sound.muted = false;
  await settle();
  assert.ok(sound.fullNow, 'sound back: the tune is there (from memory or loaded again)');
  assert.equal(sound.fullNow.name, 'beta');
  sound.close();
});

test('the sound: the notes play until the file is loaded, then the file cross-fades in with its loop', async () => {
  const ctx = fakeCtx();
  const tunes = { 'quorum-battle': tuneText('quorum-battle'), title: tuneText('title') };
  const { fetchFn } = folder({ 'music.json': JSON_OK, 'quorum-battle.mp3': MP3 });
  const sound = await createSound({ ctx, search: '', tunes, base: BASE, fetchFn, log: () => {} });
  assert.equal(sound.mode, 'chunks', 'no worklet here: the notes are the fallback');
  sound.music('quorum-battle', { fade: 0.2 });
  assert.equal(sound.fullNow, null, 'the file is not there yet: the notes play');
  assert.ok(ctx.started.length >= 1, 'the notes are playing');
  await new Promise((r) => setTimeout(r, 30));
  assert.ok(sound.fullNow, 'the file is in');
  const s = ctx.started.find((x) => x.loop);
  assert.ok(s, 'a looped source was started');
  assert.equal(s.loopStart, 2.39);
  assert.ok(Math.abs(s.loopEnd - 56.16941) < 1e-9);
  assert.equal(sound.playing, null, 'the notes stop after the cross-fade');
  // the tune that has no file: the file fades out, the notes come back
  sound.music('title', { fade: 0.2 });
  assert.equal(sound.fullNow, null, 'title has no file: the recorded tune goes');
  sound.music(null, { fade: 0.1 });
  await new Promise((r) => setTimeout(r, 300));
  sound.close();
});

test('the sound with no folder is the notes alone', async () => {
  const ctx = fakeCtx();
  const sound = await createSound({ ctx, search: '', tunes: { 'quorum-battle': tuneText('quorum-battle') } });
  assert.equal(sound.full, null);
  sound.music('quorum-battle', { fade: 0.1 });
  assert.equal(sound.fullNow, null);
  sound.close();
});

test('a music.json that failed once is read again, and so is a file that failed', async () => {
  let manifestTries = 0;
  const fetchFn = async (url) => {
    if (url.endsWith('music.json')) {
      manifestTries++;
      if (manifestTries === 1) return { ok: false, status: 503 };
      return { ok: true, json: async () => JSON_OK };
    }
    if (url.endsWith('quorum-battle.mp3')) return { ok: true, arrayBuffer: async () => MP3 };
    return { ok: false, status: 404 };
  };
  const full = new FullMusic({ ctx: fakeCtx(), base: BASE, fetchFn, log: () => {} });
  assert.equal(await full.load('quorum-battle'), null, 'the first read of music.json fails');
  assert.ok(await full.load('quorum-battle'), 'the second time it is read again and the tune plays');
  assert.equal(manifestTries, 2);

  let mp3Tries = 0;
  const fetchFn2 = async (url) => {
    if (url.endsWith('music.json')) return { ok: true, json: async () => JSON_OK };
    mp3Tries++;
    if (mp3Tries === 1) return { ok: false, status: 500 };
    return { ok: true, arrayBuffer: async () => MP3 };
  };
  const full2 = new FullMusic({ ctx: fakeCtx(), base: BASE, fetchFn: fetchFn2, log: () => {} });
  assert.equal(await full2.load('quorum-battle'), null, 'the file fails once');
  assert.ok(await full2.load('quorum-battle'), 'and is fetched again');
  assert.equal(mp3Tries, 2);
});

test('muted: the recorded tune stops and starts again when sound comes back; finished timers leave the list', async () => {
  const ctx = fakeCtx();
  const tunes = { 'quorum-battle': tuneText('quorum-battle') };
  const { fetchFn } = folder({ 'music.json': JSON_OK, 'quorum-battle.mp3': MP3 });
  const sound = await createSound({ ctx, search: '', tunes, base: BASE, fetchFn, log: () => {} });
  sound.music('quorum-battle', { fade: 0.1 });
  await new Promise((r) => setTimeout(r, 30));
  assert.ok(sound.fullNow, 'the recorded tune plays');
  const first = sound.fullNow.src;
  sound.muted = true;
  assert.equal(sound.fullNow, null, 'muted: the recorded tune is let go');
  await new Promise((r) => setTimeout(r, 150));
  assert.equal(first.stopped, true, 'and its source is stopped');
  sound.music('quorum-battle', { fade: 0.1 });
  assert.equal(sound.fullNow, null, 'asked for while muted: nothing starts');
  sound.muted = false;
  assert.ok(sound.fullNow, 'sound back: the tune starts again');
  assert.equal(sound.fullNow.name, 'quorum-battle');
  await new Promise((r) => setTimeout(r, 1200));
  assert.equal(sound.timers.length, 0, 'the timers that ran are not kept');
  sound.close();
});

test('the default fetch is called as a plain function: the browser refuses another "this" (Illegal invocation)', async () => {
  const saved = globalThis.fetch;
  const seen = [];
  globalThis.fetch = function (url) {
    seen.push(this);
    if (this !== undefined && this !== globalThis) throw new TypeError("Failed to execute 'fetch': Illegal invocation");
    return Promise.resolve({ ok: true, json: async () => JSON_OK, arrayBuffer: async () => MP3 });
  };
  try {
    const full = new FullMusic({ ctx: fakeCtx(), base: BASE });          // no fetchFn given: the default one
    assert.ok(await full.load('quorum-battle'), 'the tune loads with the default fetch');
    assert.ok(seen.length >= 2 && seen.every((t) => t === undefined || t === globalThis));
  } finally {
    globalThis.fetch = saved;
  }
});
