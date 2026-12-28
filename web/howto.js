// How to play: seven pages of the PC's words (texts.js keys how.1 .. how.7; a page is Title|paragraph|paragraph) with
// the pictures the game has. Built as plain DOM: the title, the pictures, the text, Back / Next and Close. Keys:
// Left and Right turn the pages, Enter goes on (and closes after the last), Esc goes back (closes). Readable at
// 360 x 640 and 1280 x 720; the title's screen and a war's screen (paused while it is open) use the same one.
import { TEXT } from './texts.js';

export const HOW_KEYS = ['how.1', 'how.2', 'how.3', 'how.4', 'how.5', 'how.6', 'how.7'];
// the pictures of each page: units and buildings of the roster (the sheets of images.js)
const PICS = [
  ['core', 'landing', 'minehead'],
  ['mote', 'hauler', 'borer'],
  ['spark', 'trooper', 'rider'],
  ['mast', 'relay', 'pad'],
  ['stilt', 'bulwark', 'ox'],
  ['petals', 'hive', 'bay'],
  ['thorn', 'mender', 'pad'],
];

export const HOWTO_CSS = `
.howto{display:flex;flex-direction:column;gap:10px;width:min(92vw,560px);max-height:100%;box-sizing:border-box;color:#f4f8ff;font:16px/1.4 sans-serif}
.howto-pics{display:flex;flex-wrap:wrap;gap:10px;align-items:flex-end;justify-content:center;min-height:72px}
.howto-pic{flex:0 0 auto;image-rendering:pixelated;image-rendering:crisp-edges}
.howto-title{font:bold 22px/1.2 sans-serif;color:#ffe9b8;margin:0}
.howto-text p{margin:6px 0}
.howto-nav{display:flex;gap:8px;align-items:center;justify-content:space-between;flex-wrap:wrap}
.howto-nav button{min-height:44px;min-width:96px;font:bold 16px sans-serif}
.howto-count{font-size:14px;opacity:.8}
.howto-keys{font-size:14px;opacity:.75}
.howto-over{position:absolute;inset:0;z-index:20;display:flex;align-items:center;justify-content:center;background:rgba(11,15,20,.95);overflow:auto;padding:12px;box-sizing:border-box}
`;

// the sprite of a unit or a building: the frame the panel shows (units: 32 x 32 at 2x; buildings: the done frame, 1x)
function spriteStyle(entry, url) {
  const style = {};
  if (entry.size) {
    const fw = entry.size[0] * 32, fh = entry.size[1] * 32;
    style.w = fw; style.h = fh; style.s = 1;
    style.sw = 8 * fw; style.sh = fh; style.px = 4 * fw; style.py = 0;
  } else {
    style.w = 32; style.h = 32; style.s = 2;
    style.sw = 160; style.sh = 128; style.px = 0; style.py = 0;
  }
  return {
    width: style.w * style.s + 'px',
    height: style.h * style.s + 'px',
    backgroundImage: 'url("' + url + '")',
    backgroundSize: style.sw * style.s + 'px ' + style.sh * style.s + 'px',
    backgroundPosition: -style.px * style.s + 'px ' + -style.py * style.s + 'px',
  };
}

// The How to play screen inside `parent`. picture(id): the sheet of a unit or building (a canvas) or null.
// onClose(): called once, when the page is left (Close, Enter after the last page, Esc).
export function createHowTo({ doc, win, lang = 'en', roster, picture, onClose = () => {} }) {
  const words = (key) => {
    const e = TEXT[key];
    return e ? e[lang] || e.en : '';
  };
  const unitsById = {}, buildingsById = {};
  roster.units.forEach((u) => { unitsById[u.id] = u; });
  roster.buildings.forEach((b) => { buildingsById[b.id] = b; });
  const urls = new Map();
  const urlOf = (id) => {
    if (!urls.has(id)) {
      const c = picture(id);
      urls.set(id, c ? (typeof c === 'string' ? c : c.toDataURL()) : null);
    }
    return urls.get(id);
  };
  const el = (tag, cls, text) => {
    const e = doc.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const button = (label, fn) => {
    const b = el('button', 'mn-btn', label);
    b.type = 'button';
    b.addEventListener('click', fn);
    return b;
  };

  let page = 0;
  let closed = false;
  const root = el('div', 'howto');
  const pics = el('div', 'howto-pics');
  const title = el('h2', 'howto-title');
  const text = el('div', 'howto-text');
  const count = el('span', 'howto-count');
  const back = button(words('howto.back'), () => turn(-1));
  const next = button(words('howto.next'), () => turn(1));
  const nav = el('div', 'howto-nav');
  nav.appendChild(back);
  nav.appendChild(count);
  nav.appendChild(next);
  const keys = el('div', 'howto-keys', words('howto.keys'));
  const close = button(words('howto.close'), () => leave());
  root.appendChild(pics);
  root.appendChild(title);
  root.appendChild(text);
  root.appendChild(nav);
  root.appendChild(keys);
  root.appendChild(close);

  function show() {
    const parts = words(HOW_KEYS[page]).split('|');
    title.textContent = parts[0];
    text.textContent = '';
    for (const p of parts.slice(1)) text.appendChild(el('p', '', p));
    pics.textContent = '';
    for (const id of PICS[page]) {
      const url = urlOf(id);
      if (!url) continue;
      const entry = unitsById[id] || buildingsById[id];
      const d = el('div', 'howto-pic');
      Object.assign(d.style, spriteStyle(entry || {}, url));
      pics.appendChild(d);
    }
    count.textContent = words('howto.page').replace('{n}', String(page + 1)).replace('{m}', String(HOW_KEYS.length));
    back.disabled = page === 0;
    next.textContent = page === HOW_KEYS.length - 1 ? words('howto.close') : words('howto.next');
  }
  function turn(d) {
    const to = page + d;
    if (to < 0) return;
    if (to >= HOW_KEYS.length) { leave(); return; }
    page = to;
    show();
  }
  // Enter goes on, Esc goes back: a page before the first one leaves
  function onKey(e) {
    if (closed) return;
    if (e.key === 'ArrowRight') { e.preventDefault && e.preventDefault(); turn(1); }
    else if (e.key === 'ArrowLeft') { e.preventDefault && e.preventDefault(); turn(-1); }
    else if (e.key === 'Enter') { e.preventDefault && e.preventDefault(); turn(1); }
    else if (e.key === 'Escape') { e.preventDefault && e.preventDefault(); leave(); }
  }
  function leave() {
    if (closed) return;
    closed = true;
    if (win && win.removeEventListener) win.removeEventListener('keydown', onKey);
    onClose();
  }
  if (win && win.addEventListener) win.addEventListener('keydown', onKey);
  show();
  return { el: root, leave };
}
