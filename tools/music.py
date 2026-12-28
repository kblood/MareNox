"""Music for the SID of the C64: check, render, build the data for the game, and test the player.

    python tools/music.py check music/x.mus                  faults, length, notes per voice, bytes
    python tools/music.py wav music/x.mus built/x.wav        what the chip would play (own model, numpy)
    python tools/music.py sid music/x.mus built/x.sid        PSID, PAL, 50 Hz, with our player
    python tools/music.py data music/x.mus built/x.bin       the model's row format
    python tools/music.py data64 music/x.mus built/x.bin     packed tracks for the C64 player
    python tools/music.py --selftest                         parse, model, 6502 against model, WAV, PSID

The text format is docs/MUSIC.md. The model and the C64 player each read their own encoding of
the score. --selftest compares all 25 SID registers in every frame, using the llvm-mos CPU simulator.
Nothing here plays a sound.
"""

import argparse
import math
import os
import pathlib
import re
import struct
import subprocess
import sys
import tempfile
import time
import wave

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent
MOS_BIN = pathlib.Path(os.environ.get("MOS_BIN") or
                       pathlib.Path(os.environ.get("MARENOX_LLVM_MOS", "E:/Devstuff/GameDev/MareNox-tools/llvm-mos")) / "bin")
CLOCK = 985248            # PAL clock of the SID
FRAME_CLOCKS = 19705      # one frame, 50 Hz
RATE = 44100
PER_FRAME = RATE // 50    # 882 samples a frame
MAX_NOTE = 94             # A#7 is the top: B-7 is above the 16 bits of the chip at this clock
PITCH_MAX = MAX_NOTE * 256 + 255
ZERO_TAIL_CRTL = 0xFE
SENTINEL = 0x5A           # what the test puts into voice 3 when the game takes it: the player must leave it
PACE = [9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11720, 19532, 31251]
WAVE_BITS = {"tri": 0x10, "saw": 0x20, "pul": 0x40, "noi": 0x80, "off": 0x00}
FILTER_BITS = {"lp": 0x10, "bp": 0x20, "hp": 0x40}
NOTE_BASE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
NOTE_RE = re.compile(r"^([A-G])([#-])([0-7])$")       # C-2 natural, C#2 sharp
CELL_RE = re.compile(r"^([A-G][#-][0-7])\s+([A-Za-z][A-Za-z0-9_]*)(?:\s*/\s*(\d+))?$")
NAME_RE = re.compile(r"^[A-Za-z][A-Za-z0-9_-]*$")
HEADER = 16
FREQ_AT = 16              # 97 * 16 words: the chip's frequency for pitch n + k/16 half tones, from here
PTAB_AT = FREQ_AT + 2 * 97 * 16
INST_HEAD = 22            # bytes of an instrument before its lists
C64_BANK_TUNE = 0x2000    # available bytes at $A000 in a cartridge bank


class MusicError(Exception):
    pass


def freq_tables():
    """The chip's number for each note (A-4 is 440 Hz), and the step to the next one, a sixteenth of the difference."""
    top = []
    for n in range(97):
        hz = 440.0 * 2.0 ** ((n - 57) / 12.0)
        top.append(min(65535, int(math.floor(hz * 16777216 / CLOCK + 0.5))))
    steps = [(top[n + 1] - top[n]) >> 4 for n in range(96)]
    return top, steps


def fine_table(top, steps):
    """Frequency of each sixteenth of a half tone: top[n] + steps[n] * k, the same integers the model adds."""
    out = []
    for n in range(97):
        st = steps[n] if n < len(steps) else 0
        for k in range(16):
            out.append((top[n] + st * k) & 0xFFFF)
    return out


def half_to_units(hundredths):
    """Hundredths of a half tone to 1/256 of a half tone."""
    return int(math.floor(hundredths * 256 / 100 + 0.5))


# ---------------------------------------------------------------- the text

class Inst:
    def __init__(self, name):
        self.name = name
        self.waves = [0x10]
        self.pulse = (2048, 0, 2048, 2048)
        self.adsr = (0, 0, 15, 0)
        self.arps = []
        self.arp_stay = False
        self.vib = None           # (depth in hundredths, quarter in frames, delay in frames)
        self.slide = 0
        self.filt = None          # (mode code, from, to, step, res, round)


class Pattern:
    def __init__(self, name, line):
        self.name = name
        self.line = line
        self.rows = []            # per row: three (code, instrument name, gate frames)


class Tune:
    def __init__(self):
        self.name = None
        self.speed = None
        self.rows = None
        self.volume = 12
        self.once = False
        self.loop = 0
        self.play = []            # (name, line)
        self.patterns = {}
        self.pattern_order = []
        self.instruments = {}
        self.inst_order = []
        self.faults = []          # (line, text)


def _ints(tokens, line, lo, hi, what):
    out = []
    for t in tokens:
        try:
            v = int(t)
        except ValueError:
            raise MusicError(f"{what}: '{t}' is not a number")
        if not lo <= v <= hi:
            raise MusicError(f"{what}: {v} is outside {lo} to {hi}")
        out.append(v)
    return out


def _pairs(tokens, keys, what, defaults=None):
    """'from 20 to 90 step 1': a dict of the words of `keys`, each followed by a number."""
    got = dict(defaults or {})
    i = 0
    while i < len(tokens):
        k = tokens[i]
        if k not in keys or i + 1 >= len(tokens):
            raise MusicError(f"{what}: '{k}' is not one of {' '.join(keys)} with a number")
        got[k] = tokens[i + 1]
        i += 2
    for k in keys:
        if k not in got and (defaults is None or k not in defaults):
            raise MusicError(f"{what}: '{k}' is missing")
    return got


