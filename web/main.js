// The page: menu, trial battle, watch two computers, story, end of battle. Plain modules, no packages.
// Everything is built into one file by web/bundle.py. The rules are the core's alone (web/core.js).
//
// Test addresses (for the build machine): ?test=1 starts muted and shows the menu, title "ready";
//   &a=0&b=1&map=0&seed=1&ticks=600 plays that many ticks at once, draws one picture, title "ready";
//   &story=intro plays one scene, title "ready" after a moment. &lang=da sets the words. &watch=1: two computers.
// window.nox gives the core, the hand (ui) and the view to the tests.
import { loadCore, EV, NONE, BLD } from './core.js';
import { createView } from './view.js';
import { createUI } from './ui.js';
import { createSound } from './sound.js';
import { createStory } from './story.js';
import { loadImages } from './images.js';
import { TEXT } from './texts.js';
import { getScene, timelineOf, renderFrame, toRGB, W as SCENE_W, H as SCENE_H } from './scenes.js';
import { TUNES } from './built/tunes.js';
import { UI_CSS } from './ui-css.js';

const MAPS = 8;                  // core.trial(): 0 open, 1 crater, 2 strait, 3 islands, 4 rims, 5 plain, 6 boulders, 7 poor
const SIDE_KEYS = ['quorum', 'mandate', 'remnant'];
const STORY_SIDE = { quorum: 'quorum', mandate: 'mandate', remnant: 'remnant' };
const SPEEDS = [1, 2, 4];
const CALM_AFTER = 120;          // ticks (12 s) without a shot at our things before the calm tune
const SCENE_STEPS = 6;           // briefings per side: <side>-1 .. <side>-6

const params = new URLSearchParams(location.search);
const TEST = params.has('test');
const WATCH = params.get('watch') === '1';
let lang = params.get('lang') === 'da' ? 'da' : 'en';

const app = document.getElementById('app');
const nox = (window.nox = {});

// ---- the words ----
function t(key, vars) {
  const e = TEXT[key];
  let s = e ? e[lang] || e.en || key : key;
  if (vars) for (const k of Object.keys(vars)) s = s.split('{' + k + '}').join(String(vars[k]));
  return s;
}
function el(tag, cls, text) {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (text !== undefined) e.textContent = text;
  return e;
}
function button(label, onClick, cls = 'mn-btn') {
  const b = el('button', cls, label);
  b.type = 'button';
  b.addEventListener('click', onClick);
  return b;
}
function clock(ticks) {
  const s = Math.floor(ticks / 10);
  return Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
}
function ready() { document.title = 'ready'; }

// ---- the loaded parts, started at once ----
const corePromise = loadCore();
const imagesPromise = loadImages();
const soundPromise = createSound({ tunes: TUNES });
let core = null, images = null, sound = null;
Promise.all([corePromise, imagesPromise, soundPromise]).then(([c, im, s]) => {
  core = c; images = im; sound = s;
  nox.core = c; nox.sound = s;
  nox.roster = c.roster;
});
// the first press unlocks the sound (browsers want a gesture)
app.addEventListener('pointerdown', () => { soundPromise.then((s) => s.unlock()); });

// ---- screens: one at a time; each starts from an empty page ----
let battle = null;       // the running battle (see startBattle)
let story = null;        // the story player on screen
let screen = 'none';

function clear() {
  if (battle) stopBattle();
  if (story) { story.destroy(); story = null; }
  app.textContent = '';
}

// the title picture: the scene "intro" at the title frame, as tools/scene.py draws it
function paintTitle(canvas) {
  canvas.width = SCENE_W;
  canvas.height = SCENE_H;
  const ctx = canvas.getContext('2d');
  const tl = timelineOf(getScene('intro'), lang, []);
  const img = ctx.createImageData(SCENE_W, SCENE_H);
  if (tl) {
    const rgb = toRGB(renderFrame(tl, 60));
    for (let i = 0; i < SCENE_W * SCENE_H; i++) {
      img.data[4 * i] = rgb[3 * i];
      img.data[4 * i + 1] = rgb[3 * i + 1];
      img.data[4 * i + 2] = rgb[3 * i + 2];
      img.data[4 * i + 3] = 255;
    }
  }
  ctx.putImageData(img, 0, 0);
}

function sideName(i) {
  const e = core.roster.sides[i];
  return lang === 'da' ? e.da : e.en;
}

