#!/usr/bin/env python3
"""Test of amiga/sound/music.c without hearing it: a model of the four Paula voices plays the register writes that the
C code makes on the PC, and it is compared with tools/music.py's own WAV of each tune.

  python amiga/sound/paula.py [tune ...]       the twelve tunes by default; prints a table; exit 1 when a limit is missed

What it does, per tune:
1. Builds the C data (convert.py) and the harness (test/harness.c with music.c, -DSND_PC_TEST: the register writes go
   to a log instead of the chip), runs it for the tune's frames (the same count tools/music.py uses).
2. Plays the writes on a model of Paula: four channels, the period in colour clocks (3546895 a second), a sample each
   time the period runs out, a loop that reloads its pointer and length at the end of the cycle, volume 0-64. The
   output goes through the A500's own filter (two poles at 3.3 kHz; the A1200 has none). Writes WAV files.
3. Makes the reference with tools/music.py (its model of the SID, the same frames) and writes its WAV.
4. Compares, note by note, with the score (the notes of the .mus file, read here):
   - pitch: the peak of the spectrum near the note, in the last 0.19 s of the note's gate; within 20 cents of the score;
     notes with arpeggios or noise are not measured (their pitch is not one);
   - note starts: the first time the note's band (its own frequency, 10 ms average) reaches a quarter of its peak; Paula
     and the reference within 20 ms;
   - loudness: rms of 50 ms blocks in dB, the same gain removed; mean difference and 95th percentile;
   - energy above 6 kHz, as a share of the whole tune, for Paula.
Tests are silent: this writes files only. The WAVs go to test-results/amiga-sound/ (not in git: *.wav is ignored).
"""
import argparse
import math
import os
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path[:0] = [str(ROOT / "tools"), str(HERE)]
import music  # noqa: E402  (tools/music.py: the reference)
import convert  # noqa: E402  (amiga/sound/convert.py: the data)

RATE = 44100
CLK = 3546895.0                 # PAL colour clock: Paula's clock
PER_FRAME = RATE // 50          # 882 samples a frame
LIMITS = {
    "pitch_cents": 20.0,        # every measured note: Paula against the score
    "onset_ms": 20.0,           # Paula against the reference, for every measured note
    "loud_mean_db": 3.0,        # mean difference of the loudness curves, the gain removed
    "loud_p95_db": 6.0,         # 95th percentile of the same
    "hf_share": 0.03,           # energy above 6 kHz, Paula, share of the whole tune
    "min_notes": 20,            # notes measured for pitch in a tune
}
REG_DMACON = 0x096
OUT = ROOT / "test-results" / "amiga-sound"
BUILT = HERE / "built"
CLANG = ["clang", "C:/Program Files/LLVM/bin/clang.exe"]


# ---------------------------------------------------------------- the C side

def compiler():
    for name in CLANG:
        if shutil.which(name) or Path(name).exists():
            return name
    raise SystemExit("no clang: install LLVM or put clang on the PATH")


def build_harness():
    """Compiles the harness, with music.c built for the PC: the register writes are logged, not played."""
    convert.build(BUILT)
    exe = BUILT / ("harness.exe" if os.name == "nt" else "harness")
    flags = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-DSND_PC_TEST", "-I", str(BUILT),
             "-I", str(HERE)]
    cmd = [compiler(), *flags, str(HERE / "music.c"), str(HERE / "test" / "harness.c"),
           str(BUILT / "sound_data.c"), "-o", str(exe)]
    done = subprocess.run(cmd, capture_output=True, text=True)
    if done.returncode:
        raise SystemExit("harness build failed:\n" + done.stdout + done.stderr)
    return exe


def run_harness(exe, kind, ident, frames):
    """The writes of each frame: list of (offset, value) per frame."""
    done = subprocess.run([str(exe), kind, str(ident), str(frames)], capture_output=True, text=True)
    if done.returncode:
        raise SystemExit("harness failed:\n" + done.stderr)
    writes = [[] for _ in range(frames)]
    frame = 0
    for line in done.stdout.splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "f":
            frame = int(parts[1])
        elif parts[0] == "w":
            writes[min(frame, frames - 1)].append((int(parts[1]), int(parts[2])))
    return writes


# ---------------------------------------------------------------- the model of Paula

