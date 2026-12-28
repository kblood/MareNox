// The tips of the free war: the same words as the PC (pc/words.toml, texts.js keys tip.*). A tip is shown once in a
// war, never two within 20 s, never over an alarm, and not at all with Advice off (kept in the browser).
// tipState() reads the core; chooseTip is a plain function of that state, so the node tests check each tip alone.
import { TEXT } from './texts.js';

export const TIP_GAP = 200;               // ticks (10 a second): 20 s between two tips
export const ADVICE_KEY = 'mare-nox.advice.v1';
const SAND_HIGH = 400;                    // sand over this, for SAND_TICKS, with nothing built or made
const SAND_TICKS = 300;                   // 30 s
const FIELD_R = 6;                        // tiles round a home's field (or the home) where its collectors dig
const NONE = 255;                         // core.NONE
const DARK = 2;                           // core GROUND.DARK
const FIGHTERS = ['fast', 'heavy', 'long']; // the roles that fight (not collectors, not support)

// the first collector, the building that sends it to the sand, the first fighter and the building that makes it
export const SIDE_TIPS = {
  quorum: { collector: 'mote', home: 'hive', fighter: 'spark', maker: 'foundry' },
  mandate: { collector: 'hauler', home: 'refinery', fighter: 'trooper', maker: 'barracks' },
  remnant: { collector: 'borer', home: 'minehead', fighter: 'rider', maker: 'burrow' },
};

// Advice is on unless the browser says "0" (a browser that refuses storage keeps it on for this visit)
export function readAdvice(storage) {
  try {
    return !(storage && storage.getItem(ADVICE_KEY) === '0');
  } catch (e) {
    return true;
  }
}

export function writeAdvice(storage, on) {
  try {
    if (storage) storage.setItem(ADVICE_KEY, on ? '1' : '0');
  } catch (e) {
    // refused: the switch holds for this visit only
  }
}

// The state the tips read, from the core (web/core.js) for the player's slot `me`. extra: { field, night }:
// field is true once the player has set a field or sent a collector to the sand (the borers have no field of their own);
// night is true when one of the player's houses stands in the shadow.
export function tipState(core, me, extra = {}) {
  const RO = core.roster;
  const side = RO.sides[core.g_side[me]].id;
  const info = SIDE_TIPS[side] || SIDE_TIPS.quorum;
  const s = {
    side, sand: core.g_sand[me], made: core.g_made[me], used: core.g_used[me],
    collectors: 0, fighters: 0, making: false, homeStands: false, fieldSet: !!extra.field,
    darkNear: false, enemySeen: false, night: !!extra.night,
  };
  const homes = [];
  for (let u = me * core.UPS; u < me * core.UPS + core.UPS; u++) {
    if (core.u_kind[u] === NONE) continue;
    const role = RO.units[core.u_kind[u]].role;
    if (role === 'collector') s.collectors++;
    else if (FIGHTERS.includes(role)) s.fighters++;
  }
  for (let b = me * core.BPS; b < me * core.BPS + core.BPS; b++) {
    if (core.b_kind[b] === NONE) continue;
    if (core.b_qn[b] || core.b_left[b]) s.making = true;
    if (core.b_left[b] === 0 && RO.buildings[core.b_kind[b]].id === info.home) {
      s.homeStands = true;
      homes.push(b);
      if (core.b_fx[b] !== NONE) s.fieldSet = true;
    }
  }
  // dark sand with sand in it, within FIELD_R of each home's field (or of the home when no field is set)
  for (const b of homes) {
    const cx = core.b_fx[b] !== NONE ? core.b_fx[b] : core.b_x[b];
    const cy = core.b_fx[b] !== NONE ? core.b_fy[b] : core.b_y[b];
    for (let y = Math.max(0, cy - FIELD_R); y <= cy + FIELD_R && y < core.W; y++) {
      for (let x = Math.max(0, cx - FIELD_R); x <= cx + FIELD_R && x < core.W; x++) {
        const t = y * core.W + x;
        if ((core.m_ground[t] & 7) === DARK && core.m_amt[t] > 0) s.darkNear = true;
      }
    }
  }
  for (let b = (1 - me) * core.BPS; b < (2 - me) * core.BPS; b++) {
    if (core.b_kind[b] !== NONE && core.fog(me, core.b_x[b], core.b_y[b]) >= 1) s.enemySeen = true;
  }
  s.info = info;
  return s;
}

// The tip to show now, as a texts.js key, or null. now: core ticks. busy: an alarm is on the screen.
// Each tip is a condition on the state; the first one in this order that has come, and was not shown, is the one.
export function createTipper({ advice = true } = {}) {
  const shown = new Set();
  let last = -Infinity;
  let sandSince = -1;                      // the tick since sand has been over SAND_HIGH with nothing made; -1: not
  return {
    shown,
    next(s, now, busy = false) {
      if (s.sand > SAND_HIGH && !s.making) {
        if (sandSince < 0) sandSince = now;
      } else {
        sandSince = -1;
      }
      if (!advice || busy || now - last < TIP_GAP) return null;
      const side = s.side;
      const list = [
        ['goal', 'tip.goal', now >= 50],
        ['collect', 'tip.collect.' + side, now >= 200 && s.collectors === 0],
        ['field', 'tip.field.' + side, s.collectors > 0 && !s.fieldSet],
        ['power', 'tip.power', s.used > 0 && s.used >= s.made - 4],
        ['fight', 'tip.fight.' + side, now >= 1000 && s.fighters === 0],
        ['sand', 'tip.sand', sandSince >= 0 && now - sandSince >= SAND_TICKS],
        ['helium', 'tip.helium', s.homeStands && !s.darkNear],
        ['scout', 'tip.scout', now >= 3000 && !s.enemySeen],
        ['night', 'hint.night', s.night],
      ];
      for (const [id, key, come] of list) {
        if (!come || shown.has(id)) continue;
        shown.add(id);
        last = now;
        return key;
      }
      return null;
    },
  };
}

// the words of a key in one language (English when the key has none in that language)
export function wordOf(key, lang) {
  const e = TEXT[key];
  return e ? e[lang] || e.en : '';
}
