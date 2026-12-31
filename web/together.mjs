// A war with two people on the page: the line to the relay (web/wire.js), the engine in the core (net/, through web/core.js) and the
// clock (a step is due by time: web/pace.mjs, the beat from web/clock.mjs). docs/MULTIPLAYER.md is the plan.
// Alone nothing of this is used: a lone war runs by the frames as before (web/main.js).
//
// Use: const t = new Together({ core, url, store, onNews }); t.make(); or t.join(code); or t.resume() after a reload.
// onNews gets {kind, ...}: 'welcome' (code), 'news' (news: NET.NEWS.*, seat, value), 'done' (an order had its step: code, answer,
// seat, x, y, what, unitKind, made), 'full', 'nostart', 'long', 'lost' (the line is gone; coming back is tried), 'gave_up', 'failed'.
import { NET } from './core.js';
import { Wire, relayUrl } from './wire.js';
import { stepsDue, stepMsAt, STEP_MS, CATCH_UP_SLICE } from './pace.mjs';
import { blobBeat } from './clock.mjs';

const EVENT = NET.EVENT;
export const ROOM_KEY = 'marenox-room';   // sessionStorage: the code and the secret, so that a reloaded page can come back
const KEY = ROOM_KEY;

// The war's clock: milliseconds that only go forward. The computer's wall clock may be set back (or jump), and a war that read it
// would stop for an hour; performance.now() does not move that way. Used for the step clock, the engine's time and the wire's tries.
export function warNow() {
  return globalThis.performance ? performance.now() : Date.now();
}

const hex = (bytes) => Array.from(bytes, (b) => b.toString(16).padStart(2, '0')).join('');
const unhex = (s) => Uint8Array.from(s.match(/../g) || [], (h) => parseInt(h, 16));

export class Together {
  // core: a loaded core (web/core.js). url: the relay (default: relayUrl(location)). store: sessionStorage or a Map-like object.
  // now: milliseconds (tests give a clock of their own). beat(ms, fn): the step clock (default: the Blob worker).
  constructor({ core, url = relayUrl(globalThis.location), WebSocket = globalThis.WebSocket, store = null, now = warNow,
    wireNow = warNow, beat = blobBeat, onNews = () => {}, language = 0, fingerprint = null, setTimeout: st, clearTimeout: ct }) {
    this.core = core;
    this.store = store;
    this.now = now;
    this.beat = beat;
    this.onNews = onNews;
    this.onStep = () => {};                // set by the page: called after each step that ran
    this.language = language ? 1 : 0;
    this.fingerprint = fingerprint === null ? core.fingerprint() : fingerprint;
    this.want = null;                      // the hello the next open sends: {mode, code, secret}
    this.room = null;                      // {code, secret} once the relay has welcomed this seat
    this.running = false;                  // the war has begun and has not ended
    this.catching = false;                 // after coming back: steps run as fast as the bundles allow
    this.seated = false;                   // the relay has welcomed this seat (it is in its room)
    this.fails = 0;                        // tries to open the line that failed, before the seat was welcomed
    this.stood = false;                    // the step that is due has had to wait for the other's bundle
    this.t0 = 0;                           // step k is due at t0 + k * stepMs (rebased when the speed changes or after catching up)
    this.beatJob = null;
    // wireNow: the five minutes of tries are the real ones, whatever clock the war has
    this.wireOpts = { url, WebSocket, now: wireNow, setTimeout: st, clearTimeout: ct,
      onOpen: () => this.opened(), onMessage: (b) => this.received(b), onLost: () => this.lost(), onGaveUp: () => this.gaveUp(),
      onFailed: (why) => this.failedTry(why) };
    this.wire = new Wire(this.wireOpts);
  }

  // A line that was stopped (leaving a room, a refusal, a room that is over) is never opened again (web/wire.js). The page keeps one
  // Together for all its rooms, so the next room gets a new line here; the old one is dropped.
  openLine() {
    if (this.wire.stopped) this.wire = new Wire(this.wireOpts);
    this.wire.open();
    this.startBeat();                      // also in the room: the pings of a host that waits come from it (net_idle)
  }

  // ---- how a room is entered ----
  // a new room starts from nothing: nothing of the room before it (welcomed, failed tries, its code, news not read yet) is left
  fresh() {
    this.seated = false;
    this.fails = 0;
    this.room = null;
    this.running = false;
    this.catching = false;
    this.stood = false;
    this.core.netEvents();
  }
  make() {
    this.fresh();
    this.want = { mode: NET.MAKE, code: '', secret: null };
    this.openLine();
  }
  join(code) {
    this.fresh();
    this.want = { mode: NET.JOIN, code: String(code).toUpperCase(), secret: null };
    this.openLine();
  }
  // a page that was reloaded: the code and secret of its room, from the store. false when there is none.
  resume() {
    const raw = this.store && this.store.getItem(KEY);
    if (!raw) return false;
    const r = JSON.parse(raw);
    this.fresh();
    this.room = { code: r.code, secret: unhex(r.secret) };
    this.want = { mode: NET.BACK, code: r.code, secret: this.room.secret };
    this.openLine();
    return true;
  }

