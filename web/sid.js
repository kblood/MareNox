// The SID model of tools/music.py in JavaScript: the text parser, the encoder (the bytes the game's player reads),
// the player (the same steps in the same order) and the chip (the registers as sound). Same numbers as the Python
// tool; the sound agrees with its wav to float rounding. Plain JavaScript, no imports, no DOM.
//
//   parseTune(text)            -> {name, speed, rows, volume, once, loop, play, patterns, instruments, faults}
//   encodeTune(text)          -> {faults, data (Uint8Array or null), seconds, notes}
//   renderFrames(data, n, rate) -> Float32Array of n frames of 1/50 s (no limiter)
//   toPcm16(samples)           -> Int16Array as the wav of tools/music.py (0.85 * tanh, rounded)
//
// sidMachine() holds the player and the chip. It is written as one self-contained function so that the AudioWorklet
// can get the same code as text (web/worklet.js calls sidMachine.toString()): it uses no names from this module.

export class TuneError extends Error {}

const CLOCK = 985248;           // PAL clock of the SID
const FREQ_AT = 16;             // 97 * 16 words: the chip's frequency for pitch n + k/16 half tones
const PTAB_AT = FREQ_AT + 2 * 97 * 16;
const INST_HEAD = 22;
const MAX_NOTE = 94;
const WAVE_BITS = { tri: 0x10, saw: 0x20, pul: 0x40, noi: 0x80, off: 0x00 };
const FILTER_BITS = { lp: 0x10, bp: 0x20, hp: 0x40 };
const NOTE_BASE = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
const NOTE_RE = /^([A-G])([#-])([0-7])$/;
const CELL_RE = /^([A-G][#-][0-7])\s+([A-Za-z][A-Za-z0-9_]*)(?:\s*\/\s*(\d+))?$/;
const NAME_RE = /^[A-Za-z][A-Za-z0-9_-]*$/;
const INT_RE = /^[+-]?\d+$/;

function freqTables() {
  const top = [];
  for (let n = 0; n < 97; n++) {
    const hz = 440 * Math.pow(2, (n - 57) / 12);
    top.push(Math.min(65535, Math.floor((hz * 16777216) / CLOCK + 0.5)));
  }
  const steps = [];
  for (let n = 0; n < 96; n++) steps.push((top[n + 1] - top[n]) >> 4);
  const fine = [];
  for (let n = 0; n < 97; n++) {
    const st = n < steps.length ? steps[n] : 0;
    for (let k = 0; k < 16; k++) fine.push((top[n] + st * k) & 0xffff);
  }
  return fine;
}

function halfToUnits(hundredths) {
  return Math.floor((hundredths * 256) / 100 + 0.5);
}

// ---------------------------------------------------------------- the text

function newInst(name) {
  return {
    name, waves: [0x10], pulse: [2048, 0, 2048, 2048], adsr: [0, 0, 15, 0], arps: [], arpStay: false,
    vib: null, slide: 0, filt: null,
  };
}

function ints(tokens, lo, hi, what) {
  return tokens.map((t) => {
    if (!INT_RE.test(t)) throw new TuneError(`${what}: '${t}' is not a number`);
    const v = parseInt(t, 10);
    if (v < lo || v > hi) throw new TuneError(`${what}: ${v} is outside ${lo} to ${hi}`);
    return v;
  });
}

function pairs(tokens, keys, what, defaults) {
  const got = Object.assign({}, defaults || {});
  let i = 0;
  while (i < tokens.length) {
    const k = tokens[i];
    if (!keys.includes(k) || i + 1 >= tokens.length) throw new TuneError(`${what}: '${k}' is not one of ${keys.join(' ')} with a number`);
    got[k] = tokens[i + 1];
    i += 2;
  }
  for (const k of keys) {
    if (!(k in got) && !(defaults && k in defaults)) throw new TuneError(`${what}: '${k}' is missing`);
  }
  return got;
}

function noteOf(s) {
  const m = NOTE_RE.exec(s);
  return parseInt(m[3], 10) * 12 + NOTE_BASE[m[1]] + (m[2] === '#' ? 1 : 0);
}

function waveOf(tok) {
  const plus = tok.indexOf('+');
  const form = plus < 0 ? tok : tok.slice(0, plus);
  const extra = plus < 0 ? '' : tok.slice(plus + 1);
  if (!(form in WAVE_BITS)) throw new TuneError(`wave: '${form}' is not tri, saw, pul, noi or off`);
  if (extra !== '' && extra !== 'ring' && extra !== 'sync') throw new TuneError(`wave: '+${extra}' is not +ring or +sync`);
  if (form === 'off' && extra) throw new TuneError('wave: off has no +ring or +sync');
  return WAVE_BITS[form] | { '': 0, ring: 0x04, sync: 0x02 }[extra];
}

function parseLine(t, state, no, s) {
  const w = s.split(/\s+/);
  const key = w[0];
  if (state && state.kind === 'pat') {
    if (key === 'end' && w.length === 1) {
      t.patterns.set(state.p.name, state.p);
      t.patternOrder.push(state.p.name);
      return null;
    }
    if (!s.includes('|')) throw new TuneError('a row has three cells with | between them');
    const cells = s.split('|').map((c) => c.trim());
    if (cells.length !== 3) throw new TuneError(`a row has ${cells.length} cells, must be 3`);
    const row = [];
    for (const c of cells) {
      if (c === '...') { row.push([0, null, 0]); continue; }
      if (c === '---') { row.push([1, null, 0]); continue; }
      const m = CELL_RE.exec(c);
      if (!m) throw new TuneError(`cell '${c}': want '...', '---' or 'NOTE name [/N]' such as 'C-2 bass /3'`);
      const note = noteOf(m[1]);
      if (note > MAX_NOTE) throw new TuneError(`note ${m[1]} is above the top of the chip (A#7)`);
      const gl = m[3] ? parseInt(m[3], 10) : 0;
      if (gl > 255) throw new TuneError('/N is at most 255 frames');
      row.push([2 + note, m[2], gl]);
    }
    state.p.rows.push(row);
    return state;
  }
  if (state && state.kind === 'inst') {
    const i = state.i;
    if (key === 'end' && w.length === 1) {
      t.instruments.set(i.name, i);
      t.instOrder.push(i.name);
      return null;
    }
    const args = w.slice(1);
    if (key === 'wave') {
      if (args.length < 1 || args.length > 16) throw new TuneError('wave: 1 to 16 forms');
      i.waves = args.map(waveOf);
    } else if (key === 'pulse') {
      if (!args.length) throw new TuneError('pulse: start first');
      const start = ints(args.slice(0, 1), 0, 4095, 'pulse start')[0];
      const d = pairs(args.slice(1), ['step', 'from', 'to'], 'pulse');
      const [step, frm, to] = ints([d.step, d.from, d.to], 0, 4095, 'pulse');
      if (step > 255) throw new TuneError('pulse step is at most 255');
      i.pulse = [start, step, frm, to];
    } else if (key === 'adsr') {
      const v = ints(args, 0, 15, 'adsr');
      if (v.length !== 4) throw new TuneError('adsr: four numbers 0-15');
      i.adsr = v;
    } else if (key === 'arp') {
      const stay = args.length > 0 && args[args.length - 1] === 'stay';
      const vals = stay ? args.slice(0, -1) : args;
      if (vals.length < 1 || vals.length > 16) throw new TuneError('arp: 1 to 16 half tones');
      i.arps = ints(vals, -24, 24, 'arp');
      i.arpStay = stay;
    } else if (key === 'vibrato') {
      if (!args.length) throw new TuneError('vibrato: depth first');
      const depth = ints(args.slice(0, 1), 0, 99, 'vibrato depth')[0];
      const d = pairs(args.slice(1), ['speed', 'after'], 'vibrato', { after: '0' });
      const sp = ints([d.speed], 1, 63, 'vibrato speed')[0];
      const af = ints([d.after], 0, 255, 'vibrato after')[0];
      i.vib = [depth, sp, af];
    } else if (key === 'slide') {
      if (args.length !== 1) throw new TuneError('slide: one number, hundredths of a half tone a frame');
      i.slide = ints(args, 0, 99, 'slide')[0];
    } else if (key === 'filter') {
      if (!args.length || !(args[0] in FILTER_BITS)) throw new TuneError('filter: lp, bp or hp first');
      const rnd = args.includes('round');
      const rest = args.slice(1).filter((a) => a !== 'round');
      const d = pairs(rest, ['from', 'to', 'step', 'res'], 'filter', { res: '0' });
      const [frm, to, step, res] = ints([d.from, d.to, d.step, d.res], 0, 255, 'filter');
      if (res > 15 || step > 255) throw new TuneError('filter: res 0-15, step 0-255');
      i.filt = [FILTER_BITS[args[0]], frm, to, step, res, rnd ? 1 : 0];
    } else {
      throw new TuneError(`'${key}' is not a line of an instrument`);
    }
    return state;
  }
  // top level
  if (key === 'tune') {
    if (w.length !== 2 || !NAME_RE.test(w[1])) throw new TuneError('tune: one name');
    t.name = w[1];
  } else if (key === 'speed') {
    t.speed = ints(w.slice(1, 2), 2, 15, 'speed')[0];
  } else if (key === 'rows') {
    t.rows = ints(w.slice(1, 2), 1, 64, 'rows')[0];
  } else if (key === 'volume') {
    t.volume = ints(w.slice(1, 2), 0, 15, 'volume')[0];
  } else if (key === 'once') {
    t.once = true;
  } else if (key === 'loop') {
    t.loop = ints(w.slice(1, 2), 0, 255, 'loop')[0];
  } else if (key === 'play') {
    t.play = w.slice(1).map((n) => ({ name: n, line: no }));
    if (!t.play.length) throw new TuneError('play: names of patterns');
  } else if (key === 'instrument') {
    if (w.length !== 2 || !NAME_RE.test(w[1])) throw new TuneError('instrument: one name');
    if (t.instruments.has(w[1])) throw new TuneError(`instrument ${w[1]} is given twice`);
    return { kind: 'inst', i: newInst(w[1]) };
  } else if (key === 'pattern') {
    if (w.length !== 2 || !NAME_RE.test(w[1])) throw new TuneError('pattern: one name');
    if (t.patterns.has(w[1])) throw new TuneError(`pattern ${w[1]} is given twice`);
    return { kind: 'pat', p: { name: w[1], line: no, rows: [] } };
  } else {
    throw new TuneError(`'${key}' is not a line here`);
  }
  return null;
}

// The text of a tune to its parts. Faults come with their line numbers; the rest goes on.
export function parseTune(text) {
  const t = {
    name: null, speed: null, rows: null, volume: 12, once: false, loop: 0, play: [],
    patterns: new Map(), patternOrder: [], instruments: new Map(), instOrder: [], faults: [],
  };
  let state = null;
  const lines = text.split(/\r?\n/);
  lines.forEach((raw, k) => {
    const no = k + 1;
    const s = raw.replace(/(^|\s)#.*$/, '').trim();
    if (!s) return;
    try {
      state = parseLine(t, state, no, s);
    } catch (e) {
      if (!(e instanceof TuneError)) throw e;
      t.faults.push([no, e.message]);
    }
  });
  if (state) t.faults.push([lines.length, `'${state.kind === 'pat' ? state.p.name : state.i.name}' is not closed with end`]);
  if (t.name === null) t.faults.push([1, "no 'tune' line"]);
  if (t.patterns.size > 127) t.faults.push([1, 'at most 127 patterns']);
  if (t.instruments.size > 63) t.faults.push([1, 'at most 63 instruments']);
  if (t.speed === null) t.faults.push([1, "no 'speed' line"]);
  if (t.rows === null) t.faults.push([1, "no 'rows' line"]);
  if (!t.play.length) t.faults.push([1, "no 'play' line"]);
  for (const { name, line } of t.play) {
    if (!t.patterns.has(name)) t.faults.push([line, `play: no pattern '${name}'`]);
  }
  if (t.play.length && !t.faults.length) {
    if (!(t.loop >= 0 && t.loop < t.play.length)) t.faults.push([1, `loop ${t.loop} is not an entry of play`]);
  }
  for (const name of t.patternOrder) {
    const p = t.patterns.get(name);
    if (t.rows !== null && p.rows.length !== t.rows) t.faults.push([p.line, `pattern ${name} has ${p.rows.length} rows, must be ${t.rows}`]);
    for (const row of p.rows) {
      for (const [, inst] of row) {
        if (inst !== null && !t.instruments.has(inst)) t.faults.push([p.line, `pattern ${name}: no instrument '${inst}'`]);
      }
    }
  }
  t.faults.sort((a, b) => a[0] - b[0] || (a[1] < b[1] ? -1 : a[1] > b[1] ? 1 : 0));
  return t;
}

// ---------------------------------------------------------------- the data

function instBytes(i) {
  const [a, d, s, r] = i.adsr;
  const [st, step, frm, to] = i.pulse;
  let vs, delay, vstep;
  if (i.vib && i.vib[0] > 0) {
    const du = halfToUnits(i.vib[0]);
    vs = i.vib[1];
    delay = i.vib[2];
    vstep = Math.max(1, Math.floor(du / vs + 0.5));
  } else {
    vs = 1;
    delay = i.vib ? i.vib[2] : 0;
    vstep = 0;
  }
  const slide = i.slide ? Math.max(1, halfToUnits(i.slide)) : 0;
  const [fm, ff, ft, fst, fres, fr] = i.filt || [0, 0, 0, 0, 0, 0];
  const head = [
    (a << 4) | d, (s << 4) | r, i.waves.length, i.arps.length, i.arpStay ? 1 : 0,
    st & 255, st >> 8, step, frm & 255, frm >> 8, to & 255, to >> 8,
    delay, vs, vstep, slide, fm, ff, ft, fst, fres, fr,
  ];
  return head.concat(i.waves, i.arps.map((x) => x & 255));
}

function encodeParsed(t) {
  const fine = freqTables();
  const npat = t.patternOrder.length, ninst = t.instOrder.length;
  const patIndex = new Map(t.patternOrder.map((n, k) => [n, k]));
  const instIndex = new Map(t.instOrder.map((n, k) => [n, k]));
  const ptabAt = PTAB_AT, itabAt = ptabAt + 2 * npat, playAt = itabAt + 2 * ninst;
  let pos = playAt + t.play.length;
  const patOffs = [], patBlobs = [];
  for (const name of t.patternOrder) {
    const blob = [];
    for (const row of t.patterns.get(name).rows) {
      for (const [code, inst, gl] of row) blob.push(code, inst ? instIndex.get(inst) : 0, gl);
    }
    patOffs.push(pos);
    patBlobs.push(blob);
    pos += blob.length;
  }
  const instOffs = [], instBlobs = [];
  for (const name of t.instOrder) {
    const blob = instBytes(t.instruments.get(name));
    instOffs.push(pos);
    instBlobs.push(blob);
    pos += blob.length;
  }
  const flags = t.once ? 1 : 0;
  const loop = t.once ? 0 : t.loop;
  const out = [t.speed, t.rows, t.volume, flags, loop, t.play.length, npat, ninst];
  const u16 = (v) => [v & 255, (v >> 8) & 255];
  for (const v of [ptabAt, itabAt, playAt, 0]) out.push(...u16(v));
  for (const f of fine) out.push(...u16(f));
  for (const o of patOffs) out.push(...u16(o));
  for (const o of instOffs) out.push(...u16(o));
  for (const { name } of t.play) out.push(patIndex.get(name));
  for (const b of patBlobs) out.push(...b);
  for (const b of instBlobs) out.push(...b);
  if (out.length !== pos) throw new Error(`encode: ${out.length} bytes, expected ${pos}`);
  return Uint8Array.from(out);
}

// Seconds of one pass of play, and the notes of each voice.
function statsOf(t) {
  let frames = 0;
  const notes = [0, 0, 0];
  for (const { name } of t.play) {
    const p = t.patterns.get(name);
    frames += p.rows.length * t.speed;
    for (const row of p.rows) row.forEach(([code], v) => { if (code >= 2) notes[v]++; });
  }
  return { seconds: frames / 50, notes };
}

// Text in, bytes out. Faults: [line, message] pairs; data is null when there are any.
export function encodeTune(text) {
  const t = parseTune(text);
  if (t.faults.length) return { name: t.name, faults: t.faults, data: null, seconds: 0, notes: [0, 0, 0] };
  const { seconds, notes } = statsOf(t);
  return { name: t.name, faults: [], data: encodeParsed(t), seconds, notes };
}

// ---------------------------------------------------------------- the model and the chip

export function sidMachine() {
  const FC = 19705;                 // clocks of one frame, 50 Hz
  const PACE = [9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11720, 19532, 31251];
  const PITCH_MAX = 94 * 256 + 255;
  const ZERO_TAIL = 0xfe;
  const TWO51 = 2251799813685248;
  const FREQ_AT = 16;               // where the chip frequency table starts in the data
  const INST_HEAD = 22;             // bytes of an instrument before its lists

  function slowStep(level) {
    if (level >= 94) return 1;
    if (level >= 55) return 2;
    if (level >= 27) return 4;
    if (level >= 15) return 8;
    if (level >= 7) return 16;
    return 30;
  }
  // cumulative clocks of falling from each level, per decay/release rate
  const FALL = [];
  for (let rate = 0; rate < 16; rate++) {
    const D = new Float64Array(256);
    for (let x = 1; x < 256; x++) D[x] = D[x - 1] + 3 * PACE[rate] * slowStep(x);
    FALL.push(D);
  }
  // level after t clocks of falling from x; it stops at floor
  function fall(x, t, rate, floor) {
    if (x <= floor) return x;
    const D = FALL[rate];
    const q = D[x] - t;
    let lo = 0, hi = 256;
    while (lo < hi) {
      const mid = (lo + hi) >> 1;
      if (D[mid] < q) lo = mid + 1; else hi = mid;
    }
    if (lo < floor) return floor;
    return lo > x ? x : lo;
  }
  const u16 = (d, at) => d[at] | (d[at + 1] << 8);
  const s8 = (v) => (v & 0x80 ? v - 256 : v);
  const rec = () => ({
    dead: 0, gate: 0, gl: 0, ip: 0, cur: 0, tgt: 0, slide: 0, hasp: 0, arpi: 0, wavei: 0, vd: 0, vq: 0, vc: 0,
    vs: 0, vstep: 0, vv: 0, wval: 0, wph: 0, wfrm: 0, wto: 0, wstep: 0, wrnd: 0, rfreq: 0, rpw: 0, rctrl: 0,
    rad: 0, rsr: 0, fmode: 0, fres: 0, froute: 0,
  });

  // The player: the steps of the 6502 player, in the same order, reading the same bytes.
  class Player {
    constructor() {
      this.ram = new Uint8Array(25);
      this.data = null;
      this.stopped = 0;
      this.ended = 0;
      this.pend = null;
      this.recs = [rec(), rec(), rec(), rec()];
      this.pendad = [0, 0, 0];
      this.rf = [0, 0, 0];
      this.ft = new Int32Array(97 * 16);
    }

    start(data) {
      this.stopped = 0;
      this.recs = [rec(), rec(), rec(), rec()];
      this.pendad = [1, 1, 1];
      this._switch(data);
    }

    change(data) {
      if (this.stopped || !this.data) return;
      if (this.ended) this._switch(data);
      else this.pend = data;
    }

    stop() {
      this.stopped = 1;
    }

    _switch(data) {
      this.data = data;
      this.speed = data[0];
      this.rows = data[1];
      this.vol = data[2];
      this.once = data[3] & 1;
      this.loop = data[4];
      this.plen = data[5];
      this.ptab = u16(data, 8);
      this.itab = u16(data, 10);
      this.play = u16(data, 12);
      for (let v = 0; v < 3; v++) {
        const r = this.recs[v];
        r.dead = 1; r.gate = 0; r.gl = 0; r.hasp = 0;
        r.rctrl &= ZERO_TAIL;
      }
      for (let n = 0; n < 97 * 16; n++) this.ft[n] = u16(data, FREQ_AT + 2 * n);
      this.rf = this.speed >= 3 ? [0, 1, 2] : [0, 0, 0];
      this.pidx = 0; this.row = 0; this.fr = 0; this.ended = 0; this.pend = null;
      this.rp = this._patBase();
    }

    _patBase() {
      return u16(this.data, this.ptab + 2 * this.data[this.play + this.pidx]);
    }

    // one frame: returns the 25 registers (the same array every time)
    frame() {
      const ram = this.ram;
      if (this.stopped || !this.data) return ram;
      const d = this.data, R = this.recs;
      for (let v = 0; v < 3; v++) {
        const r = R[v];
        if (r.gl) {
          r.gl--;
          if (r.gl === 0) r.gate = 0;
        }
        if (this.fr === this.rf[v] && !this.ended) {
          const cell = this.rp + 3 * v;
          const code = d[cell], inst = d[cell + 1], gl = d[cell + 2];
          if (code === 1) { r.gate = 0; r.gl = 0; } else if (code >= 2) this._start(v, code - 2, inst, gl);
        }
        if (!r.dead) this._update(v);
        if (this.pendad[v]) {
          ram[7 * v + 5] = r.rad;
          ram[7 * v + 6] = r.rsr;
          this.pendad[v] = 0;
        }
        ram[7 * v] = r.rfreq & 255;
        ram[7 * v + 1] = r.rfreq >> 8;
        ram[7 * v + 2] = r.rpw & 255;
        ram[7 * v + 3] = (r.rpw >> 8) & 15;
        ram[7 * v + 4] = r.rctrl;
      }
      const f = R[3];
      f.rpw = f.wval;
      this._walk(f);
      ram[21] = 0;
      ram[22] = f.rpw & 255;
      ram[23] = ((f.fres << 4) | f.froute) & 255;
      ram[24] = (f.fmode | this.vol) & 255;
      this._advance();
      return ram;
    }

    _start(v, note, inst, gl) {
      const d = this.data;
      const r = this.recs[v];
      r.dead = 0; r.gate = 1; r.gl = gl;
      const ip = u16(d, this.itab + 2 * inst);
      r.ip = ip;
      r.rad = d[ip];
      r.rsr = d[ip + 1];
      this.pendad[v] = 1;
      const pstart = u16(d, ip + 5), pstep = d[ip + 7], pfrm = u16(d, ip + 8), pto = u16(d, ip + 10);
      const vdelay = d[ip + 12], vs = d[ip + 13], vstep = d[ip + 14], slide = d[ip + 15];
      const fm = d[ip + 16], ff = d[ip + 17], ft = d[ip + 18], fst = d[ip + 19], fres = d[ip + 20], fr = d[ip + 21];
      const tgt = note << 8;
      if (!(slide && r.hasp)) r.cur = tgt;
      r.tgt = tgt;
      r.hasp = 1;
      r.slide = slide;
      r.arpi = 0; r.wavei = 0;
      r.vd = vdelay; r.vq = 0; r.vc = 0; r.vs = vs; r.vstep = vstep; r.vv = 0;
      r.wval = pstart; r.wph = 0; r.wfrm = pfrm; r.wto = pto; r.wstep = pstep; r.wrnd = 1;
      if (fm) {
        const f = this.recs[3];
        f.wval = ff; f.wph = 0; f.wfrm = ff; f.wto = ft; f.wstep = fst; f.wrnd = fr;
        f.fmode = fm; f.fres = fres; f.froute = 1 << v;
      }
    }

    _update(v) {
      const d = this.data;
      const r = this.recs[v];
      const ip = r.ip;
      const nw = d[ip + 2], na = d[ip + 3], arpflags = d[ip + 4];
      if (r.slide && r.cur !== r.tgt) {
        if (r.cur < r.tgt) r.cur = Math.min(r.cur + r.slide, r.tgt);
        else r.cur = Math.max(r.cur - r.slide, r.tgt);
      }
      let a = 0;
      if (na) {
        a = s8(d[ip + INST_HEAD + nw + r.arpi]);
        if (arpflags & 1) {
          if (r.arpi < na - 1) r.arpi++;
        } else {
          r.arpi = (r.arpi + 1) % na;
        }
      }
      const vout = r.vv;
      if (r.vd) {
        r.vd--;
      } else if (r.vstep) {
        r.vv += (r.vq === 0 || r.vq === 3 ? 1 : -1) * r.vstep;
        r.vc++;
        if (r.vc === r.vs) {
          r.vc = 0;
          r.vq = (r.vq + 1) & 3;
        }
      }
      let p = r.cur + (a << 8) + vout;
      p = Math.min(Math.max(p, 0), PITCH_MAX);
      const n = p >> 8, k = (p >> 4) & 15;
      r.rfreq = this.ft[n * 16 + k];
      r.rpw = r.wval;
      this._walk(r);
      const w = d[ip + INST_HEAD + Math.min(r.wavei, nw - 1)];
      if (r.wavei < nw - 1) r.wavei++;
      r.rctrl = w | r.gate;
    }

    _walk(r) {
      if (r.wph === 2 || r.wstep === 0) return;
      const tgt = r.wph === 0 ? r.wto : r.wfrm;
      if (r.wval < tgt) r.wval = Math.min(r.wval + r.wstep, tgt);
      else if (r.wval > tgt) r.wval = Math.max(r.wval - r.wstep, tgt);
      if (r.wval === tgt) {
        if (r.wph === 0) r.wph = r.wrnd ? 1 : 2;
        else r.wph = 0;
      }
    }

    _advance() {
      this.fr++;
      if (this.fr < this.speed) return;
      this.fr = 0;
      this.row++;
      this.rp += 9;
      if (this.row < this.rows) return;
      this.row = 0;
      this.pidx++;
      if (this.pend !== null) {
        const data = this.pend;
        this.pend = null;
        this._switch(data);
      } else if (this.pidx === this.plen) {
        if (this.once) {
          this.ended = 1;
        } else {
          this.pidx = this.loop;
          this.rp = this._patBase();
        }
      } else {
        this.rp = this._patBase();
      }
    }
  }

  function biquad(mode, cut, res, rate) {
    const fc = Math.min(30 * Math.pow(2, (cut / 255) * 8), rate * 0.45);
    const q = 0.5 + res * 0.5;
    const w0 = (2 * Math.PI * fc) / rate;
    const alpha = Math.sin(w0) / (2 * q);
    const c = Math.cos(w0);
    let b;
    if (mode === 0x10) b = [(1 - c) / 2, 1 - c, (1 - c) / 2];
    else if (mode === 0x20) b = [alpha, 0, -alpha];
    else b = [(1 + c) / 2, -(1 + c), (1 + c) / 2];
    const a = [1 + alpha, -2 * c, 1 - alpha];
    return [b[0] / a[0], b[1] / a[0], b[2] / a[0], a[1] / a[0], a[2] / a[0]];
  }

  // The chip: the registers of one frame as samples. Keeps the envelopes, phases and filter between frames.
  class Chip {
    constructor(rate) {
      this.rate = rate || 44100;
      this.per = Math.round(this.rate / 50);
      const per = this.per;
      this.tc = new Float64Array(per);
      for (let i = 0; i < per; i++) this.tc[i] = Math.floor(i * (FC / per));
      this.tot = [0, 0, 0];
      this.envs = [{ level: 0, ph: 0 }, { level: 0, ph: 0 }, { level: 0, ph: 0 }];
      this.z1 = 0;
      this.z2 = 0;
      this.free = [new Float64Array(per), new Float64Array(per), new Float64Array(per)];
      this.phase = [new Float64Array(per), new Float64Array(per), new Float64Array(per)];
      this.lv = new Int32Array(per);
      this.sig = new Float64Array(per);
      this.routed = new Float64Array(per);
      this.fq = [0, 0, 0];
      this.pw = [0, 0, 0];
      this.ct = [0, 0, 0];
    }

    // envelope of one voice for each sample of the frame, into out; st: {level, ph}, ph 0 attack, 1 decay, 2 release
    env(st, gate, ad, sr, out) {
      const tc = this.tc, per = this.per;
      let level = st.level, ph = st.ph;
      const a = ad >> 4, dd = ad & 15, sus = (sr >> 4) * 17, rr = sr & 15;
      if (gate) {
        if (ph === 2) ph = 0;
        if (ph === 0 && level >= 255) ph = 1;
        if (ph === 0) {
          const pa = PACE[a];
          const tTop = (255 - level) * pa;
          for (let i = 0; i < per; i++) {
            const t = tc[i];
            let l = Math.min(255, level + Math.floor(t / pa));
            if (t >= tTop) l = fall(255, t - tTop, dd, sus);
            out[i] = l;
          }
          if (FC >= tTop) {
            st.level = fall(255, FC - tTop, dd, sus);
            st.ph = 1;
          } else {
            st.level = Math.min(255, level + Math.floor(FC / pa));
            st.ph = 0;
          }
          return;
        }
        for (let i = 0; i < per; i++) out[i] = fall(level, tc[i], dd, sus);
        st.level = fall(level, FC, dd, sus);
        st.ph = 1;
        return;
      }
      for (let i = 0; i < per; i++) out[i] = fall(level, tc[i], rr, 0);
      st.level = fall(level, FC, rr, 0);
      st.ph = 2;
    }

    // one frame of registers into out (per samples, about -1 to 1 before the limiter)
    frame(ram, out) {
      const per = this.per, tc = this.tc, tot = this.tot, free = this.free, ph = this.phase;
      const freq = this.fq, pw = this.pw, ctrl = this.ct, lv = this.lv;
      for (let v = 0; v < 3; v++) {
        freq[v] = ram[7 * v] | (ram[7 * v + 1] << 8);
        pw[v] = ram[7 * v + 2] | ((ram[7 * v + 3] & 15) << 8);
        ctrl[v] = ram[7 * v + 4];
        const f = free[v], base = tot[v], fq = freq[v];
        for (let i = 0; i < per; i++) f[i] = base + fq * tc[i];
      }
      for (let v = 0; v < 3; v++) {
        const src = (v + 2) % 3, p = ph[v], f = free[v];
        if ((ctrl[v] & 2) && freq[src]) {
          const fs = free[src], fsrc = freq[src], fv = freq[v];
          for (let i = 0; i < per; i++) p[i] = Math.floor(fv * ((fs[i] % 16777216) / fsrc)) % 16777216;
        } else {
          for (let i = 0; i < per; i++) p[i] = f[i] % 16777216;
        }
      }
      const sig = this.sig, routed = this.routed;
      sig.fill(0);
      routed.fill(0);
      const route = ram[23] & 7, fmode = ram[24] & 0x70, vol = ram[24] & 15;
      for (let v = 0; v < 3; v++) {
        const form = ctrl[v] & 0xf0;
        this.env(this.envs[v], ctrl[v] & 1, ram[7 * v + 5], ram[7 * v + 6], lv);
        let mode = 0;
        if (form & 0x10) mode = 1;
        else if (form & 0x20) mode = 2;
        else if (form & 0x40) mode = 3;
        else if (form & 0x80) mode = 4;
        if (!mode) continue;
        const p = ph[v], other = ctrl[v] & 4 ? ph[(v + 2) % 3] : null, f = free[v];
        const to = route & (1 << v) ? routed : sig;
        for (let i = 0; i < per; i++) {
          let w;
          if (mode === 1) {
            const pp = p[i], o = other ? other[i] : 0;
            const down = ((pp ^ o) >> 23) & 1;
            w = ((down ? pp ^ 0xffffff : pp) >> 11) & 0xfff;
          } else if (mode === 2) {
            w = (p[i] >> 12) & 0xfff;
          } else if (mode === 3) {
            w = (p[i] >> 12) >= pw[v] ? 0xfff : 0;
          } else {
            const k = Math.floor(f[i] / 524288) % 4294967296;
            w = ((Math.imul(k | 0, 0x9e3779b1 | 0) + 12345) >>> 20) & 0xfff;
          }
          to[i] += (w / 2047.5 - 1) * (lv[i] / 255);
        }
      }
      for (let v = 0; v < 3; v++) tot[v] = (tot[v] + freq[v] * FC) % TWO51;
      if (fmode && route) {
        const [b0, b1, b2, a1, a2] = biquad(fmode, ram[22], ram[23] >> 4, this.rate);
        let z1 = this.z1, z2 = this.z2;
        for (let i = 0; i < per; i++) {
          const x = routed[i];
          const y = b0 * x + z1;
          z1 = b1 * x - a1 * y + z2;
          z2 = b2 * x - a2 * y;
          sig[i] += y;
        }
        this.z1 = z1;
        this.z2 = z2;
      } else {
        for (let i = 0; i < per; i++) sig[i] += routed[i];
        this.z1 = 0;
        this.z2 = 0;
      }
      for (let i = 0; i < per; i++) out[i] = (sig[i] * (vol / 15)) / 2;
      return out;
    }
  }

  return { Player, Chip, FRAME_CLOCKS: FC };
}

const M = sidMachine();

// Frames of a tune played from its start, as samples at `rate` (not limited).
export function renderFrames(data, frames, rate = 44100) {
  const p = new M.Player();
  p.start(data);
  const c = new M.Chip(rate);
  const out = new Float32Array(frames * c.per);
  for (let f = 0; f < frames; f++) c.frame(p.frame(), out.subarray(f * c.per, (f + 1) * c.per));
  return out;
}

// The wav of tools/music.py: 0.85 * tanh, 16 bits.
export function toPcm16(samples) {
  const out = new Int16Array(samples.length);
  for (let i = 0; i < samples.length; i++) {
    const v = Math.round(0.85 * Math.tanh(samples[i]) * 32767);
    out[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
  }
  return out;
}

export { M as machine };
