// The recorded tunes of the page: music/full/<name>.mp3 and music/full/music.json, by the contract in music/full/README.md.
// The file is decoded by the browser and played as one buffer; the loop is the buffer's own (Web Audio plays from 0,
// jumps from S+L back to S). Nothing here is needed: without the folder, or when a file does not load, the notes of
// music/*.mus play (web/sound.js decides).
//
//   const full = new FullMusic({ ctx, base: 'http://.../music/full/' });
//   const entry = await full.load('quorum-battle');      {name, buffer, start, loop, seconds} or null
//   full.cached('quorum-battle')                          the same entry, at once, once it is loaded; else undefined
//   full.start(entry, gainNode)                           a source playing it into gainNode; returns the source
//   full.want(name)                                       the tune the page wants now: it is not let go to make room
//
// Memory: the decoded buffers of at most two tunes are kept (the one playing and the one coming); the rest are dropped.

const MARGIN = 0.5;          // seconds of the loop's end before S and of its beginning after S+L (the contract)
const EPS = 1e-6;
const KEEP = 2;

// null when a music.json entry is as the contract says; else what is wrong with it
export function checkEntry(e) {
  if (!e || typeof e !== 'object') return 'not an object';
  const { start, loop, seconds } = e;
  if (![start, loop, seconds].every((v) => typeof v === 'number' && Number.isFinite(v))) return 'not numbers';
  if (start < 0 || loop < 0 || seconds <= 0) return 'out of range';
  if (loop === 0) return null;                             // played once, from 0
  if (start < MARGIN - EPS) return 'less than 0.5 s before the loop';
  if (seconds < start + loop + MARGIN - EPS) return 'less than 0.5 s after the loop';
  return null;
}

// the loop's arithmetic: where the playhead jumps (from, to) and what stands beside the loop (lead, tail), in seconds
export function loopPlan(e) {
  const from = e.start + e.loop;
  return { from, to: e.start, lead: e.start, tail: e.seconds - from, loop: e.loop };
}

// the tune's whole sequence as the page plays it: [0, S+L) once, then the loop [S, S+L) again and again (none when loop is 0)
export function playOrder(e) {
  if (e.loop === 0) return [{ from: 0, to: e.seconds }];
  return [{ from: 0, to: e.start + e.loop, then: e.start }];
}

// fetch as a plain function: the browser's fetch refuses to run with another object as its "this" (Illegal invocation)
function defaultFetch() {
  return typeof fetch !== 'undefined' ? (url, opt) => fetch(url, opt) : null;
}

export class FullMusic {
  // ctx: an AudioContext (or a stand-in); base: the folder's address (ends with /); fetchFn: fetch by default
  constructor({ ctx, base, fetchFn = defaultFetch(), log = () => {} }) {
    this.ctx = ctx;
    this.base = base;
    this.fetchFn = fetchFn;
    this.log = log;
    this.entries = null;               // the manifest, once read: name -> entry (null: none)
    this.manifestP = null;
    this.loads = new Map();            // name -> promise of an entry or null
    this.done = new Map();             // name -> entry, once decoded
    this.wanted = null;                // the tune the page wants now (never let go, unless nothing else can be)
  }

  // the tune the page wants now (null: none)
  want(name) {
    this.wanted = name;
  }

  // the music.json of the folder, read once: a map of valid entries; null when there is no folder or no file
  // A failed read is not kept: the next tune asked for reads it again.
  manifest() {
    if (!this.manifestP) {
      this.manifestP = (async () => {
        if (!this.fetchFn || !this.base) return null;
        try {
          const res = await this.fetchFn(this.base + 'music.json');
          if (!res || !res.ok) return this._retryManifest();
          const all = await res.json();
          const out = {};
          for (const [name, e] of Object.entries(all || {})) {
            const bad = checkEntry(e);
            if (bad) this.log(`full music: ${name} ${bad}; played from its notes`);
            else out[name] = e;
          }
          return out;
        } catch (err) {
          return this._retryManifest();
        }
      })();
    }
    return this.manifestP;
  }

  _retryManifest() {
    this.manifestP = null;
    return null;
  }

  // the decoded entry of a tune, when it is there already (no wait)
  cached(name) {
    return this.done.get(name);
  }

  // the decoded entry of a tune: {name, buffer, start, loop, seconds}; null when the folder or the file does not load
  load(name) {
    if (this.loads.has(name)) return this.loads.get(name);
    const p = this._load(name).then((entry) => {
      if (!entry) this.loads.delete(name);     // a failed file is tried again the next time it is asked for
      return entry;
    });
    this.loads.set(name, p);
    return p;
  }

  async _load(name) {
    const m = await this.manifest();
    if (!m || !m[name]) return null;
    const e = m[name];
    try {
      const res = await this.fetchFn(this.base + name + '.mp3');
      if (!res || !res.ok) return null;
      const buffer = await this.ctx.decodeAudioData(await res.arrayBuffer());
      if (Math.abs(buffer.duration - e.seconds) > 0.25) {
        this.log(`full music: ${name} is ${buffer.duration.toFixed(2)} s, music.json says ${e.seconds}; played from its notes`);
        return null;
      }
      const entry = { name, buffer, start: e.start, loop: e.loop, seconds: e.seconds };
      this.done.set(name, entry);
      this._trim(name);
      return entry;
    } catch (err) {
      return null;
    }
  }

  // keeps the newest KEEP decoded tunes; the one just loaded and the one wanted now are kept too
  _trim(keep) {
    const names = [...this.done.keys()];
    while (names.length > KEEP) {
      const drop = names.find((n) => n !== keep && n !== this.wanted);
      if (drop === undefined) break;
      this.done.delete(drop);
      this.loads.delete(drop);
      names.splice(names.indexOf(drop), 1);
    }
  }

  // a source that plays the entry into the gain node: with the loop of the file when it has one
  start(entry, gain) {
    const src = this.ctx.createBufferSource();
    src.buffer = entry.buffer;
    if (entry.loop > 0) {
      src.loop = true;
      src.loopStart = entry.start;
      src.loopEnd = entry.start + entry.loop;
    }
    src.connect(gain);
    src.start(0);
    return src;
  }
}
