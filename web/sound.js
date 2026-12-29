// Tunes and effects of the game, played by the SID model of web/sid.js.
//
//   const sound = await createSound({tunes});   tunes: {name: text of music/<name>.mus}
//   sound.unlock()                                  on the first click (browsers want a gesture)
//   sound.music(name | null, {fade})                same side (quorum-calm -> quorum-battle) changes at the end of a pattern
//   sound.effect(name, {near: 0..1})                true when it started (see the limits below)
//   sound.volume = {music, effects}                 0..1 each
//   sound.muted = true | false
//
// Recorded tunes: with a folder (createSound({base}), see web/fullmusic.js), a tune whose file is there plays from the file, with
// a cross-fade of about 1 s. Until the file is loaded, and when it does not load, the notes play as before.
//
// Tunes run in an AudioWorklet, made from a Blob. Where there is none, the same model renders the tune ahead, in
// pieces of half a second, into AudioBuffers. Effects are rendered once by the same chip. Limits: at most 6 effects
// at once, and the same effect not more than once in 80 ms. Muted is the default when the address has ?test=1.
import { encodeTune, renderFrames, machine } from './sid.js';
import { workletSource, WORKLET_NAME } from './worklet.js';
import { EFFECT_NAMES, renderEffect } from './sound-effects.js';
import { FullMusic } from './fullmusic.js';

const MAX_EFFECTS = 6;
const EFFECT_GAP = 0.08;
const PIECE_FRAMES = 25;          // half a second of tune per piece in the fallback
const AHEAD = 0.6;                // seconds the fallback keeps ready

// True when the address asks for the automatic tests: muted by default.
export function isTestAddress(search) {
  try {
    return new URLSearchParams(search || '').get('test') === '1';
  } catch (e) {
    return false;
  }
}

// At most `max` effects at once, the same effect not more than once in `gap` seconds. Times in seconds of the audio clock.
export function makeLimiter({ max = MAX_EFFECTS, gap = EFFECT_GAP } = {}) {
  const ends = [];
  const last = new Map();
  return {
    allow(name, now, duration) {
      for (let i = ends.length - 1; i >= 0; i--) if (ends[i] <= now) ends.splice(i, 1);
      const prev = last.get(name);
      if (prev !== undefined && now - prev < gap) return false;
      if (ends.length >= max) return false;
      ends.push(now + duration);
      last.set(name, now);
      return true;
    },
    count(now) {
      return ends.filter((e) => e > now).length;
    },
  };
}

// The family of a tune: quorum-calm and quorum-battle share one (they change at a pattern end).
function family(name) {
  const i = name.lastIndexOf('-');
  return i > 0 ? name.slice(0, i) : name;
}

// Renders a tune ahead into AudioBuffers, in pieces, for browsers without AudioWorklet.
class ChunkPlayer {
  constructor(ctx, dest, data) {
    this.ctx = ctx;
    this.dest = dest;
    this.rate = ctx.sampleRate;
    const { Player, Chip } = machine;
    this.player = new Player();
    this.player.start(data);
    this.chip = new Chip(this.rate);
    this.next = 0;
    this.sources = [];
    this.timer = null;
  }

  start() {
    this.next = this.ctx.currentTime + 0.05;
    this.pump();
    this.timer = setInterval(() => this.pump(), 150);
    if (this.timer && this.timer.unref) this.timer.unref();
  }

  pump() {
    while (this.next < this.ctx.currentTime + AHEAD) {
      const per = this.chip.per;
      const pcm = new Float32Array(PIECE_FRAMES * per);
      for (let f = 0; f < PIECE_FRAMES; f++) {
        this.chip.frame(this.player.frame(), pcm.subarray(f * per, (f + 1) * per));
      }
      for (let i = 0; i < pcm.length; i++) pcm[i] = 0.85 * Math.tanh(pcm[i]);
      const buf = this.ctx.createBuffer(1, pcm.length, this.rate);
      buf.getChannelData(0).set(pcm);
      const src = this.ctx.createBufferSource();
      src.buffer = buf;
      src.connect(this.dest);
      src.start(this.next);
      this.sources.push(src);
      this.next += pcm.length / this.rate;
      if (this.sources.length > 40) this.sources.shift();
    }
  }

