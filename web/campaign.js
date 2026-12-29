// The campaign on the web: the three sides of six missions, the progress (kept in localStorage when the browser lets us,
// else for this visit), the words of a war (a queue, one line of words on the map at a time) and the page's look for them.
// No rules here: the rules are the core's (web/core.js). The order and the ending are those of pc/game.c.
//
//   const progress = createProgress(storageOrNull());
//   progress.markWon(0, 2);                      // side 0 (Quorum), mission 3
//   progress.reached(0, 3, true)                 // may it be played now?
//
// The names of the missions are those of docs/missions/*.md (English / Danish).

export const SIDES = ['quorum', 'mandate', 'remnant'];
export const KEY = 'mare-nox.campaign.v1';
export const MISSIONS = 6;
export const WORDS = { TASK: 0, WON: 1, LOST: 2 };          // the first numbers of a mission's words; then NOX_MO_SAY numbers

// the six missions of each side: English and Danish name
export const NAMES = [
  [
    { en: 'The core lands', da: 'Kernen lander' },
    { en: 'The dark sand', da: 'Det mørke sand' },
    { en: 'The shaft under the rim', da: 'Skakten under randen' },
    { en: 'The night of the masts', da: 'Mastenes nat' },
    { en: 'The invoice', da: 'Regningen' },
    { en: 'The vote', da: 'Afstemningen' },
  ],
  [
    { en: 'The First Lot', da: 'Første lod' },
    { en: 'The Refinery Holds', da: 'Raffinaderiet holder' },
    { en: 'The Eye on the Rim', da: 'Øjet i randen' },
    { en: 'The Night of the Masts', da: 'Mastenes nat' },
    { en: 'Ortiz Out', da: 'Ud med Ortiz' },
    { en: 'The Switch', da: 'Afbryderen' },
  ],
  [
    { en: 'The gate', da: 'Porten' },
    { en: 'The dark sand', da: 'Det mørke sand' },
    { en: 'The last pad', da: 'Sidste Plads' },
    { en: 'The masts field', da: 'Mastefeltet' },
    { en: 'The invoice', da: 'Fakturaen' },
    { en: 'The ring', da: 'Ringen' },
  ],
];

// the number of a mission in core/missions.h: side * 6 + k, k 0..5
export function missionIndex(side, k) { return side * MISSIONS + k; }

// "quorum-1" -> { side: 0, k: 0 }; anything else -> null
export function parseMission(name) {
  const m = /^(quorum|mandate|remnant)-([1-6])$/.exec(String(name || ''));
  if (!m) return null;
  return { side: SIDES.indexOf(m[1]), k: Number(m[2]) - 1 };
}

export function sceneOf(side, k) { return SIDES[side] + '-' + (k + 1); }

// the words of a war in the language: word number n (0 task, 1 won, 2 lost, 2a + n for a NOX_MO_SAY), the core has English, Danish pairs
export function wordSlot(n, lang) { return 2 * n + (lang === 'da' ? 1 : 0); }

// the three lines of a text ('|' between them); the empty ones dropped
export function linesOf(text) {
  if (!text) return [];
  return String(text).split('|').map((s) => s.trim()).filter((s) => s.length > 0);
}

// The progress of the campaign. storage: an object with getItem and setItem (localStorage), or null: then it lives for this visit.
// A storage that throws (file:// or a private window) is taken as none.
export function createProgress(storage = null, key = KEY) {
  let data = { won: {}, intro: false, openAll: false };
  let kept = false;
  const read = () => {
    if (!storage) return;
    try {
      const raw = storage.getItem(key);
      if (raw) {
        const d = JSON.parse(raw);
        if (d && typeof d === 'object') {
          data = { won: d.won && typeof d.won === 'object' ? d.won : {}, intro: !!d.intro, openAll: !!d.openAll };
        }
      }
      kept = true;
    } catch (e) {
      kept = false;
    }
  };
  // another page on the same storage (a second tab) may have written since this one read it: what it won or saw stays
  const merge = () => {
    try {
      const raw = storage.getItem(key);
      const d = raw ? JSON.parse(raw) : null;
      if (!d || typeof d !== 'object') return;
      if (d.won && typeof d.won === 'object') {
        for (const name of Object.keys(d.won)) data.won[name] = data.won[name] || !!d.won[name];
      }
      if (d.intro) data.intro = true;
      if (d.openAll) data.openAll = true;     // "open all" in another tab stays
    } catch (e) {
      // a damaged entry is written over
    }
  };
  const save = (fresh = false) => {
    if (!storage) return;
    try {
      if (!fresh) merge();
      storage.setItem(key, JSON.stringify(data));
      kept = true;
    } catch (e) {
      kept = false;
    }
  };
  read();
  const name = (side, k) => SIDES[side] + '-' + (k + 1);
  return {
    // true when the progress is written to the browser's storage (false: it lives for this visit only)
    get kept() { return kept; },
    won(side, k) { return !!data.won[name(side, k)]; },
    // a mission is open when the one before it or it is won (pc/game.c), or everything is open
    reached(side, k, made = true) {
      if (!made) return false;
      if (data.openAll || k === 0) return true;
      return this.won(side, k - 1) || this.won(side, k);
    },
    markWon(side, k) {
      data.won[name(side, k)] = true;
      save();
    },
    get introSeen() { return data.intro; },
    setIntroSeen() { data.intro = true; save(); },
    get openAll() { return data.openAll; },
    setOpenAll(v) { data.openAll = !!v; save(); },
    // how many of a side's six are won
    count(side) {
      let n = 0;
      for (let k = 0; k < MISSIONS; k++) if (this.won(side, k)) n++;
      return n;
    },
    // the hidden ending: the sixth mission of all three sides is won (pc/game.c)
    hiddenEnding() {
      return [0, 1, 2].every((s) => this.won(s, MISSIONS - 1));
    },
    // the next mission after a win: its side and number, or null after the sixth
    next(side, k) { return k + 1 < MISSIONS ? { side, k: k + 1 } : null; },
    reset() { data = { won: {}, intro: false, openAll: false }; save(true); },
  };
}