class Channel:
    def __init__(self):
        self.lch = 0
        self.pend_addr = 0
        self.pend_bytes = 2
        self.addr = 0
        self.bytes = 2
        self.pos = 0
        self.per = 124
        self.vol = 0
        self.on = False
        self.next_t = 0.0
        self.cur = 0


def paula_samples(writes, wave):
    """The output of the four channels for the frames in `writes`, as floats (before the A500 filter)."""
    wl = [int(b) - 256 if b >= 128 else int(b) for b in wave]
    chans = [Channel() for _ in range(4)]
    nframes = len(writes)
    mix = np.zeros(nframes * PER_FRAME)
    master = False                      # DMACON bit 9: the DMA as a whole
    wanted = [False] * 4                # DMACON bits 0-3: each channel
    for f in range(nframes):
        t0 = f * CLK / 50.0
        t1 = (f + 1) * CLK / 50.0
        for off, val in writes[f]:
            if off == REG_DMACON:
                if val & 0x200:
                    master = bool(val & 0x8000)
                for ch in range(4):
                    if val & (1 << ch):
                        wanted[ch] = bool(val & 0x8000)
                for ch in range(4):
                    c = chans[ch]
                    on = wanted[ch] and master
                    if on and not c.on:                 # DMA starts: the pointer and length are loaded now
                        c.addr, c.bytes, c.pos = c.pend_addr, c.pend_bytes, 0
                        c.cur = wl[c.addr] if c.addr < len(wl) else 0
                        c.next_t = t0 + c.per
                        c.on = True
                    elif not on and c.on:
                        c.on = False
                        c.cur = 0
                continue
            ch = (off - 0x0A0) // 0x10
            reg = (off - 0x0A0) % 0x10
            if not 0 <= ch < 4:
                continue
            c = chans[ch]
            if reg == 0x0:
                c.lch = val
            elif reg == 0x2:
                c.pend_addr = (c.lch << 16) | (val & 0xFFFE)
            elif reg == 0x4:
                c.pend_bytes = 2 * val          # taken at the end of the cycle that plays now
            elif reg == 0x6:
                c.per = max(1, val)             # taken at the next sample
            elif reg == 0x8:
                c.vol = min(val & 0x7F, 64)
        tj = np.arange(f * PER_FRAME, (f + 1) * PER_FRAME) * (CLK / RATE)
        for ch in range(4):
            c = chans[ch]
            if not c.on:
                continue
            prev = c.cur
            ticks, vals = [], []
            t = c.next_t
            while t < t1:
                ticks.append(t)
                c.pos += 1
                if c.pos >= c.bytes:            # the end of the cycle: the pointer and length are reloaded
                    c.pos = 0
                    c.addr, c.bytes = c.pend_addr, c.pend_bytes
                i = c.addr + c.pos
                c.cur = wl[i] if i < len(wl) else 0
                vals.append(c.cur)
                t += c.per
            c.next_t = t
            if c.vol == 0:
                continue
            arr = np.array([prev] + vals, dtype=np.float64)
            idx = np.searchsorted(np.asarray(ticks, dtype=np.float64), tj, side="right")
            mix[f * PER_FRAME:(f + 1) * PER_FRAME] += arr[idx] * c.vol / 64.0 / 128.0
    return mix / 4.0


def a500_filter(x):
    """The A500's own filter: two poles at 3.3 kHz (the LED filter, on by default; the A1200 has none)."""
    from scipy.signal import butter, lfilter
    b, a = butter(2, 3300.0, btype="low", fs=RATE)
    return lfilter(b, a, x)


# ---------------------------------------------------------------- the score

def score_notes(t, nframes):
    """Note events of a tune's first pass: dicts with voice, start frame, end frame (gate), code, instrument."""
    events = {v: [] for v in range(3)}
    start = 0
    for name, _ in t.play:
        p = t.patterns[name]
        for r, row in enumerate(p.rows):
            for v in range(3):
                frame = start + r * t.speed + (v if t.speed >= 3 else 0)
                code, inst, gl = row[v]
                if code:
                    events[v].append((frame, code, inst, gl))
        start += len(p.rows) * t.speed
    notes = []
    for v in range(3):
        ev = events[v]
        for i, (frame, code, inst, gl) in enumerate(ev):
            if code < 2 or frame >= nframes:
                continue
            nxt = ev[i + 1][0] if i + 1 < len(ev) else nframes
            end = min(nxt, nframes)
            if gl:
                end = min(end, frame + gl)
            inst_obj = t.instruments[inst]
            steady = not (inst_obj.arps or inst_obj.slide)
            notes.append({"voice": v, "start": frame, "end": end, "code": code, "inst": inst,
                          "arp": bool(inst_obj.arps), "noise": any((w & 0xF0) == 0x80 for w in inst_obj.waves),
                          "steady": steady})
    return notes


