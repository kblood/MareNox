// The page: menu, campaign (three sides of six missions), trial battle, watch two computers, story, end of battle.
// Plain modules, no packages.
// Everything is built into one file by web/bundle.py. The rules are the core's alone (web/core.js).
//
// Test addresses (for the build machine): ?test=1 starts muted and shows the menu, title "ready";
//   &a=0&b=1&map=0&seed=1&ticks=600 plays that many ticks at once, draws one picture, title "ready";
//   &story=intro plays one scene, title "ready" after a moment. &lang=da sets the words. &watch=1: two computers.
//   &mission=quorum-1&seed=1&ticks=600 plays one campaign mission (its words, task and clock) as the ticks say; no briefing.
// window.nox gives the core, the hand (ui) and the view to the tests.
import { loadCore, EV, NONE, BLD, DRAW, NET } from './core.js';
import { SIDES, NAMES, MISSIONS, WORDS, CAMPAIGN_CSS, createProgress, createWordQueue, createStrip, linesOf, missionIndex,
  parseMission, sceneOf, wordSlot, newSeed } from './campaign.js';
import { createView } from './view.js';
import { createUI } from './ui.js';
import { createSound } from './sound.js';
import { createStory } from './story.js';
import { loadImages } from './images.js';
import { TEXT } from './texts.js';
import { getScene, timelineOf, renderFrame, toRGB, W as SCENE_W, H as SCENE_H } from './scenes.js';
import { TUNES } from './built/tunes.js';
import { UI_CSS } from './ui-css.js';
import { createHowTo, HOWTO_CSS } from './howto.js';
import { readAdvice, writeAdvice } from './tips.js';
import { encodeRecord, decodeRecord, missionOk, putSave, getSave, newestSaves, mayAutosave, pageTabId, dropOwnAutosave, releaseAutosave, KEY_MANUAL, KEY_AUTO, KEY_LEVEL, KEY_LANG, AUTO_MS } from './save.js';
import { paceFrame } from './pace.mjs';
import { Together, ROOM_KEY } from './together.mjs';
import { relayUrl } from './wire.js';
import { TwoWar, TWO_CSS, looksOn, playLook, keepsRecord, leaveAsks, escAction, endKeys, waitLine } from './war-two.mjs';
import { RoomMenu, codeFromHash } from './room.mjs';
import { drawRoom } from './room-page.mjs';
import { pictureScale, backingSize, pointerDot, dotToPage, tileCentrePage, tileAtDot, cameraIn } from './screen.mjs';
import LOGO from '../art/logo/fine/logo.png';

const MAPS = 8;                  // core.trial(): 0 open, 1 crater, 2 strait, 3 islands, 4 rims, 5 plain, 6 boulders, 7 poor
const SIDE_KEYS = ['quorum', 'mandate', 'remnant'];
const STORY_SIDE = { quorum: 'quorum', mandate: 'mandate', remnant: 'remnant' };
const SPEEDS = [1, 2, 4];
const CALM_AFTER = 120;          // ticks (12 s) without a shot at our things before the calm tune
const SCENE_STEPS = 6;           // briefings per side: <side>-1 .. <side>-6

const params = new URLSearchParams(location.search);
const TEST = params.has('test');
const WATCH = params.get('watch') === '1';
let lang = 'en';                // set below, once the storage is open

const app = document.getElementById('app');
const nox = (window.nox = {});
nox.story = () => story;    // the story player while a scene plays (the pictures wait for its words)

// the progress: the browser's storage when the page may use it (file:// and private windows may refuse), else for this visit
function storageOrNull() {
  try {
    return window.localStorage || null;
  } catch (e) {
    return null;
  }
}
// a link to a room (#room=CODE) joins it at once, once the page has its core; the hash is taken out of the address after, so that a
// reload comes back with the secret and does not join anew
const roomLink = codeFromHash(location.hash);
if (roomLink !== null) {
  try { history.replaceState(null, '', location.pathname + location.search); } catch (e) { /* a page that cannot change its address (file://) keeps it */ }
}
const progress = createProgress(storageOrNull());
const store = storageOrNull();
// the tips of the free war (web/tips.js): on unless switched off on the title; kept in the browser
let adviceOn = readAdvice(store);
// the words: ?lang= sets them for this visit; else the language kept in the browser (the title's Language button keeps it)
if (params.get('lang') === 'da' || params.get('lang') === 'en') lang = params.get('lang');
else if (getSave(store, KEY_LANG) === 'da') lang = 'da';

// the computer's level of a trial battle: easy first, then the last one chosen (0 easy, 1 normal, 2 hard)
const LEVELS = [0, 1, 2];
function readLevel() {
  const v = Number(getSave(store, KEY_LEVEL));
  return LEVELS.includes(v) ? v : 0;
}
function writeLevel(v) {
  putSave(store, KEY_LEVEL, String(v));
}
// the words of the page, kept in the browser for the next visit
function setLang(v) {
  lang = v;
  putSave(store, KEY_LANG, v);
}

// the core's sizes, as a saved game's head must have them
function sizesOf() {
  return { ws: Math.round(Math.log2(core.W)), ups: core.UPS, bps: core.BPS };
}

// one line about a saved game: the side, the war (mission or free), the map, the game time and the date
function saveLabel(text) {
  let r;
  try {
    r = JSON.parse(text);
  } catch (e) {
    return '';
  }
  if (!r || typeof r !== 'object') return '';
  const side = core.roster.sides[r.side] ? sideName(r.side) : '';
  const name = r.kind === 'mission' && missionOk(r.mission) ? NAMES[r.mission.side][r.mission.k] : null;
  const what = name
    ? t('save.mission', { n: r.mission.k + 1, name: lang === 'da' ? name.da : name.en })
    : t('save.free');
  const map = r.kind === 'free' && r.map !== undefined ? t('map.' + r.map) : '';
  const when = new Date(r.when);
  const date = isNaN(when.getTime()) ? '' : when.toLocaleString(lang === 'da' ? 'da-DK' : 'en-GB', { dateStyle: 'short', timeStyle: 'short' });
  return [side, what, map, clock(r.ticks || 0), date].filter((x) => x && x !== '').join(' · ');
}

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
// the recorded tunes beside the page; none from file:// (a fetch there fails, and the console would say so)
const soundPromise = createSound({ tunes: TUNES, base: location.protocol === 'file:' ? undefined : new URL('music/full/', location.href).href });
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
let storyThen = null;    // what comes after the scenes on screen: called with true (all played) or false (left)
let screen = 'none';
let howtoUp = false;     // the How to play pages are over the war (showHowToInWar): its keys wait

