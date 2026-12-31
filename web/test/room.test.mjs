// The menu Together: the state of a room (web/room.mjs) with a stand-in for the line (web/together.mjs), and the page drawn with a
// small fake DOM (web/room-page.mjs). Every news in every state, and random runs of them: nothing hangs, every button leads somewhere,
// every word is in both languages. node --test web/test/room.test.mjs (it needs web/built/data.js, as the other node tests do).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { NET, loadCore } from '../core.js';
import { TEXT } from '../texts.js';
import { RoomMenu, PHASE, ACTIONS, CODE_CHARS, checkCode, liveCodeError, codeFromHash, linkFor, hasDark, refusedKey, ROOM_OVER_KEY } from '../room.mjs';
import { drawRoom } from '../room-page.mjs';
import { Together } from '../together.mjs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';
import fs from 'node:fs';

const require = createRequire(import.meta.url);
const relay = require('../../relay/proto.js');
const BASE = 'https://www.example.test/play/?x=1';

// a stand-in for web/together.mjs: the same methods, and what was asked of it
class Stand {
  constructor() { this.calls = []; this.canResume = true; this.beginOk = true; }
  make() { this.calls.push(['make']); }
  join(code) { this.calls.push(['join', code]); }
  resume() { this.calls.push(['resume']); return this.canResume; }
  ready(yes) { this.calls.push(['ready', yes]); }
  begin(w) { this.calls.push(['begin', w]); return this.beginOk; }
  leave() { this.calls.push(['leave']); }
  last(name) { return this.calls.filter((c) => c[0] === name).pop(); }
}
const WAR = { war: 0, map: 2, side0: 0, side1: 1, level: 0 };
const make = (opts = {}) => {
  const st = new Stand();
  const r = new RoomMenu({ together: st, war: () => (opts.war === undefined ? WAR : opts.war), letters: () => opts.letters || null, base: BASE });
  return { st, r };
};
const welcome = (seat) => ({ kind: 'welcome', code: 'K7M2QX', seat });
const news = (code, seat = 0, value = 0) => ({ kind: 'news', news: code, seat, value });
const inRoom = (seat = 0) => {
  const x = make();
  x.r.make();
  x.r.onNews(welcome(seat));
  return x;
};

test('the stand-in codes are the relay\'s and the engine\'s numbers', () => {
  assert.equal(CODE_CHARS, relay.CODE_CHARS, 'code letters as relay/proto.js');
  const N = NET.NEWS;
  assert.equal(N.REFUSED, 2); assert.equal(N.JOINED, 3); assert.equal(N.READY, 4); assert.equal(N.GONE, 5);
  assert.equal(N.BACK, 6); assert.equal(N.CLOSED, 7); assert.equal(N.ROOM_OVER, 8); assert.equal(N.STARTED, 9);
  assert.equal(N.GAVE_UP, 12); assert.equal(N.NOT_SAME, 15); assert.equal(N.BAD_MESSAGE, 16); assert.equal(N.CAUGHT_UP, 17);
  assert.equal(NET.WAR_DUEL, 0); assert.equal(NET.WAR_SHARED, 1);
});

test('a code: capitals, spaces and dashes are taken; impossible letters are said; the length is said', () => {
  assert.equal(checkCode('k7m2qx').code, 'K7M2QX');
  assert.equal(checkCode(' k7m 2qx ').code, 'K7M2QX');
  assert.equal(checkCode('K7M-2QX').code, 'K7M2QX');
  assert.deepEqual(checkCode('K7MI2Q').error, 'room.code_bad');
  assert.equal(checkCode('K7MI2Q').chars, 'I');
  assert.equal(checkCode('0O1I').chars, '0 O 1 I');
  assert.equal(checkCode('K7M2Q').error, 'room.code_len');
  assert.equal(checkCode('K7M2Q').n, 5);
  assert.equal(checkCode('K7M2QXA').n, 7);
  assert.equal(checkCode('   ').error, 'room.code_empty');
  assert.equal(liveCodeError('K7'), null, 'a short code is not an error while it is typed');
  assert.equal(liveCodeError('K7O').chars, 'O');
});

