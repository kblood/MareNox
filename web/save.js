// Saved games on the page: a record is one text (JSON), kept in the browser's storage or in a file.
// The war itself is the core's bytes (core/save.h), kept as base64; the page adds what it knows (the mission, the words
// on the map, the level, the speed, the counts) and the time. No rules here.
//
//   const text = encodeRecord(fields, war);        war: Uint8Array from core.save(); fields: see below
//   const r = decodeRecord(text, sizes);           {rec, war} or {error: 'short' | 'not' | 'version' | 'sizes' | 'damaged' | 'other'}
//   putSave(storage, KEY_MANUAL, text); getSave(storage, KEY_MANUAL)
//
// The check is the core's own (core/save.c): the head, then the two sums over all bytes before the last two. It is made
// here before the page gives the war to the core, so a damaged file never replaces the war on the screen.

export const VERSION = 1;
export const KEY_MANUAL = 'mare-nox.save.v1';
export const KEY_AUTO = 'mare-nox.save.auto.v1';
export const KEY_LEVEL = 'mare-nox.level.v1';
export const KEY_LANG = 'mare-nox.lang.v1';      // 'en' or 'da': the words of the page, kept between visits
export const AUTO_MS = 120000;        // a save by itself every two minutes, and when the page is hidden

const HEAD = 9;
const MAGIC = [77, 78, 79, 88];        // M N O X
const SIDES = 3;                       // the Quorum, the Mandate, the Remnant (web/campaign.js)
const MISSIONS = 6;                    // per side

// The core's check over the first n bytes: ck1 starts at 1 and adds every byte, ck2 adds ck1 after every byte.
export function warCheck(bytes, n = bytes.length) {
  let a = 1, c = 0;
  for (let i = 0; i < n; i++) {
    a = (a + bytes[i]) & 255;
    c = (c + a) & 255;
  }
  return [a, c];
}

// null when the war's bytes are as the core wrote them; else a code. sizes: {ws, ups, bps} of this core (ws: log2 of the map's width).
export function checkWar(war, sizes) {
  if (!war || war.length < HEAD + 2) return 'short';
  for (let i = 0; i < 4; i++) if (war[i] !== MAGIC[i]) return 'not';
  if (war[4] !== VERSION) return 'version';
  if (war[5] !== sizes.ws || war[6] !== sizes.ups || war[7] !== sizes.bps) return 'sizes';
  const n = war.length;
  const [a, c] = warCheck(war, n - 2);
  if (war[n - 2] !== a || war[n - 1] !== c) return 'damaged';
  return null;
}

function toBase64(bytes) {
  let s = '';
  for (let i = 0; i < bytes.length; i += 8192) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 8192));
  return btoa(s);
}

