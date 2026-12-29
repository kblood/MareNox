// The sound of the page, in node: no audio device, no browser. Run: node --test web/test/sound.test.mjs
// The tunes are compared with the wav of tools/music.py (made here if test-results/music-wav lacks it).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, statSync, mkdirSync, readFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { encodeTune, renderFrames, toPcm16, machine } from '../sid.js';
import { createSound, makeLimiter, isTestAddress } from '../sound.js';
import { workletSource } from '../worklet.js';
import { EFFECT_NAMES, EFFECTS, SCENE_CUES, effectText, renderEffect } from '../sound-effects.js';

const ROOT = fileURLToPath(new URL('../../', import.meta.url));
const TUNES = ['briefing', 'defeat', 'mandate-battle', 'mandate-calm', 'mandate-victory', 'quorum-battle', 'quorum-calm',
  'quorum-victory', 'remnant-battle', 'remnant-calm', 'remnant-victory', 'title'];
const SHOTS = EFFECT_NAMES.filter((n) => n.startsWith('shot_'));
const RATE = 44100;

const tuneText = (name) => readFileSync(`${ROOT}music/${name}.mus`, 'utf8');

// The wav of tools/music.py for a tune, as 16-bit samples; made by the tool if it is not there yet.
function pythonWav(name) {
  const dir = `${ROOT}test-results/music-wav`;
  const out = `${dir}/${name}.wav`;
  const made = existsSync(out) ? statSync(out).mtimeMs : 0;
  if (made < Math.max(statSync(`${ROOT}music/${name}.mus`).mtimeMs, statSync(`${ROOT}tools/music.py`).mtimeMs)) {   // a new tune: render again
    mkdirSync(dir, { recursive: true });
    execFileSync(process.env.PYTHON || 'python', ['tools/music.py', 'wav', `music/${name}.mus`, out], { cwd: ROOT, stdio: 'ignore' });
  }
  const b = readFileSync(out);
  let p = 12;
  while (p + 8 <= b.length) {
    const id = b.toString('ascii', p, p + 4);
    const size = b.readUInt32LE(p + 4);
    if (id === 'data') return new Int16Array(b.buffer.slice(b.byteOffset + p + 8, b.byteOffset + p + 8 + size));
    p += 8 + size + (size & 1);
  }
  throw new Error(`no data chunk in ${out}`);
}

// Goertzel power at a set of frequencies: the 'voice' of a sound, to tell the shots apart.
const BANDS = [];
for (let f = 90; f <= 6000; f *= 1.3) BANDS.push(f);
function signature(s) {
  return BANDS.map((f) => {
    const w = (2 * Math.PI * f) / RATE;
    const c2 = 2 * Math.cos(w);
    let s1 = 0, s2 = 0;
    for (let i = 0; i < s.length; i++) {
      const s0 = s[i] + c2 * s1 - s2;
      s2 = s1;
      s1 = s0;
    }
    return Math.log10(1e-9 + (s1 * s1 + s2 * s2 - c2 * s1 * s2) / s.length);
  });
}

// A stand-in for AudioContext: records what is started; time moves when the test says so.
function fakeCtx() {
  const ctx = {
    sampleRate: RATE, currentTime: 0, state: 'running', destination: {}, started: [], sources: [],
    createGain() {
      return {
        gain: { value: 1, setValueAtTime() {}, linearRampToValueAtTime() {}, cancelScheduledValues() {} },
        connect() {},
      };
    },
    createBuffer(channels, n, rate) {
      const data = new Float32Array(n);
      return { duration: n / rate, length: n, getChannelData: () => data };
    },
    createBufferSource() {
      const s = {
        buffer: null, stopped: false,
        connect() {},
        start(t) { ctx.started.push({ t, dur: s.buffer.duration, buffer: s.buffer }); },
        stop() { s.stopped = true; },
      };
      ctx.sources.push(s);
      return s;
    },
  };
  return ctx;
}

test('all 12 tunes and all effects parse with no faults', () => {
  for (const name of TUNES) {
    const enc = encodeTune(tuneText(name));
    assert.deepEqual(enc.faults, [], name);
    assert.ok(enc.data.length > 100 && enc.data.length < 0x10000, `${name} ${enc.data.length} bytes`);
  }
  for (const name of EFFECT_NAMES) {
    assert.deepEqual(encodeTune(effectText(name)).faults, [], name);
  }
});

test('the first 10 s of each tune differ from the python wav by less than 1 % RMS', () => {
  const n = 10 * 50;
  const frames = n;
  const samples = RATE * 10;
  for (const name of TUNES) {
    const { data } = encodeTune(tuneText(name));
    const js = toPcm16(renderFrames(data, frames, RATE));
    const ref = pythonWav(name);
    assert.ok(ref.length >= samples, `${name}: reference shorter than 10 s`);
    let se = 0, sr = 0;
    for (let i = 0; i < samples; i++) {
      const d = (js[i] - ref[i]) / 32768;
      se += d * d;
      sr += (ref[i] / 32768) ** 2;
    }
    const pct = (100 * Math.sqrt(se / sr));
    console.log(`  ${name.padEnd(16)} rms difference ${pct.toFixed(4)} %`);
    assert.ok(pct < 1, `${name}: ${pct.toFixed(4)} % RMS`);
  }
});