function clear() {
  if (screen === 'together') leaveTogether();
  if (battle) stopBattle();
  howtoUp = false;
  if (story) { story.destroy(); story = null; }
  storyThen = null;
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

function showMenu(note) {
  clear();
  screen = 'menu';
  if (sound) sound.music('title', { fade: 0.5 });
  const page = el('div', 'menu');
  const pic = el('canvas', 'menu-pic');
  const box = el('div', 'menu-box');
  const logo = el('img', 'menu-logo');
  logo.src = LOGO;
  logo.alt = 'MARE NOX';
  box.appendChild(logo);
  // every save the browser holds: the manual one and the autosave (each its own line; the newest first)
  newestSaves(store).forEach((s, i) => box.appendChild(button(t('menu.continue') + ': ' + saveLabel(s.text), () => continueText(s.text), i === 0 ? 'mn-btn on' : 'mn-btn')));
  box.appendChild(button(t('menu.campaign'), () => showCampaign()));
  box.appendChild(button(t('menu.trial'), () => showSetup('trial')));
  box.appendChild(button(t('menu.watch'), () => showSetup('watch')));
  box.appendChild(button(t('menu.together'), () => showTogether()));
  box.appendChild(button(t('menu.story'), () => showStoryMenu()));
  box.appendChild(button(t('menu.lang'), () => { setLang(lang === 'en' ? 'da' : 'en'); showMenu(); }));
  const snd = button(sound && sound.muted ? t('menu.sound_off') : t('menu.sound_on'), () => {
    if (sound) sound.muted = !sound.muted;
    showMenu();
  });
  box.appendChild(snd);
  box.appendChild(button(t('menu.advice', { s: t(adviceOn ? 'word.on' : 'word.off') }), () => {
    adviceOn = !adviceOn;
    writeAdvice(store, adviceOn);
    showMenu();
  }));
  box.appendChild(button(t('menu.howto'), () => showHowTo()));
  box.appendChild(button(t('menu.load_file'), () => pickFile()));
  if (note) box.appendChild(el('div', 'cmp-small', note));
  page.appendChild(pic);
  page.appendChild(box);
  app.appendChild(page);
  paintTitle(pic);
  if (TEST) ready();
}

// ---- the menu Together: a room for two people (web/room.mjs the state, web/room-page.mjs the boxes, web/together.mjs the line) ----
let together = null;      // the line to the relay and the war for two; made the first time the menu is opened
let room = null;          // the menu's state of the room (web/room.mjs)
let togetherBox = null;   // the box drawn in the page; drawn again after every change

function sessionOrNull() {
  try {
    return window.sessionStorage || null;
  } catch (e) {
    return null;
  }
}

function ensureTogether() {
  if (together) return;
  // ?relay= names the relay for a test on this machine (relayUrl takes only 127.0.0.1 and localhost); otherwise it is beside the game
  together = new Together({
    core, store: sessionOrNull(), language: lang === 'da' ? 1 : 0, url: relayUrl(location, params.get('relay')),
    onNews: (n) => togetherNews(n),
  });
  together.onStep = () => { if (battle && battle.together) afterStep(); };
  room = new RoomMenu({
    together,
    war: () => {
      const w = core.netWar();
      return w ? Object.assign({}, w, { slot: core.netMySlot() }) : null;
    },
    letters: (m) => mapLetters(m),
    base: location.href.split('#')[0],
  });
}

// the 256 letters of a trial map (core/maps/README.md), or null before the core is there
function mapLetters(m) {
  if (!core) return null;
  const out = new Uint8Array(256);
  for (let i = 0; i < 256; i++) out[i] = core.mapLetter(m, i);
  return out;
}

// a small picture of a map: each letter 3 by 3 dots, the colours of the ground (dark sand the darkest, as on the war's small map)
const GROUND_COLOUR = { 46: '#7a6a4f', 115: '#c9a45c', 100: '#2a1d14', 114: '#5b6270', 98: '#3f4652', 99: '#9aa0aa', 105: '#cfe8f0' };
function mapCanvas(m) {
  const c = el('canvas', 'room-map-pic');
  c.width = 48;
  c.height = 48;
  const ctx = c.getContext('2d');
  const letters = mapLetters(m) || new Uint8Array(256);
  for (let r = 0; r < 16; r++) {
    for (let q = 0; q < 16; q++) {
      ctx.fillStyle = GROUND_COLOUR[letters[r * 16 + q]] || '#000';
      ctx.fillRect(q * 3, r * 3, 3, 3);
    }
  }
  return c;
}

// the link is copied when the browser lets the page do it; when it does not, the page says so and selects the link
function copyLink(link) {
  const done = (ok) => {
    room.setCopy(ok ? 'copied' : 'by_hand');
    drawTogether();
  };
  try {
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(link).then(() => done(true), () => done(false));
      return;
    }
  } catch (e) { /* the browser has no clipboard here: said by hand */ }
  done(false);
}

// how: {resume: true} after a reload (the room of the store comes back with its secret); {join: code} from a link; {bad: key}
// when a link had no room in it. Otherwise the menu's top of Together.
function showTogether(how = {}) {
  if (!core) return;
  clear();
  screen = 'together';
  ensureTogether();
  together.language = lang === 'da' ? 1 : 0;
  const page = el('div', 'menu room-screen');
  togetherBox = el('div', 'room-holder');
  page.appendChild(togetherBox);
  app.appendChild(page);
  if (how.resume) {
    if (!room.resume()) room.openHome();
  } else if (how.join) {
    room.openJoin(how.join);
    room.submit();
  } else if (how.bad) {
    room.openJoin('');
    room.note = { key: how.bad };
  } else if (how.make) {
    room.openHome();
    room.make();
  } else {
    room.openHome();
  }
  drawTogether();
  if (TEST) ready();
}

// the state of the room drawn again (only while the page is on screen)
function drawTogether() {
  if (screen !== 'together' || !togetherBox || !room) return;
  const view = room.view();
  const h = {
    el, t,
    side: (i) => sideName(i),
    map: (m) => mapCanvas(m),
    do: (key, method, arg) => {
      room.focus = key;
      if (Array.isArray(arg)) room[method](...arg);
      else room[method](arg);
      drawTogether();
    },
    back: () => {
      room.focus = 'back';
      if (room.back() === 'menu') showMenu();
      else drawTogether();
    },
    typed: (text) => room.typeCode(text),
    copy: (link) => copyLink(link),
    reload: () => location.reload(),
  };
  togetherBox.textContent = '';
  const box = drawRoom(view, h);
  togetherBox.appendChild(box);
  const focus = view.focus && box.querySelector('[data-key="' + view.focus + '"]');
  room.focus = null;
  if (focus && !focus.disabled) focus.focus();
  else box.focus();
  if (h.afterDraw) h.afterDraw();
}

// leaving the page (any way out) leaves the room; a room that was left says nothing more
function leaveTogether() {
  if (room) room.leaveIfIn();
  togetherBox = null;
}

// How to play from the title: the pages in their own screen; Close (or Esc after the first page) goes back to the title
function showHowTo() {
  clear();
  screen = 'howto';
  const page = el('div', 'menu');
  const box = el('div', 'menu-box howto-page');
  box.appendChild(createHowTo({
    doc: document, win: window, lang, roster: core.roster, picture: pictureOf, onClose: () => showMenu(),
  }).el);
  page.appendChild(box);
  app.appendChild(page);
  if (TEST) ready();
}

// How to play from a war: the war stands still while the pages are open, and goes on as it was when they close
function showHowToInWar() {
  if (!battle) return;
  const b = battle;
  const running = b.running && !b.over;
  b.running = false;
  cancelAnimationFrame(b.raf);
  const cover = el('div', 'howto-over');
  howtoUp = true;
  cover.appendChild(createHowTo({
    doc: document, win: window, lang, roster: core.roster, picture: pictureOf,
    onClose: () => {
      cover.remove();
      howtoUp = false;
      if (running && battle === b && !b.over) {
        b.running = true;
        b.last = performance.now();
        b.raf = requestAnimationFrame(frame);
      }
    },
  }).el);
  b.root.appendChild(cover);
}

// the setup of a trial battle (you against a computer) or of a watch (two computers); the seed is read from its box
function showSetup(mode) {
  clear();
  screen = mode;
  const st = { a: 0, b: 1, map: 0, seed: 1, level: readLevel() };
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
      opts.appendChild(button(text, () => {
        readSeed();
        // a side is in one row only: the other row takes the side this row had
        if (key === 'a' || key === 'b') { const other = key === 'a' ? 'b' : 'a'; if (st[other] === val) st[other] = st[key]; }
        st[key] = val;
        if (key === 'level') writeLevel(val);
        rebuild();
      }, 'mn-btn' + (st[key] === val ? ' on' : '')));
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
    if (mode === 'trial') box.appendChild(row(t('menu.level'), LEVELS.map((v) => [v, t('level.' + v)]), 'level'));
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
      startBattle({ a: st.a, b: st.b, map: st.map, seed: st.seed, watch: mode === 'watch', level: st.level });
    }, 'mn-btn on'));
    go.appendChild(button(t('menu.back'), () => showMenu()));
    box.appendChild(go);
  };
  rebuild();
  page.appendChild(box);
  app.appendChild(page);
  if (TEST) ready();
}