function fromBase64(text) {
  const s = atob(text);
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

// fields: { when (ms), kind: 'mission' | 'free', mission: {side, k} | null, me (the player's slot, 0 or 1), trial: {a, b, map, seed, watch},
//           lang, level, speed, made, taskLeft, battleUntil, words: {items, shown, left} }
export function encodeRecord(fields, war) {
  const rec = { v: VERSION, ...fields, when: new Date(fields.when || Date.now()).toISOString(), war: toBase64(war) };
  return JSON.stringify(rec);
}

// a mission's side and number as the page can name them (the war's check does not cover them)
export function missionOk(m) {
  return !!m && Number.isInteger(m.side) && Number.isInteger(m.k) && m.side >= 0 && m.side < SIDES && m.k >= 0 && m.k < MISSIONS;
}

// the record of a text: {rec, war} when it is a whole save, else {error}. Nothing is changed in the war here.
export function decodeRecord(text, sizes) {
  let rec;
  try {
    rec = JSON.parse(String(text));
  } catch (e) {
    return { error: 'not' };
  }
  if (!rec || typeof rec !== 'object' || typeof rec.war !== 'string') return { error: 'not' };
  if (rec.v !== VERSION) return { error: 'version' };
  let war;
  try {
    war = fromBase64(rec.war);
  } catch (e) {
    return { error: 'damaged' };
  }
  const bad = checkWar(war, sizes);
  if (bad) return { error: bad };
  if (!(rec.kind === 'free' || rec.kind === 'mission')) return { error: 'damaged' };
  if (rec.kind === 'mission' && !missionOk(rec.mission)) return { error: 'damaged' };
  if (!(Date.parse(rec.when) > 0)) return { error: 'damaged' };
  if (!fieldsOk(rec)) return { error: 'damaged' };
  // the war's head names its mission (core/save.c: the mission's number + 1, 0 for a free war): another one is refused
  const named = rec.kind === 'mission' ? rec.mission.side * MISSIONS + rec.mission.k + 1 : 0;
  if (war[8] !== named) return { error: 'other' };
  delete rec.war;
  return { rec, war };
}

// the page's own fields as the page writes them: a trial's sides and map, a level, a seed. A tampered record is refused.
function fieldsOk(rec) {
  const int = (v, lo, hi) => Number.isInteger(v) && v >= lo && v <= hi;
  if (!int(rec.level, 0, 2) || !int(rec.seed, 0, 65535)) return false;
  if (rec.me !== undefined && !int(rec.me, 0, 1)) return false;     // the player's slot; a save of 0.2 has none (0)
  if (rec.kind === 'free' && !(int(rec.a, 0, SIDES - 1) && int(rec.b, 0, SIDES - 1) && int(rec.map, 0, 7))) return false;
  return true;
}

// the storage: an object with getItem and setItem, or null; a storage that throws is taken as none
export function putSave(storage, key, text) {
  if (!storage) return false;
  try {
    storage.setItem(key, text);
    return true;
  } catch (e) {
    return false;
  }
}

export function getSave(storage, key) {
  if (!storage) return null;
  try {
    const v = storage.getItem(key);
    return v ? String(v) : null;
  } catch (e) {
    return null;
  }
}

// The autosave is one slot for all the tabs of the browser. A tab writes it when the slot holds its own war (the record's
// `session` is the tab's), when the slot holds no record, or when the record is older than STALE_MS (its tab has not saved
// for a while: closed, or idle), or when its page has said that it was left (releaseAutosave). Another open tab's war is kept, and the page says so (web/main.js).
// A record without a session (the page before this rule) counts as another tab's, until it is stale.
export const STALE_MS = AUTO_MS * 2.5;

export function mayAutosave(text, session, now) {
  if (!text) return true;
  let rec = null;
  try { rec = JSON.parse(text); } catch (e) { return true; }     // not a record: nothing of a war to keep
  if (!rec || typeof rec !== 'object') return true;
  if (rec.session === session || rec.left === true) return true;
  const when = Date.parse(rec.when);
  if (!(when > 0)) return true;
  return now - when > STALE_MS;
}

// The tab's id for the autosave. A reload or a back/forward step is the same tab, so it keeps the id the tab's
// session has. Any other page load (a new tab, a duplicated tab, a link opened in a new tab) gets a new id: a browser
// copies sessionStorage into a duplicate, and two tabs with one id would take turns over one autosave slot.
// navType is the page's navigation type ('navigate', 'reload', 'back_forward', or '' when unknown).
export function pageTabId(storage, navType, makeId) {
  const KEY = 'mare-nox.tab.v1';
  const fresh = () => makeId();
  if (!storage) return fresh();
  let kept = null;
  try { kept = storage.getItem(KEY); } catch (e) { return fresh(); }
  const same = navType === 'reload' || navType === 'back_forward';
  if (kept && same) return String(kept);
  const id = fresh();
  try { storage.setItem(KEY, id); } catch (e) { /* the id still serves this page */ }
  return id;
}

// A tab whose war has ended drops the autosave that is its own: the war is over, nothing of it is to continue, and
// another tab's war is never touched. Returns true when the slot was cleared.
export function dropOwnAutosave(storage, key, session) {
  if (!storage) return false;
  const text = getSave(storage, key);
  if (!text) return false;
  let rec = null;
  try { rec = JSON.parse(text); } catch (e) { return false; }
  if (!rec || typeof rec !== 'object' || rec.session !== session) return false;
  try { storage.removeItem(key); } catch (e) { return false; }
  return true;
}

// A page that is left marks its own autosave: the war is still there to continue, but no open tab holds the slot. Without
// the mark, leaving the game and coming back in the same tab (a new id, see pageTabId) blocked the autosave until STALE_MS.
export function releaseAutosave(storage, key, session) {
  const text = getSave(storage, key);
  if (!text) return false;
  let rec = null;
  try { rec = JSON.parse(text); } catch (e) { return false; }
  if (!rec || typeof rec !== 'object' || rec.session !== session) return false;
  rec.left = true;
  return putSave(storage, key, JSON.stringify(rec));
}

// the newest of the saves that are there: [{key, text, when}], newest first
export function newestSaves(storage, keys = [KEY_MANUAL, KEY_AUTO]) {
  const out = [];
  for (const key of keys) {
    const text = getSave(storage, key);
    if (!text) continue;
    let when = 0, rec = null;
    try { rec = JSON.parse(text); when = Date.parse(rec.when) || 0; } catch (e) { rec = null; }
    if (!rec || typeof rec !== 'object') continue;      // not a record: nothing to show or to continue
    out.push({ key, text, when });
  }
  return out.sort((a, b) => b.when - a.when);
}
