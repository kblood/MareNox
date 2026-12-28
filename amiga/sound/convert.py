#!/usr/bin/env python3
"""The sound of the Amiga: the wave tables, the pitch table and the tunes, as C data for amiga/sound/music.c.

  python amiga/sound/convert.py [outdir]     writes outdir/sound_data.c, sound_data.h, sound_ids.h (default amiga/sound/built)

What it makes (the same source as the PC: music/*.mus and web/sound-effects.js, read with tools/music.py):
- Wave tables for Paula, 8-bit signed, looped. Families: triangle, saw, pulse with four widths (1/8, 1/4, 3/8, 1/2; a
  wider pulse is the same sound with its sign turned round), noise, and a bell (sine with a third harmonic, for the
  Quorum's ring modulated glass). Each family in four lengths (128, 64, 32, 16 bytes) and four band limits: the first
  1, then 3, 8 and all harmonics. The band limit stands in for the SID's filter: a note is sent through the variant
  whose harmonics are below the cut-off. A table of N bytes has no harmonic above N/2, so a note at the period the
  chip allows (124 colour clocks at least) never folds back: that is why the lengths are short for high notes.
  Index 0 of the table is 16 bytes of silence.
- The pitch table: for each sixteenth of a half tone (97 notes), the chip's period for a 128-byte cycle, times 16,
  as a 16-bit number T. A table of N bytes plays at period (T << s) >> 4 with N = 128 >> s; so the period of any length
  is a shift of one number (see music.c).
- The cut-off in Hz for each filter value 0-255 (the SID's 30 * 2^(cut/255*8)), for choosing the band limit.
- Each tune and each effect as a song: header, pattern table, instrument table, play list, patterns and instruments.
  Layout in music.c (the comments there and docs/AMIGA-SOUND.md). The envelopes are turned into per-frame steps
  here: attack linear, decay and release exponential, with the time the SID's own rates take.

The tunes are the twelve of TUNES below; their ids are in sound_ids.h. Effects are the names of web/sound-effects.js.
"""
import math
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "pc")]
import music  # noqa: E402  (tools/music.py: the parser, the SID's tables and its envelope times)
import pack_sound  # noqa: E402  (pc/pack_sound.py: the effects as text, read from web/sound-effects.js)

TUNES = ["briefing", "defeat", "mandate-battle", "mandate-calm", "mandate-victory", "quorum-battle", "quorum-calm",
         "quorum-victory", "remnant-battle", "remnant-calm", "remnant-victory", "title"]
CLOCK = 3546895                 # PAL colour clock: Paula's clock
FRAME_CLOCKS = 19705            # the SID's clocks in a frame (1/50 s); the same frame for the Amiga
MAXLVL = 65535                  # envelope level, 16 bits
PAULA_MIN_PERIOD = 124          # the shortest period the DMA plays safely
F16 = CLOCK / 8.0               # T * f = F16: the period of a 128-byte cycle, times 16, times the frequency (443361.9)

# wave families (the code in a song is 0-5; the table family is the same for 0-4, pulse has four)
FAM_TRI, FAM_SAW, FAM_PUL, FAM_NOI, FAM_BELL = 0, 1, 2, 6, 7      # FAM_PUL + duty index 0-3 is 2-5
CODE_TRI, CODE_SAW, CODE_PUL, CODE_NOI, CODE_BELL, CODE_OFF = 0, 1, 2, 3, 4, 5
LENGTHS = [128, 64, 32, 16]     # index 0-3 (s = 0-3: length 128 >> s)
BANDS = [1, 3, 8, 64]           # harmonics kept: index 0-3
DUTIES = [1, 2, 3, 4]           # pulse widths in eighths of the cycle: 1/8, 1/4, 3/8, 1/2
FAMILIES = 8                    # tri, saw, four pulses, noise, bell
NSONG_TUNES = len(TUNES)

# the instrument record (bytes): see INST_* in music.c
IN_WAVES = 27


def u16(v):
    return struct.pack(">H", int(v) & 0xFFFF)


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


# ---------------------------------------------------------------- the wave tables

