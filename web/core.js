// The rules core in the browser (or in node). All state is read straight out of the core's memory.
import { ROSTER, WASM } from './built/data.js';

export const NONE = 255, BLD = 0x80;
export const DRAW = 0xFE;                  // the winner of a free war both sides lost their last building in, in one tick
export const ORDER = { STOP: 0, MOVE: 1, ATTACK: 2 };
export const EV = { STEP: 1, SHOT: 2, DIE: 3, BLD: 4, BORN: 5, GROUND: 6, BIG: 7, SAY: 8, DOWN: 9, BLOW: 10, MINE: 11 };
// the campaign, as core/mission.h has them (the numbers are in the mission files)
export const MF = { COMPUTER: 1, THIRD: 2 };
export const MC = { TIME: 1, HELIUM: 2, SAND: 3, GONE: 4, AT: 5, NO_HOUSES: 6, NO_FIGHTERS: 7, FREE: 8, STAND: 9, HOUSES: 10, UNITS: 11 };
export const MO = { END: 0, UNIT: 1, HOUSE: 2, RAISE: 3, GO: 4, HUNT: 5, SAY: 6, COMPUTER: 7, STONE: 8, WAIT: 9, DUST: 10, RICH: 11, MARCH: 12 };
export const GONE = 0xFE;
export const GROUND = { DUST: 0, SAND: 1, DARK: 2, ROCK: 3, BOULDER: 4, RIM: 5, ICE: 6 };
// u_dir: the step a unit took last: 0 east, 1 south-east, 2 south ... 7 north-east
export const DX = [1, 1, 0, -1, -1, -1, 0, 1], DY = [0, 1, 1, 1, 0, -1, -1, -1];

const bytes = (s) => (typeof Buffer !== 'undefined' ? Buffer.from(s, 'base64') : Uint8Array.from(atob(s), (c) => c.charCodeAt(0)));