  change(data) {
    this.player.change(data);
  }

  stop() {
    if (this.timer) clearInterval(this.timer);
    this.timer = null;
    for (const s of this.sources) {
      try { s.stop(); } catch (e) { /* already ended */ }
    }
    this.sources = [];
  }
}

class Sound {
  constructor(ctx, opt) {
    this.ctx = ctx;
    this.mode = 'none';
    this.tunes = new Map();
    for (const [name, text] of Object.entries(opt.tunes || {})) this.tunes.set(name, { text, data: undefined });
    this.limiter = makeLimiter();
    this.effectBuffers = new Map();
    this.warned = new Set();
    this.cur = null;            // the tune asked for last
    this.playing = null;        // the tune the player has now (it may still be fading)
    this.worklet = null;
    this.chunks = null;
    this._muted = opt.test ? true : false;
    this._volume = { music: 0.8, effects: 0.8 };
    this.timers = [];
    this.full = opt.full || null;     // FullMusic (web/fullmusic.js) or none
    this.fullNow = null;              // {name, src, gain} of the recorded tune playing
    this.notesFade = 0;
    if (ctx) {
      this.master = ctx.createGain();
      this.musicBus = ctx.createGain();
      this.fxBus = ctx.createGain();
      this.fullBus = ctx.createGain();      // the recorded tunes: own gains, so a cross-fade with the notes is simple
      this.musicBus.connect(this.master);
      this.fullBus.connect(this.master);
      this.fxBus.connect(this.master);
      this.master.connect(ctx.destination);
      this.master.gain.value = this._muted ? 0 : 1;
      this._applyVolume();
    }
  }

  get muted() {
    return this._muted;
  }

  // muted: the recorded tune stops (no work for nothing) and starts again from its beginning when sound comes back
  set muted(v) {
    const was = this._muted;
    this._muted = !!v;
    if (this.master) this.master.gain.value = this._muted ? 0 : 1;
    if (this._muted && !was) {
      this._fullStop(0.05);
    } else if (!this._muted && was && this.cur && this.full) {
      const name = this.cur;
      const entry = this.full.cached(name);
      if (entry) this._fullTo(name, entry, 1.0);
      else this.full.load(name).then((got) => { if (got && !this._muted && this.cur === name) this._fullTo(name, got, 1.0); });
    }
  }

  // a timer that removes itself from this.timers when it has run
  _later(fn, ms) {
    const t = setTimeout(() => {
      this.timers = this.timers.filter((x) => x !== t);
      fn();
    }, Math.max(0, ms));
    if (t && t.unref) t.unref();
    this.timers.push(t);
    return t;
  }

  get volume() {
    return { ...this._volume };
  }

  set volume(v) {
    this._volume = { ...this._volume, ...v };
    this._applyVolume();
  }

  _applyVolume() {
    if (this.musicBus) this.musicBus.gain.value = this._volume.music;
    if (this.fullBus) this.fullBus.gain.value = this._volume.music;
    if (this.fxBus) this.fxBus.gain.value = this._volume.effects;
  }

  // Makes the audio clock run; called from a click.
  unlock() {
    if (this.ctx && this.ctx.state === 'suspended' && this.ctx.resume) return this.ctx.resume();
    return Promise.resolve();
  }

  async _setup() {
    if (!this.ctx) return;
    const ctx = this.ctx;
    try {
      if (!ctx.audioWorklet || typeof Blob === 'undefined' || typeof URL === 'undefined' || typeof AudioWorkletNode === 'undefined') {
        throw new Error('no AudioWorklet');
      }
      const url = URL.createObjectURL(new Blob([workletSource()], { type: 'text/javascript' }));
      await ctx.audioWorklet.addModule(url);
      URL.revokeObjectURL(url);
      this.worklet = new AudioWorkletNode(ctx, WORKLET_NAME, { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [1] });
      this.worklet.connect(this.musicBus);
      this.mode = 'worklet';
    } catch (e) {
      this.worklet = null;
      this.mode = 'chunks';
    }
  }

