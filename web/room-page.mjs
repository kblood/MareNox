// The menu "Together" as it is drawn: web/room.mjs says what the state is (view()), this file makes the boxes. Every button sits in the
// page's own style (.menu-box, .mn-btn) and is a real button, so Tab and Enter work; Esc goes back (the caller's `back`).
// h gives what the page needs (see web/main.js): el(tag, cls, text), t(key, vars), side(i) (the side's name), map(m) (a small picture
// canvas of the map), do(key, method, arg) (a call to the state, then the page is drawn again), back(), typed(text) (the join box's
// text: returns the error or null), copy(link) (copies; the page then says so), reload().
import { PHASE } from './room.mjs';

const LEVELS = [0, 1, 2];
const SIDE_KEYS = ['quorum', 'mandate', 'remnant'];

// the page for the state view; returns the box to put in the page
export function drawRoom(view, h) {
  const { el, t } = h;
  const box = el('div', 'menu-box room-page');
  box.tabIndex = -1;
  box.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') { e.preventDefault(); h.back(); }
  });
  const button = (label, key, fn, cls = 'mn-btn', disabled = false) => {
    const b = el('button', cls, label);
    b.type = 'button';
    b.dataset.key = key;
    b.disabled = disabled;
    b.addEventListener('click', fn);
    return b;
  };
  const back = () => button(t('menu.back'), 'back', () => h.back(), 'mn-btn room-back');
  const noteLine = (n) => (n && n.key ? el('div', 'room-note', t(n.key, n)) : null);
  const title = el('div', 'menu-name', t('room.title'));
  box.appendChild(title);

  if (view.phase === PHASE.HOME) {
    box.appendChild(button(t('room.make'), 'make', () => h.do('make', 'make')));
    box.appendChild(button(t('room.join'), 'join', () => h.do('join', 'openJoin')));
    box.appendChild(el('div', 'room-line', t('room.privacy')));
    box.appendChild(back());
    if (view.note) box.appendChild(noteLine(view.note));
    return box;
  }

  if (view.phase === PHASE.JOIN) {
    box.appendChild(el('div', 'setup-label', t('room.code_label')));
    const form = el('form', 'room-form');
    const input = el('input', 'room-code-in');
    input.type = 'text';
    input.maxLength = 16;
    input.autocomplete = 'off';
    input.spellcheck = false;
    input.setAttribute('autocapitalize', 'characters');
    input.setAttribute('aria-label', t('room.code_label'));
    input.dataset.key = 'code';
    input.value = view.typed || '';
    const err = el('div', 'room-err', view.codeError ? t(view.codeError.error, view.codeError) : '');
    err.setAttribute('role', 'alert');
    input.addEventListener('input', () => {
      const e2 = h.typed(input.value);
      err.textContent = e2 ? t(e2.error, e2) : '';
    });
    form.appendChild(input);
    const go = button(t('room.code_go'), 'submit', () => {}, 'mn-btn on room-go');
    go.type = 'submit';
    form.appendChild(go);
    form.addEventListener('submit', (e) => {
      e.preventDefault();
      h.typed(input.value);
      h.do('submit', 'submit');
    });
    box.appendChild(form);
    box.appendChild(el('div', 'room-hint', t('room.code_hint')));
    box.appendChild(err);
    if (view.note) box.appendChild(noteLine(view.note));
    if (view.reload) box.appendChild(button(t('room.reload'), 'reload', () => h.reload()));
    box.appendChild(back());
    return box;
  }

  if (view.phase === PHASE.WAIT) {
    box.appendChild(el('div', 'room-line', t('room.wait')));
    if (view.note) box.appendChild(noteLine(view.note));
    box.appendChild(back());
    return box;
  }

  if (view.phase === PHASE.ROOM) {
    box.appendChild(el('div', 'setup-label', t('room.code_shown')));
    box.appendChild(el('div', 'room-code', view.code));
    // the link: a box with the address (selected when the browser would not copy it), and a button that copies it
    const linkRow = el('div', 'room-link');
    const linkIn = el('input', 'room-link-in');
    linkIn.type = 'text';
    linkIn.readOnly = true;
    linkIn.value = view.link;
    linkIn.setAttribute('aria-label', t('room.link'));
    linkIn.dataset.key = 'link';
    linkRow.appendChild(linkIn);
    linkRow.appendChild(button(t('room.copy'), 'copy', () => h.copy(view.link)));
    box.appendChild(linkRow);
    if (view.copy === 'copied') box.appendChild(el('div', 'room-ok', t('room.copied')));
    if (view.copy === 'by_hand') {
      box.appendChild(el('div', 'room-err', t('room.copy_by_hand')));
      h.afterDraw = () => { linkIn.focus(); linkIn.select(); };
    }
    // who is here and ready, on both sides; "you" and "the other", never a name
    const people = el('div', 'room-people');
    people.appendChild(el('div', 'setup-label', t('room.people')));
    [0, 1].forEach((s) => {
      const mine = view.seat === s;
      const here = view.here[s];
      const ready = view.ready[s];
      const who = mine ? t('room.you') : t('room.other');
      const state = (here ? t('room.here') : t('room.away')) + ', ' + (ready ? t('room.is_ready') : t('room.not_ready'));
      people.appendChild(el('div', 'room-who' + (here ? '' : ' room-away'), who + ': ' + state));
    });
    box.appendChild(people);
    // ready: each side presses it; the host's Start waits for both
    const mineReady = view.ready[view.seat === 1 ? 1 : 0];
    box.appendChild(button(mineReady ? t('room.unready_btn') : t('room.ready_btn'), 'ready',
      () => h.do('ready', 'setReady', !mineReady), 'mn-btn' + (mineReady ? ' on' : '')));
    if (view.host) {
      const c = view.choices;
      box.appendChild(el('div', 'setup-label', t('room.choices')));
      // the kind of war
      const kinds = el('div', 'setup-opts');
      [0, 1].forEach((k) => kinds.appendChild(button(t('room.kind' + k), 'kind' + k,
        () => h.do('kind' + k, 'setKind', k), 'mn-btn' + (c.kind === k ? ' on' : ''))));
      box.appendChild(el('div', 'setup-label', t('room.kind')));
      box.appendChild(kinds);
      // the map: a small picture and the name; a map without dark sand says helium cannot be had
      const maps = el('div', 'room-maps');
      for (let m = 0; m < 8; m++) {
        const b = button('', 'map' + m, () => h.do('map' + m, 'setMap', m), 'mn-btn room-map' + (c.map === m ? ' on' : ''));
        b.appendChild(h.map(m));
        b.appendChild(el('span', 'room-map-name', t('map.' + m)));
        maps.appendChild(b);
      }
      box.appendChild(el('div', 'setup-label', t('menu.map')));
      box.appendChild(maps);
      if (!view.darkMap) box.appendChild(el('div', 'room-err', t('room.no_dark')));
      // the sides: two rows; for a war with the computer the second row is the computer's
      const sideRow = (label, which, val) => {
        const r = el('div', 'setup-row');
        r.appendChild(el('div', 'setup-label', label));
        const opts = el('div', 'setup-opts');
        SIDE_KEYS.forEach((k, i) => opts.appendChild(button(h.side(i), 'side' + which + i,
          () => h.do('side' + which + i, 'setSide', [which, i]), 'mn-btn' + (val === i ? ' on' : ''))));
        r.appendChild(opts);
        return r;
      };
      if (c.kind === 1) {
        box.appendChild(sideRow(t('room.your_side'), 'A', c.sideA));
        box.appendChild(sideRow(t('room.comp_side'), 'B', c.sideB));
        const lv = el('div', 'setup-row');
        lv.appendChild(el('div', 'setup-label', t('menu.level')));
        const opts = el('div', 'setup-opts');
        LEVELS.forEach((v) => opts.appendChild(button(t('level.' + v), 'level' + v,
          () => h.do('level' + v, 'setLevel', v), 'mn-btn' + (c.level === v ? ' on' : ''))));
        lv.appendChild(opts);
        box.appendChild(lv);
      } else {
        box.appendChild(sideRow(t('menu.first'), 'A', c.sideA));
        box.appendChild(sideRow(t('menu.second'), 'B', c.sideB));
      }
      box.appendChild(el('div', 'room-line', t('room.corners')));
    } else {
      box.appendChild(el('div', 'room-line', t('room.guest_note')));
      box.appendChild(el('div', 'room-line', t('room.corners')));
    }
    if (view.host) {
      const why = view.startWhy;
      box.appendChild(button(t('room.start'), 'start', () => h.do('start', 'start'), 'mn-btn on room-start', !view.canStart));
      if (why) box.appendChild(el('div', 'room-hint', t(why)));
    }
    if (view.note) box.appendChild(noteLine(view.note));
    box.appendChild(el('div', 'room-line', t('room.privacy')));
    box.appendChild(el('div', 'room-line', t('room.leave_note')));
    box.appendChild(back());
    return box;
  }

  if (view.phase === PHASE.WAR) {
    box.appendChild(el('div', 'room-line', t('room.war_begun')));
    const w = view.war;
    if (w) {
      const names = (side) => (side === undefined ? '' : h.side(side));
      box.appendChild(el('div', 'room-line', t('room.war_info', { map: t('map.' + w.map), a: names(w.side0), b: names(w.side1) })));
      if (w.slot !== undefined && w.slot !== null) {
        box.appendChild(el('div', 'room-line', t('room.war_corner', { corner: t(w.slot === 0 ? 'room.corner_nw' : 'room.corner_se') })));
      }
    }
    box.appendChild(el('div', 'room-hint', t('room.war_screen')));
    if (view.note) box.appendChild(noteLine(view.note));
    box.appendChild(back());
    return box;
  }

  // over: the reason, big; Back goes to the start of this menu, Load the page again when two versions differ
  box.appendChild(el('div', 'room-over', t(view.over || (view.note && view.note.key) || 'room.unreachable', view.note || {})));
  if (view.reload) box.appendChild(button(t('room.reload'), 'reload', () => h.reload()));
  box.appendChild(back());
  return box;
}