  opened() {
    const w = this.want;
    this.core.netMeet({ mode: w.mode, code: w.code, secret: w.secret, language: this.language, fingerprint: this.fingerprint, now: this.now() });
    this.after();
  }

  // a whole message from the relay: the engine reads it, and then the messages, the news and the steps follow
  received(bytes) {
    if (!this.core.netMessage(bytes, this.now())) this.onNews({ kind: 'long', length: bytes.length });
    this.after();
  }

  after() {
    this.flush();
    this.events();
    this.pump();
  }

  // the engine's messages go to the line; a message the line cannot take is one the relay never got: the engine sends it again
  // after coming back, from its own progress
  flush() {
    for (const m of this.core.netOut()) this.wire.send(m);
  }

  events() {
    for (const ev of this.core.netEvents()) {
      if (ev.type === EVENT.NEWS) this.news(ev);
      else if (ev.type === EVENT.DONE) this.onNews({ kind: 'done', seat: ev.seat, code: ev.code, answer: ev.answer, x: ev.x, y: ev.y,
        what: ev.what, unitKind: ev.kind, made: ev.made });
      else if (ev.type === EVENT.FULL) {
        this.onNews({ kind: 'full', length: ev.value });
        this.wire.drop();                  // a message was not kept: the line cannot be trusted, so it is closed and come back
      } else if (ev.type === EVENT.NOSTART) {
        this.leave();                      // this seat cannot play that war: its room is over for it, and a reload does not come back to it
        this.onNews({ kind: 'nostart', value: ev.value });
        return;
      } else if (ev.type === EVENT.LONG) this.onNews({ kind: 'long', length: ev.value });
    }
  }

  news(ev) {
    const N = NET.NEWS;
    switch (ev.code) {
      case N.WELCOME: {
        this.seated = true;
        this.fails = 0;
        if (!this.running) this.wire.settle();   // in the room: the outage is over (in a war it is over when the war has caught up)
        this.room = this.core.netRoom();
        if (this.store) this.store.setItem(KEY, JSON.stringify({ code: this.room.code, secret: hex(this.room.secret) }));
        this.onNews({ kind: 'welcome', code: this.room.code, seat: ev.seat });
        return;
      }
      case N.REFUSED:
        // 15 (the war cannot start now) and 17 (that seat is not silent long enough yet) are soft: the line stays open, as in net/
        if (ev.value === 15 || ev.value === 17) {
          this.onNews({ kind: 'news', news: ev.code, seat: ev.seat, value: ev.value });
          return;
        }
        // 22 (the line reads too slowly) and 24 (it was silent: a computer that slept) end the line, not the room or its war: the relay
        // closes it, and this seat comes back as after any lost line
        if (this.seated && (ev.value === 22 || ev.value === 24)) return;
        this.halt();
        this.forget();
        this.onNews({ kind: 'news', news: ev.code, seat: ev.seat, value: ev.value });
        return;
      case N.ROOM_OVER:
      case N.NOT_SAME:
        this.halt();
        this.forget();
        this.onNews({ kind: 'news', news: ev.code, seat: ev.seat, value: ev.value });
        return;
      case N.STARTED:
        this.catching = false;
        this.startClock();
        this.t0 = this.now();
        break;
      case N.CAUGHT_UP:
        this.wire.settle();
        this.catching = true;
        this.startClock();
        break;
      case N.SPEED:
        this.rebase();
        break;
      default:
        break;
    }
    this.onNews({ kind: 'news', news: ev.code, seat: ev.seat, value: ev.value });
  }

  // ---- the room, before the war ----
  ready(yes) {
    this.core.netReady(yes);
    this.after();
  }
  begin(war) {
    const ok = this.core.netBegin(war);
    this.after();
    return ok;
  }
  // computer takes a slot whose last seat has gone: order 12 (net/ carries it out at its step)
  computerFor(slot, level) {
    return this.order({ code: 12, what: slot, kind: level });
  }
  // a seat that has been silent for the time the relay asks: close it (the relay says so to all, and then the computer may take it)
  closeSeat(seat) {
    const ok = this.core.netCloseSeat(seat, this.now());
    this.after();
    return ok;
  }
  // leaving for good: before the war the seat ends at once; in the war the relay keeps the seat for five minutes. The news that wait
  // belong to the room that was left: they are dropped, so that they are not told in the next one
  leave() {
    this.core.netLeave();
    this.flush();
    this.halt();
    this.forget();
    this.core.netEvents();
  }