test('the model runs at least 20 times real time in node', () => {
  const { data } = encodeTune(tuneText('title'));
  renderFrames(data, 50, RATE);                       // warm up
  const seconds = 60;
  const t0 = performance.now();
  renderFrames(data, seconds * 50, RATE);
  const took = (performance.now() - t0) / 1000;
  const speed = seconds / took;
  console.log(`  model: ${seconds} s of sound in ${took.toFixed(2)} s, ${speed.toFixed(0)} times real time`);
  assert.ok(speed >= 20, `only ${speed.toFixed(1)} times real time`);
});

test('effects are short, quiet and dull (low-passed); the ten shots are told apart', () => {
  const sigs = {};
  for (const name of EFFECT_NAMES) {
    const { samples, seconds } = renderEffect(name, RATE);
    let peak = 0;
    for (const v of samples) peak = Math.max(peak, Math.abs(v));
    assert.ok(seconds <= 1.6, `${name} lasts ${seconds.toFixed(2)} s`);
    assert.ok(peak > 0.02 && peak <= 0.5, `${name} peak ${peak.toFixed(3)}`);
    assert.match(effectText(name), /filter lp/, `${name} must go through the low-pass`);
    if (SHOTS.includes(name)) assert.ok(seconds <= 0.9, `${name} lasts ${seconds.toFixed(2)} s`);
    sigs[name] = signature(samples);
  }
  assert.equal(SHOTS.length, 10);
  let minD = Infinity, pair = '';
  for (let a = 0; a < SHOTS.length; a++) {
    for (let b = a + 1; b < SHOTS.length; b++) {
      let d = 0;
      for (let i = 0; i < BANDS.length; i++) d += (sigs[SHOTS[a]][i] - sigs[SHOTS[b]][i]) ** 2;
      d = Math.sqrt(d / BANDS.length);
      if (d < minD) { minD = d; pair = `${SHOTS[a]} ${SHOTS[b]}`; }
    }
  }
  console.log(`  closest pair of shots: ${pair}, ${minD.toFixed(3)} log10 units apart`);
  assert.ok(minD > 0.2, pair);
  assert.ok(EFFECTS.order_quorum && EFFECTS.order_mandate && EFFECTS.order_remnant, 'one order sound per side');
  for (const name of ['big_glass', 'big_driver', 'big_hammer']) assert.ok(EFFECTS[name], name);
});

test('at most 6 effects at once; the same effect not more than once in 80 ms', () => {
  const lim = makeLimiter();
  let ok = 0;
  for (const name of EFFECT_NAMES.slice(0, 7)) if (lim.allow(name, 1.0, 0.5)) ok++;
  assert.equal(ok, 6, 'seventh effect refused while six sound');
  assert.equal(lim.allow('hit', 1.0, 0.1), false, 'the 7th refused');
  assert.equal(lim.allow('turret', 1.6, 0.5), true, 'a slot is free after the first ends');

  const l2 = makeLimiter();
  assert.equal(l2.allow('turret', 2.0, 0.3), true);
  assert.equal(l2.allow('turret', 2.079, 0.3), false, '79 ms later: refused');
  assert.equal(l2.allow('turret', 2.08, 0.3), true, '80 ms later: allowed');
  assert.equal(l2.allow('hit', 2.08, 0.3), true, 'another effect at the same time is allowed');
});

test('muted by default when the address has ?test=1; effects follow the mute and the limits', async () => {
  assert.equal(isTestAddress('?test=1'), true);
  assert.equal(isTestAddress('?a=0&test=1&map=0'), true);
  assert.equal(isTestAddress('?test=10'), false);
  assert.equal(isTestAddress(''), false);

  const testSound = await createSound({ ctx: fakeCtx(), search: '?test=1' });
  assert.equal(testSound.muted, true);
  assert.equal(testSound.effect('hit'), false, 'muted: nothing starts');
  testSound.muted = false;
  assert.equal(testSound.effect('hit'), true, 'unmuted: starts');
  testSound.close();

  const quiet = fakeCtx();
  const live = await createSound({ ctx: quiet, search: '' });
  assert.equal(live.muted, false);
  for (const name of EFFECT_NAMES.slice(0, 8)) live.effect(name);
  assert.equal(quiet.started.length, 6, 'six started of eight at the same moment');
  quiet.currentTime = 0.05;
  assert.equal(live.effect(EFFECT_NAMES[0]), false, 'the same effect 50 ms later is refused');
  assert.equal(quiet.started.length, 6);
  quiet.currentTime = 1.0;
  assert.equal(live.effect(EFFECT_NAMES[0], { near: 0 }), true, 'after the sounds end, a new one starts');
  assert.equal(quiet.started.length, 7);
  live.close();
});

