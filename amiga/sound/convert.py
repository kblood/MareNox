"""Build the resident Amiga sound bank from the game's scores and effect recipes."""
import argparse
from functools import lru_cache
import math
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "pc")]
import music
import pack_sound

CLOCK = 3546895
MIN_PERIOD = 124
MAX_PERIOD = 511
LENGTHS = (128, 64, 32, 16, 8, 4)
# The centre frequencies of the prepared low-pass waves, in multiples of the note.
BANDS = (1, 2.8, 6, math.inf)
TRI, SAW, PULSE, NOISE, RING, OFF = 0, 1, 2, 6, 7, 8
FAMILIES = OFF
WAVE_RMS = 0.48
OUTPUT_GAIN = 0.65
PCUT_BIAS = 32
FILTER_ZERO = 64
FILTER_SIZE = 128
BLOCK_FRAMES = 16
CLOCKS = np.arange(music.PER_FRAME) * music.FRAME_CLOCKS // music.PER_FRAME


def inputs():
    tunes = [(path.stem, music.load(path)) for path in sorted((ROOT / "music").glob("*.mus"))]
    effects = [(name, music.parse(score)) for name, score in pack_sound.effects_text()]
    for name, tune in tunes + effects:
        if tune.faults:
            raise music.MusicError(f"{name}: {tune.faults}")
    return tunes, effects


def pack_words(words):
    words = tuple(words)
    return struct.pack(f">{len(words)}H", *words)


def pulse_width(family):
    return (family - PULSE + 1) / 8