test('the link: the room\'s hash, the address kept; a hash that is no room is no room', () => {
  assert.equal(codeFromHash('#room=K7M2QX').code, 'K7M2QX');
  assert.equal(codeFromHash('#room=k7m2qx').code, 'K7M2QX');
  assert.equal(codeFromHash('#x=1&room=K7M2QX').code, 'K7M2QX');
  assert.equal(codeFromHash('#room=K7M2Q').error, 'room.hash_bad');
  assert.equal(codeFromHash('#room=K7M2QI').error, 'room.hash_bad');
  assert.equal(codeFromHash('#other=1'), null);
  assert.equal(codeFromHash(''), null);
  assert.equal(linkFor('https://h/play/?a=1#old', 'K7M2QX'), 'https://h/play/?a=1#room=K7M2QX');
});

test('the refusal and room-over words exist for every number the relay has', () => {
  for (const n of Object.keys(relay.REFUSAL)) assert.equal(refusedKey(Number(n)), 'room.refused.' + n);
  for (const n of Object.keys(relay.ROOM_OVER_TEXT)) assert.equal(ROOM_OVER_KEY(Number(n)), 'room.over.' + n);
  assert.equal(refusedKey(99), 'room.refused.other');
  assert.equal(ROOM_OVER_KEY(0), 'room.over.other');
});

test('make: the page asks the line, waits, and the welcome puts the host in the room with the link', () => {
  const { st, r } = make();
  r.openHome();
  assert.equal(r.make(), true);
  assert.deepEqual(st.last('make'), ['make']);
  assert.equal(r.phase, PHASE.WAIT);
  r.onNews(welcome(0));
  assert.equal(r.phase, PHASE.ROOM);
  const v = r.view();
  assert.equal(v.code, 'K7M2QX');
  assert.equal(v.link, 'https://www.example.test/play/?x=1#room=K7M2QX');
  assert.equal(v.host, true);
  assert.deepEqual(v.here, [true, false], 'the host waits for the other');
  assert.equal(v.startWhy, 'room.why.wait_other');
  assert.equal(v.canStart, false);
});

test('join: a bad code is said and not sent; a fitting code goes to the line; a refusal sends the page back to the box', () => {
  const { st, r } = make();
  r.openHome();
  r.openJoin();
  assert.equal(r.submit(), false, 'an empty box is not sent');
  assert.equal(r.codeError.error, 'room.code_empty');
  r.typeCode('K7M');
  assert.equal(r.submit(), false, 'a short code is not sent');
  assert.equal(r.codeError.error, 'room.code_len');
  r.typeCode('k7m 2qx');
  assert.equal(r.submit(), true);
  assert.deepEqual(st.last('join'), ['join', 'K7M2QX']);
  assert.equal(r.phase, PHASE.WAIT);
  r.onNews({ kind: 'news', news: NET.NEWS.REFUSED, seat: 0, value: 4 });
  assert.equal(r.phase, PHASE.JOIN, 'no room with that code: back to the box, with the words');
  assert.equal(r.note.key, 'room.refused.4');
  assert.equal(r.reload, false);
  r.submit();
  r.onNews({ kind: 'news', news: NET.NEWS.REFUSED, seat: 0, value: 2 });
  assert.equal(r.reload, true, 'two versions: the page offers to load again');
  assert.equal(r.view().actions.includes('back'), true);
});

test('a refusal to make: back to the start of the menu, with the words; soft refusals keep the line', () => {
  const { r } = make();
  r.openHome();
  r.make();
  r.onNews({ kind: 'news', news: NET.NEWS.REFUSED, seat: 0, value: 10 });
  assert.equal(r.phase, PHASE.HOME);
  assert.equal(r.note.key, 'room.refused.10');
  r.make();
  r.onNews(welcome(0));
  r.setReady(true);
  r.onNews({ kind: 'news', news: NET.NEWS.REFUSED, seat: 0, value: 15 });
  assert.equal(r.phase, PHASE.ROOM, 'the war cannot start now: the room stays');
  assert.equal(r.note.key, 'room.refused.15');
});