  // ---- the war ----
  // The war's orders for the page. Each one goes with the next bundle and is carried out at its step on every machine, so everybody
  // sees it at the same time (the engine's news says who did it). Speed: seat 0 only, and only 1 or 2 here (the engine refuses the rest).
  pause(yes) { return this.order({ code: 8, what: yes ? 1 : 0 }); }
  speed(s) { return this.order({ code: 9, what: s }); }
  giveUp() { return this.order({ code: 10 }); }
  draw(yes) { return this.order({ code: 11, what: yes ? 1 : 0 }); }
  // a look at a place of the map (x, y inside the wall ring): a mark on the partner's map
  look(x, y) { return this.order({ code: 13, x, y }); }
  // the units I have chosen (a mask of my slot's units, see link.h): the partner draws them with a thin ring
  chosen(mask) { return this.order({ code: 14, mask }); }
  // the seconds the war has stood still, for the page's waiting line (0: it goes on)
  waited() { return this.core.netWaited(this.now() >>> 0); }
  // steps a page is behind the newest bundle (coming back: how far the catching up has to go)
  behind() { return this.core.netBehind(); }
  // the report of the war so far (NOXREP01.REP bytes), or null when it could not be kept
  report() { return this.core.report(); }

  // an order (code, mask, what, kind, made, x, y as core/link.h): 1 when it goes with the next bundle
  order(o) {
    return this.core.netOrder(o);
  }

  startClock() {
    this.running = true;
    this.startBeat();
  }
  startBeat() {
    if (!this.beatJob) this.beatJob = this.beat(STEP_MS, () => this.pump());
  }

  // the line is gone: the engine waits (the steps stay due), and the wire tries again on its own
  lost() {
    this.core.netLineLost(this.now());
    if (!this.room) {
      this.halt();
      this.onNews({ kind: 'failed' });
      return;
    }
    this.want = { mode: NET.BACK, code: this.room.code, secret: this.room.secret };
    this.onNews({ kind: 'lost' });
  }

  gaveUp() {
    this.halt();
    this.forget();                         // the relay keeps the seat no longer than the tries lasted
    this.onNews({ kind: 'gave_up' });
  }

  // a try to open the line failed before this seat is in its room. A try that did not open in 8 s (the wire's CONNECT_MS) is given up
  // at once, and after three refusals in a row the page is told the relay cannot be reached: a player waits no longer with no word
  failedTry(why) {
    if (this.seated) return;
    if (why !== 'timeout' && ++this.fails < 3) return;
    this.halt();
    this.onNews({ kind: 'failed' });
  }

  // the step clock: a step is due when its time has come; a step that waits stays due. After coming back the steps are run as the
  // bundles allow, a slice at a time (CATCH_UP_SLICE per beat), and then the clock starts from where the war is.
  pump() {
    if (!this.running) {                   // a room that waits, or a line that is being made: only the pings
      if (this.wire.up) this.idle(this.now());
      return;
    }
    const t = this.now();                  // the war's own time (not wrapped): the due count is taken from it
    let budget = this.catching ? CATCH_UP_SLICE : Infinity;
    while (budget > 0 && (this.catching || this.core.netSteps() < stepsDue(t - this.t0, this.core.netSpeed()))) {
      budget--;
      const r = this.core.netStep(t >>> 0); // the engine's time is 32 bits, as net/ takes it
      if (r === NET.RAN) {
        // after a wait the war goes on from there and does not hurry to where it would have been: the two pages' clocks fall into
        // step with each other, and the lead need only cover the line, not the difference between when the two pages began
        if (this.stood) {
          this.stood = false;
          if (!this.catching) this.t0 = t - (this.core.netSteps() - 1) * stepMsAt(this.core.netSpeed());
        }
        this.events();                     // the answers and news of this step go out now, not at the next message
        if (this.running) this.onStep();   // the page reads what the step did (the core's events, the hand) before the next one
        if (!this.running) break;
        continue;
      }
      if (r === NET.WAITING) {
        this.stood = true;
        if (this.catching) {
          this.catching = false;
          this.rebase();
        }
        break;
      }
      this.running = false;                // stopped: no war, or it is over
      this.events();                       // the step may have said why (the sums differ): the page is told
      break;
    }
    this.idle(t);
  }

  idle(t) {
    this.core.netIdle(t >>> 0);
    this.flush();
  }

  // the clock starts where the war is now: step k is due at now plus the steps the war has run
  rebase() {
    this.t0 = this.now() - this.core.netSteps() * stepMsAt(this.core.netSpeed());
  }

  halt() {
    this.running = false;
    this.wire.stop();
    if (this.beatJob) this.beatJob.stop();
    this.beatJob = null;
  }

  forget() {
    if (this.store) this.store.removeItem(KEY);
  }
}