def waveform(family, length, cutoff, repeats):
    """Fourier synthesis without partials at or above the sample Nyquist limit."""
    phase = np.arange(length * repeats) / (length * repeats)
    harmonic = np.arange(1, length * repeats // 2, dtype=float)
    freq = harmonic / repeats
    response = np.ones_like(freq) if math.isinf(cutoff) else 1 / np.sqrt(1 + (freq / cutoff) ** 4)
    if family == NOISE:
        # A long prepared noise loop keeps individual blows from sounding pitched.
        rng = np.random.default_rng(16)
        coeffs = np.exp(2j * np.pi * rng.random(len(harmonic)))
        response *= np.sinc(freq / 32)
    elif family == TRI or family == RING:
        coeffs = -np.where(harmonic % 2, 1 / harmonic ** 2, 0).astype(complex)
        if family == RING:
            coeffs = np.where(harmonic == 1, -0.75, coeffs * 2.2)
            if len(coeffs) >= 2:
                coeffs[1] = 0.34j
    elif family == SAW:
        coeffs = 1j / harmonic
    else:
        # Centred duty cycle keeps the pulse's phase stable across width steps.
        coeffs = np.sin(np.pi * harmonic * pulse_width(family)) / harmonic
    values = np.real((response * coeffs) @ np.exp(2j * np.pi * harmonic[:, None] * phase))
    values = values / np.sqrt(np.mean(values ** 2)) * (128 * WAVE_RMS)
    return np.clip(np.round(values), -127, 127).astype(np.int8).tobytes()


def waves():
    bank = bytearray()
    offsets = []
    cache = {}
    for family in range(FAMILIES):
        for cutoff in BANDS:
            for length in LENGTHS:
                repeats = 2 if family == NOISE else 1
                wave = waveform(family, length, cutoff, repeats)
                if wave not in cache:
                    cache[wave] = len(bank)
                    bank.extend(wave)
                offsets.append(cache[wave])
    return bytes(bank), offsets


class WaveBank:
    def __init__(self):
        data, offsets = waves()
        self.data = bytearray(data)
        self.offsets = {}
        self.lengths = {}
        for family in range(FAMILIES):
            for band in range(len(BANDS)):
                for index, length in enumerate(LENGTHS):
                    repeats = 2 if family == NOISE else 1
                    offset = offsets[(family * len(BANDS) + band) * len(LENGTHS) + index]
                    self.offsets[family, band, index] = offset
                    self.lengths[offset, length * repeats] = length

    def select(self, family, band, index):
        key = family, band, index
        length = LENGTHS[index] if index >= 0 else LENGTHS[0] << -index
        repeats = 2 if family == NOISE else 1
        if key not in self.offsets:
            # Very low notes need a longer cycle to cap the restart wait.
            # Add only the longer samples actually used by the shipped scores.
            self.offsets[key] = len(self.data)
            self.lengths[len(self.data), length * repeats] = length
            self.data.extend(waveform(family, length, BANDS[band], repeats))
        return self.offsets[key], length * repeats // 2


def pitch():
    words, cutoff = [], []
    for f in music.fine_table(*music.freq_tables())[:music.PITCH_MAX // 16 + 1]:
        hz = f * music.CLOCK / 2**24
        index, period = next((index, max(MIN_PERIOD, round(CLOCK / (length * hz))))
                             for index, length in enumerate(LENGTHS)
                             if CLOCK / (length * hz) >= MIN_PERIOD - 0.5)
        words.append(index << 12 | period)
        cutoff.append(PCUT_BIAS + round(255 / 8 * math.log2(hz / 30)))
    return words, cutoff


def gain_tables(resonances):
    # The AC power of the source shapes. A pulse has duty-dependent DC, which
    # the Amiga output removes, so only its AC power is matched.
    raw = [1 / math.sqrt(3), 1 / math.sqrt(3)]
    raw += [2 * math.sqrt(pulse_width(w) * (1 - pulse_width(w))) for w in range(PULSE, NOISE)]
    raw += [1 / math.sqrt(3), 1 / math.sqrt(3)]
    dry = [round(64 * OUTPUT_GAIN * rms / WAVE_RMS) for rms in raw]
    filt = []
    # Band and gain at a log cutoff difference in units of the SID cutoff register.
    for res in range(resonances):
        for i in range(-FILTER_ZERO, FILTER_SIZE - FILTER_ZERO):
            ratio = 2 ** (i * 8 / 255)
            omega = 1 / ratio
            q = 0.5 + 0.5 * res
            response = 1 / math.hypot(1 - omega**2, omega / q)
            band = sum(ratio > x for x in (1.7, 4, 10))
            filt.append(band << 8 | max(1, min(255, round(64 * response))))
    return dry, filt


@lru_cache(maxsize=None)
def envelope(state, gate, ad, sr):
    levels, next_state = music._env(state, gate, ad, sr, CLOCKS)
    return next_state, round(np.sqrt(np.mean(levels * levels)))


class ScoreFrames:
    """Resolve the SID register timeline to Paula sample and volume commands."""

    def __init__(self, tune, effect, tables):
        self.tune = tune
        self.voices = 1 if effect else 3
        self.model = music.Model()
        self.data = music.encode(tune)
        self.model.start(self.data)
        self.env = [(0, 0)] * self.voices
        self.samples, self.dry, self.filters, self.periods = tables
        highest = 0
        highs = dict.fromkeys(tune.inst_order, 0)
        for name, _ in tune.play:
            for row in tune.patterns[name].rows:
                for code, inst, _ in row[:self.voices]:
                    if inst:
                        highest = max(highest, code - 2)
                        highs[inst] = max(highs[inst], code - 2)
        self.lengths = {}
        for index, name in enumerate(tune.inst_order):
            inst = tune.instruments[name]
            if inst.filt and inst.filt[0] != music.FILTER_BITS["lp"]:
                raise music.MusicError(f"{tune.name}: Paula bank supports low-pass recipes")
            if any(w & 2 for w in inst.waves):
                raise music.MusicError(f"{tune.name}: Paula bank does not support oscillator sync")
            ad = music.inst_bytes(inst)
            high = (highest if inst.slide else highs[name]) + max(inst.arps, default=0)
            top = min(music.PITCH_MAX, max(0, high * 256 + ad[13] * ad[14]))
            ip = music.u16(self.data, self.model.itab + index * 2)
            self.lengths[ip] = self.periods[self.model.ft[top >> 4]][0]

    def state(self):
        return tuple(tuple(getattr(rec, field) for field in music.Rec.FIELDS) for rec in self.model.recs), tuple(self.env)

    def frame(self):
        model = self.model
        notes = [not model.ended and model.fr == model.rf[v] and self.data[model.rp + 3*v] > 1
                 for v in range(self.voices)]
        regs = model.frame()
        return tuple(self.channel(regs, v, marker) for v, marker in enumerate(notes))

    def channel(self, regs, v, marker):
        lo, hi, pw_lo, pw_hi, ctrl, ad, sr = regs[7*v:7*v+7]
        self.env[v], rms = envelope(self.env[v], ctrl & 1, ad, sr)
        if not (ctrl & 0xf0 and rms and self.tune.volume):
            return 0, 0, 0, 0, marker
        length, per, log_hz = self.periods[lo | hi << 8]
        fixed = self.lengths[self.model.recs[v].ip]
        if fixed > length:
            per <<= fixed - length
            length = fixed
        while per > MAX_PERIOD:
            per = (per + 1) >> 1
            length -= 1
        if ctrl & 64:
            duty = (pw_hi << 8) | pw_lo
            width = max(1, (min(duty, 4096 - duty) + 256) >> 9)
            family = PULSE + width - 1
        elif ctrl & 128:
            family = NOISE
        elif ctrl & 32:
            family = SAW
        else:
            family = RING if ctrl & 4 else TRI
        band = len(BANDS) - 1
        gain = self.dry[family]
        if regs[23] & (1 << v):
            diff = max(0, min(FILTER_SIZE - 1, regs[22] - log_hz + FILTER_ZERO + PCUT_BIAS))
            filt = self.filters[(regs[23] >> 4) * FILTER_SIZE + diff]
            band, multiplier = filt >> 8, filt & 255
            gain = gain * multiplier >> 6
        scale = self.tune.volume * 17
        level = (rms * scale + 128) >> 8
        volume = max(1, min(64, (level * gain + 128) >> 8))
        at, words = self.samples.select(family, band, length)
        return at, words, per, volume, marker

    def frames(self, count):
        return [self.frame() for _ in range(count)]


def score_tables(samples, scores):
    periods, cutoff = pitch()
    pitch_ids = music.fine_table(*music.freq_tables())
    by_freq = {f: (periods[i] >> 12, periods[i] & 4095, cutoff[i])
               for i, f in enumerate(pitch_ids[:len(periods)])}
    resonances = 1 + max(i.filt[4] for _, t in scores for i in t.instruments.values() if i.filt)
    dry, filt = gain_tables(resonances)
    return samples, dry, filt, by_freq


class FrameBank:
    """Share fixed-size phrases and their track lists across all scores."""

    def __init__(self):
        self.phrases = bytearray()
        self.phrase_offsets = {}

    def phrase(self, frames, previous, first):
        out = bytearray()
        wait = 0
        for i, (*fields, note) in enumerate(frames):
            wave, words, per, vol = fields
            curr = (wave, words, per, vol) if vol else previous[:3] + (0,)
            flags = 16 if note else 0
            restart = bool(vol and (not previous[3] or (first and i == 0)))
            for j, (new, old) in enumerate(zip(curr, previous)):
                if new != old or restart or (first and i == 0 and j == 3):
                    flags |= 1 << j
            if not flags:
                wait += 1
                continue
            if wait:
                out.append(64 + wait)
                wait = 0
            if flags == 8:
                out.append(vol)
            else:
                out.append(128 + flags)
                for j, value in enumerate(curr):
                    if flags & (1 << j):
                        field = value.bit_length() - 1 if j == 1 else value
                        out.extend(field.to_bytes(2 if j in (0, 2) else 1, "big"))
            previous = curr
        if wait:
            out.append(64 + wait)
        phrase = bytes(out)
        if phrase not in self.phrase_offsets:
            self.phrase_offsets[phrase] = len(self.phrases)
            self.phrases.extend(phrase)
        return self.phrase_offsets[phrase], previous

    def score(self, source):
        t = source.tune
        duration = t.speed * t.rows
        patterns = [source.frames(duration) for _ in t.play]
        loop = 0
        once = 0
        if t.once:
            once = len(patterns)
            tail = []
            states = {}
            while len(tail) < 4096:
                before = source.state()
                if before in states:
                    stable = states[before]
                    if stable:
                        patterns.append(tail[:stable])
                    loop = len(patterns)
                    patterns.append(tail[stable:])
                    break
                states[before] = len(tail)
                tail.append(source.frame())
                if all(frame[3] == 0 for frame in tail[-1]) and all(
                        state == (0, 2) for state in source.env):
                    patterns.append(tail)
                    loop = len(patterns)
                    patterns.append(tail[-1:])
                    break
            else:
                raise music.MusicError(f"{t.name}: once-only tail does not settle")
        else:
            # Begin the repeating loop after the first pass, which may have
            # entered its loop point with a different releasing envelope.
            loop = len(patterns)
            extra = len(t.play) - t.loop
            last = [source.frames(duration) for _ in range(extra)]
            for _ in range(8):
                after = [source.frames(duration) for _ in range(extra)]
                if last == after:
                    patterns.extend(last)
                    break
                patterns.extend(last)
                loop += extra
                last = after
            else:
                raise music.MusicError(f"{t.name}: repeat does not settle")
        tracks = {}
        entries = []
        stride = 2 + 2 * source.voices
        directory_end = 6 + stride * len(patterns)
        track_data = bytearray()
        for pattern in patterns:
            entry = [len(pattern)]
            for voice in zip(*pattern):
                previous = (0, 0, 0, 0)
                track = []
                for at in range(0, len(voice), BLOCK_FRAMES):
                    offset, previous = self.phrase(voice[at:at+BLOCK_FRAMES], previous, at == 0)
                    track.append(offset)
                key = pack_words(track)
                if key not in tracks:
                    tracks[key] = directory_end + len(track_data)
                    track_data.extend(key)
                entry.append(tracks[key])
            entries.extend(entry)
        header = (directory_end, 6 + loop * stride, 6 + once * stride if once else 0)
        return pack_words(header) + pack_words(entries) + track_data


def write_array(ctype, name, data, prefix=""):
    lines = [", ".join(str(x) for x in data[i:i+16]) + "," for i in range(0, len(data), 16)]
    return f"const {ctype} {name}[{len(data)}]{prefix} = {{\n    " + "\n    ".join(lines) + "\n};\n"


def build(out):
    tunes, effects = inputs()
    frame_bank = FrameBank()
    blob = bytearray()
    sizes, offsets = {}, []
    samples = WaveBank()
    tables = score_tables(samples, tunes + effects)
    for effect, scores in enumerate((tunes, effects)):
        for name, tune in scores:
            block = frame_bank.score(ScoreFrames(tune, effect, tables))
            sizes[name] = len(block)
            offsets.append(len(blob))
            blob.extend(block)
    out.mkdir(parents=True, exist_ok=True)
    fields = [
        ("unsigned char", "snd_wave", samples.data),
        ("unsigned char", "snd_phrases", bytes(frame_bank.phrases)),
        ("unsigned char", "snd_songs", bytes(blob)),
        ("unsigned short", "snd_song_at", offsets),
    ]
    defs = {"SND_BLOCK_FRAMES": BLOCK_FRAMES}
    ids = {f"SND_{kind}_COUNT": len(scores) for kind, scores in (("TUNE", tunes), ("FX", effects))}
    for kind, scores in (("TUNE", tunes), ("FX", effects)):
        ids.update((f"SND_{kind}_{name.upper().replace('-', '_')}", i) for i, (name, _) in enumerate(scores))
    notice = "/* Generated by amiga/sound/convert.py. */\n"
    (out / "sound_ids.h").write_text(notice + "".join(f"#define {k} {v}\n" for k, v in ids.items()), encoding="ascii")
    (out / "sound_data.h").write_text(notice + "".join(f"#define {k} {v}\n" for k, v in defs.items())
                                      + "".join(f"extern const {t} {n}[{len(d)}];\n" for t, n, d in fields), encoding="ascii")
    (out / "sound_data.c").write_text(notice + '#include "sound_data.h"\n'
                                     + "".join(write_array(t, n, d, ' __attribute__((section(".chip.sound"), aligned(2)))'
                                                           if n == "snd_wave" else "") for t, n, d in fields), encoding="ascii")
    (out / "sound_wave.bin").write_bytes(samples.data)
    frames = [t.speed * t.rows * len(t.play) + (60 if t.once else t.speed * t.rows) for _, t in tunes]
    (out / "sound_frames.h").write_text(notice + "static const unsigned short sound_frames[] = {"
                                        + ", ".join(map(str, frames)) + "};\n", encoding="ascii")
    return sizes, {n: len(d) * (2 if t == "unsigned short" else 1) for t, n, d in fields}, tables


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path, nargs="?", default=HERE / "built")
    args = parser.parse_args()
    sizes, sections, _ = build(args.out)
    print(f"{len(sizes)} scores ({sections['snd_songs']} bytes), {sections['snd_wave']} bytes of chip waves, "
          f"{sum(sections.values())} bytes of data")


if __name__ == "__main__":
    main()