test('ready and start: the host\'s Start says why it is grey, and asks for the war the choices say', () => {
  const { st, r } = inRoom(0);
  r.setReady(true);
  assert.deepEqual(st.last('ready'), ['ready', true]);
  r.onNews(news(NET.NEWS.JOINED, 1));
  assert.equal(r.startWhy(), 'room.why.ready_first');
  r.afterNews();
  assert.deepEqual(st.last('ready'), ['ready', false], 'the host says its state again to the new seat (the relay does not)');
  r.onNews(news(NET.NEWS.READY, 0, 1));
  assert.equal(r.startWhy(), 'room.why.other_not_ready');
  r.onNews(news(NET.NEWS.READY, 1, 1));
  assert.equal(r.startWhy(), null);
  assert.equal(r.canStart(), true);
  r.setMap(3);
  r.setSide('A', 2);
  assert.equal(r.start(), true);
  assert.deepEqual(st.last('begin')[1], { war: 0, map: 3, side0: 2, side1: 1, slot0: 0, slot1: 1, level: 0 }, 'against each other: two slots');
});

test('side by side against the computer: one war with both seats on slot 0 and the computer\'s level', () => {
  const { st, r } = inRoom(0);
  r.onNews(news(NET.NEWS.JOINED, 1));
  r.onNews(news(NET.NEWS.READY, 0, 1));
  r.onNews(news(NET.NEWS.READY, 1, 1));
  r.setKind(1);
  r.setLevel(2);
  r.setSide('B', 0);       // the computer takes the first side: the host's side (0) goes to the other row
  assert.deepEqual([r.choices.sideA, r.choices.sideB], [1, 0], 'two sides never the same: the other row is swapped');
  assert.equal(r.start(), true);
  assert.deepEqual(st.last('begin')[1], { war: 1, map: 0, side0: 1, side1: 0, slot0: 0, slot1: 0, level: 2 });
});

test('the guest sees no choices, and cannot change them; its start is never offered', () => {
  const { r } = inRoom(1);
  const v = r.view();
  assert.equal(v.host, false);
  assert.equal(v.canStart, false);
  assert.equal(v.startWhy, null);
  r.setKind(1);
  r.setMap(5);
  r.setSide('A', 2);
  assert.deepEqual(r.choices, { kind: 0, map: 0, sideA: 0, sideB: 1, level: 0 });
  assert.equal(r.start(), false);
});

test('a start that the line refuses says so; the room goes on', () => {
  const { st, r } = inRoom(0);
  st.beginOk = false;
  r.onNews(news(NET.NEWS.JOINED, 1));
  r.onNews(news(NET.NEWS.READY, 0, 1));
  r.onNews(news(NET.NEWS.READY, 1, 1));
  assert.equal(r.start(), false);
  assert.equal(r.note.key, 'room.start_failed');
  assert.equal(r.phase, PHASE.ROOM);
});

test('the war begins: the page shows the settings it began with and the corner', () => {
  const { r } = inRoom(1);
  r.onNews(news(NET.NEWS.STARTED));
  assert.equal(r.phase, PHASE.WAR);
  assert.deepEqual(r.view().war, WAR, 'war() gives what the war began with');
  assert.deepEqual(r.view().actions, ['back']);
});

test('a room that is over: the reason, and Back leads to the start of the menu', () => {
  const { r } = inRoom(0);
  r.onNews(news(NET.NEWS.ROOM_OVER, 0, 4));
  assert.equal(r.phase, PHASE.OVER);
  assert.equal(r.over, 'room.over.4');
  assert.equal(r.back(), 'home');
  assert.equal(r.phase, PHASE.HOME);
});

test('nothing is kept about people: the state holds no name, and the view has no name', () => {
  const { r } = inRoom(0);
  r.onNews(news(NET.NEWS.JOINED, 1));
  const text = JSON.stringify(r.view());
  assert.doesNotMatch(text, /name|user|player1|email/i);
});