function showMenu() {
  clear();
  screen = 'menu';
  if (sound) sound.music('title', { fade: 0.5 });
  const page = el('div', 'menu');
  const pic = el('canvas', 'menu-pic');
  const box = el('div', 'menu-box');
  box.appendChild(el('div', 'menu-name', 'MARE NOX'));
  box.appendChild(button(t('menu.trial'), () => showSetup('trial')));
  box.appendChild(button(t('menu.watch'), () => showSetup('watch')));
  box.appendChild(button(t('menu.story'), () => showStoryMenu()));
  box.appendChild(button(t('menu.lang'), () => { lang = lang === 'en' ? 'da' : 'en'; showMenu(); }));
  const snd = button(sound && sound.muted ? t('menu.sound_off') : t('menu.sound_on'), () => {
    if (sound) sound.muted = !sound.muted;
    showMenu();
  });
  box.appendChild(snd);
  page.appendChild(pic);
  page.appendChild(box);
  app.appendChild(page);
  paintTitle(pic);
  if (TEST) ready();
}

// the setup of a trial battle (you against a computer) or of a watch (two computers); the seed is read from its box
function showSetup(mode) {
  clear();
  screen = mode;
  const st = { a: 0, b: 1, map: 0, seed: 1 };
  const page = el('div', 'menu');
  const box = el('div', 'setup');
  const sides = SIDE_KEYS.map((k, i) => [i, sideName(i)]);
  const maps = [];
  for (let m = 0; m < MAPS; m++) maps.push([m, t('map.' + m)]);
  const readSeed = () => {
    const inp = box.querySelector('.setup-seed');
    if (inp) st.seed = Math.max(1, Math.min(9999, parseInt(inp.value, 10) || 1));
  };
  const row = (label, options, key) => {
    const r = el('div', 'setup-row');
    r.appendChild(el('div', 'setup-label', label));
    const opts = el('div', 'setup-opts');
    options.forEach(([val, text]) => {
      opts.appendChild(button(text, () => { readSeed(); st[key] = val; rebuild(); }, 'mn-btn' + (st[key] === val ? ' on' : '')));
    });
    r.appendChild(opts);
    return r;
  };
  const rebuild = () => {
    box.textContent = '';
    box.appendChild(el('div', 'menu-name', t(mode === 'watch' ? 'menu.watch' : 'menu.trial')));
    box.appendChild(row(t(mode === 'watch' ? 'menu.first' : 'menu.you'), sides, 'a'));
    box.appendChild(row(t(mode === 'watch' ? 'menu.second' : 'menu.enemy'), sides, 'b'));
    box.appendChild(row(t('menu.map'), maps, 'map'));
    const seedRow = el('div', 'setup-row');
    seedRow.appendChild(el('div', 'setup-label', t('menu.seed')));
    const inp = el('input', 'setup-seed');
    inp.type = 'number';
    inp.min = '1';
    inp.max = '9999';
    inp.value = String(st.seed);
    seedRow.appendChild(inp);
    box.appendChild(seedRow);
    const go = el('div', 'setup-go');
    go.appendChild(button(t('menu.start'), () => {
      readSeed();
      startBattle({ a: st.a, b: st.b, map: st.map, seed: st.seed, watch: mode === 'watch' });
    }, 'mn-btn on'));
    go.appendChild(button(t('menu.back'), () => showMenu()));
    box.appendChild(go);
  };
  rebuild();
  page.appendChild(box);
  app.appendChild(page);
  if (TEST) ready();
}

// the story: the introduction, or the briefings of one side in order (Esc or the end leaves)
function showStoryMenu() {
  clear();
  screen = 'story-menu';
  const page = el('div', 'menu');
  const box = el('div', 'menu-box');
  box.appendChild(el('div', 'menu-name', t('menu.story')));
  box.appendChild(button(t('menu.intro'), () => playStory(['intro'])));
  SIDE_KEYS.forEach((k, i) => {
    const names = [];
    for (let n = 1; n <= SCENE_STEPS; n++) names.push(STORY_SIDE[k] + '-' + n);
    box.appendChild(button(sideName(i), () => playStory(names)));
  });
  box.appendChild(button(t('menu.back'), () => showMenu()));
  page.appendChild(box);
  app.appendChild(page);
  if (TEST) ready();
}

async function playStory(names) {
  clear();
  screen = 'story';
  const page = el('div', 'story');
  const canvas = el('canvas', 'stage');
  const bar = el('div', 'story-bar');
  bar.appendChild(el('span', 'story-hint', t('menu.story_hint')));
  const back = button(t('menu.menu'), () => leaveStory(), 'mn-btn story-back');
  bar.appendChild(back);
  page.appendChild(canvas);
  page.appendChild(bar);
  app.appendChild(page);
  const s = await soundPromise;
  story = createStory({ canvas, lang, sound: s });
  const mine = story;
  const todo = names.filter((n) => getScene(n));
  if (TEST) setTimeout(ready, 1500);
  for (const n of todo) {
    if (story !== mine) return;
    const r = await story.play(n);
    if (r && r.left) break;
  }
  if (story === mine) showMenu();
}