def ideal(fam, n, duty_index=0):
    """One cycle of n samples of a family, before the band limit. Returned without its mean."""
    t = np.arange(n) / n
    if fam == FAM_TRI:
        x = 4.0 * np.abs(t - 0.5) - 1.0
    elif fam == FAM_SAW:
        x = 2.0 * t - 1.0
    elif FAM_PUL <= fam <= FAM_PUL + 3:
        d = DUTIES[fam - FAM_PUL] / 8.0
        x = np.where(t < d, 1.0, -1.0)
    elif fam == FAM_NOI:
        x = np.random.default_rng(1000 + n).uniform(-1.0, 1.0, n)
    elif fam == FAM_BELL:
        x = np.sin(2 * np.pi * t) + 0.3 * np.sin(6 * np.pi * t)
    else:
        raise ValueError(fam)
    return x - x.mean()


def band_table(fam, n, band, scale):
    """n bytes: the cycle with only the harmonics 1..band, scaled by `scale` (so that the full band has peak 127)."""
    x = ideal(fam, n)
    spec = np.fft.rfft(x)
    if band < len(spec):
        spec[band + 1:] = 0.0
    spec[0] = 0.0
    y = np.fft.irfft(spec, n)
    q = np.clip(np.round(y * scale), -128, 127).astype(np.int64)
    return bytes((q & 255).astype(np.uint8).tolist())


def build_waves():
    """Returns (bytes of all tables, the table index list [family][band][length] -> offset). Offset 0 is silence."""
    body = bytearray(16)                # silence, 16 bytes
    index = {}
    for fam in range(FAMILIES):
        for li, n in enumerate(LENGTHS):
            full = ideal(fam, n)
            scale = 127.0 / max(1e-9, float(np.max(np.abs(full))))
            for bi, band in enumerate(BANDS):
                table = band_table(fam, n, band, scale)
                while len(body) % 4:
                    body.append(0)
                index[(fam, bi, li)] = len(body)
                body += table
    assert len(body) < 65536
    return bytes(body), index


def wave_at(index):
    """snd_wave_at[(family * 4 + band) * 4 + length]: the offsets, families 0-7 (pulse: 2 + duty index)."""
    out = []
    for fam in range(FAMILIES):
        for bi in range(4):
            for li in range(4):
                out.append(index[(fam, bi, li)])
    return out


def pitch_table():
    """T = CLOCK / (8 * hz), rounded: the period at a 128-byte cycle is T / 16 (music.c). F16 = CLOCK / 8."""
    out = []
    for i in range(97 * 16):
        hz = 440.0 * 2.0 ** ((i / 16.0 - 57) / 12.0)
        out.append(int(math.floor(F16 * 1.0 / hz + 0.5)))
    return out


def cut_table():
    return [min(7680, int(round(30 * 2 ** (c / 255.0 * 8)))) for c in range(256)]


# ---------------------------------------------------------------- songs

def env_factors(a, d, s, r):
    """(attack step per frame, decay factor, sustain level, release factor) from the SID's four rates.
    Factors are 16-bit: level = level * factor >> 16 each frame. The SID's own fall times set the lengths."""
    frames_a = music.PACE[a] * 255.0 / FRAME_CLOCKS
    step_a = int(clamp(round(MAXLVL / max(frames_a, 1.0)), 1, MAXLVL))
    sus = s * 17
    sus16 = s * 4369                       # 15 -> 65535
    fall = music.FALL[d]
    t_dec = max(0.5, (fall[255] - fall[sus]) / FRAME_CLOCKS) if sus < 255 else 1.0
    if sus16 >= MAXLVL:
        df = 65535
    else:
        df = int(clamp(round(65536 * (sus16 / MAXLVL) ** (1.0 / t_dec)), 0, 65535))
    fall_r = music.FALL[r]
    t_rel = max(0.25, fall_r[255] / FRAME_CLOCKS)
    rf = int(clamp(round(65536 * (1.0 / MAXLVL) ** (1.0 / t_rel)), 0, 65535))
    return step_a, df, sus16, rf


def half_units(hundredths):
    return music.half_to_units(hundredths)