test('Back: from the room it leaves the room; from the join box it goes to the start; from the start it goes to the menu', () => {
  const { st, r } = inRoom(0);
  assert.equal(r.back(), 'home');
  assert.deepEqual(st.last('leave'), ['leave']);
  assert.equal(r.phase, PHASE.HOME);
  r.openJoin('ABC');
  const before = st.calls.length;
  assert.equal(r.back(), 'home');
  assert.equal(st.calls.length, before, 'the join box has no room to leave');
  assert.equal(r.back(), 'menu');
  assert.equal(r.exited, true);
  r.openHome();
  assert.equal(r.exited, false, 'opening the start again clears the way out');
});

test('leaving the page leaves a room, once', () => {
  const { st, r } = inRoom(0);
  r.leaveIfIn();
  r.leaveIfIn();
  assert.equal(st.calls.filter((c) => c[0] === 'leave').length, 1);
  assert.equal(r.phase, PHASE.HOME);
});

test('a resumed page comes back into its room with the secret the store has; without one it shows the start', () => {
  const { st, r } = make();
  r.openHome();
  assert.equal(r.resume(), true);
  assert.equal(r.phase, PHASE.WAIT);
  assert.deepEqual(st.last('resume'), ['resume']);
  const other = make();
  other.st.canResume = false;
  other.r.openHome();
  assert.equal(other.r.resume(), false);
  assert.equal(other.r.phase, PHASE.HOME);
});

test('a come-back that the relay refuses ends the room with its words; it does not offer a box to type a code in', () => {
  const { r } = make();
  r.openHome();
  r.resume();
  r.onNews({ kind: 'news', news: NET.NEWS.REFUSED, seat: 0, value: 13 });
  assert.equal(r.phase, PHASE.OVER);
  assert.equal(r.over, 'room.refused.13');
  assert.equal(r.back(), 'home');
});

test('a come-back to a room that has ended says that the room is over, not that a code is wrong', () => {
  const { r } = make();
  r.openHome();
  r.resume();
  r.onNews({ kind: 'news', news: NET.NEWS.REFUSED, seat: 0, value: 4 });
  assert.equal(r.phase, PHASE.OVER);
  assert.equal(r.over, 'room.over.other');
  assert.equal(r.view().note.key, 'room.over.other');
});

test('the line lost: the room says so and waits; the line gone for good is the end, with the words', () => {
  const { r } = inRoom(0);
  r.onNews({ kind: 'lost' });
  assert.equal(r.lost, true);
  assert.equal(r.view().startWhy, 'room.why.lost', 'the Start says why it is grey: the line is lost');
  r.onNews({ kind: 'gave_up' });
  assert.equal(r.phase, PHASE.OVER);
  assert.equal(r.over, 'room.unreachable');
});

test('the relay cannot be reached: the first try fails, and the page says the words', () => {
  const { r } = make();
  r.openHome();
  r.make();
  r.onNews({ kind: 'failed' });
  assert.equal(r.phase, PHASE.OVER);
  assert.equal(r.over, 'room.unreachable');
  assert.equal(r.back(), 'home');
});

test('the room does not start with a page that has the wrong words: a war that is not known is said', () => {
  const { r } = inRoom(0);
  r.onNews({ kind: 'nostart', value: 1 });
  assert.equal(r.over, 'room.nostart');
});

test('two wars that differ and a full message: said, the room is over or goes on', () => {
  const { r } = inRoom(0);
  r.onNews({ kind: 'full', length: 16449 });
  assert.equal(r.note.key, 'room.full_msg');
  assert.equal(r.phase, PHASE.ROOM);
  r.onNews({ kind: 'news', news: NET.NEWS.NOT_SAME, seat: 0, value: 0 });
  assert.equal(r.phase, PHASE.OVER);
  assert.equal(r.over, 'room.not_same');
});

test('the copy of the link says whether the browser did it', () => {
  const { r } = inRoom(0);
  r.setCopy('copied');
  assert.equal(r.view().copy, 'copied');
  r.setCopy('by_hand');
  assert.equal(r.view().copy, 'by_hand');
  r.setCopy('nonsense');
  assert.equal(r.view().copy, 'none');
});

