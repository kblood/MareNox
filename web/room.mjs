// The menu "Together": the state of a room on the page, with no picture in it. web/room-page.mjs draws what view() says; this file
// is what the node tests drive (web/test/room.test.mjs) with a stand-in for web/together.mjs, every message in every state.
// The words are keys of web/texts.js; the page translates them. Nothing here asks for a name or keeps anything about people.
// docs/MULTIPLAYER.md is the plan; the relay's refusal numbers and room-over reasons are relay/proto.js (never change those numbers).

// the room code's letters: 32 signs, no 0, O, 1 or I (as relay/proto.js); 6 of them
export const CODE_CHARS = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
export const CODE_LEN = 6;
export const DARK_SAND = 100;          // 'd' in a map's letters (core/maps/README.md)

export const PHASE = { HOME: 'home', JOIN: 'join', WAIT: 'wait', ROOM: 'room', WAR: 'war', OVER: 'over' };
// the news codes of net/net.h (NET.NEWS in web/core.js; the test checks they are the same numbers)
const NEWS = { REFUSED: 2, JOINED: 3, READY: 4, GONE: 5, BACK: 6, CLOSED: 7, ROOM_OVER: 8, STARTED: 9, GAVE_UP: 12, NOT_SAME: 15,
  BAD_MESSAGE: 16, CAUGHT_UP: 17 };
// the refusals that keep the line open (the war cannot start yet; that seat has not been silent long enough)
const SOFT = [15, 17];
// the refusals that say the two versions differ: the page offers to load it again
const VERSION = [2, 3, 16, 19, 23];
// which actions each phase offers; every phase has 'back', so nothing leads nowhere
// the actions only the host sees (its choices and its Start)
const HOST_ONLY = ['kind', 'map', 'side', 'start'];
export const ACTIONS = {
  home: ['make', 'join', 'back'],
  join: ['submit', 'back'],
  wait: ['back'],
  room: ['ready', 'copy', 'kind', 'map', 'side', 'level', 'start', 'back'],
  war: ['back'],
  over: ['back'],
};

// The code the player typed: capitals, no spaces and no dashes. {code} when it is a code, else {error: key, ...}.
export function checkCode(raw) {
  const s = String(raw == null ? '' : raw).toUpperCase().replace(/[\s\-\u2013]/g, '');
  if (s.length === 0) return { error: 'room.code_empty' };
  const bad = [];
  for (const c of s) if (CODE_CHARS.indexOf(c) < 0 && bad.indexOf(c) < 0) bad.push(c);
  if (bad.length) return { error: 'room.code_bad', chars: bad.join(' ') };
  if (s.length !== CODE_LEN) return { error: 'room.code_len', n: s.length };
  return { code: s };
}

// while the player types: only a letter that cannot be in a code is said at once (a short code is not an error yet)
export function liveCodeError(raw) {
  const s = String(raw == null ? '' : raw).toUpperCase().replace(/[\s\-\u2013]/g, '');
  const bad = [];
  for (const c of s) if (CODE_CHARS.indexOf(c) < 0 && bad.indexOf(c) < 0) bad.push(c);
  return bad.length ? { error: 'room.code_bad', chars: bad.join(' ') } : null;
}