  _data(name) {
    const t = this.tunes.get(name);
    if (!t) {
      if (!this.warned.has(name)) {
        this.warned.add(name);
        console.warn(`sound: no tune ${name}`);
      }
      return null;
    }
    if (t.data === undefined) {
      const enc = encodeTune(t.text);
      if (enc.faults.length) {
        console.warn(`sound: tune ${name} has faults: ${JSON.stringify(enc.faults)}`);
        t.data = null;
      } else {
        t.data = enc.data;
      }
    }
    return t.data;
  }

  _send(msg) {
    if (this.mode === 'worklet' && this.worklet) this.worklet.port.postMessage(msg);
  }

  _stopTune() {
    this._send({ t: 'stop' });
    if (this.chunks) this.chunks.stop();
    this.chunks = null;
  }

  _startTune(data) {
    if (!this.ctx) return;
    if (this.mode === 'worklet') {
      this._send({ t: 'play', d: data.slice() });
    } else if (this.mode === 'chunks') {
      if (this.chunks) this.chunks.stop();
      this.chunks = new ChunkPlayer(this.ctx, this.musicBus, data.slice());
      this.chunks.start();
    }
  }

  _changeTune(data) {
    if (this.mode === 'worklet') this._send({ t: 'change', d: data.slice() });
    else if (this.mode === 'chunks' && this.chunks) this.chunks.change(data.slice());
  }

  // name: a tune, or null for silence. Same family: changes at the end of the pattern playing now.
  music(name, { fade = 1.5 } = {}) {
    if (name === null) {
      this.cur = null;
      if (this.full) this.full.want(null);
      this._fullStop(fade);
      this._fadeMusic(0, fade, () => {
        if (this.cur === null) {
          this._stopTune();
          this.playing = null;
        }
      });
      return true;
    }
    const data = this._data(name);
    if (!data) return false;
    if (name === this.cur) return true;
    this.cur = name;
    if (!this.ctx) return true;
    if (this.full) {
      this.full.want(name);
      const entry = this.full.cached(name);
      if (entry) {
        this._fullTo(name, entry, fade);
        return true;
      }
      this._fullStop(fade);            // the one before goes; the notes play until this one is loaded
      this.full.load(name).then((got) => {
        if (got && this.cur === name) this._fullTo(name, got, 1.0);
      });
    }
    if (this.playing !== null && family(this.playing) === family(name)) {
      this._changeTune(data);          // the same side: it changes at the end of the pattern playing now
      if (this._busTo === 0) this._fadeMusic(1, fade / 2);     // a fade to silence (music(null)) is still going: the bus comes back up
      this.playing = name;
      return true;
    }
    if (this.playing === null) {
      this._setMusicGain(0);
      this._startTune(data);
      this.playing = name;
      this._fadeMusic(1, fade);
      return true;
    }
    this._fadeMusic(0, fade / 2, () => {
      if (this.cur !== name) return;   // another choice came meanwhile: that one counts
      this._startTune(data);
      this.playing = name;
      this._fadeMusic(1, fade / 2);
    });
    return true;
  }

  // the recorded tune: a cross-fade from whatever plays now (the notes or the tune before) to this one
  _fullTo(name, entry, fade) {
    if (this._muted) return;             // muted: the notes (silent) stand in; the tune starts when sound comes back
    if (this.fullNow && this.fullNow.name === name) return;
    const now = this.ctx.currentTime;
    const gain = this.ctx.createGain();
    gain.gain.value = 0;
    gain.connect(this.fullBus);
    const src = this.full.start(entry, gain);
    const secs = Math.max(0.01, fade);
    if (gain.gain.setValueAtTime) gain.gain.setValueAtTime(0, now);
    if (gain.gain.linearRampToValueAtTime) gain.gain.linearRampToValueAtTime(1, now + secs);
    this._fullStop(fade);
    this.fullNow = { name, src, gain };
    if (this.playing !== null) {
      // the notes fade out and stop, unless they were started again meanwhile
      const token = ++this.notesFade;
      this.playing = null;
      this._fadeMusic(0, secs, () => {
        if (token === this.notesFade && this.playing === null) this._stopTune();
      });
    }
  }