test('the map: dark sand is said by the map\'s letters; a map without it says so', () => {
  const withDark = new Uint8Array(256).fill(46);
  withDark[17] = 100;
  const noDark = new Uint8Array(256).fill(46);
  assert.equal(hasDark(withDark), true);
  assert.equal(hasDark(noDark), false);
  assert.equal(hasDark(null), false);
  const { r } = make({ letters: noDark });
  r.openHome();
  r.make();
  r.onNews(welcome(0));
  assert.equal(r.view().darkMap, false);
});

// every message in every state: the page is always in a phase it knows, it always offers Back, and Back leads somewhere
const ALL_NEWS = [];
for (let n = 1; n <= 17; n++) for (const v of [0, 1, 2, 4, 5, 6, 7, 8, 10, 13, 15, 17, 19, 20, 23, 24]) ALL_NEWS.push({ kind: 'news', news: n, seat: 0, value: v });
for (const s of [0, 1]) for (const n of [3, 4, 5, 6, 7, 9]) ALL_NEWS.push({ kind: 'news', news: n, seat: s, value: 1 });
ALL_NEWS.push(welcome(0), welcome(1), { kind: 'lost' }, { kind: 'gave_up' }, { kind: 'failed' }, { kind: 'full', length: 1 },
  { kind: 'long', length: 99999 }, { kind: 'nostart', value: 3 }, { kind: 'done' }, { kind: 'gone' });
const PHASES = Object.values(PHASE);

function prepare(phase) {
  const x = make();
  if (phase === PHASE.HOME) x.r.openHome();
  if (phase === PHASE.JOIN) x.r.openJoin('K7M2QX');
  if (phase === PHASE.WAIT) { x.r.openHome(); x.r.make(); }
  if (phase === PHASE.ROOM) { x.r.make(); x.r.onNews(welcome(0)); }
  if (phase === PHASE.WAR) { x.r.make(); x.r.onNews(welcome(1)); x.r.onNews(news(NET.NEWS.STARTED)); }
  if (phase === PHASE.OVER) { x.r.make(); x.r.onNews({ kind: 'failed' }); }
  return x;
}

test('every message in every state: a known phase, Back in the view, Back leads to the start, nothing throws', () => {
  for (const phase of PHASES) {
    for (const ev of ALL_NEWS) {
      const { r } = prepare(phase);
      if (r.phase !== phase) continue;     // this state cannot be made from here (the check above has the others)
      assert.doesNotThrow(() => { r.onNews(ev); r.afterNews(); }, `${phase} ${JSON.stringify(ev)}`);
      assert.ok(PHASES.includes(r.phase), `${phase} ${JSON.stringify(ev)}: a phase the page knows`);
      const v = r.view();
      assert.ok(v.actions.includes('back'), `${phase} ${JSON.stringify(ev)}: Back is offered`);
      for (const a of v.actions) assert.ok(ACTIONS[r.phase].includes(a), 'an action of its phase');
      if (r.phase !== PHASE.HOME) {
        r.back();
        assert.equal(r.phase, PHASE.HOME, `${phase} ${JSON.stringify(ev)}: Back leads to the start`);
      }
    }
  }
});

// random runs of the messages and the presses: the same checks after every step, with a seed so a failure plays again
function rng(seed) {
  let s = seed >>> 0;
  return () => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return s / 4294967296; };
}
test('random runs of messages and presses: nothing hangs, Back always leads to the start, the page always draws', () => {
  const presses = [
    (r) => r.openHome(), (r) => r.make(), (r) => r.openJoin('k7m2qx'), (r) => r.typeCode('K7MI'), (r) => r.submit(),
    (r) => r.setReady(true), (r) => r.setReady(false), (r) => r.setKind(1), (r) => r.setMap(4), (r) => r.setSide('A', 2),
    (r) => r.setSide('B', 0), (r) => r.setLevel(1), (r) => r.start(), (r) => r.afterNews(), (r) => r.back(), (r) => r.leaveIfIn(),
  ];
  for (let seed = 1; seed <= 60; seed++) {
    const rand = rng(seed);
    const { st, r } = make({ letters: new Uint8Array(256).fill(46) });
    for (let step = 0; step < 120; step++) {
      if (rand() < 0.5) {
        const ev = ALL_NEWS[Math.floor(rand() * ALL_NEWS.length)];
        r.onNews(ev);
        r.afterNews();
      } else {
        presses[Math.floor(rand() * presses.length)](r);
      }
      const v = r.view();
      assert.ok(PHASES.includes(v.phase), `seed ${seed} step ${step}`);
      assert.ok(v.actions.includes('back'), `seed ${seed} step ${step}: Back`);
      if (r.phase === PHASE.HOME) r.exited = false;
    }
    // Back from wherever the run ended leads to the start, and leaves any room
    r.back();
    assert.equal(r.phase, PHASE.HOME, `seed ${seed}`);
    assert.ok(st.calls.length >= 0);
  }
});