def encode_inst(i):
    step_a, df, sus16, rf = env_factors(*i.adsr)
    if i.vib and i.vib[0] > 0:
        depth, vs, delay = i.vib
        du = half_units(depth)
        vstep = max(1, int(math.floor(du / vs + 0.5)))
    else:
        vs, delay, vstep = 1, (i.vib[2] if i.vib else 0), 0
    slide = max(1, half_units(i.slide)) if i.slide else 0
    if slide > 255:
        raise SystemExit(f"slide too big in {i.name}")
    if i.filt:
        fm, ff, ft, fst, fres, fr = i.filt
        if fm != 0x10:
            raise SystemExit(f"{i.name}: only the low-pass filter is in the Amiga player")
        filt = bytes([1, ff, ft, fst, fr])
    else:
        filt = bytes([0, 0, 0, 0, 0])
    waves = []
    for w in i.waves:
        form = w & 0xF0
        ring = w & 0x04
        if form == 0x10:
            waves.append(CODE_BELL if ring else CODE_TRI)
        elif form == 0x20:
            waves.append(CODE_SAW)
        elif form == 0x40:
            waves.append(CODE_PUL)
        elif form == 0x80:
            waves.append(CODE_NOI)
        else:
            waves.append(CODE_OFF)
    arps = [a & 255 for a in i.arps]
    st, step, frm, to = i.pulse
    head = (u16(step_a) + u16(df) + u16(sus16) + u16(rf)
            + bytes([len(waves), len(arps), 1 if i.arp_stay else 0, delay, vs, vstep, slide])
            + u16(st) + bytes([step]) + u16(frm) + u16(to) + filt)
    assert len(head) == IN_WAVES, len(head)
    return head + bytes(waves) + bytes(arps)


def encode_song(t):
    """A tune (or an effect) as bytes; the header is 16 bytes, then the tables; offsets from the start of the song."""
    npat, ninst, plen = len(t.pattern_order), len(t.inst_order), len(t.play)
    pat_index = {n: k for k, n in enumerate(t.pattern_order)}
    inst_index = {n: k for k, n in enumerate(t.inst_order)}
    ptab, itab, play = 16, 16 + 2 * npat, 16 + 2 * npat + 2 * ninst
    pos = play + plen
    pats, pat_offs = [], []
    for name in t.pattern_order:
        blob = bytearray()
        for row in t.patterns[name].rows:
            for code, inst, gl in row:
                blob += bytes([code, inst_index[inst] if inst else 0, gl])
        pat_offs.append(pos)
        pats.append(bytes(blob))
        pos += len(blob)
    insts, inst_offs = [], []
    for name in t.inst_order:
        blob = encode_inst(t.instruments[name])
        inst_offs.append(pos)
        insts.append(blob)
        pos += len(blob)
    head = bytes([t.speed, t.rows, t.volume, 1 if t.once else 0, 0 if t.once else t.loop, plen, npat, ninst])
    head += u16(ptab) + u16(itab) + u16(play) + u16(0)
    data = head + b"".join(u16(o) for o in pat_offs) + b"".join(u16(o) for o in inst_offs)
    data += bytes(pat_index[n] for n, _ in t.play) + b"".join(pats) + b"".join(insts)
    assert len(data) == pos
    assert len(data) < 65536
    return bytes(data)


def parse_checked(text, what):
    t = music.parse(text)
    if t.faults:
        raise SystemExit(f"{what}: {t.faults}")
    if t.patterns and any(len(p.rows) != t.rows for p in t.patterns.values()):
        raise SystemExit(f"{what}: rows")
    return t


def build_songs():
    """(bytes of all songs, offsets, names): songs 0-11 are the tunes in TUNES order, 12 on are the effects.
    Each song starts on an even address; the offsets are from the start of the blob."""
    songs, names = [], []
    for name in TUNES:
        t = parse_checked((ROOT / "music" / f"{name}.mus").read_text(encoding="utf-8"), name)
        songs.append(encode_song(t))
        names.append(name)
    for name, text in pack_sound.effects_text():
        songs.append(encode_song(parse_checked(text, name)))
        names.append(name)
    body = bytearray()
    offs = []
    for s in songs:
        while len(body) % 2:
            body.append(0)
        offs.append(len(body))
        body += s
    assert len(body) < 65536
    return bytes(body), offs, names


# ---------------------------------------------------------------- the C files

def c_bytes(data, per=16):
    lines = []
    for i in range(0, len(data), per):
        lines.append("    " + ", ".join("0x%02x" % b for b in data[i:i + per]) + ",")
    return "\n".join(lines)