export async function loadCore() {
  const { instance } = await WebAssembly.instantiate(bytes(WASM), {});
  const e = instance.exports, mem = e.memory.buffer;
  const u8 = (name, n) => new Uint8Array(mem, e[name].value, n);
  const u16 = (name, n) => new Uint16Array(mem, e[name].value, n);
  const u32 = (name, n) => new Uint32Array(mem, e[name].value, n);
  const [W, UPS, BPS, NUNITS, NBLDS, EVENTS, SUN_ROWS, SUN_LOOP, FS, LOADS, START_SAND, GLASS_CHG, DRIVER_CHG] = u16('web_size', 13);
  const U = 2 * UPS, B = 2 * BPS, T = W * W;
  const c = { W, UPS, BPS, U, B, T, NUNITS, NBLDS, SUN_ROWS, SUN_LOOP, FS, LOADS, START_SAND, GLASS_CHG, DRIVER_CHG, roster: ROSTER };
  for (const n of 'kind x y dir hp mode wake tgt kills load cell job dark'.split(' ')) c['u_' + n] = u8('u_' + n, U);
  for (const n of 'kind x y hp left qn qk ql chg fx fy'.split(' ')) c['b_' + n] = u8('b_' + n, B);
  for (const n of ['m_ground', 'm_occ', 'm_amt']) c[n] = u8(n, T);
  c.s_fog = [u8('s_fog', 512).subarray(0, 256), u8('s_fog', 512).subarray(256)];
  c.s_sig = u8('s_sig', 256);
  c.g_sand = u16('g_sand', 2);
  c.g_he4 = u16('g_he4', 2);          // helium in quarters
  c.g_made = u8('g_made', 2);
  c.g_used = u8('g_used', 2);
  c.g_side = u8('g_side', 2);
  c.g_nb = u8('g_nb', 2);
  c.g_mission = u8('g_mission', 1);   // 1 while a mission is on
  c.g_limit = u16('g_limit', 1);      // seconds of the clock, 0: none
  c.g_tag = u8('g_tag', 8);           // unit, NOX_BLD | house, NOX_NONE: not come yet, GONE: lost
  c.g_won = u8('g_won', 1);
  const progA = u16('web_prog_a', 1), progB = u16('web_prog_b', 1);
  const front = u8('g_front', 1), nev = u8('g_nev', 1), ev = u8('g_ev', EVENTS * 4), map = u8('web_map', 256);

  // ---- questions ----
  c.tile = (x, y) => y * W + x;
  c.cell = (x, y) => ((y >> FS) << 4) | (x >> FS);
  c.slotOfUnit = (u) => (u >= UPS ? 1 : 0);
  c.slotOfBuilding = (b) => (b >= BPS ? 1 : 0);
  c.front = () => front[0];
  c.dark = (y) => ((front[0] + y - W) & 255) < SUN_ROWS;
  c.fog = (slot, x, y) => c.s_fog[slot][c.cell(x, y)];    // 0 never seen, 1 seen once, 2 and more: seen now
  c.events = () => { const out = []; for (let i = 0; i < nev[0]; i++) out.push({ what: ev[4 * i], a: ev[4 * i + 1], b: ev[4 * i + 2], c: ev[4 * i + 3] }); return out; };
  c.ground = (t) => c.m_ground[t] & 7;
  c.ticks = () => e.nox_ticks();
  c.checksum = () => e.nox_checksum();
  c.winner = () => { const w = e.nox_winner(); return w === NONE ? null : w; };   // a side number or null

  // ---- deeds ----
  // me: the slot the player plays (0 or 1; the computer takes the other). Missions and the menu's wars are me 0.
  c.trial = ({ a = 0, b = 1, map: m = 0, front: f = 0, seed = 1, watch = false, me = 0 }) => {
    if (typeof m === 'number') e.web_take_map(m); else for (let i = 0; i < 256; i++) map[i] = m.charCodeAt(i);
    return e.web_trial_as(a, b, f, seed, watch ? 1 : 0, me ? 1 : 0);   // 0 when the war starts; else the core's refusal (the same side twice)
  };
  c.start = (letters, a, b, f, seed) => { for (let i = 0; i < 256; i++) map[i] = letters.charCodeAt(i); e.nox_start(e.web_map.value, a, b, f, seed); };
  c.tick = () => e.nox_tick();
  c.putUnit = (kind, x, y) => e.nox_put_unit(kind, x, y);
  c.putBuilding = (kind, x, y) => e.nox_put_bld(kind, x, y);
  c.order = (unit, order, x, y) => e.nox_order(unit, order, x, y);
  c.hit = (unit, target) => e.nox_hit(unit, target);       // target: unit number, or BLD | building number
  c.canBuild = (kind, x, y) => !!e.nox_can_build(kind, x, y);
  c.build = (kind, x, y) => { const b = e.nox_build(kind, x, y); return b === NONE ? null : b; };
  c.make = (building, kind) => !!e.nox_make(building, kind);
  c.field = (building, x, y) => e.nox_field(building, x, y);
  c.fire = (building, x, y) => !!e.nox_fire(building, x, y);
  c.computer = (slot) => e.nox_computer(slot);
  c.level = (slot, level) => e.nox_level(slot, level);          // 0 easy, 1 normal, 2 hard (after the start)

  // ---- saved games: the core writes its bytes into web_io; a copy goes out, and bytes come in for a load ----
  // save(missionNumber): a copy of the war as bytes, or null when it cannot be saved. missionNumber: the mission's
  // number (missionIndex), or null for a free war. load(bytes, missionNumber): NOX_SAVE_OK (0) or a code of core/save.h.
  const io = u8('web_io', 16384);
  c.save = (missionNumber = null) => {
    e.web_save_mission(missionNumber === null ? 255 : missionNumber);
    const n = e.web_save();
    return n ? io.slice(0, n) : null;
  };
  c.load = (bytes, missionNumber = null) => {
    io.set(bytes.subarray(0, 16384), 0);
    return e.web_load(Math.min(bytes.length, 16384), missionNumber === null ? 255 : missionNumber);
  };

  // ---- the campaign ----
  c.missions = 18;                                              // by side * 6 + number - 1
  c.missionMade = (n) => !!e.web_msn_made(n);
  c.mission = (n, seed) => e.web_mission(n, seed) === 0;        // starts it; false when it does not start
  c.goal = (n, da) => {                                         // the goal line of mission n, English or Danish
    const p = e.web_goal(n, da ? 1 : 0);
    if (!p) return '';
    const mem = new Uint8Array(e.memory.buffer);
    let q = p;
    while (mem[q]) q++;
    return new TextDecoder().decode(mem.subarray(p, q));
  };
  c.words = (n, k) => {                                         // word k of mission n: k 0 task, 1 won, 2 lost, then the timetable
    const p = e.web_word(n, k);
    if (!p) return null;
    const mem = new Uint8Array(e.memory.buffer);
    let q = p;
    while (mem[q]) q++;
    return new TextDecoder().decode(mem.subarray(p, q));
  };
  // the places of the win line of mission n: [{x, y, r}] (the way out or the goal; r tiles round it)
  c.winPlaces = (n) => {
    const k = e.web_win_places(n), out = [];
    for (let i = 0; i < k; i++) out.push({ x: e.web_win_get(i, 0), y: e.web_win_get(i, 1), r: e.web_win_get(i, 2) });
    return out;
  };
  // the places of the lose line of mission n (red on the map and the small map): [{x, y, r}]
  c.losePlaces = (n) => {
    const k = e.web_lose_places(n), out = [];
    for (let i = 0; i < k; i++) out.push({ x: e.web_lose_get(i, 0), y: e.web_lose_get(i, 1), r: e.web_lose_get(i, 2) });
    return out;
  };
  // the looks the goal must hold before the war is won (0: a mission that is not a hold); the clock says "hold out" then
  c.holds = (n) => e.web_hold(n);
  c.mayBuild = (kind) => !!e.nox_may_build(kind);
  c.mayMake = (kind) => !!e.nox_may_make(kind);
  c.hidden = (u) => !!e.web_hidden(u);
  c.limit = () => c.g_limit[0];
  // how far a lost mission is (web/glue.c): null, or { kind: 1 helium a of b | 2 to destroy a | 3 time missing a seconds, a, b }
  c.progress = (n) => {
    const k = e.web_progress(n);
    return k ? { kind: k, a: progA[0], b: progB[0] } : null;
  };
  // ---- one way out for the orders (docs/MULTIPLAYER.md): a war alone runs through net/ with one seat and lead 0 ----
  // netAlone(me, front): the war starts (its page calls trial, mission or load first); me: the player's slot.
  // netOrder({code, mask, what, kind, made, x, y}): the order goes with the next step; false when not taken now.
  // netStep(ms): one step if it is due; returns the engine's answer (1 ran, 0 waiting, 2 stopped). netEvents(): what came since.
  const ord = u8('web_ord', 11), evBuf = u8('web_ev', 256 * 12);
  const evHead = u16('web_ev_head', 1), evTail = u16('web_ev_tail', 1), evLost = u16('web_ev_lost', 1);
  c.netAlone = (me, front) => !!e.web_net_alone(me, front);
  c.netOrder = (o) => {
    ord[0] = o.code;
    for (let i = 0; i < 5; i++) ord[1 + i] = (o.mask && o.mask[i]) || 0;
    ord[6] = o.what || 0; ord[7] = o.kind || 0; ord[8] = o.made || 0; ord[9] = o.x || 0; ord[10] = o.y || 0;
    return !!e.web_net_order();
  };
  c.netStep = (ms) => e.web_net_step(ms);
  c.netPaused = () => !!e.web_net_paused();
  c.netSetLead = (n) => e.web_net_lead(n);     // tests only: the lead of the alone war (web/glue.c)
  c.netSpeed = () => e.web_net_speed();
  c.netSteps = () => e.web_net_steps();
  c.netLost = () => evLost[0];
  // the news and the answers since the last call, oldest first; a record is {type, seat, code, answer, x, y, what, kind, made, value}
  c.netEvents = () => {
    const out = [];
    while (evTail[0] !== evHead[0]) {
      const p = (evTail[0] % 256) * 12;
      out.push({ type: evBuf[p], seat: evBuf[p + 1], code: evBuf[p + 2], answer: evBuf[p + 3], x: evBuf[p + 4], y: evBuf[p + 5],
        what: evBuf[p + 6], kind: evBuf[p + 7], made: evBuf[p + 8], value: evBuf[p + 9] | (evBuf[p + 10] << 8) });
      evTail[0]++;
    }
    return out;
  };

  // ---- together (web/glue.c, docs/MULTIPLAYER.md): a war with two people through net/ and the relay. The page moves whole messages:
  // netMessage in, netOut out (after every call, the messages are taken away); the events of the engine come with netEvents.
  const inBuf = u8('web_in', 16448), outBuf = u8('web_out', 65536);
  const outUsed = u32('web_out_used', 1), outFull = u32('web_out_full', 1);
  const codeBuf = u8('web_code', 6), secretBuf = u8('web_secret', 16), roomBuf = u8('web_room', 22);
  c.checksum32 = () => e.nox_checksum32() >>> 0;      // the sum that goes with the bundles (all of the save's list)
  c.fingerprint = () => e.web_fingerprint() >>> 0;    // the rules' print: the relay refuses another one
  // netMeet({mode, code, secret, language, fingerprint, now}): NET.MAKE, NET.JOIN or NET.BACK; code: 6 letters (join, come back);
  // secret: 16 bytes (come back). The hello goes into the outgoing messages.
  c.netMeet = ({ mode, code = '', secret = null, language = 0, fingerprint = c.fingerprint(), now = 0 }) => {
    for (let i = 0; i < 6; i++) codeBuf[i] = code.charCodeAt(i) || 0;
    for (let i = 0; i < 16; i++) secretBuf[i] = (secret && secret[i]) || 0;
    e.web_net_meet(mode, language ? 1 : 0, fingerprint >>> 0, now >>> 0);
  };
  // a message from the relay (a Uint8Array, type byte first); false when it is longer than the page can give the engine
  c.netMessage = (bytes, now) => {
    if (bytes.length > 16448) return false;
    inBuf.set(bytes, 0);
    e.web_net_message(bytes.length, now >>> 0);
    return true;
  };
  // the messages the engine sent since the last call, as Uint8Arrays (copies); the buffer is emptied
  c.netOut = () => {
    const n = outUsed[0], out = [];
    let p = 0;
    while (p < n) {
      const len = outBuf[p] | (outBuf[p + 1] << 8);
      out.push(outBuf.slice(p + 2, p + 2 + len));
      p += 2 + len;
    }
    outUsed[0] = 0;
    return out;
  };
  c.netOutFull = () => outFull[0];                    // messages not kept since the war began (the events say so too)
  c.netLineLost = (now) => e.web_net_line_lost(now >>> 0);
  c.netReady = (yes) => e.web_net_ready(yes ? 1 : 0);
  // netBegin({war, map, side0, side1, slot0, slot1, level}): seat 0 starts the war; the relay draws the seed and the places
  c.netBegin = ({ war, map = 0, side0 = 0, side1 = 1, slot0 = 0, slot1 = 1, level = 1 }) =>
    !!e.web_net_begin(war, map, side0, side1, slot0, slot1, level);
  c.netLeave = () => e.web_net_leave();
  c.netIdle = (now) => e.web_net_idle(now >>> 0);
  c.netCloseSeat = (seat, now) => !!e.web_net_close(seat, now >>> 0);
  // the room's code and this seat's secret, after the welcome: {code: 6 letters, secret: Uint8Array(16)}
  c.netRoom = () => {
    e.web_net_room();
    let code = '';
    for (let i = 0; i < 6; i++) code += String.fromCharCode(roomBuf[i]);
    return { code, secret: roomBuf.slice(6, 22) };
  };
  c.netMe = () => e.web_net_me();
  c.netMySlot = () => e.web_net_slot();
  c.netBehind = () => e.web_net_behind_now();
  c.netWaited = (now) => e.web_net_waited(now >>> 0);
  c.netLeadNow = () => e.web_net_lead_now();
  // the settings the war began with (from the start message): {war, map, side0, side1, level}; null before a war
  c.netWar = () => (e.web_net_war_get(2) === 0 && e.web_net_war_get(3) === 0) ? null   // two sides of a war are never the same: 0 and 0 is none
    : { war: e.web_net_war_get(0), map: e.web_net_war_get(1), side0: e.web_net_war_get(2), side1: e.web_net_war_get(3), level: e.web_net_war_get(4) };
  // a letter of trial map n (0 to 7), i from 0 to 255: the map's ground as core/maps/README.md has it
  c.mapLetter = (n, i) => e.web_map_letter(n, i);
  // the report of the war so far (NOXREP01.REP, net/report.c): a copy of its bytes, or null when a record did not fit (1 MB)
  const rep = u8('web_rep', 1048576), chosen = u8('web_chosen', 10);
  c.report = () => {
    const n = e.web_report();
    return n ? rep.slice(0, n) : null;
  };
  // a report played again in a fresh core (tests and the page's check): reportLoad, then filmBegin with its length and the rules' print;
  // filmStep gives 1 for a step run, 0 at its end, and filmBad then 1 (a sum is not ours) or 2 (the file is broken)
  c.reportLoad = (bytes) => rep.set(bytes.subarray(0, 1048576), 0);
  c.filmBegin = (n, fingerprint = c.fingerprint()) => !!e.web_film_begin(n, fingerprint >>> 0);
  c.filmStep = () => !!e.web_film_step();
  c.filmBad = () => e.web_film_bad();
  // the units a seat has chosen (its own slot's mask, 5 bytes), as its last LINK_CHOSEN took: a copy
  c.netChosen = (seat) => chosen.slice(5 * (seat ? 1 : 0), 5 * (seat ? 1 : 0) + 5);
  return c;
}

// The engine's answers and news (net/net.h): NET.RAN etc. are what netStep gives; the events have a type: EVENT.DONE (an order has had
// its step), EVENT.NEWS (the engine's news, code = NEWS.*), EVENT.FULL (an outgoing message did not fit), EVENT.NOSTART (the war did not
// start: value the core's code), EVENT.LONG (an incoming message was too long).
export const NET = {
  MAKE: 1, JOIN: 2, BACK: 3,
  RAN: 1, WAITING: 0, STOPPED: 2,
  WAR_DUEL: 0, WAR_SHARED: 1,
  NEWS: { WELCOME: 1, REFUSED: 2, JOINED: 3, READY: 4, GONE: 5, BACK: 6, CLOSED: 7, ROOM_OVER: 8, STARTED: 9, PAUSE: 10, SPEED: 11,
    GAVE_UP: 12, DRAW: 13, COMPUTER: 14, NOT_SAME: 15, BAD_MESSAGE: 16, CAUGHT_UP: 17 },
  EVENT: { DONE: 1, NEWS: 2, FULL: 3, NOSTART: 4, LONG: 5 },
};