// ---- the campaign: the sides, the six missions of each side, the briefings, the wars and their ends (as pc/game.c) ----
function showCampaign() {
  clear();
  screen = 'campaign';
  const page = el('div', 'menu cmp-menu');
  const pic = el('canvas', 'menu-pic');
  const box = el('div', 'menu-box cmp-page');
  page.appendChild(pic);
  box.appendChild(el('div', 'menu-name', t('menu.campaign')));
  SIDES.forEach((k, i) => {
    box.appendChild(button(sideName(i) + '   ' + progress.count(i) + ' / ' + MISSIONS, () => showMissions(i), 'mn-btn cmp-side'));
    box.appendChild(el('div', 'cmp-note', t('side.' + SIDE_KEYS[i] + '_note')));   // one line of what the side is, as pc/game.c
  });
  box.appendChild(button(t('menu.back'), () => showMenu(), 'mn-btn cmp-back'));
  const open = button(t(progress.openAll ? 'campaign.open_all_done' : 'campaign.open_all'), () => {
    progress.setOpenAll(true);
    showCampaign();
  }, 'mn-btn cmp-small');
  open.disabled = progress.openAll;
  box.appendChild(open);
  if (!progress.kept) box.appendChild(el('div', 'cmp-small', t('campaign.not_kept')));
  page.appendChild(box);
  app.appendChild(page);
  paintTitle(pic);   // the title picture beside the sides, as on the menu
  if (TEST) ready();
}

// the six missions of one side: done ones ticked, the next one open, the others locked
function showMissions(side) {
  clear();
  screen = 'missions';
  const page = el('div', 'menu cmp-menu');
  const pic = el('canvas', 'menu-pic');
  const box = el('div', 'menu-box cmp-list cmp-page');
  page.appendChild(pic);
  box.appendChild(el('div', 'menu-name', sideName(side)));
  for (let k = 0; k < MISSIONS; k++) {
    const made = core.missionMade(missionIndex(side, k));
    const won = progress.won(side, k);
    const open = progress.reached(side, k, made);
    const name = NAMES[side][k];
    const tail = !made ? t('campaign.not_yet') : won ? t('campaign.done') : open ? t('campaign.open') : t('campaign.locked');
    const row = el('button', 'mn-btn cmp-row' + (open ? '' : ' mn-off'));
    row.type = 'button';
    row.disabled = !open;
    row.appendChild(el('span', '', (won ? '\u2713 ' : '') + (k + 1) + '. ' + (lang === 'da' ? name.da : name.en)));
    row.appendChild(el('small', '', tail));
    row.addEventListener('click', () => playBriefing(side, k));
    box.appendChild(row);
  }
  box.appendChild(button(t('menu.back'), () => showCampaign(), 'mn-btn cmp-back'));
  page.appendChild(box);
  app.appendChild(page);
  paintTitle(pic);
  if (TEST) ready();
}

// a mission from its briefing on (pc/game.c play_from): the introduction once, the briefing, then the war
function playBriefing(side, k) {
  const brief = () => playStory([sceneOf(side, k)], (done) => {
    if (done) startMission(side, k, newSeed());
    else showMissions(side);
  });
  if (progress.introSeen) return brief();
  progress.setIntroSeen();
  return playStory(['intro'], (done) => (done ? brief() : showMissions(side)));
}

function startMission(side, k, seed) {
  startBattle({ mission: { side, k }, seed });
}