// The words of a war, one at a time: each line stays for a while (its length: about 6.7 characters a second, 5 to 14 seconds),
// and the next one waits. tick(n) moves on n ticks of the core (a tenth of a second each).
export function holdTicks(text) {
  const len = String(text || '').length;
  return Math.max(50, Math.min(140, Math.round(len * 1.5)));
}

export function createWordQueue({ show = null } = {}) {
  const items = [];
  let shown = null;
  let left = 0;
  const set = (text) => {
    shown = text;
    if (show) show(text);
  };
  const advance = () => {
    if (items.length) {
      const text = items.shift();
      left = holdTicks(text);
      set(text);
    } else if (shown !== null) {
      set(null);
    }
  };
  return {
    push(text) {
      if (!text) return;
      items.push(String(text));
      if (shown === null) advance();
    },
    tick(n = 1) {
      for (let i = 0; i < n; i++) {
        if (shown === null) {
          if (items.length) advance();
          continue;
        }
        left--;
        if (left <= 0) advance();
      }
      return shown;
    },
    current() { return shown; },
    queued() { return items.length; },
    // the words as they are now, for a saved game; restore puts them back (and shows the line on the map)
    state() { return { items: items.slice(), shown, left }; },
    restore(st) {
      items.length = 0;
      for (const text of (st && Array.isArray(st.items) ? st.items : [])) items.push(String(text));
      shown = st && typeof st.shown === 'string' ? st.shown : null;
      left = st && Number.isFinite(st.left) ? Math.max(0, st.left | 0) : 0;
      if (show) show(shown);
    },
    clear() {
      items.length = 0;
      left = 0;
      if (shown !== null) set(null);
    },
  };
}

// a random seed of the war: never the same twice in a row (restart keeps the seed new)
export function newSeed(prev = 0, rnd = Math.random) {
  for (let n = 0; n < 8; n++) {
    const s = 1 + Math.floor(rnd() * 65534);
    if (s !== prev) return s;
  }
  return prev === 1 ? 2 : 1;
}

// The page's own look for the campaign, the strip of words and the task box: added once, next to the panel's style.
export const CAMPAIGN_CSS = `
.cmp-strip{position:absolute;left:50%;bottom:64px;transform:translateX(-50%);max-width:min(92%,640px);
  background:rgba(11,15,20,.86);color:#ffe9b8;border:1px solid #c9a24a;padding:8px 14px;font:16px/1.35 sans-serif;
  text-align:center;pointer-events:none;z-index:6}
.cmp-strip:empty{display:none}
.cmp-strip.off{display:none}
.menu-logo{display:block;width:512px;max-width:100%;height:auto;margin:0 auto 12px;image-rendering:pixelated;image-rendering:crisp-edges}
.game-save-note{font-size:14px;opacity:.8;margin-left:8px}
.cmp-strip p{margin:2px 0}
.cmp-goal{position:absolute;left:10px;top:44px;max-width:min(88%,460px);color:#ffe9b8;font:14px/1.3 sans-serif;text-shadow:0 0 3px #000;pointer-events:none}
.cmp-goal.off{display:none}
.cmp-task{position:absolute;left:10px;top:66px;max-width:min(88%,460px);background:rgba(11,15,20,.9);color:#d8e6f0;
  border-left:4px solid #5cc45a;padding:8px 12px;font:14px/1.35 sans-serif;z-index:6}
.cmp-task p{margin:2px 0}
.cmp-task.off{display:none}
.cmp-list{display:flex;flex-direction:column;gap:6px;min-width:300px}
.cmp-row{display:flex;justify-content:space-between;gap:12px}
.cmp-row small{opacity:.75}
.cmp-small{font-size:14px;opacity:.7;margin-top:10px}
.cmp-note{font-size:14px;line-height:1.3;opacity:.8;margin:-2px 4px 4px}
.cmp-end-words{margin:8px 0;font:16px/1.35 sans-serif;color:#ffe9b8}
.cmp-end-words p{margin:2px 0}
`;

// The strip of words over the map: lines of the text in one box, at the bottom of the map.
export function createStrip(parent) {
  const el = parent.ownerDocument.createElement('div');
  el.className = 'cmp-strip';
  parent.appendChild(el);
  return {
    el,
    set(text) {
      el.textContent = '';
      for (const line of linesOf(text)) {
        const p = parent.ownerDocument.createElement('p');
        p.textContent = line;
        el.appendChild(p);
      }
    },
  };
}