def parse(text):
    t = Tune()
    state = None                  # None, ("inst", Inst), ("pat", Pattern)
    for no, raw in enumerate(text.splitlines(), 1):
        s = re.sub(r"(^|\s)#.*$", "", raw).strip()
        if not s:
            continue
        try:
            state = _line(t, state, no, s)
        except MusicError as e:
            t.faults.append((no, str(e)))     # the line is lost; the rest goes on
    if state is not None:
        t.faults.append((len(text.splitlines()), f"'{state[0]}' is not closed with end"))
    if t.name is None:
        t.faults.append((1, "no 'tune' line"))
    if len(t.patterns) > 127:
        t.faults.append((1, "at most 127 patterns"))
    if len(t.instruments) > 63:
        t.faults.append((1, "at most 63 instruments"))
    if t.speed is None:
        t.faults.append((1, "no 'speed' line"))
    if t.rows is None:
        t.faults.append((1, "no 'rows' line"))
    if not t.play:
        t.faults.append((1, "no 'play' line"))
    for name, line in t.play:
        if name not in t.patterns:
            t.faults.append((line, f"play: no pattern '{name}'"))
    if t.play and not t.faults:
        if not 0 <= t.loop < len(t.play):
            t.faults.append((1, f"loop {t.loop} is not an entry of play"))
    for name in t.pattern_order:
        p = t.patterns[name]
        if t.rows is not None and len(p.rows) != t.rows:
            t.faults.append((p.line, f"pattern {name} has {len(p.rows)} rows, must be {t.rows}"))
        for row in p.rows:
            for _, inst, _ in row:
                if inst is not None and inst not in t.instruments:
                    t.faults.append((p.line, f"pattern {name}: no instrument '{inst}'"))
    t.faults.sort()
    return t


def _line(t, state, no, s):
    w = s.split()
    key = w[0]
    if state is not None and state[0] == "pat":
        if key == "end" and len(w) == 1:
            p = state[1]
            t.patterns[p.name] = p
            t.pattern_order.append(p.name)
            return None
        if "|" not in s:
            raise MusicError("a row has three cells with | between them")
        cells = [c.strip() for c in s.split("|")]
        if len(cells) != 3:
            raise MusicError(f"a row has {len(cells)} cells, must be 3")
        row = []
        for c in cells:
            if c == "...":
                row.append((0, None, 0))
            elif c == "---":
                row.append((1, None, 0))
            else:
                m = CELL_RE.match(c)
                if not m:
                    raise MusicError(f"cell '{c}': want '...', '---' or 'NOTE name [/N]' such as 'C-2 bass /3'")
                note = _note(m.group(1))
                if note > MAX_NOTE:
                    raise MusicError(f"note {m.group(1)} is above the top of the chip (A#7)")
                gl = int(m.group(3)) if m.group(3) else 0
                if gl > 255:
                    raise MusicError("/N is at most 255 frames")
                row.append((2 + note, m.group(2), gl))
        state[1].rows.append(row)
        return state
    if state is not None and state[0] == "inst":
        i = state[1]
        if key == "end" and len(w) == 1:
            t.instruments[i.name] = i
            t.inst_order.append(i.name)
            return None
        args = w[1:]
        if key == "wave":
            if not 1 <= len(args) <= 16:
                raise MusicError("wave: 1 to 16 forms")
            i.waves = [_wave(a) for a in args]
        elif key == "pulse":
            if not args:
                raise MusicError("pulse: start first")
            start = _ints(args[:1], no, 0, 4095, "pulse start")[0]
            d = _pairs(args[1:], ["step", "from", "to"], "pulse")
            step, frm, to = _ints([d["step"], d["from"], d["to"]], no, 0, 4095, "pulse")
            if step > 255:
                raise MusicError("pulse step is at most 255")
            i.pulse = (start, step, frm, to)
        elif key == "adsr":
            v = _ints(args, no, 0, 15, "adsr")
            if len(v) != 4:
                raise MusicError("adsr: four numbers 0-15")
            i.adsr = tuple(v)
        elif key == "arp":
            stay = bool(args) and args[-1] == "stay"
            vals = args[:-1] if stay else args
            if not 1 <= len(vals) <= 16:
                raise MusicError("arp: 1 to 16 half tones")
            i.arps = _ints(vals, no, -24, 24, "arp")
            i.arp_stay = stay
        elif key == "vibrato":
            if not args:
                raise MusicError("vibrato: depth first")
            depth = _ints(args[:1], no, 0, 99, "vibrato depth")[0]
            d = _pairs(args[1:], ["speed", "after"], "vibrato", {"after": "0"})
            sp = _ints([d["speed"]], no, 1, 63, "vibrato speed")[0]
            af = _ints([d["after"]], no, 0, 255, "vibrato after")[0]
            i.vib = (depth, sp, af)
        elif key == "slide":
            if len(args) != 1:
                raise MusicError("slide: one number, hundredths of a half tone a frame")
            i.slide = _ints(args, no, 0, 99, "slide")[0]
        elif key == "filter":
            if not args or args[0] not in FILTER_BITS:
                raise MusicError("filter: lp, bp or hp first")
            rnd = "round" in args
            rest = [a for a in args[1:] if a != "round"]
            d = _pairs(rest, ["from", "to", "step", "res"], "filter", {"res": "0"})
            frm, to, step, res = _ints([d["from"], d["to"], d["step"], d["res"]], no, 0, 255, "filter")
            if res > 15 or step > 255:
                raise MusicError("filter: res 0-15, step 0-255")
            i.filt = (FILTER_BITS[args[0]], frm, to, step, res, 1 if rnd else 0)
        else:
            raise MusicError(f"'{key}' is not a line of an instrument")
        return state
    # top level
    if key == "tune":
        if len(w) != 2 or not NAME_RE.match(w[1]):
            raise MusicError("tune: one name")
        t.name = w[1]
    elif key == "speed":
        t.speed = _ints(w[1:2], no, 2, 15, "speed")[0]
    elif key == "rows":
        t.rows = _ints(w[1:2], no, 1, 64, "rows")[0]
    elif key == "volume":
        t.volume = _ints(w[1:2], no, 0, 15, "volume")[0]
    elif key == "once":
        t.once = True
    elif key == "loop":
        t.loop = _ints(w[1:2], no, 0, 255, "loop")[0]
    elif key == "play":
        t.play = [(n, no) for n in w[1:]]
        if not t.play:
            raise MusicError("play: names of patterns")
    elif key == "instrument":
        if len(w) != 2 or not NAME_RE.match(w[1]):
            raise MusicError("instrument: one name")
        if w[1] in t.instruments:
            raise MusicError(f"instrument {w[1]} is given twice")
        return ("inst", Inst(w[1]))
    elif key == "pattern":
        if len(w) != 2 or not NAME_RE.match(w[1]):
            raise MusicError("pattern: one name")
        if w[1] in t.patterns:
            raise MusicError(f"pattern {w[1]} is given twice")
        return ("pat", Pattern(w[1], no))
    else:
        raise MusicError(f"'{key}' is not a line here")
    return None


def _note(s):
    m = NOTE_RE.match(s)
    return int(m.group(3)) * 12 + NOTE_BASE[m.group(1)] + (1 if m.group(2) == "#" else 0)


