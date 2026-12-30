// node --test web/test/   (after: python web/scenes-build.py)
// The renderer must draw the same dots as tools/scene.py at the reference moments; the player is tested with
// a stand-in canvas and sound (no browser, no sound).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { createHash } from 'node:crypto';
import { createStory } from '../story.js';
import { sceneNames, getScene, timelineOf, renderFrame, toRGB, W, H } from '../scenes.js';
import { SCENE_CUES } from '../sound-effects.js';

const ref = JSON.parse(readFileSync(new URL('./story-ref.json', import.meta.url), 'utf8')).moments;

function fakeCanvas() {
  const listeners = {};
  const ctx = {
    puts: 0, last: null,
    createImageData(w, h) { return { width: w, height: h, data: new Uint8ClampedArray(w * h * 4) }; },
    putImageData(img) { this.puts++; this.last = Uint8ClampedArray.from(img.data); },
    getContext() { return ctx; },
  };
  return {
    width: 0, height: 0, ctx, listeners,
    getContext: () => ctx,
    getBoundingClientRect: () => ({ left: 0, top: 0, width: 640, height: 400 }),
    addEventListener(type, f) { (listeners[type] ||= []).push(f); },
    removeEventListener(type, f) { listeners[type] = (listeners[type] || []).filter((g) => g !== f); },
  };
}

function fakeSound() {
  const calls = [];
  return { calls, music(name, opt) { calls.push(['music', name]); }, effect(name) { calls.push(['effect', name]); }, unlock() {} };
}

// keys and steps until the scene ends: answers from `answers`, presses the key on each wait
function drive(story, answers = []) {
  let steps = 0;
  while (story.playing) {
    if (++steps > 200000) throw new Error('scene does not end');
    const s = story.state;
    if (s.paused === 'choose') { story.key(String(answers.length ? answers.shift() : 1)); continue; }
    if (s.paused === 'waitkey') { story.key(' '); continue; }
    story.step(0.1);
  }
}

test('the scene list: 27 scenes, both languages', () => {
  const names = sceneNames();
  assert.equal(names.length, 27);
  for (const n of names) {
    const sc = getScene(n);
    for (const lang of ['da', 'en']) assert.ok(timelineOf(sc, lang, [...Array(sc.chooses).fill(1)]), `${n} ${lang}`);
  }
});

// the expected hashes come from tools/scene.py now, computed when the test runs (web/scene-ref.py), so a changed scene
// is compared with what the tool draws today; the sha1 in story-ref.json is only a record
test('the frames equal tools/scene.py at the reference moments (sha1 of the 320 x 200 RGB screen)', () => {
  assert.equal(ref.length, 10);
  const want = execFileSync(process.env.PYTHON || 'python',
    [fileURLToPath(new URL('../scene-ref.py', import.meta.url)), fileURLToPath(new URL('./story-ref.json', import.meta.url))],
    { encoding: 'utf8', maxBuffer: 1 << 24 }).trim().split(/\r?\n/);
  assert.equal(want.length, ref.length);
  ref.forEach((m, i) => {
    const sc = getScene(m.scene);
    const tl = timelineOf(sc, m.lang, m.picks);
    const sha = createHash('sha1').update(toRGB(renderFrame(tl, m.frame / 12.5))).digest('hex');
    assert.equal(sha, want[i], `${m.scene} ${m.lang} ${m.picks.join(',')} frame ${m.frame}`);
  });
});

test('a frame is 320 x 200 colours of the C64 (0 to 15)', () => {
  const tl = timelineOf(getScene('intro'), 'da', []);
  const screen = renderFrame(tl, 12.0);
  assert.equal(screen.length, W * H);
  assert.ok(screen.every((c) => c >= 0 && c <= 15));
});

test('play: the scene runs to its end with the music of the timeline and the sounds in order', async () => {
  for (const name of ['intro', 'mandate-1', 'win-quorum']) {
    const canvas = fakeCanvas(), sound = fakeSound();
    const story = createStory({ canvas, lang: 'da', sound });
    const done = story.play(name);
    drive(story);
    const res = await done;
    assert.equal(res.left, false, name);
    const tl = timelineOf(getScene(name), 'da', []);
    const music = tl.events.filter((e) => e.op === 'music').map((e) => ['music', e.name]);
    const effects = tl.events.filter((e) => e.op === 'sound').map((e) => ['effect', SCENE_CUES[e.name] || e.name]);
    assert.deepEqual(sound.calls.filter((c) => c[0] === 'effect'), effects, name);
    assert.deepEqual(sound.calls.filter((c) => c[0] === 'music'), [...music, ['music', null]], name);
    assert.ok(canvas.ctx.puts > 0);
  }
});

