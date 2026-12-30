// The state of a war with two people on the page, with no DOM: what the lines and boxes say (web/main.js draws them).
// It reads the engine's news and the page's own events (web/together.mjs) and keeps what is true now. docs/MULTIPLAYER.md, "When somebody
// is gone", and the war's menu: pause, speed, give up, draw. Node tests: web/test/war-two.test.mjs.
import { NET } from './core.js';

const N = NET.NEWS;
export const WAIT_SHOW_MS = 1000;      // the war has stood still this long: "Waiting for the other player" with the seconds
export const WAIT_ASK_MS = 10000;      // and after this long the three buttons: go on waiting, the computer takes over, leave

export class TwoWar {
  constructor(me) {
    this.me = me ? 1 : 0;
    this.other = 1 - this.me;
    this.paused = false;               // the war is paused (the engine's news, both seats)
    this.speed = 1;                    // 1 or 2 steps of the tens of ms
    this.gaveUp = [false, false];      // a seat gave up
    this.drawOffer = [false, false];   // a seat offers a draw (takes it back with 0)
    this.closed = [false, false];      // the relay closed a seat: the computer may take it
    this.otherGone = false;            // the other's line is gone (the relay keeps its place for 5 minutes)
    this.myLost = false;               // my own line is gone: trying again
    this.notSame = false;              // the wars differ: the war has stopped
    this.roomOver = null;              // the relay's reason, when the room ends
    this.lastTurn = 0;                 // counts the news, so that a line that changes says so once
    this.said = [];                    // the keys the page should say now, oldest first (taken with take())
  }

  // one piece of news from the engine (NET.NEWS) or the page ({kind: 'lost' | 'caught_up'}). Returns the keys said for it.
  news(ev) {
    const before = this.said.length;
    if (ev.kind === 'lost') {
      this.myLost = true;
      this.say('my_lost');
    } else if (ev.kind === 'caught_up') {
      this.myLost = false;
      this.say('caught_up');
    } else if (ev.kind === 'news') {
      this.engineNews(ev);
    }
    return this.said.slice(before);
  }

  engineNews(ev) {
    const seat = ev.seat === 1 ? 1 : 0;
    switch (ev.news) {
      case N.GONE:
        if (seat === this.other) { this.otherGone = true; this.say('other_gone'); }
        return;
      case N.BACK:
        if (seat === this.other) { this.otherGone = false; this.say('other_back'); }
        return;
      case N.PAUSE:
        this.paused = ev.value === 1;
        if (seat !== this.me) this.say(this.paused ? 'other_paused' : 'other_resumed');
        return;
      case N.SPEED:
        this.speed = ev.value === 2 ? 2 : 1;
        if (seat !== this.me) this.say('other_speed');
        return;
      case N.GAVE_UP:
        this.gaveUp[seat] = true;
        this.say(seat === this.me ? 'i_gave_up' : 'other_gave_up');
        return;
      case N.DRAW:
        this.drawOffer[seat] = ev.value === 1;
        if (seat !== this.me) this.say(ev.value === 1 ? 'other_offers_draw' : 'other_takes_back_draw');
        return;
      case N.CLOSED:
        this.closed[seat] = true;
        if (seat === this.other) this.say('other_closed');
        return;
      case N.COMPUTER:
        this.say('computer_has_slot');
        return;
      case N.NOT_SAME:
        this.notSame = true;
        this.say('not_same');
        return;
      case N.ROOM_OVER:
        this.roomOver = ev.value;
        this.say('room_over');
        return;
      default:
        return;
    }
  }

  say(key) { this.said.push(key); }

  // the keys said since the last take, oldest first (the page shows each one as a line)
  take() {
    const out = this.said;
    this.said = [];
    return out;
  }

  // what the wait line shows for a war that has stood still for waitedMs: null, 'wait' (the bar with seconds), 'ask' (the three buttons).
  // The bar is not shown when the other has been closed (the computer takes over at once) or when the war goes on.
  waitState(waitedMs) {
    if (this.closed[this.other] || this.notSame || this.roomOver !== null) return null;
    if (waitedMs >= WAIT_ASK_MS) return 'ask';
    if (waitedMs >= WAIT_SHOW_MS) return 'wait';
    return null;
  }