def _wave(tok):
    form, _, extra = tok.partition("+")
    if form not in WAVE_BITS:
        raise MusicError(f"wave: '{form}' is not tri, saw, pul, noi or off")
    if extra not in ("", "ring", "sync"):
        raise MusicError(f"wave: '+{extra}' is not +ring or +sync")
    if form == "off" and extra:
        raise MusicError("wave: off has no +ring or +sync")
    bits = WAVE_BITS[form]
    bits |= {"": 0, "ring": 0x04, "sync": 0x02}[extra]
    return bits


# ---------------------------------------------------------------- the data

def inst_bytes(i):
    waves = bytes(i.waves)
    arps = bytes(a & 255 for a in i.arps)
    a, d, s, r = i.adsr
    st, step, frm, to = i.pulse
    if i.vib and i.vib[0] > 0:
        depth, vs, delay = i.vib
        du = half_to_units(depth)
        vstep = max(1, int(math.floor(du / vs + 0.5)))
    else:
        vs, delay, vstep = 1, (i.vib[2] if i.vib else 0), 0
    slide = max(1, half_to_units(i.slide)) if i.slide else 0
    fm, ff, ft, fst, fres, fr = i.filt if i.filt else (0, 0, 0, 0, 0, 0)
    head = bytes([(a << 4) | d, (s << 4) | r, len(i.waves), len(i.arps), 1 if i.arp_stay else 0,
                  st & 255, st >> 8, step, frm & 255, frm >> 8, to & 255, to >> 8,
                  delay, vs, vstep, slide, fm, ff, ft, fst, fres, fr])
    assert len(head) == INST_HEAD
    return head + waves + arps


def encode(t):
    """The bytes of a tune that is free of faults: what the game's player reads."""
    top, steps = freq_tables()
    npat, ninst = len(t.pattern_order), len(t.inst_order)
    pat_index = {n: k for k, n in enumerate(t.pattern_order)}
    inst_index = {n: k for k, n in enumerate(t.inst_order)}
    ptab_at = PTAB_AT
    itab_at = ptab_at + 2 * npat
    play_at = itab_at + 2 * ninst
    pos = play_at + len(t.play)
    pat_offs, pat_blobs = [], []
    for name in t.pattern_order:
        blob = bytearray()
        for row in t.patterns[name].rows:
            for code, inst, gl in row:
                blob += bytes([code, inst_index[inst] if inst else 0, gl])
        pat_offs.append(pos)
        pat_blobs.append(bytes(blob))
        pos += len(blob)
    inst_offs, inst_blobs = [], []
    for name in t.inst_order:
        blob = inst_bytes(t.instruments[name])
        inst_offs.append(pos)
        inst_blobs.append(blob)
        pos += len(blob)
    flags = 1 if t.once else 0
    loop = 0 if t.once else t.loop
    head = bytes([t.speed, t.rows, t.volume, flags, loop, len(t.play), npat, ninst])
    head += struct.pack("<HHHH", ptab_at, itab_at, play_at, 0)
    data = head + struct.pack("<%dH" % (97 * 16), *fine_table(top, steps))
    assert len(data) == PTAB_AT
    data += b"".join(struct.pack("<H", o) for o in pat_offs)
    data += b"".join(struct.pack("<H", o) for o in inst_offs)
    data += bytes(pat_index[n] for n, _ in t.play)
    data += b"".join(pat_blobs) + b"".join(inst_blobs)
    assert len(data) == pos
    return data


def encode64(t, *, size_limit=C64_BANK_TUNE):
    """The C64's sparse, shared voice tracks and their play list (c64/music/README.md)."""
    instruments = {name: index for index, name in enumerate(t.inst_order)}
    tracks = {}
    patterns = {}
    for name in dict.fromkeys(name for name, _ in t.play):
        voices = []
        for cells in zip(*t.patterns[name].rows):
            track = bytearray()
            empty = 0
            for code, inst, gate in cells:
                if code == 0:
                    empty += 1
                    continue
                if empty:
                    track.append(0x80 + empty - 1)
                    empty = 0
                track.append(code - 1)
                if code >= 2:
                    track.extend((2 * instruments[inst], gate))
            if empty:
                track.append(0x80 + empty - 1)
            track = bytes(track)
            tracks.setdefault(track, 0)
            voices.append(track)
        patterns[name] = voices

    # Each play entry has three relative addresses. The addresses index the shared tracks directly.
    play_at = PTAB_AT
    itab_at = play_at + 6 * len(t.play)
    pos = itab_at + 2 * len(instruments)
    for track in tracks:
        tracks[track] = pos
        pos += len(track)
    inst_offs, inst_blobs = [], []
    for name in t.inst_order:
        blob = bytearray(inst_bytes(t.instruments[name]))
        # ROM list cursors are byte offsets from the instrument's own address.
        first_arp = INST_HEAD + blob[2]
        end_arp = first_arp + blob[3] if blob[3] else 0
        restart_arp = end_arp - 1 if blob[4] else first_arp
        blob[2:5] = bytes((first_arp, end_arp, restart_arp))
        if t.instruments[name].pulse[0] > t.instruments[name].pulse[3]:
            blob[6] |= 0x80  # initial pulse walk is downward
        blob[20] <<= 4  # SID filter resonance is in the upper nibble
        if blob[17] > blob[18]:
            blob[21] |= 0x80  # initial filter walk is downward
        inst_offs.append(pos)
        inst_blobs.append(blob)
        pos += len(blob)

    if pos > size_limit:
        raise MusicError(f"C64 tune {t.name} uses {pos} bytes, exceeding its {size_limit}-byte limit")
    if len(t.play) > 255:
        raise MusicError(f"C64 tune {t.name} has {len(t.play)} play entries, exceeding 255")
    flags = 1 if t.once else 0
    loop = 0 if t.once else t.loop
    head = bytes([t.speed, t.rows, t.volume, flags, loop, len(t.play), 0, len(instruments)])
    head += struct.pack("<HHHH", 0, itab_at, play_at, 0)
    freq = struct.pack("<%dH" % (97 * 16), *fine_table(*freq_tables()))
    play = b"".join(struct.pack("<3H", *(tracks[track] for track in patterns[name])) for name, _ in t.play)
    return head + freq + play + struct.pack(f"<{len(inst_offs)}H", *inst_offs) + b"".join(tracks) + b"".join(inst_blobs)