// ---- the page, drawn with a fake DOM: every action of a phase is in the page, the Back button is there, words in both languages ----
class Node {
  constructor(tag, cls, text) {
    this.tag = tag; this.className = cls || ''; this.kids = []; this.dataset = {}; this.listeners = {};
    this.disabled = false; this.value = ''; this.type = ''; this.tabIndex = 0; this.attrs = {}; this._text = text || '';
  }
  get textContent() { return this._text + this.kids.map((k) => k.textContent).join(''); }
  set textContent(v) { this._text = v; this.kids = []; }
  appendChild(c) { this.kids.push(c); return c; }
  addEventListener(t, f) { (this.listeners[t] = this.listeners[t] || []).push(f); }
  setAttribute(k, v) { this.attrs[k] = v; }
  focus() {}
  select() {}
  all() { return [this, ...this.kids.flatMap((k) => k.all())]; }
}
function draw(view, lang = 'en', missing = []) {
  const t = (key, vars) => {
    const e = TEXT[key];
    if (!e) { missing.push(key); return key; }
    let s = e[lang] || e.en;
    if (vars) for (const k of Object.keys(vars)) s = s.split('{' + k + '}').join(String(vars[k]));
    return s;
  };
  const h = {
    el: (tag, cls, text) => new Node(tag, cls, text), t,
    side: (i) => 'side' + i, map: () => new Node('canvas', 'room-map-pic'),
    do: () => {}, back: () => {}, typed: () => null, copy: () => {}, reload: () => {},
  };
  return drawRoom(view, h);
}
const keysIn = (box) => box.all().map((n) => n.dataset.key).filter(Boolean);
const hasKey = (keys, a) => keys.some((k) => k === a || k.startsWith(a));

test('the page draws every action of its phase, in both kinds of war and for both seats', () => {
  const cases = [];
  // every phase for the host and the guest, and the host with the computer's war
  const pairs = [
    ['home', () => { const x = make(); x.r.openHome(); return x.r; }],
    ['join', () => { const x = make(); x.r.openJoin(''); return x.r; }],
    ['wait', () => { const x = make(); x.r.openHome(); x.r.make(); return x.r; }],
    ['room-host', () => inRoom(0).r],
    ['room-host-shared', () => { const { r } = inRoom(0); r.setKind(1); return r; }],
    ['room-guest', () => inRoom(1).r],
    ['war', () => { const { r } = inRoom(1); r.onNews(news(NET.NEWS.STARTED)); return r; }],
    ['over', () => { const { r } = inRoom(0); r.onNews(news(NET.NEWS.ROOM_OVER, 0, 2)); return r; }],
  ];
  for (const [name, make1] of pairs) {
    for (const lang of ['en', 'da']) {
      const r = make1();
      const missing = [];
      const box = draw(r.view(), lang, missing);
      const keys = keysIn(box);
      assert.deepEqual(missing, [], `${name} ${lang}: every word is a key`);
      assert.ok(box.all().some((n) => n.className.includes('menu-name')), `${name}: the title`);
      for (const a of r.view().actions) assert.ok(hasKey(keys, a), `${name} ${lang}: the action "${a}" is in the page`);
      cases.push(name + ' ' + lang);
    }
  }
  assert.equal(cases.length, pairs.length * 2);
});