  // the result the end box shows: winner is a side number, or 'draw' for a draw (the page turns the core's DRAW into it). mySide is my
  // side's number. The counts are the page's own; this only says which of the words.
  outcome(winner, mySide) {
    if (winner === 'draw') return 'draw';
    if (this.gaveUp[this.me] && winner !== mySide) return 'lost_gave_up';
    if (this.gaveUp[this.other] && winner === mySide) return 'won_other_gave_up';
    return winner === mySide ? 'won' : 'lost';
  }
}

// A look ("look here", net/net.h LINK_LOOK) is a mark on the ground and on the small map for LOOK_MS, with a soft sound for the partner's.
export const LOOK_MS = 4000;
export const LOOK_SOUND = 'look_here';         // web/sound-effects.js: quieter than the hit and the chosen units' blip
// the marks still to show at time now (performance.now() ms); the others are gone
export function looksOn(marks, now) {
  return marks.filter((m) => now - m.t < LOOK_MS);
}
// the sound of the partner's look: sound.effect says false when the sound is muted or has no audio; true when it started
export function playLook(sound) {
  return !!(sound && sound.effect && sound.effect(LOOK_SOUND, { near: 0.5 }));
}
// The page keeps no record of a war together: no Save, no File, no autosave. Only a war alone has one.
export function keepsRecord(b) {
  return !(b && b.together);
}
// The page asks before the tab is left: only while a war together runs (not in the end box, not after the war)
export function leaveAsks(b) {
  return !!(b && b.together && !b.over && b.running);
}
// The Esc key in a war together. 'let_go': a placing, an aim or a choice is let go first, the war's menu stays shut (web/ui.js does
// that); 'menu': the war's menu opens or shuts; 'none': not a war together, or the war is over. Esc never pauses the war by itself.
export function escAction({ together, over, holding, menuOpen }) {
  if (!together || over) return 'none';
  if (holding && !menuOpen) return 'let_go';
  return 'menu';
}
// The buttons under the end box of a war together: no Again and no Next (a second war in the same room is not possible: the relay keeps
// the room's seats in their playing state), so the page offers a new room instead.
export function endKeys() {
  return ['two.new_room', 'two.back_menu'];
}
// The wait line (main.js shows it): the line's key and numbers (null: none), and whether the three buttons are asked for now.
// w: TwoWar; waitedMs: how long the war has stood still; catching: coming back, with behind steps to go.
export function waitLine(w, waitedMs, catching, behind) {
  const ws = w.waitState(waitedMs);
  let line = null;
  if (w.myLost) line = { key: 'two.my_lost' };
  else if (catching) line = { key: 'two.coming_back', n: behind };
  else if (ws) line = { key: 'two.wait', secs: Math.floor(waitedMs / 1000) };
  return { line, ask: ws === 'ask' };
}

// the style of the war together's lines, boxes and marks (main.js adds it to the page's style, once)
export const TWO_CSS = `
.two-said{position:absolute;left:50%;top:8%;transform:translateX(-50%);z-index:6;display:flex;flex-direction:column;gap:.4em;align-items:center;pointer-events:none;width:max-content;max-width:92%}
.two-wait{pointer-events:auto;background:rgba(20,14,8,.88);color:#f3e6c8;padding:.4em .8em;border:1px solid #c9a45c;text-align:center;display:flex;flex-direction:column;gap:.3em;align-items:center}
.two-wait.off{display:none}
.two-lines{display:flex;flex-direction:column;gap:.3em;pointer-events:none;align-items:center}
.two-line{background:rgba(20,14,8,.8);color:#f3e6c8;padding:.25em .6em;font-size:.9em}
.two-marks{position:absolute;left:0;top:0;width:100%;height:100%;pointer-events:none;z-index:4}
.two-mark{position:absolute;width:26px;height:26px;margin:-13px 0 0 -13px;border-radius:50%;border:2px solid #7fd0ff}
.two-ring{position:absolute;width:20px;height:20px;margin:-10px 0 0 -10px;border-radius:50%;border:1px solid #ff9f40}
.two-menu{position:absolute;left:50%;top:30%;transform:translateX(-50%);z-index:7;background:#20160e;border:1px solid #c9a45c;padding:.6em;display:flex;flex-direction:column;gap:.4em;min-width:14em}
.two-menu.off{display:none}
.two-ask{color:#f3e6c8;text-align:center}
`;