function leaveStory() {
  if (story) { story.destroy(); story = null; }
  showMenu();
}

// ---- the battle ----
// the picture of a unit or building: the whole sheet, as the hand cuts it
function pictureOf(id) {
  const img = (images.units && images.units[id]) || (images.buildings && images.buildings[id]);
  if (!img) return null;
  const c = document.createElement('canvas');
  c.width = img.width;
  c.height = img.height;
  c.getContext('2d').drawImage(img, 0, 0);
  return c;
}

// the page position of the middle of a tile (for tests and the mouse)
function pageAt(x, y) {
  const r = battle.canvas.getBoundingClientRect();
  const step = 1 / (battle.view.toTile(1, 0).x - battle.view.toTile(0, 0).x);
  const cam = battle.view.camera;
  return { x: r.left + (x + 0.5 - cam.x) * step, y: r.top + (y + 0.5 - cam.y) * step };
}

function centre(x, y) {
  const cam = battle.view.camera;
  const step = 1 / (battle.view.toTile(1, 0).x - battle.view.toTile(0, 0).x);
  const vw = battle.canvas.clientWidth * step, vh = battle.canvas.clientHeight * step;
  const n = core.W;
  cam.x = Math.max(0, Math.min(n - vw, x + 0.5 - vw / 2));
  cam.y = Math.max(0, Math.min(n - vh, y + 0.5 - vh / 2));
}

// the page's view of the battle: slot 0 is ours (the player), slot 1 the computer's (or the second one when watching)
function startBattle({ a, b, map, seed, watch = false, ticks = null }) {
  if (!core) return;
  clear();
  screen = 'battle';
  const page = el('div', 'game');
  const canvas = el('canvas', 'map');
  const root = el('div', 'mn-root');
  const top = el('div', 'game-bar');
  const clockEl = el('span', 'game-clock', '0:00');
  const speedBtns = SPEEDS.map((s) => button('x' + s, () => setSpeed(s), 'mn-btn game-speed'));
  top.appendChild(button(t('menu.menu'), () => { leaveBattle(); showMenu(); }, 'mn-btn game-menu'));
  speedBtns.forEach((x) => top.appendChild(x));
  top.appendChild(clockEl);
  page.appendChild(root);
  root.appendChild(canvas);
  root.appendChild(top);
  app.appendChild(page);

  core.trial({ a, b, map, front: (seed * 7) % core.SUN_LOOP, seed: seed * 7919 + 1, watch: watch || WATCH });
  const view = createView(canvas, core, { me: 0, images });
  const ui = createUI({
    root, canvas, core, view, sound, lang, me: 0, picture: pictureOf,
    doc: document, win: window,
  });
  battle = {
    canvas, root, view, ui, top, clockEl, speedBtns,
    speed: 1, acc: 0, raf: 0, last: performance.now(), running: true,
    battleUntil: -1, music: '', over: null, side: core.g_side[0], watch: watch || WATCH, made: 0,
    a, b, map, seed,
  };
  nox.ui = ui;
  nox.view = view;
  nox.battle = battle;
  nox.pageAt = pageAt;
  nox.centre = centre;
  nox.speed = (s) => setSpeed(s);
  // the test's fast forward: n ticks at once and one picture (a human waits for the same ticks at x4)
  nox.advance = (n) => { if (battle && !battle.over) { doTicks(n); drawFrame(0); } return core.ticks(); };
  setSpeed(1);
  sizeView();
  // the camera starts on our first building
  for (let b = 0; b < core.BPS; b++) {
    if (core.b_kind[b] !== NONE) { centre(core.b_x[b] + 1, core.b_y[b] + 1); break; }
  }
  if (ticks !== null) {
    // the picture for the build machine: play the ticks at once, draw one frame, stop
    doTicks(ticks);
    if (!battle.over) sizeView();
    drawFrame(0);
    battle.running = false;
    ready();
    return;
  }
  battle.last = performance.now();
  battle.raf = requestAnimationFrame(frame);
}

function setSpeed(s) {
  if (!battle) return;
  battle.speed = s;
  battle.speedBtns.forEach((x, i) => x.classList.toggle('on', SPEEDS[i] === s));
}

function sizeView() {
  const c = battle.canvas;
  const w = c.clientWidth || c.width, h = c.clientHeight || c.height;
  if (c.width !== w || c.height !== h) battle.view.resize(w, h);
}

