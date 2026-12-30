// The story player: plays scenes/*.scene on a canvas (320 x 200 dots, CSS scales it). Timing, pauses and pictures
// are the same as tools/scene.py; the pictures come from web/scenes.js, the tunes and effects from the sound object.
//
//   const story = createStory({canvas, lang, sound});
//   const {picks, left} = await story.play('quorum-1');      // key or click: next text; 1 / 2 or a click on the answer; Esc: leave
//
// sound: music(name | null, {fade}) and effect(name); both optional. Scene music stops at the end and on Esc.
import { W, H, getScene, timelineOf, stateAt, renderFrame, toRGB, defaultAssets } from './scenes.js';
import { SCENE_CUES } from './sound-effects.js';

const ANSWER_ROWS = [168, 184];   // the screen rows of the two answers (8 dots high each)

export function createStory({ canvas, lang = 'da', sound = null } = {}) {
  if (!canvas) throw new Error('createStory needs a canvas');
  canvas.width = W;
  canvas.height = H;
  const ctx = canvas.getContext('2d');
  const image = ctx.createImageData(W, H);
  const assets = defaultAssets();
  let curLang = lang === 'en' ? 'en' : 'da';
  let run = null;          // the scene being played: { name, scene, lang, picks, tl, T, ei, paused, done, resolve }
  let raf = 0, last = 0, listening = false;

  // ---- events of the scene: fire what has come, stop at a choice or a wait for a key
  function indexAfter(events, t) {
    let i = 0;
    while (i < events.length && events[i].t <= t + 1e-9) i++;
    return i;
  }

  function goTo(target, jumping) {
    const ev = run.tl.events;
    while (run.ei < ev.length && ev[run.ei].t <= target + 1e-9) {
      const e = ev[run.ei];
      if (e.op === 'choose' || e.op === 'waitkey') {
        run.T = e.t;
        run.paused = e;
        return;
      }
      run.ei++;
      if (e.op === 'music') sound?.music?.(e.name, { fade: 0.5 });
      else if (e.op === 'sound' && !jumping) sound?.effect?.(SCENE_CUES[e.name] || e.name);
    }
    run.T = target;
    if (target >= run.tl.duration - 1e-9) run.done = true;
  }

  function pick(p) {
    const e = run.paused;
    run.picks[e.id] = p;
    run.paused = null;
    run.tl = timelineOf(run.scene, run.lang, run.picks);
    run.ei = indexAfter(run.tl.events, e.t);       // the branch goes on after this choice
    goTo(e.t + e.dur, true);
  }

  function resumeWait() {
    const e = run.paused;
    run.paused = null;
    run.ei++;                                      // past the wait
    goTo(e.t + e.hold, true);
  }

  // "next text": finish the text being written, else go to the next text, answer or wait
  function nextStop() {
    const ev = run.tl.events;
    for (let i = run.ei; i < ev.length; i++) {
      const e = ev[i];
      if (e.op === 'say' || e.op === 'choose' || e.op === 'waitkey') return Math.max(e.t, run.T);
    }
    return run.tl.duration;
  }

  function advance() {
    if (!run || run.done) return;
    if (run.paused) {
      if (run.paused.op === 'waitkey') resumeWait();
      return;                                      // at an answer: only 1, 2 or a click on it
    }
    const st = stateAt(run.tl.events, run.T);
    // a key moves the scene on as if the time ran out: the sound cues it passes are played (only a pick or a resume skips them)
    if (st.say && run.T < st.say.end - 1e-9) goTo(st.say.end, false);
    else goTo(nextStop(), false);
    after();
  }

  function answer(p) {
    if (!run || !run.paused || run.paused.op !== 'choose') return false;
    if (p < 1 || p > run.paused.options.length) return false;
    pick(p);
    after();
    return true;
  }

  // ---- drawing
  function draw() {
    const rgb = toRGB(renderFrame(run.tl, run.T, assets));
    const d = image.data;
    for (let i = 0; i < W * H; i++) {
      d[i * 4] = rgb[i * 3]; d[i * 4 + 1] = rgb[i * 3 + 1]; d[i * 4 + 2] = rgb[i * 3 + 2]; d[i * 4 + 3] = 255;
    }
    ctx.putImageData(image, 0, 0);
  }

  function blackScreen() {
    image.data.fill(0);
    for (let i = 3; i < image.data.length; i += 4) image.data[i] = 255;
    ctx.putImageData(image, 0, 0);
  }

  function after() {
    if (!run) return;
    draw();
    if (run.done) end(false);
  }

  // ---- start, step, end
  function step(dt) {
    if (!run || run.paused || run.done) return;
    run.T += dt;
    goTo(run.T, false);
    after();
  }

  function frame(now) {
    if (!run) return;
    const dt = last ? Math.min(0.1, (now - last) / 1000) : 0;
    last = now;
    step(dt);
    if (run) raf = requestAnimationFrame(frame);
  }

  function end(left) {
    const r = run;
    if (!r) return;
    run = null;
    if (left) blackScreen();
    if (raf && typeof cancelAnimationFrame === 'function') cancelAnimationFrame(raf);
    raf = 0;
    detach();
    sound?.music?.(null, { fade: 0.5 });
    r.resolve({ picks: r.picks.slice(), left });
  }

  // ---- input
  function onKey(ev) {
    if (!run || ev.repeat || ev.ctrlKey || ev.metaKey || ev.altKey) return;
    if (ev.key === 'Escape') { ev.preventDefault?.(); end(true); return; }
    if (ev.key === ' ') ev.preventDefault?.();
    if (ev.key === '1' || ev.key === '2') { if (answer(Number(ev.key))) return; }
    advance();
  }

  function onClick(ev) {
    if (!run) return;
    const rect = canvas.getBoundingClientRect();
    const x = (ev.clientX - rect.left) * W / rect.width;
    const y = (ev.clientY - rect.top) * H / rect.height;
    click(x, y);
  }

  // a click at a screen position (320 x 200): on an answer picks it; at an answer's line of text, else next text
  function click(x, y) {
    if (!run) return;
    if (run.paused && run.paused.op === 'choose') {
      const i = ANSWER_ROWS.findIndex((r) => y >= r && y < r + 8);
      if (i >= 0) answer(i + 1);
      return;
    }
    advance();
  }

  function attach() {
    if (listening) return;
    listening = true;
    if (typeof window !== 'undefined' && window.addEventListener) window.addEventListener('keydown', onKey);
    if (canvas.addEventListener) canvas.addEventListener('click', onClick);
  }

  function detach() {
    if (!listening) return;
    listening = false;
    if (typeof window !== 'undefined' && window.removeEventListener) window.removeEventListener('keydown', onKey);
    if (canvas.removeEventListener) canvas.removeEventListener('click', onClick);
  }

  // Plays a scene. Resolves when it ends ({picks, left: false}) or on Esc ({picks, left: true}).
  // A scene that is already playing is left first (left: true). Unknown names reject.
  function play(name) {
    const scene = getScene(name);
    if (!scene) return Promise.reject(new Error('no scene ' + name));
    if (run) end(true);
    sound?.unlock?.();
    return new Promise((resolve) => {
      const picks = new Array(scene.chooses).fill(1);
      run = { name, scene, lang: curLang, picks, tl: null, T: 0, ei: 0, paused: null, done: false, resolve };
      run.tl = timelineOf(scene, curLang, picks);
      if (!run.tl) { run = null; resolve({ picks: [], left: true }); return; }
      attach();
      goTo(0, false);
      after();
      last = 0;
      if (run && typeof requestAnimationFrame === 'function') raf = requestAnimationFrame(frame);
    });
  }

  return {
    play,
    step,                                          // time passes by dt seconds (the loop calls it; tests too)
    key: (k) => onKey({ key: k, preventDefault() {} }),
    click,
    stop() { if (run) end(true); },
    destroy() { if (run) end(true); detach(); },
    get playing() { return !!run; },
    // where the scene is: its time, the pause (choose, waitkey or null), the answers so far (for tests and the menu)
    get state() {
      if (!run) return null;
      // shown: a line of text is on the screen; typing: that line is still being written (the picture waits for it)
      const say = stateAt(run.tl.events, run.T).say;
      return { name: run.name, lang: run.lang, T: run.T, duration: run.tl.duration, paused: run.paused ? run.paused.op : null,
               options: run.paused && run.paused.op === 'choose' ? run.paused.options : null, picks: run.picks.slice(), done: run.done,
               shown: !!say, typing: !!say && run.T < say.end - 1e-9 };
    },
    get lang() { return curLang; },
    set lang(l) { curLang = l === 'en' ? 'en' : 'da'; },   // takes effect at the next play()
  };
}
