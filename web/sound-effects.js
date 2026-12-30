// The effects of the game: short recipes, made by the same chip model as the tunes (web/sid.js). A recipe is a tune with
// one voice, written as a few lines: the instrument and the rows. Nothing else is needed: the text goes through the
// same parser and player as music/*.mus. No air on the Moon: every effect goes through the chip's low-pass filter,
// so it sounds dull, as if heard through the ground and the suit; all are short.
import { encodeTune, renderFrames } from './sid.js';

const TAIL = 30;                 // frames (0.6 s) of release after the last row

// name -> {speed, volume, inst: [instrument lines], rows: [cell] } ; a cell is a note (G-5), '...' (goes on) or '---' (released)
export const EFFECTS = {
  // the fighting units: one timbre and pitch each, so each shot is told apart by ear
  shot_spark: { speed: 2, volume: 6, inst: ['wave pul', 'pulse 1536 step 80 from 512 to 3584', 'adsr 0 5 0 3', 'filter lp from 200 to 200 step 0 res 2'], rows: ['G-5', '...', 'D-5', '---'] },
  shot_stilt: { speed: 2, volume: 9, inst: ['wave tri', 'adsr 0 8 0 3', 'filter lp from 170 to 170 step 0 res 2'], rows: ['E-3', '...', '...', '...', '---'] },
  shot_lance: { speed: 2, volume: 7, inst: ['wave saw', 'slide 15', 'adsr 0 9 0 3', 'filter lp from 180 to 180 step 0 res 2'], rows: ['C-4', '...', 'G-4', '...', '---'] },
  shot_trooper: { speed: 2, volume: 7, inst: ['wave noi', 'adsr 0 7 0 3', 'filter lp from 150 to 150 step 0 res 2'], rows: ['C-4', '...', '---'] },
  shot_bulwark: { speed: 2, volume: 10, inst: ['wave tri', 'adsr 0 9 0 3', 'filter lp from 140 to 140 step 0 res 2'], rows: ['C-2', '...', '...', '...', '...', '---'] },
  shot_petrel: { speed: 2, volume: 7, inst: ['wave tri+ring', 'adsr 0 3 0 5', 'vibrato 20 speed 5 after 0', 'filter lp from 170 to 170 step 0 res 2'], rows: ['A-3', '...', '---'] },
  shot_hopper: { speed: 2, volume: 6, inst: ['wave pul', 'pulse 2048 step 0 from 2048 to 2048', 'adsr 0 6 0 4', 'arp 12 0 stay', 'filter lp from 190 to 190 step 0 res 2'], rows: ['D-4', '...', '---'] },
  shot_rider: { speed: 2, volume: 6, inst: ['wave pul', 'pulse 512 step 128 from 512 to 3584', 'adsr 0 4 0 2', 'filter lp from 200 to 200 step 0 res 2'], rows: ['E-5', '---'] },
  shot_ox: { speed: 2, volume: 8, inst: ['wave saw', 'adsr 0 10 2 3', 'filter lp from 120 to 120 step 0 res 2'], rows: ['F-2', '...', '...', '...', '---'] },
  shot_thrower: { speed: 2, volume: 7, inst: ['wave tri', 'slide 90', 'adsr 0 6 0 4', 'filter lp from 180 to 180 step 0 res 2'], rows: ['B-4', '...', 'C-3', '...', '---'] },

  // the buildings and the game
  turret: { speed: 2, volume: 5, inst: ['wave pul', 'pulse 2048 step 0 from 2048 to 2048', 'adsr 0 3 0 2', 'filter lp from 200 to 200 step 0 res 2'], rows: ['C-5', '---', 'C-5', '---'] },
  hit: { speed: 2, volume: 6, inst: ['wave noi', 'adsr 0 4 0 2', 'filter lp from 150 to 150 step 0 res 2'], rows: ['G-3', '---'] },
  chip: { speed: 2, volume: 7, inst: ['wave noi', 'adsr 0 3 0 2', 'filter lp from 110 to 110 step 0 res 2'], rows: ['D-2', '---'] },   // a blow on a boulder: dull
  boom_small: { speed: 2, volume: 11, inst: ['wave noi', 'adsr 0 10 0 8', 'filter lp from 170 to 60 step 1 res 2'], rows: ['C-3', '...', '...', '...', '...', '...', '---'] },
  boom_big: { speed: 2, volume: 13, inst: ['wave noi tri', 'adsr 0 11 0 9', 'filter lp from 140 to 40 step 1 res 2'], rows: ['C-1', '...', '...', '...', '...', '...', '...', '...', '...', '...', '...', '---'] },
  built_placed: { speed: 3, volume: 9, inst: ['wave tri', 'adsr 0 6 0 4', 'filter lp from 180 to 180 step 0 res 2'], rows: ['G-3', '---'] },
  built_done: { speed: 3, volume: 8, inst: ['wave pul', 'pulse 2048 step 0 from 2048 to 2048', 'adsr 0 6 3 6', 'filter lp from 200 to 200 step 0 res 2'], rows: ['C-4', '...', 'G-4', '...', '---'] },
  unit_ready: { speed: 2, volume: 8, inst: ['wave pul', 'pulse 2048 step 0 from 2048 to 2048', 'adsr 0 5 0 4', 'arp 0 4 7 stay', 'filter lp from 200 to 200 step 0 res 2'], rows: ['C-4', '...', '...', '...', '---'] },
  not_possible: { speed: 3, volume: 8, inst: ['wave saw', 'adsr 0 8 0 6', 'filter lp from 120 to 120 step 0 res 2'], rows: ['A-2', '...', '---', 'F-2', '...', '---'] },
  alarm: { speed: 4, volume: 8, inst: ['wave pul', 'pulse 2048 step 0 from 2048 to 2048', 'adsr 0 0 15 10', 'filter lp from 170 to 170 step 0 res 2'], rows: ['A-4', '...', '---', '---', 'A-4', '...', '---', '---'] },
  chosen: { speed: 2, volume: 6, inst: ['wave tri', 'adsr 0 4 0 2', 'filter lp from 190 to 190 step 0 res 2'], rows: ['E-5', '---'] },
  look_here: { speed: 3, volume: 2, inst: ['wave tri', 'adsr 0 6 0 4', 'filter lp from 170 to 170 step 0 res 2'], rows: ['G-5', '---'] },   // a partner's look: softer than the blip

  // one order sound for each side
  order_quorum: { speed: 3, volume: 8, inst: ['wave tri+ring', 'adsr 1 9 0 6', 'vibrato 10 speed 6 after 0', 'filter lp from 200 to 200 step 0 res 2'], rows: ['C-5', '...', '---'] },
  order_mandate: { speed: 3, volume: 9, inst: ['wave saw', 'adsr 0 7 0 4', 'filter lp from 130 to 130 step 0 res 2'], rows: ['D-3', '...', '---'] },
  order_remnant: { speed: 3, volume: 9, inst: ['wave noi tri', 'adsr 0 6 0 3', 'filter lp from 180 to 180 step 0 res 2'], rows: ['E-4', '...', '---'] },

  sand_home: { speed: 3, volume: 9, inst: ['wave noi', 'adsr 2 10 0 8', 'filter lp from 80 to 170 step 2 res 2'], rows: ['C-3', '...', '...', '...', '...', '...', '...', '---'] },

  // the three big weapons: a shimmer for the Quorum, a drop for the Mandate, an impact for the Remnant
  big_glass: { speed: 4, volume: 12, inst: ['wave tri+ring', 'adsr 3 12 8 12', 'vibrato 25 speed 4 after 0', 'filter lp from 200 to 120 step 1 res 4'], rows: ['C-4', '...', '...', '...', '...', '...', '...', '...', '...', '...', '---'] },
  big_driver: { speed: 4, volume: 12, inst: ['wave saw', 'slide 60', 'adsr 0 13 0 10', 'filter lp from 170 to 90 step 1 res 2'], rows: ['A-3', '...', 'A-1', '...', '...', '---'] },
  big_hammer: { speed: 3, volume: 13, inst: ['wave noi tri', 'adsr 0 12 0 9', 'filter lp from 150 to 60 step 1 res 2'], rows: ['C-2', '...', '...', '...', '...', '...', '...', '---'] },

  night_begins: { speed: 6, volume: 9, inst: ['wave tri', 'adsr 6 10 4 12', 'filter lp from 170 to 100 step 1 res 2'], rows: ['A-3', '...', '...', '...', 'E-3', '...', '...', '---'] },
};