// the music of the side: calm, battle (from the first shot at ours until 12 s without one), victory or defeat
function scoreMusic(evs) {
  const core_ = core;   // the core as read here
  for (const ev of evs) {
    if (ev.what !== EV.SHOT) continue;
    const tg = ev.b;
    let slot = -1;
    if (tg & BLD) {
      const b = tg & 0x7f;
      slot = b >= core_.BPS ? 1 : 0;
    } else if (tg < core_.NUNITS) {
      slot = tg >= core_.UPS ? 1 : 0;
    }
    if (slot === 0) battle.battleUntil = core_.ticks() + CALM_AFTER;
  }
  const side = SIDE_KEYS[core_.g_side[0]] || 'quorum';
  const want = core_.ticks() <= battle.battleUntil ? side + '-battle' : side + '-calm';
  if (want !== battle.music && sound) {
    battle.music = want;
    sound.music(want, { fade: 1.5 });
  }
}

// one core tick, with the view and the hand told; the end of the war is noticed here
function doTicks(n) {
  for (let i = 0; i < n && !battle.over; i++) {
    core.tick();
    const evs = core.events();
    battle.view.events(evs);
    for (const ev of evs) if (ev.what === EV.BORN && ev.a < core.UPS) battle.made++;   // our units that came out
    battle.ui.tick();
    scoreMusic(evs);
    const w = core.winner();
    if (w !== null) endBattle(w);
  }
}

function endBattle(winner) {
  const me = battle.side;
  const won = winner === me;
  battle.over = won ? 'victory' : 'defeat';
  battle.running = false;
  if (sound) sound.music(won ? SIDE_KEYS[me] + '-victory' : 'defeat', { fade: 0.5 });
  const made = battle.made;      // units of ours that came out (g_made is the power, not units)
  let alive = 0;
  for (let u = 0; u < core.UPS; u++) if (core.u_kind[u] !== NONE) alive++;
  const box = el('div', 'end');
  box.appendChild(el('div', 'end-title', t(won ? 'game.victory' : 'game.defeat')));
  box.appendChild(el('div', 'end-line', t('game.time', { t: clock(core.ticks()) })));
  box.appendChild(el('div', 'end-line', t('game.made', { n: made })));
  box.appendChild(el('div', 'end-line', t('game.lost', { n: Math.max(0, made - alive) })));
  box.appendChild(el('div', 'end-line', t('game.alive', { n: alive })));
  const row = el('div', 'end-go');
  row.appendChild(button(t('game.again'), () => startBattle({ a: battle ? battle.a : 0, b: battle ? battle.b : 1, map: battle ? battle.map : 0, seed: battle ? battle.seed : 1, watch: battle ? battle.watch : false })));
  row.appendChild(button(t('menu.menu'), () => { leaveBattle(); showMenu(); }));
  box.appendChild(row);
  battle.root.appendChild(box);
  battle.endBox = box;
}

function frame(now) {
  if (!battle || !battle.running) return;
  const dt = Math.min(0.25, Math.max(0, (now - battle.last) / 1000));
  battle.last = now;
  if (!battle.ui.paused && !battle.over) {
    battle.acc += dt * 10 * battle.speed;
    const n = Math.floor(battle.acc);
    battle.acc -= n;
    doTicks(Math.min(n, 40));
  }
  drawFrame(battle.acc);
  battle.raf = requestAnimationFrame(frame);
}

function drawFrame(alpha) {
  sizeView();
  battle.view.draw(alpha, battle.ui);
  battle.ui.frame();
  battle.clockEl.textContent = clock(core.ticks());
}

function stopBattle() {
  if (!battle) return;
  battle.running = false;
  cancelAnimationFrame(battle.raf);
  battle.ui.destroy();
  battle = null;
  nox.battle = null;
}

function leaveBattle() {
  stopBattle();
}

// the test hooks: the page's one screen is the menu, the battle or the story
nox.screen = () => screen;
nox.start = startBattle;

// ---- the start ----
async function boot() {
  // the panel's look (the same text as ui.css; the hand adds it too, once)
  if (!document.getElementById('mn-ui-style')) {
    const style = el('style');
    style.id = 'mn-ui-style';
    style.textContent = UI_CSS;
    document.head.appendChild(style);
  }
  await Promise.all([corePromise, imagesPromise, soundPromise]);
  if (params.has('story')) {
    playStory(params.get('story').split(','));
    return;
  }
  if (params.has('ticks') || params.has('a')) {
    startBattle({
      a: Number(params.get('a') || 0), b: Number(params.get('b') || 1), map: Number(params.get('map') || 0),
      seed: Number(params.get('seed') || 1), watch: WATCH, ticks: Number(params.get('ticks') || 0),
    });
    return;
  }
  showMenu();
}

boot().catch((e) => {
  app.textContent = 'Mare Nox could not start: ' + (e && e.message ? e.message : e);
  console.error(e);
});