// after a won mission: its win scene, then the next briefing; after the sixth the side's ending, and the hidden one when all three won
function afterWin(m) {
  const next = progress.next(m.side, m.k);
  const names = ['win-' + SIDES[m.side]];
  if (!next) names.push('end-' + SIDES[m.side]);
  playStory(names, (done) => {
    if (!done) return showMissions(m.side);
    if (next) return playBriefing(next.side, next.k);
    if (progress.hiddenEnding()) return playStory(['end-hidden'], () => showMissions(m.side));
    return showMissions(m.side);
  });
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

// plays the scenes in order; then(true) when all were played, then(false) when Esc or the Menu button left (default: the menu)
async function playStory(names, then = () => showMenu()) {
  clear();
  screen = 'story';
  storyThen = then;
  const page = el('div', 'story');
  const canvas = el('canvas', 'stage');
  const bar = el('div', 'story-bar');
  bar.appendChild(el('span', 'story-hint', t('menu.story_hint')));
  const back = button(t('story.skip'), () => leaveStory(), 'mn-btn story-back');
  bar.appendChild(back);
  page.appendChild(canvas);
  page.appendChild(bar);
  app.appendChild(page);
  const s = await soundPromise;
  story = createStory({ canvas, lang, sound: s });
  const mine = story;
  const todo = names.filter((n) => getScene(n));
  if (TEST) setTimeout(ready, 1500);
  let done = true;
  for (const n of todo) {
    if (story !== mine) return;
    const r = await story.play(n);
    if (r && r.left) { done = false; break; }
  }
  if (story !== mine) return;
  const cb = storyThen;
  storyThen = null;
  if (cb) cb(done);
}

function leaveStory() {
  const cb = storyThen;
  storyThen = null;
  if (story) { story.destroy(); story = null; }
  if (cb) cb(false);
  else showMenu();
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
  const c = battle.canvas;
  return tileCentrePage(x, y, battle.view.camera, battle.view.tileDots(), c.getBoundingClientRect(), c.width, c.height);
}

function centre(x, y) {
  const t = battle.view.tileDots();   // the tile's size on the canvas, in its dots
  keepCamera(x + 0.5 - battle.canvas.width / t / 2, y + 0.5 - battle.canvas.height / t / 2);
}
// the camera at x, y (the upper left corner, in tiles), but never with more of the outside in the view than it must
function keepCamera(x, y) {
  const at = cameraIn(x, y, battle.canvas.width, battle.canvas.height, battle.view.tileDots(), core.W);
  battle.view.camera.x = at.x;
  battle.view.camera.y = at.y;
}

// the page's view of the battle: slot `me` is ours (the player: 0, or 1 in a war the test starts as slot 1), the other slot the computer's
// (both when watching). Missions are always me 0.
// With mission {side, k} it is a campaign war: the core's mission, its words, its task, its clock and what may be built.
// restore: {rec, war} of a saved game (web/save.js): the war, the words, the speed and the counts come back with it
function startBattle({ a, b, map, seed, watch = false, ticks = null, mission = null, level = 0, restore = null, me = 0 }) {
  if (!core) return;
  if (restore) {
    const r = restore.rec;
    ({ a, b, map, seed, watch } = { a: r.a, b: r.b, map: r.map, seed: r.seed, watch: !!r.watch });
    mission = r.kind === 'mission' ? r.mission : null;
    level = r.level;
    me = r.me | 0;                 // a save of 0.2 has none: slot 0
    if (r.lang === 'da' || r.lang === 'en') setLang(r.lang);     // the words the save was made in
  }
  clear();
  screen = 'battle';
  if (mission) me = 0;             // a campaign mission is always the player's slot 0
  me = me ? 1 : 0;
  const page = el('div', 'game');
  const canvas = el('canvas', 'map');
  const root = el('div', 'mn-root');
  const top = el('div', 'game-bar');
  const clockEl = el('span', 'game-clock', '0:00');
  const speedBtns = SPEEDS.map((s) => button('x' + s, () => setSpeed(s), 'mn-btn game-speed'));
  if (mission) {
    top.appendChild(button(t('menu.menu'), () => { leaveBattle(); showMissions(mission.side); }, 'mn-btn game-menu'));
  } else {
    top.appendChild(button(t('menu.menu'), () => { leaveBattle(); showMenu(); }, 'mn-btn game-menu'));
  }
  speedBtns.forEach((x) => top.appendChild(x));
  if (mission) top.appendChild(button(t('campaign.task'), () => showTask(), 'mn-btn game-task'));
  if (!watch && !WATCH) {
    top.appendChild(button(t('game.save'), () => saveNow(top), 'mn-btn game-save'));
    top.appendChild(button(t('game.save_file'), () => downloadNow(), 'mn-btn game-file'));
  }
  top.appendChild(clockEl);
  page.appendChild(root);
  root.appendChild(canvas);
  root.appendChild(top);
  let strip = null, taskEl = null;
  if (mission) {
    strip = createStrip(root);
    root.appendChild(el('div', 'cmp-goal', core.goal(missionIndex(mission.side, mission.k), lang === 'da')));
    taskEl = el('div', 'cmp-task off');
    root.appendChild(taskEl);
  }
  app.appendChild(page);

  if (restore) {
    const code = core.load(restore.war, mission ? missionIndex(mission.side, mission.k) : null);
    if (code !== 0) {
      // the file was checked before; this is the core's word too (the war on the screen is gone then)
      showMenu(t(code === 5 ? 'save.short' : code === 1 ? 'save.not' : code === 2 ? 'save.version' : code === 3 ? 'save.sizes' : code === 4 ? 'save.other' : 'save.damaged'));
      return;
    }
  } else if (mission) {
    if (!core.mission(missionIndex(mission.side, mission.k), seed)) {
      clear();
      screen = 'missions';
      const box = el('div', 'menu-box');
      box.appendChild(el('div', 'menu-name', t('campaign.failed')));
      box.appendChild(button(t('menu.back'), () => showMissions(mission.side)));
      app.appendChild(el('div', 'menu', null)).appendChild(box);
      return;
    }
  } else {
    const refused = core.trial({ a, b, map, front: (seed * 7) % core.SUN_LOOP, seed: seed * 7919 + 1, watch: watch || WATCH, me });
    if (refused) { showMenu(); return; }     // the same side in both rows: no war starts, the menu is shown
    core.level(1 - me, level);     // the computer (the other slot) at its level; the start sets normal
  }
  // the war goes through net/ (docs/MULTIPLAYER.md): alone, one seat with lead 0; it starts from the state the core has now
  core.netAlone(me, core.front());
  const view = createView(canvas, core, { me, images });
  const ui = createUI({
    root, canvas, core, view, sound, lang, me, picture: pictureOf,
    doc: document, win: window,
    keepClear: [clockEl],     // the clock sits under the top bar on a phone: the group buttons keep off it
    covered: () => howtoUp,     // the How to play pages over the war: its keys wait
    // the campaign's rules: what the mission allows (absent: all)
    ...(mission ? { mayBuild: (kind) => core.mayBuild(kind), mayMake: (kind) => core.mayMake(kind) } : {}),
    tips: !mission && !(watch || WATCH) && adviceOn,
  });
  // the way out or the goal of a campaign mission: a blinking frame on the map and the small map
  // How to play in the war: beside Attack and Pause in the panel (the top line of the war stays one row on a phone)
  const tools = root.querySelector('.mn-tools');
  if (tools) tools.appendChild(button(t('menu.howto'), () => showHowToInWar(), 'mn-btn game-howto'));
  ui.goals = mission ? core.winPlaces(missionIndex(mission.side, mission.k)) : [];
  ui.loses = mission ? core.losePlaces(missionIndex(mission.side, mission.k)) : [];   // the way lost: a red frame
  battle = {
    canvas, root, view, ui, top, clockEl, speedBtns,
    speed: 1, acc: 0, raf: 0, last: performance.now(), running: true,
    battleUntil: -1, music: '', over: null, me, side: core.g_side[me], watch: watch || WATCH, made: 0,
    a, b, map, seed, mission, level, strip,
    holds: mission ? core.holds(missionIndex(mission.side, mission.k)) > 0 : false,
    words: mission ? createWordQueue({ show: (text) => strip.set(text) }) : null,
    taskEl, taskLeft: 0,
  };
  if (mission && !restore) showTask();
  nox.ui = ui;
  nox.view = view;
  nox.battle = battle;
  nox.pageAt = pageAt;
  nox.centre = centre;
  nox.speed = (s) => setSpeed(s);
  nox.end = (won) => { if (battle && !battle.over) endBattle(won ? battle.side : (battle.side + 1) % 3); };   // a side number
  // the test's fast forward: n ticks at once and one picture (a human waits for the same ticks at x4)
  nox.advance = (n) => { if (battle && !battle.over) { doTicks(n); drawFrame(0); } return core.ticks(); };
  setSpeed(1);
  if (restore) {
    const r = restore.rec;
    battle.made = r.made | 0;
    battle.battleUntil = Number(r.battleUntil) || -1;
    if (battle.words) battle.words.restore(r.words);
    if (taskEl && r.taskLeft > 0) {
      showTask();
      battle.taskLeft = r.taskLeft | 0;
    }
    setSpeed(SPEEDS.includes(r.speed) ? r.speed : 1);
  }
  sizeView();
  // the camera starts on our first building
  for (let b = me * core.BPS; b < me * core.BPS + core.BPS; b++) {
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

// the words of the current mission in the language: word number n (0 task, 1 won, 2 lost, then the timetable's)
function missionWords(n) {
  return core.words(missionIndex(battle.mission.side, battle.mission.k), wordSlot(n, lang));
}

// the task lines, three at most, on the map for 15 s (or again with the Task button)
function showTask() {
  if (!battle || !battle.taskEl) return;
  const lines = linesOf(missionWords(WORDS.TASK));
  battle.taskEl.textContent = '';
  for (const line of lines) battle.taskEl.appendChild(el('p', '', line));
  battle.taskEl.classList.remove('off');
  battle.taskLeft = 150;
}

function setSpeed(s) {
  if (!battle) return;
  battle.speed = s;
  battle.ui.order({ code: 9, what: s });        // the speed is an order too: net/ carries it out at its step
  battle.speedBtns.forEach((x, i) => x.classList.toggle('on', SPEEDS[i] === s));
}

// the canvas has the box's device pixels (web/screen.mjs), and the art's dots are whole device pixels
function sizeView() {
  const c = battle.canvas;
  const dpr = window.devicePixelRatio || 1;
  const size = backingSize(c.clientWidth || c.width, c.clientHeight || c.height, dpr);
  const scale = pictureScale(dpr);
  if (c.width !== size.w || c.height !== size.h || battle.view.scale !== scale) {
    battle.view.resize(size.w, size.h, scale);
    if (core.W) keepCamera(battle.view.camera.x, battle.view.camera.y);      // a turned phone or a larger window does not leave the map
  }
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
    if (slot === battle.me) battle.battleUntil = core_.ticks() + CALM_AFTER;
  }
  const side = SIDE_KEYS[core_.g_side[battle.me]] || 'quorum';
  const want = core_.ticks() <= battle.battleUntil ? side + '-battle' : side + '-calm';
  if (want !== battle.music && sound) {
    battle.music = want;
    sound.music(want, { fade: 1.5 });
  }
}

// one core tick, with the view and the hand told; the end of the war is noticed here
function doTicks(n) {
  for (let i = 0; i < n && !battle.over; i++) {
    // one step of the war: its orders are carried out, then its tick, unless the war is paused (then no tick, and no events)
    if (core.netStep(Math.round(performance.now())) !== 1) break;
    afterStep();
  }
}

// what the page does after a step of the war has run: the view, the hand, the music, the end. A war together calls this after every
// step that runs (web/together.mjs onStep), a solo war from doTicks.
function afterStep() {
  if (!battle || battle.over) return;
  {
    const paused = core.netPaused();
    const evs = paused ? [] : core.events();
    battle.view.events(evs);
    for (const ev of evs) if (ev.what === EV.BORN && core.slotOfUnit(ev.a) === battle.me) battle.made++;   // our units that came out
    if (battle.words && !paused) {
      // the timetable's words, one at a time on the map
      for (const ev of evs) if (ev.what === EV.SAY) battle.words.push(missionWords(ev.a));
      battle.words.tick(1);
      if (battle.taskLeft > 0 && --battle.taskLeft === 0) battle.taskEl.classList.add('off');
    }
    battle.ui.tick();                   // the answers to the orders of this step come now, paused or not
    scoreMusic(evs);
    const w = core.winner();
    if (w !== null) {
      if (battle.together) endTogether(w === DRAW ? 'draw' : w);
      else endBattle(w);
    }
  }
}

// our main building (the core, the landing or the minehead, as the side has it) stands in the player's slot
function mainStands(side) {
  const id = ['core', 'landing', 'minehead'][side];
  for (let b = battle.me * core.BPS; b < battle.me * core.BPS + core.BPS; b++) if (core.b_kind[b] !== NONE && core.roster.buildings[core.b_kind[b]].id === id) return true;
  return false;
}

function endBattle(winner) {
  const side = battle.side;          // our side number (the winner is a side number too)
  const won = winner === side;
  battle.over = won ? 'victory' : 'defeat';
  battle.running = false;
  // the autosave of this tab's war goes too: a war that is over is not kept in the one slot for another tab
  dropOwnAutosave(store, KEY_AUTO, TAB);
  // the words, the goal line and the task leave the map: the end box is open
  if (battle.strip) battle.strip.el.classList.add('off');
  if (battle.words) battle.words.clear();
  if (battle.taskEl) battle.taskEl.classList.add('off');
  const goal = battle.root.querySelector('.cmp-goal');
  if (goal) goal.classList.add('off');
  battle.ui.finish();
  // the war is over: there is nothing to save (the page would say it cannot be saved)
  for (const b of battle.root.querySelectorAll('.game-save, .game-file')) b.disabled = true;
  if (sound) sound.music(won ? SIDE_KEYS[side] + '-victory' : 'defeat', { fade: 0.5 });
  const made = battle.made;      // units of ours that came out (g_made is the power, not units)
  let alive = 0;
  for (let u = battle.me * core.UPS; u < battle.me * core.UPS + core.UPS; u++) if (core.u_kind[u] !== NONE) alive++;
  const box = el('div', 'end');
  // a draw is a draw in a free war; in a mission it is a defeat (nobody holds the ground, and the mission is not held)
  const draw = winner === DRAW && !battle.mission;
  box.appendChild(el('div', 'end-title', t(won ? 'game.victory' : draw ? 'game.draw' : 'game.defeat')));
  if (draw) box.appendChild(el('div', 'end-line', t('game.draw_line')));
  // a lost mission says why; a won one that has a next mission names it (the words come after the title)
  const limit = battle.mission ? core.limit() : 0;
  // a lost mission says the one reason that happened, then how far it was from its goal (helium banked, things left, time missing);
  // a loss that is neither the clock nor the main building is said by the mission's own words, shown above
  if (battle.mission && !won) {
    const timeUp = limit && core.ticks() >= limit * 10;
    if (timeUp || !mainStands(side)) box.appendChild(el('div', 'end-line', t(timeUp ? 'game.why_time' : ['game.why_core', 'game.why_landing', 'game.why_minehead'][side])));
    const p = core.progress(missionIndex(battle.mission.side, battle.mission.k));
    if (p) {
      const line = p.kind === 1 ? t('game.goal_he', { a: p.a, b: p.b }) : p.kind === 2 ? t('game.goal_gone', { n: p.a })
        : t('game.goal_time', { t: clock(p.a * 10) });
      box.appendChild(el('div', 'end-line', line));
    }
  }
  if (battle.mission && won && battle.mission.k < 5) box.appendChild(el('div', 'end-line', t('campaign.next_line', { n: battle.mission.k + 2 })));
  box.appendChild(el('div', 'end-line', t('game.time', { t: clock(core.ticks()) })));
  box.appendChild(el('div', 'end-line', t('game.made', { n: made })));
  box.appendChild(el('div', 'end-line', t('game.lost', { n: Math.max(0, made - alive) })));
  box.appendChild(el('div', 'end-line', t('game.alive', { n: alive })));
  const row = el('div', 'end-go');
  if (battle.mission) {
    const m = battle.mission;
    if (won) progress.markWon(m.side, m.k);
    const words = el('div', 'cmp-end-words');
    for (const line of linesOf(missionWords(won ? WORDS.WON : WORDS.LOST))) words.appendChild(el('p', '', line));
    box.insertBefore(words, box.children[1]);
    if (won) row.appendChild(button(t('campaign.next'), () => afterWin(m)));
    row.appendChild(button(t('campaign.again'), () => startMission(m.side, m.k, newSeed(battle ? battle.seed : 0))));
    row.appendChild(button(t('campaign.list'), () => {
      if (won) showMissions(m.side);
      else playStory(['defeat'], () => showMissions(m.side));
    }));
  } else {
    row.appendChild(button(t('game.again'), () => startBattle({ a: battle ? battle.a : 0, b: battle ? battle.b : 1, map: battle ? battle.map : 0, seed: battle ? battle.seed : 1, watch: battle ? battle.watch : false, level: battle ? battle.level : 0, me: battle ? battle.me : 0 })));
    row.appendChild(button(t('menu.menu'), () => { leaveBattle(); showMenu(); }));
  }
  box.appendChild(row);
  battle.root.appendChild(box);
  battle.endBox = box;
}

// one frame: the ticks it owes (web/pace.mjs: none while paused or over, at most a quarter second after a hidden tab)
function frame(now) {
  if (!battle || !battle.running) return;
  if (battle.together) {
    // a war together: the steps are due by the clock (web/together.mjs pump); the page draws and says what waits
    if (together) together.pump();
    drawFrame(0);
    refreshTwo();
    battle.raf = requestAnimationFrame(frame);
    return;
  }
  // a pause does not stop the steps (the orders of a pause are carried out at once); the war's tick is left out by net/
  const step = paceFrame({ acc: battle.acc, last: battle.last, now, speed: battle.speed, paused: battle.over });
  battle.acc = step.acc;
  battle.last = step.last;
  doTicks(step.ticks);
  drawFrame(step.alpha);
  battle.raf = requestAnimationFrame(frame);
}

function drawFrame(alpha) {
  sizeView();
  battle.view.draw(alpha, battle.ui);
  battle.ui.frame();
  // a mission with a clock shows the time left ("hold out" in a mission that must be held); the last minute is red
  const limit = battle.mission && core.g_mission[0] ? core.limit() : 0;
  const left = limit ? Math.max(0, limit * 10 - core.ticks()) : 0;
  if (limit) {
    // the word ("Time left") is a span of its own: a phone hides it, the time stays whole
    const time = clock(left);
    setClock(t(battle.holds ? 'campaign.hold' : 'campaign.left', { t: time }).replace(time, '').trim(), time);
  } else {
    setClock('', clock(core.ticks()));
  }
  battle.clockEl.classList.toggle('warn', limit > 0 && left <= 600 && !battle.over);   // ten ticks a second: the last minute
}

// the clock of the bar: a word and the time (the DOM is changed only when the text changes)
function setClock(word, time) {
  const e = battle.clockEl;
  const key = word + '|' + time;
  if (e.dataset.key === key) return;
  e.dataset.key = key;
  e.textContent = '';
  if (word) e.appendChild(el('span', 'clock-word', word + ' '));
  e.appendChild(el('span', 'clock-time', time));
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

// ---- the war together (docs/MULTIPLAYER.md): the screen of a war with two people. web/war-two.mjs says what the lines say; the steps
// come from web/together.mjs (pump, by the clock); the orders of this seat go through the hand (ui.deliver answers them).
// There is no save, no load, no autosave, no Again or Next in it: nothing of a war together is kept on the page.
let twoLineTimer = null;

// every piece of news for the page (web/together.mjs onNews): the room's menu until the war starts, then the war's screen
function togetherNews(n) {
  if (battle && battle.together) { twoNews(n); return; }
  room.onNews(n);
  room.afterNews();
  if (n.kind === 'news' && n.news === NET.NEWS.STARTED) setTimeout(startTogetherWar, 0);   // the war screen is made after the engine's start
  drawTogether();
}

// a war together's news: the engine's news go to TwoWar, the answers of this seat to the hand, the other's looks and chosen units to the
// marks; the words that come now are shown as lines
function twoNews(n) {
  const w = battle.two;
  if (n.kind === 'news') {
    if (n.news === NET.NEWS.CAUGHT_UP) w.news({ kind: 'caught_up' });
    else w.news(n);
  } else if (n.kind === 'lost') {
    w.news({ kind: 'lost' });
  } else if (n.kind === 'done') {
    if (n.seat === battle.seat) battle.ui.deliver({ type: 1, answer: n.answer, x: n.x, y: n.y, what: n.what, kind: n.unitKind, made: n.made });
    else if (n.code === 13 && n.answer !== 0xFF) addMark(n.x, n.y, true);    // the partner's look: a mark and a sound
  } else if (n.kind === 'gave_up' || n.kind === 'failed') {
    stopTwo(null, 'room.unreachable');
    return;
  } else if (n.kind === 'nostart') {
    stopTwo(null, 'room.nostart');
    return;
  } else if (n.kind === 'news' && n.news === NET.NEWS.REFUSED && n.value !== 15 && n.value !== 17) {
    stopTwo(null, 'room.unreachable');     // a refusal that ends the line (15 and 17 are soft: the line stays open)
    return;
  }
  if (n.kind === 'news' && n.news === NET.NEWS.PAUSE) battle.ui.setPaused(n.value === 1);   // the hand shows the war's pause
  if (w.notSame) { stopTwo('report', 'room.not_same'); return; }
  if (w.roomOver !== null) { stopTwo(null, TEXT['room.over.' + w.roomOver] ? 'room.over.' + w.roomOver : 'room.over.other'); return; }
  showLines(w.take());
}

// the lines of the war: each one a few seconds, the newest at the top
function showLines(keys) {
  if (!battle || !battle.linesEl) return;
  for (const k of keys) {
    if (k === 'not_same' || k === 'room_over') continue;      // shown by the box
    if (k === 'my_lost') continue;                             // the wait line says it for as long as it is so
    const line = el('div', 'two-line', t('two.' + k));
    battle.linesEl.appendChild(line);
    setTimeout(() => line.remove(), 5000);
  }
}

// the screen of a war together, made when the engine has begun it (the core has the map, the sides and the first row of the night)
function startTogetherWar() {
  if (!core || !together || (battle && battle.together)) return;
  const war = core.netWar();
  if (!war) return;
  const seat = core.netMe();
  const me = core.netMySlot() ? 1 : 0;
  screen = 'war-two';
  clear();                              // the room's page is left as a screen, not as the room: the seat stays in it
  const page = el('div', 'game');
  const canvas = el('canvas', 'map');
  const root = el('div', 'mn-root');
  const top = el('div', 'game-bar');
  const clockEl = el('span', 'game-clock', '0:00');
  const speedBtns = [1, 2].map((s) => button('x' + s, () => twoSpeed(s), 'mn-btn game-speed'));
  top.appendChild(button(t('two.menu'), () => toggleWarMenu(), 'mn-btn game-menu'));
  speedBtns.forEach((x) => top.appendChild(x));
  top.appendChild(button(t('two.look'), () => { if (battle) battle.lookArmed = true; }, 'mn-btn game-look'));
  top.appendChild(clockEl);
  const waitEl = el('div', 'two-wait off');
  const linesEl = el('div', 'two-lines');
  const marksEl = el('div', 'two-marks');
  const menuEl = el('div', 'two-menu off');
  root.appendChild(canvas);
  root.appendChild(top);
  root.appendChild(marksEl);
  const said = el('div', 'two-said');       // the wait line and under it the lines that go away by themselves: never over each other
  said.appendChild(waitEl);
  said.appendChild(linesEl);
  root.appendChild(said);
  root.appendChild(menuEl);
  page.appendChild(root);
  app.appendChild(page);
  const view = createView(canvas, core, { me, images });
  const ui = createUI({
    root, canvas, core, view, sound, lang, me, picture: pictureOf,
    doc: document, win: window,
    keepClear: [clockEl],
    covered: () => howtoUp,
    together: true,                     // the answers come from the page (ui.deliver)
    tips: false,
  });
  ui.goals = [];
  ui.loses = [];
  battle = {
    canvas, root, view, ui, top, clockEl, speedBtns,
    speed: 1, acc: 0, raf: 0, last: performance.now(), running: true,
    battleUntil: -1, music: '', over: null, me, side: core.g_side[me], watch: false, made: 0,
    a: 0, b: 0, map: war.map, seed: 0, mission: null, level: war.level, strip: null,
    holds: false, words: null, taskEl: null, taskLeft: 0,
    together: true, seat, two: new TwoWar(seat), waitEl, linesEl, marksEl, menuEl,
    marks: [], waitKey: '', closing: false, computerSent: false, endBox: null, lookArmed: false,
    chosenKey: '', chosenAt: -1000,
  };
  nox.ui = ui;
  nox.view = view;
  nox.battle = battle;
  nox.pageAt = pageAt;
  nox.centre = centre;
  nox.together = together;               // the line and the step clock (the test reads the line's wire)
  // the look (Alt + click, or the Look button then a click): the place goes to the partner as an order
  root.addEventListener('pointerdown', (e) => {
    if (!battle || !battle.together || battle.over) return;
    if (!e.altKey && !battle.lookArmed) return;
    battle.lookArmed = false;
    const p = pointerDot(e.clientX, e.clientY, canvas.getBoundingClientRect(), canvas.width, canvas.height);
    const tt = tileAtDot(p.x, p.y, battle.view.camera, battle.view.tileDots());
    e.stopPropagation();
    e.preventDefault();
    if (tt.x < 1 || tt.y < 1 || tt.x > 30 || tt.y > 30) return;           // the wall ring is not looked at
    if (together.look(tt.x, tt.y)) addMark(tt.x, tt.y);
  }, true);
  // the camera starts on our first building, as a war alone does (the canvas has its size first: the camera is kept in the map by it)
  sizeView();
  for (let b = me * core.BPS; b < me * core.BPS + core.BPS; b++) {
    if (core.b_kind[b] !== NONE) { centre(core.b_x[b] + 1, core.b_y[b] + 1); break; }
  }
  together.onStep = () => { if (battle && battle.together) afterStep(); };
  battle.last = performance.now();
  battle.raf = requestAnimationFrame(frame);
  if (TEST) ready();
}

// a mark on the map for a few seconds (a look of either seat), drawn in refreshTwo; the partner's look also says a soft sound
function addMark(x, y, partner = false) {
  if (!battle) return;
  battle.marks.push({ x, y, t: performance.now() });
  if (battle.marks.length > 12) battle.marks.shift();
  if (partner) playLook(sound);
}

// the speed of the war together: seat 0 sets it (the engine's rule); the other gets the words
function twoSpeed(s) {
  if (!battle || battle.over) return;
  if (battle.seat !== 0) { showLines(['speed_host']); return; }
  together.speed(s);
}

// the war's menu: pause, give up, the draw, leave. Esc opens and shuts it too (it does not pause the war by itself).
function toggleWarMenu() {
  if (!battle || !battle.together || battle.over) return;
  if (!battle.menuEl.classList.contains('off')) { battle.menuEl.classList.add('off'); return; }
  drawWarMenu();
  battle.menuEl.classList.remove('off');
}
// what the war menu shows depends on these: when one of them changes while the menu is open, it is drawn again
function warMenuKey(w) {
  return [w.paused ? 1 : 0, w.drawOffer[w.me] ? 1 : 0, w.drawOffer[w.other] ? 1 : 0].join('');
}
function drawWarMenu(confirm = null) {
  const m = battle.menuEl;
  const w = battle.two;
  m.textContent = '';
  battle.menuMain = !confirm;
  if (confirm) {
    m.appendChild(el('div', 'two-ask', t(confirm.ask)));
    m.appendChild(button(t('two.yes'), () => { confirm.yes(); m.classList.add('off'); }, 'mn-btn on'));
    m.appendChild(button(t('two.no'), () => drawWarMenu(), 'mn-btn'));
    return;
  }
  battle.menuKey = warMenuKey(w);
  m.appendChild(el('div', 'menu-name', t('two.menu')));
  m.appendChild(button(t(w.paused ? 'two.resume' : 'two.pause'), () => { together.pause(!w.paused); m.classList.add('off'); }, 'mn-btn'));
  let draw = { key: 'two.offer_draw', yes: true };
  if (w.drawOffer[w.me]) draw = { key: 'two.take_back', yes: false };
  else if (w.drawOffer[w.other]) draw = { key: 'two.accept', yes: true };
  m.appendChild(button(t(draw.key), () => { together.draw(draw.yes); m.classList.add('off'); }, 'mn-btn'));
  m.appendChild(button(t('two.give_up'), () => drawWarMenu({ ask: 'two.give_up_ask', yes: () => together.giveUp() }), 'mn-btn'));
  m.appendChild(button(t('two.leave'), () => drawWarMenu({ ask: 'two.leave_ask', yes: () => leaveTwo() }), 'mn-btn'));
  m.appendChild(button(t('menu.back'), () => m.classList.add('off'), 'mn-btn'));
}

// the page's refresh once a frame: the wait line, the speed, the marks, the chosen units of the partner, my chosen units, the computer
function refreshTwo() {
  if (!battle || !battle.together) return;
  const w = battle.two;
  // the speed buttons show the war's speed (the engine's news)
  battle.speedBtns.forEach((x, i) => x.classList.toggle('on', (i + 1) === w.speed));
  // the war menu open on the draw or the pause as they are now (a draw offered while it is open shows its Accept)
  if (battle.menuMain && !battle.menuEl.classList.contains('off') && battle.menuKey !== warMenuKey(w)) drawWarMenu();
  // the wait line: one of the lines of the war, and the three buttons after ten seconds
  const wl = waitLine(w, together.waited(), together.catching, together.behind());
  let text = null;
  if (wl.line) {
    if (wl.line.key === 'two.wait') text = t('two.wait') + ' · ' + t('two.wait_secs', { s: wl.line.secs });
    else text = t(wl.line.key, { n: wl.line.n });
  }
  const asking = wl.ask && !battle.waitOn;
  const key = (text || '') + '|' + (asking ? 'ask' : '');
  if (key !== battle.waitKey) {
    battle.waitKey = key;
    battle.waitEl.textContent = '';
    battle.waitEl.classList.toggle('off', !text);
    if (text) battle.waitEl.appendChild(el('div', 'two-wait-text', text));
    if (asking) {
      battle.menuEl.classList.add('off');         // the question is not hidden under the menu
      battle.waitEl.appendChild(button(t('two.go_on'), () => { battle.waitOn = true; battle.waitKey = ''; }, 'mn-btn'));
      battle.waitEl.appendChild(button(t('two.computer'), () => askComputer(), 'mn-btn'));
      battle.waitEl.appendChild(button(t('two.leave'), () => leaveTwo(), 'mn-btn'));
    }
  }
  if (!wl.ask) battle.waitOn = false;          // the next wait that is long enough asks again
  // the computer is ordered for the other's slot once the relay has closed its seat (NET_NEWS_CLOSED)
  if (battle.closing && w.closed[w.other] && !battle.computerSent) {
    battle.computerSent = true;
    if (war2() === NET.WAR_SHARED) showLines(['goes_on_alone']);      // both seats on one side: the side goes on alone
    else together.computerFor(1 - battle.me, core.netWar().level);
  }
  // the partner's chosen units: a thin ring each (only a partner on the same side, the shared war), and my own sent twice a second at most
  if (war2() === NET.WAR_SHARED) {
    sendChosen();
  }
  drawMarks();
}

function war2() {
  const w = core.netWar();
  return w ? w.war : -1;
}

// the computer for the other's place: the wait's button; the seat is closed by the relay first (it refuses while the seat is not silent long enough)
function askComputer() {
  if (!battle || battle.closing) return;
  if (together.closeSeat(battle.two.other)) battle.closing = true;
  else showLines(['other_closed']);      // not silent long enough yet: the page asks again on the next press
}

// my chosen units (the hand's selection of my slot) go to the partner, at most twice a second and only when they changed
function sendChosen() {
  const m = [0, 0, 0, 0, 0];
  for (const u of battle.ui.selected) {
    if (u < battle.me * core.UPS || u >= battle.me * core.UPS + core.UPS) continue;
    const k = u - battle.me * core.UPS;
    m[k >> 3] |= 1 << (k & 7);
  }
  const key = m.join(',');
  const now = performance.now();
  if (key === battle.chosenKey || now - battle.chosenAt < 500) return;
  battle.chosenKey = key;
  battle.chosenAt = now;
  together.chosen(m);
}

// the marks and the rings on the map (page positions of the tiles, inside the root)
function drawMarks() {
  const root = battle.root;
  const box = battle.canvas.getBoundingClientRect();
  const rb = root.getBoundingClientRect();
  const put = (node, tx, ty) => {
    const p = tileCentrePage(tx, ty, battle.view.camera, battle.view.tileDots(), box, battle.canvas.width, battle.canvas.height);
    node.style.left = (p.x - rb.left) + 'px';
    node.style.top = (p.y - rb.top) + 'px';
  };
  battle.marksEl.textContent = '';
  const now = performance.now();
  battle.marks = looksOn(battle.marks, now);
  battle.ui.looks = battle.marks;             // the small map shows the same looks for the same time (web/view.js)
  for (const mk of battle.marks) {
    const d = el('div', 'two-mark');
    put(d, mk.x, mk.y);
    battle.marksEl.appendChild(d);
  }
  if (war2() !== NET.WAR_SHARED) return;
  const bits = core.netChosen(battle.two.other);
  for (let k = 0; k < core.UPS; k++) {
    if (!(bits[k >> 3] & (1 << (k & 7)))) continue;
    const u = battle.me * core.UPS + k;     // a partner on the same side: the same slot's units
    if (core.u_kind[u] === NONE) continue;
    const d = el('div', 'two-ring');
    put(d, core.u_x[u], core.u_y[u]);
    battle.marksEl.appendChild(d);
  }
}

// the end box is open: the wait line, the war menu and the lines leave the map
function clearTwoScreen() {
  battle.waitEl.classList.add('off');
  battle.menuEl.classList.add('off');
  battle.linesEl.remove();
}

// the war is stopped (not the same, the room is over, the line is given up): the box says why, and the report can be saved
function stopTwo(report, key) {
  if (!battle || battle.over) return;
  battle.running = false;
  battle.over = 'stopped';
  battle.ui.finish();
  clearTwoScreen();
  const box = el('div', 'end');
  box.appendChild(el('div', 'end-title', t('two.end_stopped')));
  box.appendChild(el('div', 'end-line', t(key)));
  const row = el('div', 'end-go');
  if (report) {
    row.appendChild(button(t('two.report'), () => saveReport(box)));
  }
  row.appendChild(button(t('two.back_menu'), () => leaveTwo()));
  box.appendChild(row);
  battle.root.appendChild(box);
  battle.endBox = box;
}

// NOXREP01.REP: the war's records as a file the makers can play again (net/report.c, web/glue.c)
function saveReport(box) {
  const bytes = together.report();
  if (!bytes) {
    box.appendChild(el('div', 'end-line', t('two.report_big')));
    return;
  }
  const a = document.createElement('a');
  const url = URL.createObjectURL(new Blob([bytes], { type: 'application/octet-stream' }));
  a.href = url;
  a.download = 'NOXREP01.REP';
  document.body.appendChild(a);
  a.click();
  setTimeout(() => { URL.revokeObjectURL(url); a.remove(); }, 1000);
}

// the war's end together: won, lost, draw, the other gave up; the counts as a war alone has them. Back to the menu only (a second war in
// this room is not possible without new messages).
function endTogether(winner) {
  const mySide = battle.side;
  const outcome = battle.two.outcome(winner, mySide);
  battle.over = outcome;
  battle.running = false;
  // the autosave stays: a war together writes none, so what is there is a war alone that this tab left
  battle.ui.finish();
  clearTwoScreen();
  if (sound) sound.music(outcome === 'won' || outcome === 'won_other_gave_up' ? SIDE_KEYS[mySide] + '-victory' : 'defeat', { fade: 0.5 });
  let alive = 0;
  for (let u = battle.me * core.UPS; u < battle.me * core.UPS + core.UPS; u++) if (core.u_kind[u] !== NONE) alive++;
  const made = battle.made;
  const box = el('div', 'end');
  const title = outcome === 'draw' ? 'game.draw' : (outcome === 'won' || outcome === 'won_other_gave_up') ? 'game.victory' : 'game.defeat';
  box.appendChild(el('div', 'end-title', t(title)));
  if (outcome === 'draw') box.appendChild(el('div', 'end-line', t('game.draw_line')));
  if (outcome === 'won_other_gave_up') box.appendChild(el('div', 'end-line', t('two.end_other_gave_up')));
  if (outcome === 'lost_gave_up') box.appendChild(el('div', 'end-line', t('two.end_i_gave_up')));
  box.appendChild(el('div', 'end-line', t('game.time', { t: clock(core.ticks()) })));
  box.appendChild(el('div', 'end-line', t('game.made', { n: made })));
  box.appendChild(el('div', 'end-line', t('game.lost', { n: Math.max(0, made - alive) })));
  box.appendChild(el('div', 'end-line', t('game.alive', { n: alive })));
  const row = el('div', 'end-go');
  for (const k of endKeys()) row.appendChild(button(t(k), () => (k === 'two.new_room' ? leaveTwo({ make: true }) : leaveTwo())));
  box.appendChild(row);
  battle.root.appendChild(box);
  battle.endBox = box;
}

// the way out of a war together: the seat leaves the room (the relay keeps it five minutes in a war), and the title shows
// how: {make: true} goes straight to a new room (the end box's button); else the title
function leaveTwo(how = null) {
  if (together) together.leave();
  stopBattle();
  if (how) showTogether(how);
  else showMenu();
}

// the Esc key in a war together: it shuts the war's menu; else it lets go of a placing, an aim and the choice, as in a war alone
// (web/ui.js); with nothing to let go of it opens the menu (never a pause by itself)
window.addEventListener('keydown', (e) => {
  if (e.key !== 'Escape' || !battle || !battle.together) return;
  const ui = battle.ui;
  const act = escAction({
    together: battle.together, over: !!battle.over, menuOpen: !battle.menuEl.classList.contains('off'),
    holding: ui.placing != null || ui.aim != null || ui.building != null || ui.selected.size > 0,
  });
  if (act !== 'menu') return;
  e.stopPropagation();
  toggleWarMenu();
}, true);

// ---- saved games: the war (the core's bytes) with what the page knows; in the browser's storage, or as a file ----
function currentRecord() {
  if (!battle || battle.over || !keepsRecord(battle) || !core) return null;
  // orders still waiting for their answer: one step runs first, so a click just before the save is in the saved war
  if (battle.ui.waiting()) doTicks(1);
  if (battle.over) return null;
  const war = core.save(battle.mission ? missionIndex(battle.mission.side, battle.mission.k) : null);
  if (!war) return null;
  return encodeRecord({
    when: Date.now(), session: TAB, kind: battle.mission ? 'mission' : 'free', mission: battle.mission ? { ...battle.mission } : null,
    side: battle.side, me: battle.me, seed: battle.seed, a: battle.a, b: battle.b, map: battle.map, watch: !!battle.watch,
    lang, level: battle.level, speed: battle.speed, made: battle.made, taskLeft: battle.taskLeft,
    battleUntil: battle.battleUntil, ticks: core.ticks(),
    words: battle.words ? battle.words.state() : { items: [], shown: null, left: 0 },
  }, war);
}

// the Save button: the browser keeps it (the same key every time); a note in the bar for two seconds
function saveNow(bar) {
  const text = currentRecord();
  const ok = !!text && putSave(store, KEY_MANUAL, text);
  const note = el('span', 'game-save-note', ok ? t('game.saved') : t('save.failed'));
  if (bar) bar.appendChild(note);
  setTimeout(() => note.remove(), 2000);
  return ok;
}

// the File button: the save goes to the computer as a file the player can load again
function downloadNow() {
  const text = currentRecord();
  if (!text) return;
  const a = document.createElement('a');
  const url = URL.createObjectURL(new Blob([text], { type: 'application/json' }));
  a.href = url;
  a.download = 'mare-nox-' + new Date().toISOString().slice(0, 16).replace(/[:T]/g, '-') + '.json';
  document.body.appendChild(a);
  a.click();
  setTimeout(() => { URL.revokeObjectURL(url); a.remove(); }, 1000);
}

// a save's text (from the browser or a file) goes on as the war it holds; a damaged one is refused with a sentence
function continueText(text) {
  if (!core) return;
  const r = decodeRecord(text, sizesOf());
  if (r.error) {
    showMenu(t('save.' + r.error));
    return;
  }
  startBattle({ restore: r });
}

// the file picker of the title: the file's text goes to continueText
function pickFile() {
  const inp = document.createElement('input');
  inp.type = 'file';
  inp.accept = '.json,application/json';
  inp.addEventListener('change', () => {
    const f = inp.files && inp.files[0];
    if (!f) return;
    f.text().then((text) => continueText(text), () => showMenu(t('save.damaged')));
  });
  inp.click();
}

// one id per tab (kept by the tab's session, so a reload is the same tab): the autosave names the tab that wrote it
const TAB = (() => {
  const makeId = () => Math.random().toString(36).slice(2) + Date.now().toString(36);
  let navType = '';
  try { navType = performance.getEntriesByType('navigation')[0].type || ''; } catch (e) { navType = ''; }
  try {
    return pageTabId(window.sessionStorage, navType, makeId);
  } catch (e) {
    return makeId();
  }
})();

// a note in the bar for a few seconds (the words of the page's own notes)
function barNote(key, ms) {
  if (!battle) return;
  const bar = battle.root.querySelector('.game-bar');
  if (!bar) return;
  const note = el('span', 'game-save-note', t(key));
  bar.appendChild(note);
  setTimeout(() => note.remove(), ms);
}

// by itself: every two minutes of a war, and when the page is hidden (a free or a campaign war, not the watch).
// One autosave slot serves every tab: a tab does not write over another open tab's war, and says so in its bar.
function autosave() {
  if (!battle || battle.over || battle.watch || !keepsRecord(battle)) return;
  const text = currentRecord();
  if (!text) return;
  if (!mayAutosave(getSave(store, KEY_AUTO), TAB, Date.now())) {
    barNote('save.kept', 6000);
    return;
  }
  // a write the browser refuses (full storage) is said in the bar, as the Save button does
  if (!putSave(store, KEY_AUTO, text)) barNote('save.failed', 2000);
}
setInterval(autosave, AUTO_MS);
document.addEventListener('visibilitychange', () => { if (document.hidden) autosave(); });
window.addEventListener('pagehide', () => { autosave(); releaseAutosave(store, KEY_AUTO, TAB); });

// leaving the page during a war together asks first (the other player's war goes on without us)
window.addEventListener('beforeunload', (e) => {
  if (leaveAsks(battle)) {
    e.preventDefault();
    e.returnValue = '';
  }
});

// the test hooks: the page's one screen is the menu, the battle or the story
nox.screen = () => screen;
nox.start = startBattle;
nox.mission = (side, k, seed) => startMission(side, k, seed);   // the test hooks of web/ends.mjs and web/play.mjs: any time
nox.progress = progress;
nox.saveNow = () => currentRecord();
nox.continueText = (text) => continueText(text);

// ---- the start ----
async function boot() {
  // the panel's look (the same text as ui.css; the hand adds it too, once)
  if (!document.getElementById('mn-ui-style')) {
    const style = el('style');
    style.id = 'mn-ui-style';
    style.textContent = UI_CSS + CAMPAIGN_CSS + HOWTO_CSS + TWO_CSS;
    document.head.appendChild(style);
  }
  await Promise.all([corePromise, imagesPromise, soundPromise]);
  if (params.has('story')) {
    playStory(params.get('story').split(','));
    return;
  }
  if (roomLink !== null) {
    // a link to a room: the page opens and joins at once (or says why the link has no room)
    showTogether(roomLink.code ? { join: roomLink.code } : { bad: roomLink.error });
    return;
  }
  const kept = sessionOrNull();
  if (kept && kept.getItem(ROOM_KEY)) {
    // a reload in a room: it comes back with its secret, and does not join anew
    showTogether({ resume: true });
    return;
  }
  if (params.has('mission') && parseMission(params.get('mission'))) {
    // the test address: one mission at once (ticks=N plays N ticks and draws one picture)
    startBattle({
      mission: parseMission(params.get('mission')), seed: Number(params.get('seed') || 1),
      ticks: params.has('ticks') ? Number(params.get('ticks')) : null,
    });
    return;
  }
  if (params.has('ticks') || params.has('a')) {
    startBattle({
      a: Number(params.get('a') || 0), b: Number(params.get('b') || 1), map: Number(params.get('map') || 0),
      seed: Number(params.get('seed') || 1), watch: WATCH, ticks: Number(params.get('ticks') || 0), me: Number(params.get('me') || 0),
    });
    return;
  }
  showMenu();
}

// a room link pasted into a page that is already on the title: the same page, a new hash; it joins the room as a new load would
window.addEventListener('hashchange', () => {
  const link = codeFromHash(location.hash);
  if (link === null || !core || screen !== 'menu') return;
  try { history.replaceState(null, '', location.pathname + location.search); } catch (e) { /* a page that cannot change its address keeps it */ }
  showTogether(link.code ? { join: link.code } : { bad: link.error });
});

boot().catch((e) => {
  app.textContent = 'Mare Nox could not start: ' + (e && e.message ? e.message : e);
  console.error(e);
});