test('the worklet source runs (node stand-in for AudioWorkletGlobalScope) and makes sound live', () => {
  let Processor = null;
  globalThis.AudioWorkletProcessor = class { constructor() { this.port = { postMessage() {}, onmessage: null }; } };
  globalThis.registerProcessor = (name, cls) => { Processor = cls; };
  globalThis.sampleRate = RATE;
  new Function(workletSource())();
  assert.ok(Processor, 'the processor is registered');
  const p = new Processor();
  const { data } = encodeTune(tuneText('quorum-calm'));
  p.port.onmessage({ data: { t: 'play', d: data } });
  const block = [new Float32Array(128)];
  const seconds = 10;
  const blocks = (seconds * RATE) / 128;
  let energy = 0;
  const t0 = performance.now();
  for (let b = 0; b < blocks; b++) {
    p.process([], [block]);
    for (let i = 0; i < 128; i++) energy += block[0][i] * block[0][i];
    if (b === 4000) p.port.onmessage({ data: { t: 'change', d: encodeTune(tuneText('quorum-battle')).data } });
  }
  const took = (performance.now() - t0) / 1000;
  const rms = Math.sqrt(energy / (blocks * 128));
  console.log(`  worklet: ${seconds} s in ${took.toFixed(2)} s (${(seconds / took).toFixed(0)} times real time), rms ${rms.toFixed(4)}`);
  assert.ok(rms > 0.01, 'the tune is heard');
  assert.ok(seconds / took >= 20, 'the worklet keeps up');
  p.port.onmessage({ data: { t: 'stop' } });
  p.process([], [block]);
  assert.equal(block[0][0], 0, 'silent after stop');
  delete globalThis.AudioWorkletProcessor;
  delete globalThis.registerProcessor;
  delete globalThis.sampleRate;
});

test('without AudioWorklet the tune is rendered ahead in pieces, and stops', async () => {
  const ctx = fakeCtx();
  const tunes = { 'quorum-calm': tuneText('quorum-calm'), 'quorum-battle': tuneText('quorum-battle'), title: tuneText('title') };
  const sound = await createSound({ ctx, search: '', tunes });
  assert.equal(sound.mode, 'chunks');
  assert.equal(sound.music('title', { fade: 0.2 }), true);
  assert.ok(ctx.started.length >= 1, 'pieces are scheduled at once');
  const first = ctx.started[0].t;
  assert.ok(first >= 0 && first < 0.2, 'the first piece starts now');
  const n = ctx.started.length;
  sound.music('quorum-calm', { fade: 0.2 });
  sound.music('quorum-battle', { fade: 0.2 });
  assert.equal(sound.music('nothing-here'), false, 'an unknown tune is refused');
  ctx.currentTime = 2.0;
  sound.chunks && sound.chunks.pump();
  assert.ok(ctx.started.length > n, 'more pieces as the clock runs');
  sound.music(null, { fade: 0.1 });
  await new Promise((r) => setTimeout(r, 400));
  assert.equal(sound.chunks, null, 'the piece player is gone after the fade');
  assert.equal(sound.playing, null);
  sound.close();
});

// music(null) fades the bus to 0; a tune of the same family asked at once must bring the bus back up (the scene's win -> end)
test('a same-family tune right after a fade to silence brings the music back up', async () => {
  const ctx = fakeCtx();
  const tunes = { 'quorum-victory': tuneText('quorum-victory'), 'quorum-calm': tuneText('quorum-calm') };
  const sound = await createSound({ ctx, search: '', tunes });
  sound.music('quorum-victory', { fade: 0.2 });
  let target = null;
  sound.musicBus.gain.linearRampToValueAtTime = (v) => { target = v; };
  sound.music(null, { fade: 0.5 });
  assert.equal(target, 0, 'the fade to silence starts');
  sound.music('quorum-calm', { fade: 0.5 });
  assert.ok(target > 0, 'the bus ramps back up, to ' + target);
  sound.close();
});

test('every sound word of a scene plays an effect that exists (tools/scene.py SOUNDS)', () => {
  const src = readFileSync(fileURLToPath(new URL('../../tools/scene.py', import.meta.url)), 'utf8');
  const words = src.match(/^SOUNDS = \((.*)\)$/m)[1].match(/"([a-z]+)"/g).map((w) => w.slice(1, -1));
  assert.ok(words.length >= 6, 'the scene words are read from tools/scene.py');
  for (const w of words) {
    const name = SCENE_CUES[w] || w;
    assert.ok(EFFECT_NAMES.includes(name), 'scene sound ' + w + ' plays ' + name + ', which is not an effect');
  }
});