def stats(t):
    """Seconds of one pass, notes per voice, and the number of pattern rows that are played."""
    frames = 0
    notes = [0, 0, 0]
    for name, _ in t.play:
        p = t.patterns[name]
        frames += len(p.rows) * t.speed
        for row in p.rows:
            for v, (code, _, _) in enumerate(row):
                if code >= 2:
                    notes[v] += 1
    return frames / 50.0, notes


# ---------------------------------------------------------------- the model of the player

def u16(d, at):
    return d[at] | (d[at + 1] << 8)


def s8(v):
    return v - 256 if v & 0x80 else v


class Rec:
    """One record of the player: three voices and the filter (the fourth)."""
    FIELDS = ("dead", "gate", "gl", "ip", "cur", "tgt", "slide", "hasp", "arpi", "wavei", "vd", "vq", "vc", "vs",
              "vstep", "vv", "wval", "wph", "wfrm", "wto", "wstep", "wrnd", "rfreq", "rpw", "rctrl", "rad", "rsr",
              "fmode", "fres", "froute")

    def __init__(self):
        for f in self.FIELDS:
            setattr(self, f, 0)


class Model:
    """The player, written as the 6502 does it: the same steps in the same order, reading the same bytes.

    Per frame: the voices in turn (gate runs out, the cell is read in the voice's frame, the voice moves on, its
    registers go out), then the filter. The attack/decay and sustain/release of a voice go out in the first frame
    after a note starts (`pendad`), and again after the game gives voice 3 back.
    """

    def __init__(self):
        self.recs = [Rec() for _ in range(4)]
        self.ram = [0] * 25
        self.data = None
        self.stopped = 0
        self.b3 = 0
        self.pendad = [0, 0, 0]
        self.rf = [0, 0, 0]

    # tune handling
    def start(self, data):
        self.stopped = 0
        self.b3 = 0
        self.recs = [Rec() for _ in range(4)]
        self.pendad = [1, 1, 1]
        self._switch(data)

    def change(self, data):
        if self.stopped:
            return
        if self.ended:
            self._switch(data)
        else:
            self.pend = data

    def borrow3(self, n):
        self.b3 = n
        for i in range(14, 21):
            self.ram[i] = SENTINEL

    def _switch(self, data):
        self.data = data
        self.speed, self.rows, self.vol = data[0], data[1], data[2]
        self.once, self.loop, self.plen = data[3] & 1, data[4], data[5]
        self.ptab, self.itab, self.play = u16(data, 8), u16(data, 10), u16(data, 12)
        for r in self.recs[:3]:
            r.dead, r.gate, r.gl, r.hasp = 1, 0, 0, 0
            r.rctrl &= ZERO_TAIL_CRTL
        self.ft = u16_table(data)
        self.rf = [0, 1, 2] if self.speed >= 3 else [0, 0, 0]
        self.pidx, self.row, self.fr, self.ended, self.pend = 0, 0, 0, 0, None
        self.rp = self._pat_base()

    def _pat_base(self):
        return u16(self.data, self.ptab + 2 * self.data[self.play + self.pidx])

    def stop(self):
        self.stopped = 1
        for v in range(3):
            if v == 2 and self.b3:
                continue
            self.ram[7 * v + 4] &= ZERO_TAIL_CRTL
        self.ram[24] = 0
        return list(self.ram)

    # one frame
    def frame(self):
        ram = self.ram
        if self.stopped or self.data is None:
            return list(ram)
        d = self.data
        R = self.recs
        skip3 = self.b3 > 0
        if skip3:
            self.b3 -= 1
        for v in range(3):
            r = R[v]
            if r.gl:
                r.gl -= 1
                if r.gl == 0:
                    r.gate = 0
            if self.fr == self.rf[v] and not self.ended:
                cell = self.rp + 3 * v
                code, inst, gl = d[cell], d[cell + 1], d[cell + 2]
                if code == 1:
                    r.gate, r.gl = 0, 0
                elif code >= 2:
                    self._start(v, code - 2, inst, gl)
            if not r.dead:
                self._update(v)
            if v == 2 and skip3:
                self.pendad[v] = 1
                continue
            if self.pendad[v]:
                ram[7 * v + 5] = r.rad
                ram[7 * v + 6] = r.rsr
                self.pendad[v] = 0
            ram[7 * v + 0] = r.rfreq & 255
            ram[7 * v + 1] = r.rfreq >> 8
            ram[7 * v + 2] = r.rpw & 255
            ram[7 * v + 3] = (r.rpw >> 8) & 15
            ram[7 * v + 4] = r.rctrl
        f = R[3]
        f.rpw = f.wval
        self._walk(f)
        ram[21] = 0
        ram[22] = f.rpw & 255
        ram[23] = ((f.fres << 4) | f.froute) & 255
        ram[24] = (f.fmode | self.vol) & 255
        self._advance()
        return list(ram)

    def _start(self, v, note, inst, gl):
        d = self.data
        r = self.recs[v]
        r.dead, r.gate, r.gl = 0, 1, gl
        ip = u16(d, self.itab + 2 * inst)
        r.ip = ip
        r.rad, r.rsr = d[ip], d[ip + 1]
        self.pendad[v] = 1
        pstart, pstep, pfrm, pto = u16(d, ip + 5), d[ip + 7], u16(d, ip + 8), u16(d, ip + 10)
        vdelay, vs, vstep, slide = d[ip + 12], d[ip + 13], d[ip + 14], d[ip + 15]
        fm, ff, ft, fst, fres, fr = d[ip + 16], d[ip + 17], d[ip + 18], d[ip + 19], d[ip + 20], d[ip + 21]
        tgt = note << 8
        if not (slide and r.hasp):
            r.cur = tgt
        r.tgt = tgt
        r.hasp = 1
        r.slide = slide
        r.arpi, r.wavei = 0, 0
        r.vd, r.vq, r.vc, r.vs, r.vstep, r.vv = vdelay, 0, 0, vs, vstep, 0
        r.wval, r.wph, r.wfrm, r.wto, r.wstep, r.wrnd = pstart, 0, pfrm, pto, pstep, 1
        if fm:
            f = self.recs[3]
            f.wval, f.wph, f.wfrm, f.wto, f.wstep, f.wrnd = ff, 0, ff, ft, fst, fr
            f.fmode, f.fres, f.froute = fm, fres, 1 << v

    def _update(self, v):
        d = self.data
        r = self.recs[v]
        ip = r.ip
        nw, na, arpflags = d[ip + 2], d[ip + 3], d[ip + 4]
        if r.slide and r.cur != r.tgt:
            if r.cur < r.tgt:
                r.cur = min(r.cur + r.slide, r.tgt)
            else:
                r.cur = max(r.cur - r.slide, r.tgt)
        a = 0
        if na:
            a = s8(d[ip + INST_HEAD + nw + r.arpi])
            if arpflags & 1:
                if r.arpi < na - 1:
                    r.arpi += 1
            else:
                r.arpi = (r.arpi + 1) % na
        vout = r.vv
        if r.vd:
            r.vd -= 1
        elif r.vstep:
            r.vv += (1 if r.vq in (0, 3) else -1) * r.vstep
            r.vc += 1
            if r.vc == r.vs:
                r.vc = 0
                r.vq = (r.vq + 1) & 3
        p = r.cur + (a << 8) + vout
        p = min(max(p, 0), PITCH_MAX)
        n, k = p >> 8, (p >> 4) & 15
        r.rfreq = self.ft[n * 16 + k]
        r.rpw = r.wval
        self._walk(r)
        w = d[ip + INST_HEAD + min(r.wavei, nw - 1)]
        if r.wavei < nw - 1:
            r.wavei += 1
        r.rctrl = w | r.gate

    def _walk(self, r):
        if r.wph == 2 or r.wstep == 0:
            return
        tgt = r.wto if r.wph == 0 else r.wfrm
        if r.wval < tgt:
            r.wval = min(r.wval + r.wstep, tgt)
        elif r.wval > tgt:
            r.wval = max(r.wval - r.wstep, tgt)
        if r.wval == tgt:
            if r.wph == 0:
                r.wph = 1 if r.wrnd else 2
            else:
                r.wph = 0

    def _advance(self):
        self.fr += 1
        if self.fr < self.speed:
            return
        self.fr = 0
        self.row += 1
        self.rp += 9
        if self.row < self.rows:
            return
        self.row = 0
        self.pidx += 1
        if self.pend is not None:
            data, self.pend = self.pend, None
            self._switch(data)
        elif self.pidx == self.plen:
            if self.once:
                self.ended = 1
            else:
                self.pidx = self.loop
                self.rp = self._pat_base()
        else:
            self.rp = self._pat_base()