export const EFFECT_NAMES = Object.keys(EFFECTS);

// the sound words of the scenes (tools/scene.py SOUNDS) and the effect each one plays: the same as pc/story.c's SFX_OF_WORD
export const SCENE_CUES = {
  blip: 'chosen', beep: 'unit_ready', hum: 'night_begins', rumble: 'boom_small', door: 'big_hammer', radio: 'big_glass',
};

// The text of an effect, as a tune of music/ would have it.
export function effectText(name) {
  const e = EFFECTS[name];
  if (!e) throw new Error(`no effect ${name}`);
  const note = (c) => (/^[A-G][#-][0-7]$/.test(c) ? `${c} x` : c);
  return [
    `tune ${name}`, `speed ${e.speed}`, `rows ${e.rows.length}`, 'once', `volume ${e.volume}`,
    'instrument x', ...e.inst.map((l) => `  ${l}`), 'end',
    'pattern A', ...e.rows.map((c) => `  ${note(c)} | ... | ...`), 'end',
    'play A',
  ].join('\n') + '\n';
}

// The effect as samples at `rate`, with the soft limit of the wav: {samples: Float32Array, seconds}.
export function renderEffect(name, rate = 44100) {
  const enc = encodeTune(effectText(name));
  if (enc.faults.length) throw new Error(`effect ${name}: ${JSON.stringify(enc.faults)}`);
  const frames = Math.round(enc.seconds * 50) + TAIL;
  const raw = renderFrames(enc.data, frames, rate);
  let last = raw.length - 1;
  while (last > 0 && Math.abs(raw[last]) < 0.0005) last--;      // the silent end is cut away
  const n = Math.min(raw.length, last + 1 + Math.round(rate / 200));
  const out = new Float32Array(n);
  for (let i = 0; i < n; i++) out[i] = 0.85 * Math.tanh(raw[i]);
  return { samples: out, seconds: n / rate };
}