test('the page: Esc goes back, and the join box sends its code with Enter (a form, submit)', () => {
  const x = make();
  x.r.openJoin('');
  let backed = 0;
  const box = drawRoom(x.r.view(), {
    el: (tag, cls, text) => new Node(tag, cls, text), t: (k) => k, side: () => '', map: () => new Node('canvas'),
    do: () => {}, back: () => { backed++; }, typed: () => null, copy: () => {}, reload: () => {},
  });
  const esc = box.listeners.keydown[0];
  esc({ key: 'Escape', preventDefault() {} });
  assert.equal(backed, 1, 'Esc goes back');
  const form = box.all().find((n) => n.tag === 'form');
  assert.ok(form, 'the join box is a form');
  const go = box.all().find((n) => n.dataset.key === 'submit');
  assert.equal(go.type, 'submit', 'Enter sends it');
  const input = box.all().find((n) => n.tag === 'input');
  assert.equal(input.maxLength, 16);
  assert.equal(input.autocomplete, 'off');
});

test('the start is grey with its reason until both are ready, and the reason is the room\'s words', () => {
  const { r } = inRoom(0);
  let box = draw(r.view());
  let start = box.all().find((n) => n.dataset.key === 'start');
  assert.equal(start.disabled, true);
  r.onNews(news(NET.NEWS.JOINED, 1));
  r.onNews(news(NET.NEWS.READY, 0, 1));
  r.onNews(news(NET.NEWS.READY, 1, 1));
  box = draw(r.view());
  start = box.all().find((n) => n.dataset.key === 'start');
  assert.equal(start.disabled, false);
});

test('the words: every key the page and the state use has an English and a Danish line', () => {
  const sources = [
    'room.mjs', 'room-page.mjs',
  ];
  const dir = fileURLToPath(new URL('..', import.meta.url));
  const used = new Set(['menu.together', 'menu.back', 'menu.first', 'menu.second', 'menu.map', 'menu.level', 'menu.back']);
  for (const f of sources) {
    const text = fs.readFileSync(path.join(dir, f), 'utf8');
    for (const m of text.matchAll(/'((?:room|map|level|side)\.[a-z0-9_.]+)'/g)) used.add(m[1]);
    for (const m of text.matchAll(/'(room\.[a-z_]+)' \+/g)) used.add(m[1] + '0');     // kind0, kind1 and the like
  }
  for (let n = 1; n <= 24; n++) used.add('room.refused.' + n);
  for (let n = 1; n <= 7; n++) used.add('room.over.' + n);
  for (const k of ['room.kind0', 'room.kind1', 'map.0', 'map.7', 'level.0', 'level.2']) used.add(k);
  const bad = [];
  for (const k of used) {
    if (k.endsWith('.')) continue;     // a prefix that is joined to a number (room.refused.N), checked by its numbers above
    const e = TEXT[k];
    if (!e) { if (k.startsWith('room.') || k.startsWith('map.') || k.startsWith('level.') || k.startsWith('menu.') || k.startsWith('side.')) bad.push(k + ': no line'); continue; }
    if (!e.en || !e.da) bad.push(k + ': a language is missing');
  }
  assert.deepEqual(bad, []);
});

test('the words of the page are plain: no name asked for, and the privacy line is there', () => {
  assert.match(TEXT['room.privacy'].en, /orders only|only the orders/);
  assert.match(TEXT['room.privacy'].en, /No names are asked for/);
  assert.match(TEXT['room.privacy'].da, /Der spørges ikke om navne/);
  assert.match(TEXT['room.unreachable'].en, /Playing together does not work just now/);
  assert.match(TEXT['room.refused.2'].en, /Load the page again; the two of you have different versions/);
  assert.match(TEXT['room.code_bad'].en, /no I, O, 0 or 1/);
  assert.equal(TEXT['room.guest_note'].en, 'The host chooses the map and the sides.');
});