def c_words(values, per=8):
    lines = []
    for i in range(0, len(values), per):
        lines.append("    " + ", ".join("%d" % v for v in values[i:i + per]) + ",")
    return "\n".join(lines)


def ident(name):
    return name.upper().replace("-", "_")


def build(outdir):
    waves, index = build_waves()
    pitch = pitch_table()
    cut = cut_table()
    blob, offs, names = build_songs()
    n_fx = len(names) - NSONG_TUNES
    outdir.mkdir(parents=True, exist_ok=True)
    header_ids = ["/* made by amiga/sound/convert.py: the ids of the tunes and effects (music.h includes this). */",
                  "#ifndef SND_IDS_H", "#define SND_IDS_H"]
    for i, name in enumerate(TUNES):
        header_ids.append("#define SND_TUNE_%s %d" % (ident(name), i))
    header_ids.append("#define SND_TUNE_COUNT %d" % NSONG_TUNES)
    for i, name in enumerate(names[NSONG_TUNES:]):
        header_ids.append("#define SND_FX_%s %d" % (ident(name), i))
    header_ids.append("#define SND_FX_COUNT %d" % n_fx)
    header_ids.append("#endif")
    (outdir / "sound_ids.h").write_text("\n".join(header_ids) + "\n", encoding="utf-8")

    h = ["/* made by amiga/sound/convert.py: the data of the Amiga sound (see music.c). Do not edit. */",
         "#ifndef SOUND_DATA_H", "#define SOUND_DATA_H",
         "extern const unsigned char *const snd_wave_ptr;      /* the wave tables (in chip memory) */",
         "extern const unsigned short snd_wave_at[%d];        /* (family * 4 + band) * 4 + length: offsets */" % (
             FAMILIES * 16),
         "extern const unsigned short snd_pitch[%d];          /* 97 notes * 16: T, the period of a 128 cycle * 16 */" % (
             97 * 16),
         "extern const unsigned short snd_cut_hz[256];         /* the filter's cut-off in Hz for each value */",
         "extern const unsigned char snd_songs[];              /* the songs: tunes, then effects */",
         "extern const unsigned short snd_song_at[%d];" % len(offs),
         "#define SND_SONGS %d" % len(offs),
         "#define SND_TUNES %d" % NSONG_TUNES,
         "#endif"]
    (outdir / "sound_data.h").write_text("\n".join(h) + "\n", encoding="utf-8")

    c = ["/* made by amiga/sound/convert.py from the tunes and web/sound-effects.js. Do not edit. */",
         '#include "sound_data.h"', "",
         "/* the wave tables, in a struct that starts on an even address: Paula ignores bit 0 of a pointer */",
         "static const struct { unsigned long align; unsigned char b[%d]; } snd_pack = {" % len(waves),
         "    0UL, {", c_bytes(waves), "    } };",
         "const unsigned char *const snd_wave_ptr = snd_pack.b;", "",
         "const unsigned short snd_wave_at[%d] = {" % (FAMILIES * 16), c_words(wave_at(index)), "};", "",
         "const unsigned short snd_pitch[%d] = {" % (97 * 16), c_words(pitch), "};", "",
         "const unsigned short snd_cut_hz[256] = {", c_words(cut), "};", "",
         "const unsigned char snd_songs[%d] = {" % len(blob), c_bytes(blob), "};", "",
         "const unsigned short snd_song_at[%d] = {" % len(offs), c_words(offs), "};", ""]
    (outdir / "sound_data.c").write_text("\n".join(c), encoding="utf-8")
    (outdir / "sound_wave.bin").write_bytes(waves)
    return {"waves": len(waves), "pitch": 2 * len(pitch), "songs": len(blob), "cut": 512, "fx": n_fx}


def main(argv):
    outdir = Path(argv[1]) if len(argv) > 1 else HERE / "built"
    sizes = build(outdir)
    print("made in %s: wave tables %d bytes, pitch table %d bytes, songs %d bytes (%d tunes, %d effects), "
          "cut-off table %d bytes" % (outdir, sizes["waves"], sizes["pitch"], sizes["songs"], NSONG_TUNES,
                                      sizes["fx"], sizes["cut"]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