def note_hz(code):
    return 440.0 * 2.0 ** ((code - 2 - 57) / 12.0)


def cents(a, b):
    return 1200.0 * math.log2(a / b)


# ---------------------------------------------------------------- the measures

def peak_hz(x, t_end, fe, n=8192, nfft=65536):
    """The strongest spectral peak within 50 cents of fe, in the n samples before t_end. Returns (Hz, prominence)."""
    i1 = int(round(t_end * RATE))
    seg = x[max(0, i1 - n):i1]
    if len(seg) < n:
        return None
    mag = np.abs(np.fft.rfft(seg * np.hanning(n), nfft))
    fr = np.arange(mag.size) * RATE / nfft
    band = np.nonzero((fr >= fe * 2 ** (-50 / 1200.0)) & (fr <= fe * 2 ** (50 / 1200.0)))[0]
    if band.size < 3:
        return None
    k = band[int(np.argmax(mag[band]))]
    if k <= 0 or k >= mag.size - 1:
        return None
    a, b, c = (math.log(max(mag[j], 1e-30)) for j in (k - 1, k, k + 1))
    den = a - 2 * b + c
    d = 0.5 * (a - c) / den if den != 0 else 0.0
    prom = float(mag[k] / max(np.median(mag[band]), 1e-30))
    return (k + d) * RATE / nfft, prom


def onset_s(x, ts, fe):
    """First time the band of fe (10 ms average, complex demodulated) reaches a quarter of its peak near ts."""
    a = int(max(0, (ts - 0.1) * RATE))
    b = int(min(len(x), (ts + 0.4) * RATE))
    k = 441
    if b - a < 4 * k:
        return None
    tt = np.arange(a, b) / RATE
    z = x[a:b] * np.exp(-2j * np.pi * fe * tt)
    cs = np.concatenate([[0j], np.cumsum(z)])
    env = np.abs((cs[k:] - cs[:-k]) / k)
    tenv = tt[:len(env)] + (k / 2.0) / RATE
    m = (tenv >= ts - 0.02) & (tenv <= ts + 0.3)
    if not m.any():
        return None
    peak = env[m].max()
    if peak < 1e-5:
        return None
    return float(tenv[np.nonzero(m & (env >= 0.25 * peak))[0][0]])