test('play: the language gives its own timeline', async () => {
  const story = createStory({ canvas: fakeCanvas(), lang: 'en', sound: fakeSound() });
  const done = story.play('intro');
  assert.equal(story.state.lang, 'en');
  assert.equal(story.state.duration, timelineOf(getScene('intro'), 'en', []).duration);
  drive(story);
  const res = await done;
  assert.deepEqual(res.picks, []);
  assert.equal(story.state, null);
});

test('a choice: key 1 or 2 gives the branch; space does nothing while the answers show', async () => {
  for (const [key, want] of [['1', [1]], ['2', [2]]]) {
    const story = createStory({ canvas: fakeCanvas(), sound: fakeSound() });
    const done = story.play('end-quorum');
    let guard = 0;
    while (story.state.paused !== 'choose' && guard++ < 100000) story.step(0.1);
    assert.equal(story.state.paused, 'choose');
    const T = story.state.T;
    story.key(' ');
    assert.equal(story.state.T, T, 'space does not pass an answer');
    story.key(key);
    drive(story);
    assert.deepEqual((await done).picks, want);
  }
});

test('a click on the answer line picks it; a click elsewhere does not', async () => {
  const story = createStory({ canvas: fakeCanvas(), sound: fakeSound() });
  const done = story.play('end-quorum');
  let guard = 0;
  while (story.state.paused !== 'choose' && guard++ < 100000) story.step(0.1);
  const T = story.state.T;
  story.click(40, 50);                  // not an answer
  assert.equal(story.state.T, T);
  assert.equal(story.state.paused, 'choose');
  story.click(40, 186);                 // the second answer's line
  drive(story);
  assert.deepEqual((await done).picks, [2]);
});

test('key: the text being written is finished first, then the next text comes', async () => {
  const story = createStory({ canvas: fakeCanvas(), sound: fakeSound() });
  const done = story.play('win-quorum');
  const say = timelineOf(getScene('win-quorum'), 'da', []).events.find((e) => e.op === 'say');
  while (story.state.T < say.t + 0.3) story.step(0.1);
  story.key(' ');
  assert.ok(Math.abs(story.state.T - say.end) < 1e-6, 'the text is complete');
  story.stop();
  await done;
});

test('Esc leaves: resolves left, screen goes black, music stops', async () => {
  const canvas = fakeCanvas(), sound = fakeSound();
  const story = createStory({ canvas, sound });
  const done = story.play('intro');
  for (let i = 0; i < 30; i++) story.step(0.1);
  story.key('Escape');
  const res = await done;
  assert.equal(res.left, true);
  assert.equal(story.playing, false);
  assert.ok(canvas.ctx.last.every((v, i) => (i % 4 === 3 ? v === 255 : v === 0)), 'screen black');
  assert.deepEqual(sound.calls[sound.calls.length - 1], ['music', null]);
});

test('an unknown scene rejects; keys without a scene do nothing', async () => {
  const story = createStory({ canvas: fakeCanvas(), sound: fakeSound() });
  story.key(' ');
  story.click(1, 1);
  await assert.rejects(story.play('no-such-scene'), /no scene/);
});

// a key moves the scene on as if the time ran out: the sound cue between the two texts is played, not dropped
test('a key in a timed wait plays the sound cues it passes', async () => {
  const sound = fakeSound();
  const story = createStory({ canvas: fakeCanvas(), sound });
  const done = story.play('intro');
  while (story.state.T < 45) story.step(0.1);     // after the text ending at 43.14 s, before the 'sound rumble' at 50.54 s
  story.key(' ');
  assert.ok(story.state.T >= 50.5, 'the key goes on to the next text');
  assert.ok(sound.calls.some((c) => c[0] === 'effect' && c[1] === 'boom_small'), 'the rumble at 50.54 s is played (the effect boom_small, as pc/story.c)');
  story.stop();
  await done;
});