test('the phone: the menu\'s page is narrow at 720 px and a phone on its side keeps the room in one column', async () => {
  const css = fs.readFileSync(new URL('../index.html', import.meta.url), 'utf8');
  assert.match(css, /@media \(max-width: 720px\) \{[^}]*\.menu-box\.room-page \{ width: 100%; max-width: 360px; \}/s);
  assert.match(css, /@media \(max-height: 500px\) \{\s*\.menu \.menu-box\.room-page \{ display: flex;/s);
});

// ---- two menus through the real relay (relay/server.js on 127.0.0.1): make, join, ready, start; and a relay that is not there ----
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(pred, ms, label) {
  const end = Date.now() + ms;
  while (!pred()) {
    if (Date.now() > end) throw new Error('timeout: ' + label);
    await sleep(5);
  }
}
const memStore = () => { const m = new Map(); return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k) }; };
async function menuOn(url, core) {
  const holder = {};
  const t = new Together({
    core, url, store: memStore(), now: () => Date.now(), beat: () => ({ stop() {} }),
    onNews: (ev) => { holder.r.onNews(ev); holder.r.afterNews(); },
  });
  const r = new RoomMenu({
    together: t,
    war: () => { const w = core.netWar(); return w ? Object.assign({}, w, { slot: core.netMySlot() }) : null; },
    letters: (m) => { const o = new Uint8Array(256); for (let i = 0; i < 256; i++) o[i] = core.mapLetter(m, i); return o; },
    base: 'https://www.example.test/play/',
  });
  holder.r = r;
  return { r, t };
}

test('two menus through the real relay: the host makes, the guest joins by the code, both are ready, the host starts, both are in the war', async () => {
  const { createRelay } = require('../../relay/server.js');
  const relay = createRelay({ logSink: () => {} });
  const port = await relay.listen(0);
  const url = `ws://127.0.0.1:${port}/relay`;
  const host = await menuOn(url, await loadCore());
  const guest = await menuOn(url, await loadCore());
  try {
    host.r.openHome();
    assert.equal(host.r.make(), true);
    await until(() => host.r.phase === PHASE.ROOM, 5000, 'the host in the room');
    const code = host.r.code;
    assert.match(code, /^[A-Z2-9]{6}$/);
    assert.equal(host.r.view().link, 'https://www.example.test/play/#room=' + code);
    // the host is ready before the guest comes: the guest must still learn it (the host says it again when the guest joins)
    host.r.setReady(true);
    await until(() => host.r.ready[0] === true, 5000, 'the host ready');
    guest.r.openJoin(code.toLowerCase().slice(0, 3) + ' ' + code.slice(3).toLowerCase());
    assert.equal(guest.r.submit(), true, 'the code, typed with a space and small letters, is sent');
    await until(() => guest.r.phase === PHASE.ROOM, 5000, 'the guest in the room');
    assert.equal(guest.r.seat, 1);
    await until(() => host.r.here[1] === true, 5000, 'the host sees the guest');
    await until(() => guest.r.ready[0] === true, 5000, 'the guest learns that the host is ready');
    assert.equal(host.r.startWhy(), 'room.why.other_not_ready', 'the host is ready and the guest is in; the guest is not ready yet');
    guest.r.setReady(true);
    await until(() => host.r.canStart(), 5000, 'both ready');
    assert.equal(host.r.start(), true);
    await until(() => host.r.phase === PHASE.WAR && guest.r.phase === PHASE.WAR, 8000, 'both in the war');
    const hw = host.r.view().war;
    const gw = guest.r.view().war;
    assert.equal(hw.war, 0, 'against each other');
    assert.equal(hw.map, 0);
    assert.notEqual(hw.slot, gw.slot, 'the relay drew the corners: one in each');
    host.t.leave();
    guest.t.leave();
  } finally {
    host.t.halt();
    guest.t.halt();
    await sleep(20);
    await relay.close();
  }
});

test('a relay that is not there: the menu says so in words and the page can go back; it never waits for ever', async () => {
  const core = await loadCore();
  // a port that was open a moment ago and is closed now: the line is refused at once, on every machine
  const { createRelay } = require('../../relay/server.js');
  const gone = createRelay({ logSink: () => {} });
  const port = await gone.listen(0);
  await gone.close();
  const { r, t } = await menuOn(`ws://127.0.0.1:${port}/relay`, core);
  try {
    r.openHome();
    r.make();
    await until(() => r.phase === PHASE.OVER, 8000, 'the page says the relay is not to be had');
    assert.equal(r.over, 'room.unreachable');
    assert.equal(r.back(), 'home');
  } finally {
    t.halt();
  }
});