def loud_db(x, block=RATE // 20):
    n = len(x) // block
    r = x[:n * block].reshape(n, block)
    return 20.0 * np.log10(np.sqrt(np.mean(r * r, axis=1)) + 1e-6)


def hf_share(x):
    spec = np.fft.rfft(x)
    p = spec.real ** 2 + spec.imag ** 2
    fr = np.fft.rfftfreq(len(x), 1.0 / RATE)
    total = float(p[1:].sum())
    return float(p[fr > 6000.0].sum() / total) if total > 0 else 0.0


def measure(name, t, nframes, ref, pa):
    notes = score_notes(t, nframes)
    pitch_dev, pitch_ref, skipped = [], [], 0
    onset_dev, onset_skipped = [], 0
    for n in notes:
        fe = note_hz(n["code"])
        ts = n["start"] * 0.02
        dur = (n["end"] - n["start"]) * 0.02
        if n["steady"] and (not n["noise"]) and dur >= 0.3:
            t_end = n["end"] * 0.02
            pk = peak_hz(pa, t_end, fe)
            pr = peak_hz(ref, t_end, fe)
            if pk and pr and pk[1] > 3.0 and pr[1] > 3.0:
                pitch_dev.append(abs(cents(pk[0], fe)))
                pitch_ref.append(abs(cents(pk[0], pr[0])))
            else:
                skipped += 1
        else:
            skipped += 1
        op = onset_s(pa, ts, fe)
        orf = onset_s(ref, ts, fe)
        if op is not None and orf is not None:
            onset_dev.append(abs(op - orf) * 1000.0)
        else:
            onset_skipped += 1
    lr, lp = loud_db(ref), loud_db(pa)
    n = min(len(lr), len(lp))
    lr, lp = lr[:n], lp[:n]
    mask = lr > lr.max() - 60.0
    diff = lp[mask] - lr[mask]
    offset = float(np.median(diff)) if diff.size else 0.0
    err = np.abs(diff - offset)
    return {
        "name": name, "notes": len(notes), "pitch_n": len(pitch_dev), "pitch_skip": skipped,
        "pitch_max": max(pitch_dev) if pitch_dev else float("nan"),
        "pitch_ref_max": max(pitch_ref) if pitch_ref else float("nan"),
        "onset_n": len(onset_dev), "onset_max": max(onset_dev) if onset_dev else float("nan"),
        "onset_skip": onset_skipped,
        "loud_mean": float(err.mean()) if err.size else float("nan"),
        "loud_p95": float(np.percentile(err, 95)) if err.size else float("nan"),
        "gain_db": offset,
        "hf_ref": hf_share(ref), "hf_pa": hf_share(pa),
    }


def verdict(m):
    bad = []
    if m["pitch_n"] < LIMITS["min_notes"]:
        bad.append("notes")
    if not m["pitch_max"] <= LIMITS["pitch_cents"]:
        bad.append("pitch")
    if not m["onset_max"] <= LIMITS["onset_ms"]:
        bad.append("onset")
    if not m["loud_mean"] <= LIMITS["loud_mean_db"] or not m["loud_p95"] <= LIMITS["loud_p95_db"]:
        bad.append("loudness")
    if not m["hf_pa"] <= LIMITS["hf_share"]:
        bad.append("high")
    return "pass" if not bad else "FAIL " + ",".join(bad)


# ---------------------------------------------------------------- the run

def run_tune(exe, name):
    t = music.load(ROOT / "music" / f"{name}.mus")
    if t.faults:
        raise SystemExit(f"{name}: {t.faults}")
    data = music.encode(t)
    secs, _ = music.stats(t)
    frames = int(round(secs * 50))
    ident = convert.TUNES.index(name)
    ref = music.render(music.model_frames(data, frames))
    writes = run_harness(exe, "t", ident, frames)
    wave = (BUILT / "sound_wave.bin").read_bytes()
    pa = a500_filter(paula_samples(writes, wave))
    OUT.mkdir(parents=True, exist_ok=True)
    music.write_wav(OUT / f"{name}-ref.wav", ref)
    music.write_wav(OUT / f"{name}-paula.wav", pa)
    m = measure(name, t, frames, ref, pa)
    m["seconds"] = frames / 50.0
    m["verdict"] = verdict(m)
    return m


def fmt(x, digits=1):
    return "n/a" if x != x else f"{x:.{digits}f}"


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("tunes", nargs="*", default=convert.TUNES)
    a = ap.parse_args(argv[1:])
    exe = build_harness()
    rows = []
    for name in a.tunes:
        if name not in convert.TUNES:
            raise SystemExit(f"no tune {name}")
        rows.append(run_tune(exe, name))
        print(f"{name}: {rows[-1]['verdict']}", flush=True)
    head = ("tune", "secs", "notes", "pitch n", "pitch max c", "vs ref c", "onset n", "onset max ms", "loud mean dB",
            "loud p95 dB", "gain dB", "hf ref %", "hf paula %", "verdict")
    print()
    print(" | ".join(head))
    for m in rows:
        print(" | ".join([m["name"], fmt(m["seconds"], 0), str(m["notes"]), str(m["pitch_n"]), fmt(m["pitch_max"]),
                          fmt(m["pitch_ref_max"]), str(m["onset_n"]), fmt(m["onset_max"]), fmt(m["loud_mean"]),
                          fmt(m["loud_p95"]), fmt(m["gain_db"]), fmt(100 * m["hf_ref"]), fmt(100 * m["hf_pa"]),
                          m["verdict"]]))
    print()
    print("limits: pitch %.0f cents against the score, onsets %.0f ms against the reference, loudness mean %.0f dB and "
          "p95 %.0f dB, energy above 6 kHz at most %.0f %%, at least %d notes for pitch"
          % (LIMITS["pitch_cents"], LIMITS["onset_ms"], LIMITS["loud_mean_db"], LIMITS["loud_p95_db"],
             100 * LIMITS["hf_share"], LIMITS["min_notes"]))
    failed = [m["name"] for m in rows if m["verdict"] != "pass"]
    print("all %d tunes pass" % len(rows) if not failed else "failed: " + ", ".join(failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