def u16_table(d):
    return [u16(d, FREQ_AT + 2 * n) for n in range(97 * 16)]


def model_frames(data, n_frames):
    """The 25 registers at the end of each frame of a tune played from its start."""
    m = Model()
    m.start(data)
    out = []
    for _ in range(n_frames):
        out.append(m.frame())
    return out


# ---------------------------------------------------------------- the WAV

def _tables():
    def slow(level):
        if level >= 94:
            return 1
        if level >= 55:
            return 2
        if level >= 27:
            return 4
        if level >= 15:
            return 8
        if level >= 7:
            return 16
        return 30
    out = []
    for rate in range(16):
        D = np.zeros(256, dtype=np.float64)
        for x in range(1, 256):
            D[x] = D[x - 1] + 3 * PACE[rate] * slow(x)
        out.append(D)
    return out


FALL = _tables()


def _fall(x, t, rate, floor):
    """Level after `t` clocks of falling from x; it stops at floor."""
    if x <= floor:
        return np.full(t.shape, x, dtype=np.int64) if isinstance(t, np.ndarray) else x
    D = FALL[rate]
    q = D[x] - t
    idx = np.searchsorted(D, q, side="left")
    return np.clip(idx, floor, x)


def _env(state, gate, ad, sr, tc):
    """The level of an envelope for each sample of a frame: state is (level, phase), phase 0 attack, 1 decay, 2 release."""
    level, ph = state
    a, dd = ad >> 4, ad & 15
    sus = (sr >> 4) * 17
    rr = sr & 15
    if gate:
        if ph == 2:
            ph = 0
        if ph == 0 and level >= 255:
            ph = 1
        if ph == 0:
            pa = PACE[a]
            t_top = (255 - level) * pa
            lvl = np.minimum(255, level + tc // pa).astype(np.int64)
            after = tc >= t_top
            if after.any():
                lvl[after] = _fall(255, (tc[after] - t_top).astype(np.float64), dd, sus)
            if FRAME_CLOCKS >= t_top:
                return lvl, (int(_fall(255, FRAME_CLOCKS - t_top, dd, sus)), 1)
            return lvl, (min(255, level + FRAME_CLOCKS // pa), 0)
        lvl = _fall(level, tc.astype(np.float64), dd, sus)
        return lvl, (int(_fall(level, FRAME_CLOCKS, dd, sus)), 1)
    lvl = _fall(level, tc.astype(np.float64), rr, 0)
    return lvl, (int(_fall(level, FRAME_CLOCKS, rr, 0)), 2)


def _biquad(mode, cut, res):
    fc = min(30.0 * 2.0 ** (cut / 255.0 * 8.0), RATE * 0.45)
    q = 0.5 + res * 0.5
    w0 = 2 * math.pi * fc / RATE
    alpha = math.sin(w0) / (2 * q)
    c = math.cos(w0)
    if mode == 0x10:
        b = [(1 - c) / 2, 1 - c, (1 - c) / 2]
    elif mode == 0x20:
        b = [alpha, 0.0, -alpha]
    else:
        b = [(1 + c) / 2, -(1 + c), (1 + c) / 2]
    a = [1 + alpha, -2 * c, 1 - alpha]
    return np.array(b) / a[0], np.array(a) / a[0]


try:
    from scipy.signal import lfilter as _lfilter
except ImportError:      # the same filter, one sample at a time
    _lfilter = None


def _filter_frame(x, b, a, zi):
    if _lfilter is not None:
        y, zi = _lfilter(b, a, x, zi=zi)
        return y, zi
    y = np.empty_like(x)
    z1, z2 = zi
    for n in range(len(x)):
        v = b[0] * x[n] + z1
        z1 = b[1] * x[n] - a[1] * v + z2
        z2 = b[2] * x[n] - a[2] * v
        y[n] = v
    return y, np.array([z1, z2])


def render(frames):
    """Samples of a list of 25-register frames, as the chip would make them (float, roughly -1 to 1)."""
    tc = np.floor(np.arange(PER_FRAME) * (FRAME_CLOCKS / PER_FRAME)).astype(np.int64)
    total = np.zeros(len(frames) * PER_FRAME)
    tot = [0, 0, 0]                    # unbounded phase counters of the three voices
    envs = [(0, 0), (0, 0), (0, 0)]
    zi = np.zeros(2)
    for f, ram in enumerate(frames):
        freq = [ram[7 * v] | (ram[7 * v + 1] << 8) for v in range(3)]
        pw = [ram[7 * v + 2] | ((ram[7 * v + 3] & 15) << 8) for v in range(3)]
        ctrl = [ram[7 * v + 4] for v in range(3)]
        free = [tot[v] + freq[v] * tc for v in range(3)]
        phase = []
        for v in range(3):
            src = (v + 2) % 3
            if ctrl[v] & 2 and freq[src]:
                ph = (freq[v] * ((free[src] & 0xFFFFFF).astype(np.float64) / freq[src])).astype(np.int64)
            else:
                ph = free[v] & 0xFFFFFF
            phase.append(ph & 0xFFFFFF)
        sig = np.zeros(PER_FRAME)
        routed = np.zeros(PER_FRAME)
        route = ram[23] & 7
        vol = ram[24] & 15
        fmode = ram[24] & 0x70
        for v in range(3):
            form = ctrl[v] & 0xF0
            w = None
            if form & 0x10:
                p = phase[v]
                other = phase[(v + 2) % 3] if ctrl[v] & 4 else 0
                down = ((p ^ other) >> 23) & 1
                w = ((np.where(down == 1, p ^ 0xFFFFFF, p)) >> 11) & 0xFFF
            elif form & 0x20:
                w = (phase[v] >> 12) & 0xFFF
            elif form & 0x40:
                w = np.where((phase[v] >> 12) >= pw[v], 0xFFF, 0)
            elif form & 0x80:
                k = ((free[v] >> 19) & 0xFFFFFFFF).astype(np.uint64)
                w = ((k * np.uint64(2654435761) + np.uint64(12345)) >> np.uint64(20)).astype(np.int64) & 0xFFF
            lvl, envs[v] = _env(envs[v], ctrl[v] & 1, ram[7 * v + 5], ram[7 * v + 6], tc)
            if w is None:
                continue
            amp = (w.astype(np.float64) / 2047.5 - 1.0) * (lvl / 255.0)
            if route & (1 << v):
                routed += amp
            else:
                sig += amp
        for v in range(3):
            tot[v] += freq[v] * FRAME_CLOCKS
        if fmode and route:
            b, a = _biquad(fmode, ram[22], ram[23] >> 4)
            y, zi = _filter_frame(routed, b, a, zi)
            sig += y
        else:
            sig += routed
            zi = np.zeros(2)
        total[f * PER_FRAME:(f + 1) * PER_FRAME] = sig * (vol / 15.0) / 2.0
    return total


def write_wav(path, samples):
    """16-bit mono. A soft limit (tanh) keeps every sample below 0.85 of full scale, so no clicks from clipping."""
    peak = float(np.max(np.abs(samples))) if len(samples) else 0.0
    samples = 0.85 * np.tanh(samples)
    pcm = np.clip(np.round(samples * 32767), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(RATE)
        wf.writeframes(pcm.tobytes())
    return peak


# ---------------------------------------------------------------- PSID

def psid_bytes(payload, load, init, play, name, author):
    hdr = bytearray(0x7C)
    hdr[0:4] = b"PSID"
    struct.pack_into(">HHHHHHHI", hdr, 4, 2, 0x7C, load, init, play, 1, 1, 0)
    hdr[22:54] = name.encode("ascii", "replace")[:31].ljust(32, b"\0")
    hdr[54:86] = author.encode("ascii", "replace")[:31].ljust(32, b"\0")
    hdr[86:118] = b"\0" * 32
    struct.pack_into(">H", hdr, 118, 0x0004)     # bits 2-3 = 01: PAL
    return bytes(hdr) + payload


# ---------------------------------------------------------------- the 6502 side

def _mos(tool):
    p = MOS_BIN / tool
    for cand in (p, p.with_suffix(".exe")):
        if cand.exists():
            return str(cand)
    raise MusicError(f"no {tool} in {MOS_BIN}; set MOS_BIN to the llvm-mos bin folder")


def build_sim(workdir, sources, out_name):
    cmd = [_mos("clang"), "--config=" + str(MOS_BIN / "mos-sim.cfg"), "-Oz", "-flto", "-nostartfiles",
           "-Wl,--no-gc-sections", "-fno-ident", *map(str, sources), "-o", out_name]
    r = subprocess.run(cmd, cwd=workdir, capture_output=True, text=True)
    if r.returncode:
        raise MusicError("build failed:\n" + r.stderr[-2000:])
    return workdir / out_name


SCHEDULE_TEMPLATE = """
; generated by tools/music.py --selftest: the test program that plays the tunes in mos-sim
    .text
    .globl _start
_start:
    lda #<{tune_a}
    ldx #>{tune_a}
    jsr music_start
    lda #0
    sta fcount
    sta fcount+1
loop:
{events}
    lda fcount
    cmp #<{stop_at}
    bne go
    lda fcount+1
    cmp #>{stop_at}
    beq stop
go:
    sta $FFF0
    jsr music_frame
    lda $FFF0
    sta cyc
    lda $FFF1
    sta cyc+1
    jsr dump
    lda cyc
    sta $FFF9
    lda cyc+1
    sta $FFF9
    inc fcount
    bne 1f
    inc fcount+1
1:  jmp loop
stop:
    jsr music_stop
    jsr dump
    lda #<{tune_a}
    ldx #>{tune_a}
    jsr music_change
    jsr music_frame
    jsr dump
    lda #0
    sta $FFF8
dump:
    ldx #0
1:  lda $D400,x
    sta $FFF9
    inx
    cpx #25
    bne 1b
    rts

    .section .bss.test,"aw",@nobits
fcount: .fill 2
cyc:    .fill 2

    .section .rodata.test,"a",@progbits
    .globl {tune_a}, {tune_b}
{tune_a}:
    .incbin "{a_bin}"
{tune_b}:
    .incbin "{b_bin}"
"""


def event_code(events):
    """Calls at a frame number, before that frame: change and borrow, as in the model."""
    out = []
    for k, (frame, kind, arg) in enumerate(events):
        out.append(f"""    lda fcount
    cmp #<{frame}
    bne ev{k}
    lda fcount+1
    cmp #>{frame}
    bne ev{k}
""")
        if kind == "change":
            out.append(f"    lda #<{arg}\n    ldx #>{arg}\n    jsr music_change\n")
        else:
            # the game takes voice 3: its registers hold the sentinel, the player must not write them
            sent = "".join(f"    sta $D4{0x0E + i:02X}\n" for i in range(7))
            out.append(f"    lda #{SENTINEL}\n{sent}    lda #{arg}\n    jsr music_borrow3\n")
        out.append(f"ev{k}:\n")
    return "".join(out)


def sim_run(tune_a_bin, tune_b_bin, frames, events, workdir):
    """Plays tune A with the events (change, borrow) for `frames` frames in mos-sim; returns the output bytes and cycles."""
    workdir.mkdir(parents=True, exist_ok=True)
    (workdir / "a.bin").write_bytes(tune_a_bin)
    (workdir / "b.bin").write_bytes(tune_b_bin)
    ev = event_code(events)
    src = SCHEDULE_TEMPLATE.format(tune_a="tune_a", tune_b="tune_b", stop_at=frames,
                                   events=ev, a_bin="a.bin", b_bin="b.bin")
    (workdir / "main.s").write_text(src, encoding="ascii")
    player = (ROOT / "c64/music/music.s").as_posix()
    img = build_sim(workdir, [workdir / "main.s", player], "t.img")
    r = subprocess.run([_mos("mos-sim"), "--cycles", str(img)], cwd=workdir, capture_output=True)
    # the simulator writes its stdout in text mode on Windows: every 0x0A byte comes out as 0x0D 0x0A
    out = r.stdout.replace(b"\r\n", b"\n") if os.name == "nt" else r.stdout
    return out, r.stderr.decode("ascii", "replace")


# ---------------------------------------------------------------- commands

def load(path):
    t = parse(pathlib.Path(path).read_text(encoding="utf-8"))
    return t


def cmd_check(path):
    t = load(path)
    for line, msg in t.faults:
        print(f"{path}:{line}: {msg}")
    if t.faults:
        return 1
    secs, notes = stats(t)
    data = encode(t)
    print(f"{t.name}: {secs:.1f} s for one pass of play; notes per voice {notes[0]} {notes[1]} {notes[2]}; "
          f"{len(data)} bytes")
    return 0


def cmd_data(path, out, encoder=encode):
    t = load(path)
    if t.faults:
        return cmd_check(path)
    data = encoder(t)
    pathlib.Path(out).parent.mkdir(parents=True, exist_ok=True)
    pathlib.Path(out).write_bytes(data)
    return 0


def cmd_wav(path, out):
    t = load(path)
    if t.faults:
        return cmd_check(path)
    data = encode(t)
    secs, _ = stats(t)
    frames = model_frames(data, int(round(secs * 50)))
    pathlib.Path(out).parent.mkdir(parents=True, exist_ok=True)
    peak = write_wav(out, render(frames))
    print(f"{out}: {len(frames) / 50:.1f} s, peak {peak:.2f} before scaling")
    return 0


def cmd_sid(path, out):
    t = load(path)
    if t.faults:
        return cmd_check(path)
    data = encode64(t, size_limit=0xffff)
    with tempfile.TemporaryDirectory() as tmp:
        w = pathlib.Path(tmp)
        (w / "tune.bin").write_bytes(data)
        (w / "tune.s").write_text(f'    .globl tune_data\ntune_data:\n    .incbin "{(w / "tune.bin").as_posix()}"\n')
        elf = build_psid(w, [w / "tune.s"])
        raw = w / "player.bin"
        subprocess.run([_mos("llvm-objcopy"), "-O", "binary", str(elf), str(raw)], check=True)
        syms = symbols(elf)
        payload = raw.read_bytes()
    load_at = syms["__psid_load"]
    pathlib.Path(out).parent.mkdir(parents=True, exist_ok=True)
    pathlib.Path(out).write_bytes(psid_bytes(payload, load_at, syms["psid_init"], syms["music_frame"], t.name, "Mare Nox"))
    print(f"{out}: {len(payload) + 0x7C} bytes, init ${syms['psid_init']:04x}, play ${syms['music_frame']:04x}")
    return 0


def build_psid(w, sources):
    out = w / "psid.elf"
    cmd = [_mos("clang"), "--config=" + str(MOS_BIN / "mos-c64.cfg"), "-Oz", "-flto", "-nostartfiles",
           "-Wl,--no-gc-sections", "-fno-ident", f"-T{(ROOT / 'c64/music/psid.ld').as_posix()}",
           (ROOT / "c64/music/psid.s").as_posix(), (ROOT / "c64/music/music.s").as_posix(), *map(str, sources),
           "-o", str(out)]
    r = subprocess.run(cmd, cwd=w, capture_output=True, text=True)
    if r.returncode:
        raise MusicError("psid build failed:\n" + r.stderr[-2000:])
    return out


def symbols(elf):
    text = subprocess.run([_mos("llvm-nm"), str(elf)], capture_output=True, text=True, check=True).stdout
    out = {}
    for line in text.splitlines():
        p = line.split()
        if len(p) == 3:
            try:
                out[p[2]] = int(p[0], 16)
            except ValueError:
                pass
    return out


# ---------------------------------------------------------------- selftest

SELFTEST_FRAMES = 1500
GOAL_MEAN = 1400          # cycles a frame, music_frame only, mos-sim
GOAL_WORST = 2200


def c64_check(tune, frames, events=(), next_tune=None):
    """Compare both encodings and time the 6502 across the same schedule."""
    model_data = {"tune_a": encode(tune)}
    next_data = b""
    if next_tune is not None:
        model_data["tune_b"] = encode(next_tune)
        next_data = encode64(next_tune)
    with tempfile.TemporaryDirectory(prefix="music-sim-") as tmp:
        out, err = sim_run(encode64(tune), next_data, frames, events, pathlib.Path(tmp))
    if len(out) != frames * 27 + 50:
        raise MusicError(f"6502: expected {frames * 27 + 50} output bytes, received {len(out)}: {err.strip()}")

    model = Model()
    model.start(model_data["tune_a"])
    schedule = {frame: (kind, arg) for frame, kind, arg in events}
    bad, cycles = [], []
    for frame in range(frames):
        if frame in schedule:
            kind, arg = schedule[frame]
            if kind == "borrow":
                model.borrow3(arg)
            else:
                model.change(model_data[arg])
        pos = frame * 27
        if list(out[pos:pos + 25]) != model.frame():
            bad.append(frame)
        cycles.append(u16(out, pos + 25))
    if list(out[-50:-25]) != model.stop():
        bad.append(frames)
    model.change(model_data["tune_a"])
    if list(out[-25:]) != model.frame():
        bad.append(frames + 1)
    return bad, cycles


def selftest():
    fails = []

    def ok(cond, what):
        print(("ok    " if cond else "FAIL  ") + what)
        if not cond:
            fails.append(what)

    # parse: the faults are reported with line numbers
    bad = parse("tune x\nspeed 1\nrows 4\nplay A\npattern A\n  C-2 nope | ... | ...\nend\n")
    ok(any("speed" in m for _, m in bad.faults) and any("nope" in m for _, m in bad.faults), "parse: faults with line numbers")
    ok(parse("tune x\nspeed 6\nrows 1\nplay A\npattern A\n  B-7 bass | ... | ...\nend\n").faults != [], "parse: B-7 is too high")

    feats = ROOT / "music/test/features.mus"
    stress = ROOT / "music/test/stress.mus"
    tf, ts = load(feats), load(stress)
    ok(not tf.faults, "test tune features.mus parses")
    ok(not ts.faults, "test tune stress.mus parses")
    if tf.faults or ts.faults:
        print(tf.faults, ts.faults)
        return 1
    da, db = encode(tf), encode(ts)
    ok(len(da) < 0x10000 and len(db) < 0x10000, f"row-format data sizes {len(da)} and {len(db)} bytes")

    # PSID header and WAV at a short length
    t0 = time.time()
    frames = model_frames(da, 100)
    samples = render(frames)
    peak = float(np.max(np.abs(samples)))
    ok(len(samples) == 100 * PER_FRAME, "wav: 882 samples a frame at 44.1 kHz")
    ok(peak > 0.02, f"wav: the test tune sounds (peak {peak:.2f})")
    with tempfile.TemporaryDirectory() as tmp:
        p = pathlib.Path(tmp) / "x.wav"
        write_wav(p, samples)
        with wave.open(str(p)) as wf:
            ok(wf.getframerate() == 44100 and wf.getnchannels() == 1 and wf.getsampwidth() == 2, "wav: 16-bit mono 44.1 kHz")
    # a minute (3000 frames) in under 20 s: the model and the WAV, the stress tune repeated
    lt = parse(feats.read_text(encoding="utf-8"))
    lt.play = [(n, 0) for n in ["A", "B"] * 6]
    t1 = time.time()
    fr = model_frames(encode(lt), 3000)
    t2 = time.time()
    render(fr)
    t3 = time.time()
    ok(t3 - t1 < 20, f"wav: a minute in {t3 - t1:.1f} s (model {t2 - t1:.1f} s)")

    def check_player(label, tune, nframes, events=(), next_tune=None):
        try:
            if tune.faults:
                raise MusicError(str(tune.faults[0]))
            bad, cycles = c64_check(tune, nframes, events, next_tune)
        except (MusicError, OSError) as exc:
            ok(False, f"{label}: {exc}")
            return
        mismatch = f" ({len(bad)} differ, first at frame {bad[0]})" if bad else ""
        ok(not bad, f"{label}: all 25 SID registers equal in every frame ({nframes} frames plus stop){mismatch}")
        mean, worst = sum(cycles) / len(cycles), max(cycles)
        ok(mean <= GOAL_MEAN and worst <= GOAL_WORST,
           f"{label}: mean {mean:.1f}, worst {worst} cycles (goals {GOAL_MEAN} and {GOAL_WORST})")

    # Play every tune through at least one full pass and two more patterns.
    for path in sorted((ROOT / "music").rglob("*.mus")):
        tune = load(path)
        if tune.faults:
            ok(False, f"{path.stem}: {tune.faults[0]}")
            continue
        pattern_frames = tune.rows * tune.speed
        nframes = max(SELFTEST_FRAMES, (len(tune.play) + 2) * pattern_frames)
        check_player(path.stem, tune, nframes)

    # Cover borrowing while a note changes, a deferred change, and an immediate
    # change after the once-only stress tune ends.
    events = [(150, "borrow", 20), (300, "change", "tune_b"), (650, "change", "tune_a")]
    check_player("features / stress with borrow and change", tf, 899, events, ts)

    title = load(ROOT / "music/title.mus")
    if title.faults:
        ok(False, f"title with borrow and change: {title.faults[0]}")
    else:
        pattern_frames = title.rows * title.speed
        loop_frame = len(title.play) * pattern_frames
        events = [(pattern_frames - 2, "borrow", 8), (loop_frame - 3, "borrow", 10),
                  (loop_frame + 3, "change", "tune_b"), (loop_frame + pattern_frames - 2, "borrow", 11)]
        check_player("title with borrow and change after loop", title, loop_frame + 3 * pattern_frames,
                     events, tf)

    # PSID header
    try:
        with tempfile.TemporaryDirectory() as tmp:
            out_sid = pathlib.Path(tmp) / "f.sid"
            cmd_sid(str(feats), str(out_sid))
            h = out_sid.read_bytes()
            ok(h[:4] == b"PSID" and struct.unpack(">H", h[4:6])[0] == 2 and struct.unpack(">H", h[6:8])[0] == 0x7C,
               "psid: header v2, data at $7C")
            ok(struct.unpack(">I", h[18:22])[0] == 0, "psid: speed 0 = 50 Hz")
            ok(struct.unpack(">H", h[118:120])[0] & 0x0C == 0x04, "psid: PAL")
            ok(struct.unpack(">H", h[14:16])[0] == 1, "psid: one song")
    except MusicError as e:
        ok(False, f"psid: {e}")

    print("selftest:", "passed" if not fails else f"{len(fails)} failed")
    return 1 if fails else 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("cmd", nargs="?", choices=["check", "wav", "sid", "data", "data64"])
    ap.add_argument("src", nargs="?")
    ap.add_argument("out", nargs="?")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.cmd or not a.src:
        ap.print_help()
        return 2
    if a.cmd == "check":
        return cmd_check(a.src)
    if not a.out:
        ap.error(f"{a.cmd} needs an output file")
    try:
        if a.cmd == "data64":
            return cmd_data(a.src, a.out, encode64)
        return {"wav": cmd_wav, "sid": cmd_sid, "data": cmd_data}[a.cmd](a.src, a.out)
    except MusicError as exc:
        ap.exit(1, f"{exc}\n")


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
