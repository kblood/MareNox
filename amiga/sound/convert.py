"""Build the resident Amiga sound bank from the game's scores and effect recipes."""
import argparse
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
ENV_PAGE = 16


def inputs():
    tunes = [(path.stem, music.load(path)) for path in sorted((ROOT / "music").glob("*.mus"))]
    effects = [(name, music.parse(score)) for name, score in pack_sound.effects_text()]
    for name, tune in tunes + effects:
        if tune.faults:
            raise music.MusicError(f"{name}: {tune.faults}")
    return tunes, effects


class Envelopes:
    """Intern pages of exact SID frame-end level and rounded in-frame RMS."""

    def __init__(self):
        self.clocks = np.arange(music.PER_FRAME) * music.FRAME_CLOCKS // music.PER_FRAME
        self.curves = {}
        self.pages = {}
        self.directory = []

    def curve(self, phase, ad, sr):
        # Unused ADSR fields cannot affect the result. Share across scores.
        if phase == 1:
            ad &= 15
            sr &= 240
        elif phase == 2:
            ad = 0
            sr &= 15
        else:
            sr &= 240
        key = phase, ad, sr
        if key in self.curves:
            return self.curves[key]
        at = len(self.directory)
        self.curves[key] = at
        table = bytearray()
        for level in range(256):
            env, (next_level, _) = music._env((level, phase), phase != 2, ad, sr, self.clocks)
            rms = round(np.sqrt(np.mean(env * env)))
            table.extend((next_level, rms))
        for first in range(0, len(table), 2 * ENV_PAGE):
            page = bytes(table[first:first + 2 * ENV_PAGE])
            offset = self.pages.setdefault(page, len(self.pages) * ENV_PAGE)
            self.directory.append(offset)
        return at

    def instrument(self, inst, length):
        head = bytearray(music.inst_bytes(inst))
        attack, decay, release = (self.curve(phase, *head[:2]) for phase in range(3))
        # Attack can cross the top within a frame, so the phase transition is
        # decided from the initial level and the attack clock count.
        at_top = max(0, 255 - music.FRAME_CLOCKS // music.PACE[head[0] >> 4])
        head[0] = at_top
        head[4] = length if not head[4] else length | 128
        head[1] = (head[1] >> 4) * 17
        if inst.filt and inst.filt[0] != music.FILTER_BITS["lp"]:
            raise music.MusicError("Paula bank supports low-pass filter recipes")
        waves = [RING if w & 4 and w & 16 else {0: OFF, 16: TRI, 32: SAW, 64: PULSE, 128: NOISE}[w & 240]
                 for w in inst.waves]
        if any(w & 2 for w in inst.waves):
            raise music.MusicError("Paula bank does not support oscillator sync")
        head[music.INST_HEAD:music.INST_HEAD + len(waves)] = bytes(waves)
        return struct.pack(">3H", attack, decay, release) + head

    def words(self):
        return struct.unpack(f">{len(self.pages) * ENV_PAGE}H", b"".join(self.pages))


def song_block(tune, envelopes, effect=False):
    """Each play entry points to shared sparse tracks, as in the C64 bank."""
    channel_count = 1 if effect else 3
    instruments = {name: index for index, name in enumerate(tune.inst_order)}
    highs = dict.fromkeys(instruments, 0)
    highest_note = max((code - 2 for pat in tune.patterns.values() for row in pat.rows
                        for code, _, _ in row if code > 1), default=0)
    for pat in tune.patterns.values():
        for row in pat.rows:
            for code, name, _ in row:
                if name:
                    highs[name] = max(highs[name], code - 2)
    pitch_words, _ = pitch()
    tracks = {}
    entries = []
    for name, _ in tune.play:
        pattern = tune.patterns[name]
        entry = []
        for cells in list(zip(*pattern.rows))[:channel_count]:
            track = bytearray()
            empty = 0
            for code, inst, gate in cells:
                if not code:
                    empty += 1
                    continue
                if empty:
                    track.append(127 + empty)
                    empty = 0
                track.append(code - 1)
                if code > 1:
                    track.extend((2 * instruments[inst], gate))
            if empty:
                track.append(127 + empty)
            track = bytes(track)
            entry.append(track)
            tracks[track] = 0
        entries.append(entry)

    play_at = 8
    inst_at = play_at + 2 * channel_count * len(entries)
    at = inst_at + 2 * len(instruments)
    for track in tracks:
        tracks[track] = at
        at += len(track)
    instrument_data = bytearray()
    instrument_offsets = []
    for name in instruments:
        instrument_offsets.append(at + len(instrument_data))
        inst = tune.instruments[name]
        # Keeping the playback length stable across an instrument's glide,
        # arpeggio and vibrato avoids a DMA restart every time pitch crosses
        # a length boundary. The register still changes on every such frame.
        hi = highest_note if inst.slide else highs[name]
        hi += max(inst.arps, default=0)
        vb = music.inst_bytes(inst)
        top = min(music.PITCH_MAX, max(0, 256 * hi + vb[13] * vb[14]))
        length = pitch_words[top >> 4] >> 12
        instrument_data.extend(envelopes.instrument(inst, length))
    play = pack_words(tracks[track] for entry in entries for track in entry)
    assert at + len(instrument_data) < 65536
    return (bytes((tune.speed, tune.rows, tune.volume, int(tune.once), tune.loop, len(entries)))
            + pack_words([inst_at]) + play + pack_words(instrument_offsets) + b"".join(tracks)
            + instrument_data)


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


def write_array(ctype, name, data, prefix=""):
    lines = [", ".join(str(x) for x in data[i:i+16]) + "," for i in range(0, len(data), 16)]
    return f"const {ctype} {name}[{len(data)}]{prefix} = {{\n    " + "\n    ".join(lines) + "\n};\n"


def build(out):
    tunes, effects = inputs()
    env = Envelopes()
    blob = bytearray()
    sizes, offsets = {}, []
    for effect, scores in enumerate((tunes, effects)):
        for name, tune in scores:
            block = song_block(tune, env, effect=bool(effect))
            sizes[name] = len(block)
            offsets.append(len(blob))
            blob.extend(block)
    wave, wave_offsets = waves()
    periods, cutoff = pitch()
    resonances = 1 + max(i.filt[4] for _, t in tunes + effects for i in t.instruments.values() if i.filt)
    dry, filt = gain_tables(resonances)
    out.mkdir(parents=True, exist_ok=True)
    fields = [
        ("unsigned char", "snd_wave", wave),
        ("unsigned short", "snd_wave_at", wave_offsets),
        ("unsigned short", "snd_pitch", periods),
        ("unsigned char", "snd_pcut", cutoff),
        ("unsigned char", "snd_dry", dry),
        ("unsigned short", "snd_filter", filt),
        ("unsigned short", "snd_env_dir", env.directory),
        ("unsigned short", "snd_env", env.words()),
        ("unsigned char", "snd_songs", bytes(blob)),
        ("unsigned short", "snd_song_at", offsets),
    ]
    defs = {"SND_FILTER_ZERO": FILTER_ZERO, "SND_FILTER_SIZE": FILTER_SIZE, "SND_PCUT_BIAS": PCUT_BIAS}
    for name in ("TRI", "SAW", "PULSE", "NOISE", "RING", "OFF"):
        defs["SND_W_" + name] = globals()[name]
    defs["SND_BANDS"] = len(BANDS)
    defs["SND_LENGTHS"] = len(LENGTHS)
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
    (out / "sound_wave.bin").write_bytes(wave)
    frames = [t.speed * t.rows * len(t.play) + (60 if t.once else t.speed * t.rows) for _, t in tunes]
    (out / "sound_frames.h").write_text(notice + "static const unsigned short sound_frames[] = {"
                                        + ", ".join(map(str, frames)) + "};\n", encoding="ascii")
    return sizes, {n: len(d) * (2 if t == "unsigned short" else 1) for t, n, d in fields}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path, nargs="?", default=HERE / "built")
    args = parser.parse_args()
    sizes, sections = build(args.out)
    print(f"{len(sizes)} scores ({sections['snd_songs']} bytes), {sections['snd_wave']} bytes of chip waves, "
          f"{sum(sections.values())} bytes of data")


if __name__ == "__main__":
    main()