  // the recorded tune fades out and is stopped after the fade
  _fullStop(fade = 1) {
    const f = this.fullNow;
    if (!f) return;
    this.fullNow = null;
    const now = this.ctx.currentTime;
    const g = f.gain.gain;
    if (g.cancelScheduledValues) g.cancelScheduledValues(now);
    if (g.setValueAtTime) g.setValueAtTime(g.value, now);
    if (g.linearRampToValueAtTime) g.linearRampToValueAtTime(0, now + Math.max(0.01, fade));
    this._later(() => {
      try { f.src.stop(); } catch (e) { /* already ended */ }
      try { f.src.disconnect(); f.gain.disconnect(); } catch (e) { /* gone */ }
    }, Math.max(0, fade) * 1000 + 50);
  }

  _setMusicGain(v) {
    if (this.musicBus) this.musicBus.gain.value = v === 0 ? 0 : this._volume.music;
  }

  _fadeMusic(to, secs, done) {
    if (!this.musicBus) {
      if (done) done();
      return;
    }
    const now = this.ctx.currentTime;
    const g = this.musicBus.gain;
    const target = to === 0 ? 0 : this._volume.music;
    this._busTo = to;                // where the bus is heading: a same-family tune after a fade to silence needs it
    if (g.cancelScheduledValues) g.cancelScheduledValues(now);
    if (g.setValueAtTime) g.setValueAtTime(g.value, now);
    if (g.linearRampToValueAtTime) g.linearRampToValueAtTime(target, now + Math.max(0.01, secs));
    else g.value = target;
    if (done) {
      this._later(done, Math.max(0, secs) * 1000);
    }
  }

  _effectBuffer(name) {
    if (this.effectBuffers.has(name)) return this.effectBuffers.get(name);
    let buf = null;
    if (this.ctx) {
      const { samples } = renderEffect(name, this.ctx.sampleRate);
      buf = this.ctx.createBuffer(1, samples.length, this.ctx.sampleRate);
      buf.getChannelData(0).set(samples);
    }
    this.effectBuffers.set(name, buf);
    return buf;
  }

  // near: 0 far away (quiet), 1 right here. Returns true when it started.
  effect(name, { near = 1 } = {}) {
    if (!EFFECT_NAMES.includes(name)) {
      if (!this.warned.has(name)) {
        this.warned.add(name);
        console.warn(`sound: no effect ${name}`);
      }
      return false;
    }
    if (!this.ctx || this._muted) return false;
    const buf = this._effectBuffer(name);
    const now = this.ctx.currentTime;
    if (!this.limiter.allow(name, now, buf.duration)) return false;
    const src = this.ctx.createBufferSource();
    src.buffer = buf;
    const g = this.ctx.createGain();
    g.gain.value = 0.25 + 0.75 * Math.min(1, Math.max(0, near));
    src.connect(g);
    g.connect(this.fxBus);
    src.start(now);
    return true;
  }

  close() {
    for (const t of this.timers) clearTimeout(t);
    this.timers = [];
    this._fullStop(0);
    this._stopTune();
    if (this.worklet) this.worklet.disconnect();
  }
}

// The sound of the page. In tests and in node there is no AudioContext: pass {ctx} (a stand-in with the same parts).
export async function createSound(opt = {}) {
  let ctx = opt.ctx || null;
  if (!ctx && typeof AudioContext !== 'undefined') {
    try {
      ctx = new AudioContext();
    } catch (e) {
      ctx = null;
    }
  }
  const search = opt.search !== undefined ? opt.search : (typeof location !== 'undefined' ? location.search : '');
  const test = opt.test !== undefined ? !!opt.test : isTestAddress(search);
  // the recorded tunes: from the folder beside the page (opt.base, an address that ends with /); none without an AudioContext
  const full = opt.full !== undefined ? opt.full : (ctx && opt.base ? new FullMusic({ ctx, base: opt.base, fetchFn: opt.fetchFn, log: opt.log }) : null);
  const sound = new Sound(ctx, { tunes: opt.tunes, test, full });
  await sound._setup();
  return sound;
}