// a link's room: the hash of the address, #room=K7M2QX (the key in any letter case). null when the hash has no room in it.
export function codeFromHash(hash) {
  const m = /(?:^#|&)room=([^&]*)/i.exec(String(hash || ''));
  if (!m) return null;
  let v = m[1];
  try { v = decodeURIComponent(v); } catch (e) { return { error: 'room.hash_bad' }; }
  const r = checkCode(v);
  return r.code ? r : { error: 'room.hash_bad' };
}

// the link to a room: the address without its hash, then #room=CODE
export function linkFor(base, code) {
  return String(base || '').split('#')[0] + '#room=' + code;
}

// does a map have dark sand (where helium is)? letters: 256 numbers, as core.mapLetter gives them
export function hasDark(letters) {
  if (!letters) return false;
  for (let i = 0; i < letters.length; i++) if (letters[i] === DARK_SAND) return true;
  return false;
}

// the menu's state. together: web/together.mjs (or a stand-in with the same methods). war(): the settings the war began with (web/core.js
// netWar), or null. letters(m): the 256 letters of map m. base: the address without its hash (for the link).
export class RoomMenu {
  constructor({ together, war = () => null, letters = () => null, base = '' }) {
    this.t = together;
    this.war = war;
    this.letters = letters;
    this.base = base;
    this.phase = PHASE.HOME;
    this.mode = null;                 // 'make' or 'join': what the page last asked for
    this.typed = '';                  // the join box's text, kept while the page is drawn again
    this.codeError = null;            // {error, ...} for the join box
    this.code = '';                   // the room's code once the relay has welcomed this seat
    this.copy = 'none';               // 'none', 'copied' or 'by_hand' (the browser refused)
    this.seat = null;                 // 0 made the room, 1 joined it
    this.here = [false, false];
    this.ready = [false, false];
    this.lost = false;                // the line is gone; the wire tries again
    this.note = null;                 // {key, vars?}: the last thing said (a refusal, a soft news, a fault)
    this.over = null;                 // the key of why the room is over, shown big
    this.reload = false;              // the page offers "Load the page again"
    this.exited = false;              // Back at the menu's top: the page goes to the main menu
    this.choices = { kind: 0, map: 0, sideA: 0, sideB: 1, level: 0 };   // the host's choices; kind 1 is side by side against the computer
    this.warInfo = null;              // the settings of the war, once it has begun
    this.focus = null;                // the action to focus after the page is drawn again
    this.resendReady = false;         // the host says its ready state again when the other joins (the relay does not say it to a new seat)
  }

  // ---- what the player does ----
  openHome() { this.reset(); this.phase = PHASE.HOME; this.exited = false; }
  openJoin(code = '') {
    this.reset();
    this.phase = PHASE.JOIN;
    this.typed = String(code || '');
    if (this.typed) this.codeError = liveCodeError(this.typed);
  }
  typeCode(text) {
    this.typed = String(text == null ? '' : text).slice(0, 16);
    this.codeError = liveCodeError(this.typed);
    return this.codeError;
  }
  // Enter in the join box (or the button): the code is checked here; only a code that fits goes to the relay
  submit() {
    if (this.phase !== PHASE.JOIN) return false;
    const r = checkCode(this.typed);
    if (r.error) { this.codeError = r; return false; }
    this.codeError = null;
    this.mode = 'join';
    this.phase = PHASE.WAIT;
    this.note = null;
    this.t.join(r.code);
    return true;
  }
  make() {
    if (this.phase !== PHASE.HOME) return false;
    this.reset();
    this.mode = 'make';
    this.phase = PHASE.WAIT;
    this.t.make();
    return true;
  }
  // a page that was reloaded in a room: the room of the store comes back with its secret; false when there is none
  resume() {
    if (this.phase !== PHASE.HOME) return false;
    this.reset();
    this.mode = 'back';               // a come-back: a refusal of it is the end of the room, not a box to type in
    if (!this.t.resume()) { this.mode = null; return false; }
    this.phase = PHASE.WAIT;
    return true;
  }
  setReady(yes) {
    if (this.phase !== PHASE.ROOM) return false;
    this.t.ready(!!yes);              // the relay says it to all, this seat too: the page shows it then
    return true;
  }
  setCopy(v) { this.copy = v === 'copied' || v === 'by_hand' ? v : 'none'; }
  setKind(k) { if (this.phase === PHASE.ROOM && this.seat === 0) this.choices.kind = k ? 1 : 0; }
  setMap(m) { if (this.phase === PHASE.ROOM && this.seat === 0) this.choices.map = Number(m) & 7; }
  setLevel(v) { if (this.phase === PHASE.ROOM && this.seat === 0) this.choices.level = Math.max(0, Math.min(2, Number(v) | 0)); }
  // a side: two sides differ, so the one picked is taken from the other row
  setSide(which, v) {
    if (this.phase !== PHASE.ROOM || this.seat !== 0) return;
    const key = which === 'B' ? 'sideB' : 'sideA';
    const other = key === 'sideA' ? 'sideB' : 'sideA';
    const s = Math.max(0, Math.min(2, Number(v) | 0));
    if (this.choices[other] === s) this.choices[other] = this.choices[key];
    this.choices[key] = s;
  }
  canStart() {
    return this.seat === 0 && this.phase === PHASE.ROOM && this.here[1] && this.ready[0] && this.ready[1] && !this.lost;
  }
  // the reason the Start button is grey, or null when it can be pressed
  startWhy() {
    if (this.seat !== 0 || this.phase !== PHASE.ROOM) return null;
    if (this.lost) return 'room.why.lost';
    if (!this.here[1]) return 'room.why.wait_other';
    if (!this.ready[0]) return 'room.why.ready_first';
    if (!this.ready[1]) return 'room.why.other_not_ready';
    return null;
  }
  // the host's start: the war the choices say; the relay draws the corners and the night. false when it cannot be asked now.
  start() {
    if (!this.canStart()) return false;
    const c = this.choices;
    const shared = c.kind === 1;
    // kind of war 0 against each other (two slots), 1 side by side against the computer (both seats on slot 0, the computer on slot 1)
    const ok = this.t.begin({
      war: shared ? 1 : 0, map: c.map, side0: c.sideA, side1: c.sideB, slot0: 0, slot1: shared ? 0 : 1, level: shared ? c.level : 0,
    });
    if (!ok) this.note = { key: 'room.start_failed' };
    return ok;
  }
  // Back (and Esc): from a room or a wait it leaves the room; from the join box or a message it goes to the start of this menu;
  // from the start of this menu it goes to the main menu. Returns the phase it went to.
  back() {
    if (this.phase === PHASE.HOME) { this.exited = true; return 'menu'; }
    if (this.phase === PHASE.WAIT || this.phase === PHASE.ROOM || this.phase === PHASE.WAR) {
      this.t.leave();
    }
    this.reset();
    this.phase = PHASE.HOME;
    return 'home';
  }
  // leaving the page (any way out of it) leaves the room
  leaveIfIn() {
    if (this.phase === PHASE.WAIT || this.phase === PHASE.ROOM || this.phase === PHASE.WAR) this.t.leave();
    this.reset();
    this.phase = PHASE.HOME;
  }

  // ---- what the relay and the engine say (web/together.mjs onNews) ----
  // every event moves the state on; nothing is left waiting that the page cannot leave
  onNews(ev) {
    if (!ev || typeof ev !== 'object') return;
    if (this.phase === PHASE.HOME) return;      // a room that was left says nothing more
    switch (ev.kind) {
      case 'welcome': return this.welcome(ev);
      case 'news': return this.news(ev);
      case 'lost':
        this.lost = true;
        this.note = { key: 'room.lost' };
        return;
      case 'gave_up':
      case 'failed':                 // the line could not be made again (five minutes), or it was lost before a welcome
        return this.over_('room.unreachable');
      case 'nostart':
        return this.over_('room.nostart');
      case 'full':
        this.note = { key: 'room.full_msg' };
        return;
      case 'long':
        this.note = { key: 'room.long' };
        return;
      default:
        return;                // 'done' and the rest belong to the war, not to this menu
    }
  }

  welcome(ev) {
    this.seat = ev.seat === 1 ? 1 : 0;
    this.code = ev.code || this.code;
    this.lost = false;
    this.note = null;
    this.over = null;
    this.reload = false;
    this.phase = PHASE.ROOM;
    this.here = this.seat === 1 ? [true, true] : [true, false];
    this.ready = [false, false];      // the relay says who is ready after this, also to a seat that has come back to its room
    this.resendReady = false;
  }

  news(ev) {
    const n = ev.news;
    const seat = ev.seat === 1 ? 1 : 0;
    if (n === NEWS.REFUSED) return this.refused(ev.value);
    if (n === NEWS.NOT_SAME) return this.over_('room.not_same');
    if (n === NEWS.ROOM_OVER) return this.over_(ROOM_OVER_KEY(ev.value));
    if (n === NEWS.JOINED) {
      this.here[seat] = true;
      if (this.seat === 0 && seat === 1) {
        this.here[1] = true;
        this.resendReady = true;             // the other has come: say my ready state again, so that it knows it
        this.note = null;
      }
      return;
    }
    if (n === NEWS.READY) { this.ready[seat] = ev.value === 1; return; }
    if (n === NEWS.GONE) {
      this.here[seat] = false;
      this.ready[seat] = false;
      this.note = { key: seat === this.seat ? 'room.lost' : 'room.gone' };
      return;
    }
    if (n === NEWS.BACK) { this.here[seat] = true; this.note = { key: 'room.back' }; return; }
    if (n === NEWS.CLOSED) { this.note = { key: 'room.closed_seat' }; return; }
    if (n === NEWS.STARTED) {
      this.phase = PHASE.WAR;
      this.lost = false;
      this.warInfo = this.war();
      this.note = null;
      return;
    }
    if (n === NEWS.BAD_MESSAGE) { this.note = { key: 'room.bad_message' }; return; }
    if (n === NEWS.GAVE_UP) { this.note = { key: 'room.gave_up_other' }; return; }
    // draw, pause, speed, computer, caught up: nothing on this page
    return;
  }

  // a refusal: soft ones say so and stay; hard ones end the try (back to the join box or the start, or the room is over)
  refused(num) {
    const key = refusedKey(num);
    this.note = { key };
    this.reload = VERSION.indexOf(num) >= 0;
    if (SOFT.indexOf(num) >= 0) return;
    if (this.phase === PHASE.WAIT && this.mode === 'join') {
      this.phase = PHASE.JOIN;          // no such room, too many codes, full: back to the box, with the words
      this.lost = false;
      return;
    }
    if (this.phase === PHASE.WAIT && this.mode === 'make') {
      this.phase = PHASE.HOME;          // the room could not be made: back to the start of this menu
      this.mode = null;
      this.lost = false;
      return;
    }
    if (num === 4) return this.over_('room.over.other');   // no code was typed here: the room ended while the line was away
    this.over_(key, true);             // a room that cannot be come back to, or any refusal in the room: the end, with the words
  }

  // the room (or the try) is over: the page says why, big, and offers Back
  over_(key, keepNote = false) {
    this.phase = PHASE.OVER;
    this.lost = false;
    this.over = key;
    if (!keepNote) this.note = { key };
  }

  // after the page has handled an event: the host's ready state goes to a seat that has just come
  afterNews() {
    if (!this.resendReady) return false;
    this.resendReady = false;
    if (this.phase === PHASE.ROOM && this.seat === 0) this.t.ready(this.ready[0]);
    return true;
  }

  reset() {
    this.code = '';
    this.copy = 'none';
    this.seat = null;
    this.here = [false, false];
    this.ready = [false, false];
    this.lost = false;
    this.note = null;
    this.over = null;
    this.reload = false;
    this.warInfo = null;
    this.resendReady = false;
    this.codeError = null;
    this.mode = null;
  }

  // the actions this page shows now: the host's only for the host, the level only in the war with the computer
  actionsNow() {
    return (ACTIONS[this.phase] || ['back']).filter((a) => (this.seat === 0 || HOST_ONLY.indexOf(a) < 0) && (a !== 'level' || this.choices.kind === 1));
  }

  // what the page shows: plain data only
  view() {
    const letters = this.letters(this.choices.map);
    return {
      phase: this.phase,
      actions: this.actionsNow(),
      typed: this.typed,
      codeError: this.codeError,
      code: this.code,
      link: this.code ? linkFor(this.base, this.code) : '',
      copy: this.copy,
      seat: this.seat,
      host: this.seat === 0,
      here: this.here.slice(),
      ready: this.ready.slice(),
      lost: this.lost,
      note: this.note,
      over: this.over,
      reload: this.reload,
      exited: this.exited,
      choices: Object.assign({}, this.choices),
      darkMap: hasDark(letters),
      canStart: this.canStart(),
      startWhy: this.startWhy(),
      war: this.warInfo,
      focus: this.focus,
    };
  }
}

// the words for a refusal number (relay/proto.js REFUSAL); an unknown number gets the general line
export function refusedKey(num) {
  return num >= 1 && num <= 24 ? 'room.refused.' + num : 'room.refused.other';
}
// the words for a room-over reason (relay/proto.js ROOM_OVER); an unknown reason gets the general line
export function ROOM_OVER_KEY(reason) {
  return reason >= 1 && reason <= 7 ? 'room.over.' + reason : 'room.over.other';
}
