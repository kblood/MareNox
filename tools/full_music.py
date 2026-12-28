"""Full music for the PC, Windows and web games: a 48 kHz WAV becomes music/full/<name>.mp3.

    python tools/full_music.py make [NAME ...] [--wav PATH]   build tunes from music/full/recipe.toml
    python tools/full_music.py check [NAME ...]               decode the MP3s and measure them
    python tools/full_music.py beat WAV BPM                   find the beat grid and the downbeat

A recipe line with "turn" (seconds) is first carried round: the WAV up to turn + length is followed by
the sound from "turn" on, so the loop can start a second later, where both sides are the same sound.

The contract (music/full/README.md): music/full/music.json gives, per tune, "start" S, "loop" L and
"seconds" T. A looped file is the intro, then 0.5 s of the loop's end, then the loop (S to S+L), then
0.5 s of the loop's beginning. A player jumps from S+L back to S. "loop" 0 means the tune plays once.

Only writes files. Nothing here plays a sound. Needs numpy, scipy, soundfile (reads MP3 through
libsndfile) and lameenc (LAME, LGPL, a tool here and not shipped).
"""

import argparse
import json
import math
import os
import sys
import tomllib

import lameenc
import numpy as np
import soundfile as sf
from scipy import signal as sps
from scipy.ndimage import minimum_filter1d

RATE = 44100            # the files are 44.1 kHz stereo
IN_RATE = 48000         # the WAVs are 48 kHz stereo
TARGET_LUFS = -16.0     # loudness of every tune before its trim
TP_CEILING = -1.3       # made true-peak ceiling: 0.3 dB of room for the MP3 overshoot
LIMIT_MAX = 6.0         # dB of single peaks the limiter may take before the whole tune is lowered
TP_LIMIT = -1.0         # the contract: true peak under -1 dB, checked on the decoded file
BITRATE = 128           # kbit/s, constant
HALF = 0.5              # seconds of loop end before S and of loop start after S+L
SEARCH = 0.040          # seam search, seconds each way from the recipe
WIN = 0.050             # correlation window of the seam search, seconds
XF_MIN, XF_MAX = 10.0, 60.0

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FULL = os.path.join(ROOT, "music", "full")
RECIPE = os.path.join(FULL, "recipe.toml")


# ---------------------------------------------------------------- audio helpers

def load_wav(path):
    x, fs = sf.read(path, dtype="float64", always_2d=True)
    if fs != IN_RATE:
        raise SystemExit(f"{path}: {fs} Hz, the tool takes {IN_RATE} Hz")
    if x.shape[1] != 2:
        raise SystemExit(f"{path}: {x.shape[1]} channels, the tool takes stereo")
    return x


def to_rate(x):
    """48 kHz to 44.1 kHz, exact ratio 147/160."""
    return sps.resample_poly(x, 147, 160, axis=0)


def k_weight_coeffs(fs):
    """The K-weighting filter of ITU-R BS.1770-4, designed for any rate (bilinear transform)."""
    f0, gain_db, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / fs)
    vh = 10 ** (gain_db / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    b1 = [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0]
    a1 = [1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / fs)
    a0 = 1 + k / q + k * k
    b2 = [1.0, -2.0, 1.0]
    a2 = [1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    return b1, a1, b2, a2


def loudness(x, fs=RATE):
    """Integrated loudness in LUFS (BS.1770-4, gated; stereo channels weighted 1 each)."""
    b1, a1, b2, a2 = k_weight_coeffs(fs)
    y = sps.lfilter(b2, a2, sps.lfilter(b1, a1, x, axis=0), axis=0)
    n, hop = int(0.4 * fs), int(0.1 * fs)
    if len(y) < n:
        y = np.vstack([y, np.zeros((n - len(y), y.shape[1]))])
    c = np.vstack([np.zeros((1, y.shape[1])), np.cumsum(y * y, axis=0)])
    starts = np.arange(0, len(y) - n + 1, hop)
    ms = (c[starts + n] - c[starts]) / n                    # mean square per 400 ms block, per channel
    block_lk = -0.691 + 10 * np.log10(np.sum(ms, axis=1) + 1e-30)
    keep = block_lk > -70.0                                 # absolute gate
    if not keep.any():
        return -math.inf
    ungated = -0.691 + 10 * math.log10(np.sum(ms[keep].mean(axis=0)))
    keep2 = keep & (block_lk > ungated - 10.0)              # relative gate
    if not keep2.any():
        return -math.inf
    return -0.691 + 10 * math.log10(np.sum(ms[keep2].mean(axis=0)))


def true_peak_db(x):
    """Four times oversampled peak in dBTP."""
    peak = float(np.max(np.abs(sps.resample_poly(x, 4, 1, axis=0))))
    return 20 * math.log10(max(peak, 1e-12))


def ncorr(a, b):
    d = math.sqrt(float(np.dot(a, a)) * float(np.dot(b, b)))
    return float(np.dot(a, b)) / d if d > 0 else 0.0


# ---------------------------------------------------------------- seam and loop

def find_seam(m, s0, length, free):
    """Best seam near the recipe. m is the mono signal at 44.1 kHz; s0 the recipe start, in samples.

    The score is how well the sound just after the loop end (S+L) goes on as the sound at S does
    (the contract's jump): correlation of the WIN-long window at S with the one at the end.
    Not free: the length stays exact and the start moves up to SEARCH each way.
    Free: the start stays and the end moves, so the length changes.
    Returns (shift in samples, score, score at shift 0). Ties go to the smallest shift.
    """
    w = int(round(WIN * RATE))
    r = int(round(SEARCH * RATE))
    best = None
    zero = None
    for d in range(-r, r + 1):
        if free:
            s, e = s0, s0 + length + d
        else:
            s, e = s0 + d, s0 + d + length
        if s < 0 or e - w < 0 or e + w > len(m) or s + w > len(m):
            continue
        sc = ncorr(m[s:s + w], m[e:e + w])
        if d == 0:
            zero = sc
        key = (round(sc, 6), -abs(d))
        if best is None or key > best[0]:
            best = (key, d, sc)
    if best is None:
        raise SystemExit("no seam in reach: the recipe is too close to the start or the end")
    return best[1], best[2], zero


def build_loop(src, s, length, xf):
    """The loop body: src[s : s+length], its last xf samples cross-faded (equal power) into the
    material before s, so that the sample after the last one is the one before the first."""
    body = src[s:s + length].copy()
    before = src[s - xf:s]
    th = (np.arange(xf) + 1) / xf * (math.pi / 2)
    body[length - xf:] = np.cos(th)[:, None] * body[length - xf:] + np.sin(th)[:, None] * before
    return body


def assemble_loop(src, s, length, xf):
    half = int(round(HALF * RATE))
    body = build_loop(src, s, length, xf)
    intro = src[:s - half]
    pre = body[length - half:]
    post = body[:half]
    out = np.vstack([intro, pre, body, post])
    return out, len(intro) + half


def assemble_once(src, s, n, fade=0.0):
    out = src[s:s + n].copy()
    if fade > 0.0:
        k = min(n, int(round(fade * RATE)))
        out[-k:] *= np.cos(np.linspace(0.0, np.pi / 2, k))[:, None]
    f = int(round(0.005 * RATE))
    ramp = np.linspace(0.0, 1.0, f)[:, None]
    out[:f] *= ramp
    out[-f:] *= ramp[::-1]
    return out


def limit_tp(y):
    """Bring the true peak of y under TP_CEILING. Peaks up to LIMIT_MAX dB over it are turned down on
    the spot (5 ms ahead, 60 ms back up); what is over that lowers the whole tune. Returns (y, dB the
    whole tune was lowered by, 0 if none)."""
    over = true_peak_db(y) - TP_CEILING
    if over <= 0:
        return y, 0.0
    drop = -max(0.0, over - LIMIT_MAX)
    y = y * 10 ** (drop / 20)
    ceil = 10 ** ((TP_CEILING - 0.2) / 20)
    up = np.max(np.abs(sps.resample_poly(y, 4, 1, axis=0)), axis=1)
    peak = up[:len(y) * 4].reshape(-1, 4).max(axis=1)
    need = np.minimum(1.0, ceil / np.maximum(peak, 1e-9))
    ahead, back = int(0.005 * RATE), int(0.060 * RATE)
    g = minimum_filter1d(need, ahead + back + 1, origin=(back - ahead) // 2, mode="nearest")
    win = np.hanning(2 * ahead + 1)
    g = np.minimum(np.convolve(np.pad(g, ahead, mode="edge"), win / win.sum(), "valid"), 1.0)
    y = y * np.minimum(g, need)[:, None]
    left = true_peak_db(y) - TP_CEILING
    return (y * 10 ** (-left / 20) if left > 0 else y), drop


def write_mp3(path, y):
    pcm = np.clip(np.round(y * 32767.0), -32768, 32767).astype("<i2")   # interleaved L R
    enc = lameenc.Encoder()
    enc.set_bit_rate(BITRATE)
    enc.set_in_sample_rate(RATE)
    enc.set_channels(2)
    enc.set_quality(2)
    data = enc.encode(pcm.tobytes()) + enc.flush()
    with open(path, "wb") as f:
        f.write(data)


def encode_matched(out, trim_db, path):
    """Write the MP3 at TARGET_LUFS plus the trim, measured on the decoded file: the encoder
    comes out a little quieter than its input, so the gain is set again from what is decoded.
    The gain is lowered only when the true peak needs it. Returns a report dict."""
    lu_in = loudness(out)
    gain = TARGET_LUFS - lu_in + trim_db
    y, drop = limit_tp(out * 10 ** (gain / 20))
    gain += drop
    limited = drop < 0
    for _ in range(3):
        write_mp3(path, y)
        dec, _ = sf.read(path, dtype="float64", always_2d=True)
        got = loudness(dec)
        err = TARGET_LUFS + trim_db - got
        if abs(err) < 0.02:
            break
        gain += err
        y, drop = limit_tp(out * 10 ** (gain / 20))
        gain += drop
        limited = limited or drop < 0
    return {"lufs_in": lu_in, "lufs_out": got, "gain_db": gain, "limited": limited}


def update_json(path, name, entry):
    data = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            data = json.load(f)
    data[name] = entry
    data = dict(sorted(data.items()))
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=2)
        f.write("\n")


# ---------------------------------------------------------------- make

def carry_round(src, turn, length, xf):
    """src up to the end of the loop, then the loop's first 2 s again: what a player hears going round.
    With sound before the turn the two are cross-faded before the downbeat; with none, what rings on
    after the loop's end fades out under the opening. The downbeat itself keeps its full attack."""
    end = turn + length
    out = np.vstack([src[:end], src[turn:turn + 2 * RATE]])
    t = np.linspace(0.0, np.pi / 2, xf)[:, None]
    if turn >= xf:
        out[end - xf:end] = src[end - xf:end] * np.cos(t) + src[turn - xf:turn] * np.sin(t)
    elif len(src) >= end + xf:
        out[end:end + xf] += src[end:end + xf] * np.cos(t)
    return out


def read_recipe(path=RECIPE):
    with open(path, "rb") as f:
        return tomllib.load(f)


def make_tune(name, r, out_dir=FULL, wav=None):
    """Build one tune from its recipe line r (a dict). Returns the report dict."""
    wav_path = wav or os.path.join(ROOT, r["wav"])
    mode = r.get("mode", "loop")
    if mode not in ("loop", "once"):
        raise SystemExit(f"{name}: mode must be loop or once")
    xf_ms = float(r.get("xfade_ms", 40.0))
    if not XF_MIN <= xf_ms <= XF_MAX:
        raise SystemExit(f"{name}: xfade_ms must be 10 to 60")
    xf = int(round(xf_ms * RATE / 1000))
    src = to_rate(load_wav(wav_path))
    if mode == "loop" and "turn" in r:
        src = carry_round(src, int(round(float(r["turn"]) * RATE)),
                          int(round(float(r["length"]) * RATE)), xf)
    m = src.mean(axis=1)
    s0 = int(round(float(r["start"]) * RATE))
    rep = {"name": name, "wav": wav_path, "mode": mode}

    if mode == "once":
        n = int(round(float(r["length"]) * RATE)) if "length" in r else len(src) - s0
        out = assemble_once(src, s0, n, float(r.get("fade", 0.0)))
        start, loop = 0.0, 0.0
        rep.update(start_in=s0 / RATE, seconds_in=n / RATE)
    else:
        if "length" not in r:
            raise SystemExit(f"{name}: a loop needs length")
        length0 = int(round(float(r["length"]) * RATE))
        free = bool(r.get("free", False))
        d, score, zero = find_seam(m, s0, length0, free)
        if free:
            s, length = s0, length0 + d
        else:
            s, length = s0 + d, length0
        half = int(round(HALF * RATE))
        if s < max(half, xf):
            raise SystemExit(f"{name}: start must be at least {max(half, xf) / RATE:.2f} s into the WAV")
        out, s_out = assemble_loop(src, s, length, xf)
        start, loop = s_out / RATE, length / RATE
        rep.update(seam_shift_ms=d * 1000 / RATE, seam_score=score, seam_score_at_recipe=zero,
                   free=free, length_in=length / RATE, start_in=s / RATE)

    os.makedirs(out_dir, exist_ok=True)
    mp3 = os.path.join(out_dir, name + ".mp3")
    enc = encode_matched(out, float(r.get("gain", 0.0)), mp3)
    seconds = len(out) / RATE
    update_json(os.path.join(out_dir, "music.json"), name,
                {"start": round(start, 6), "loop": round(loop, 6), "seconds": round(seconds, 6)})
    rep.update(start=start, loop=loop, seconds=seconds, lufs_in=enc["lufs_in"],
               lufs_out=enc["lufs_out"], gain_db=enc["gain_db"], limited=enc["limited"],
               bytes=os.path.getsize(mp3))
    return rep


def print_make(rep):
    parts = [f"{rep['name']}: {rep['mode']}, {rep['seconds']:.3f} s"]
    if rep["mode"] == "loop":
        parts.append(f"S {rep['start']:.6f} L {rep['loop']:.6f}")
        parts.append(f"seam moved {rep['seam_shift_ms']:+.1f} ms, score {rep['seam_score']:.4f}"
                     f" (at the recipe {rep['seam_score_at_recipe']:.4f})")
        if rep["free"]:
            parts.append("length free")
    parts.append(f"{rep['lufs_out']:.2f} LUFS decoded (gain {rep['gain_db']:+.2f} dB on the cut)")
    if rep["limited"]:
        parts.append("true peak limited: loudness below the target")
    parts.append(f"{rep['bytes'] / 1024:.0f} kB")
    print("; ".join(parts))


def cmd_make(args):
    recipe = read_recipe(args.recipe)
    names = args.names or sorted(recipe)
    if args.wav and len(names) != 1:
        raise SystemExit("--wav goes with one name")
    for name in names:
        if name not in recipe:
            raise SystemExit(f"{name}: not in {args.recipe}")
        print_make(make_tune(name, recipe[name], args.out, args.wav))


# ---------------------------------------------------------------- check

def measure(dec, fs, entry):
    """Measures of a decoded tune. Returns (dict of numbers, list of faults)."""
    faults = []
    res = {}
    res["seconds"] = len(dec) / fs
    if abs(res["seconds"] - entry["seconds"]) > 0.1:
        faults.append(f"length {res['seconds']:.3f} s, json says {entry['seconds']:.3f} s")
    res["lufs"] = loudness(dec, fs)
    res["tp_db"] = true_peak_db(dec)
    if res["tp_db"] > TP_LIMIT:
        faults.append(f"true peak {res['tp_db']:.2f} dBTP over {TP_LIMIT}")
    res["clipped"] = int(np.sum(np.abs(dec) >= 1.0))
    if res["clipped"]:
        faults.append(f"{res['clipped']} samples at full scale")
    win = int(0.05 * fs)
    nwin = len(dec) // win
    rms = np.sqrt(np.mean(dec[:nwin * win].reshape(nwin, win, -1) ** 2, axis=(1, 2)))
    silent = rms < 10 ** (-60 / 20)
    longest = run = 0
    for v in silent:
        run = run + 1 if v else 0
        longest = max(longest, run)
    res["silence_s"] = longest * win / fs
    if res["silence_s"] > 1.0:                              # shorter ones are rests in the music
        faults.append(f"silence of {res['silence_s']:.2f} s")
    if entry["loop"] > 0:
        s = int(round(entry["start"] * fs))
        ln = int(round(entry["loop"] * fs))
        half = int(round(HALF * fs))
        wn = int(0.05 * fs)
        if s < half:
            faults.append("less than 0.5 s before S")
        if s + ln + half > len(dec):
            faults.append("less than 0.5 s after S+L")
        else:
            mono = dec.mean(axis=1)
            # high-passed energy in 5 ms around the jump (S+L -> S) against the median 5 ms of the
            # loop, in dB. Information only: a downbeat after a quiet end reads high by itself.
            sos = sps.butter(4, 2000, "highpass", fs=fs, output="sos")
            hp = sps.sosfilt(sos, mono)
            w5 = int(0.005 * fs)
            hp_loop = hp[s:s + ln]
            n5 = len(hp_loop) // w5
            med = float(np.median(np.mean(hp_loop[:n5 * w5].reshape(n5, w5) ** 2, axis=1)))
            junction = np.concatenate([hp[s + ln - w5 // 2:s + ln], hp[s:s + w5 // 2]])
            res["click_db"] = 10 * math.log10(max(float(np.mean(junction ** 2)), 1e-20) / max(med, 1e-20))
            # what the jump goes to (after S) against what the file goes on with (after S+L): the same
            # sound in a good loop, whatever the music's own dynamics do there
            wn = int(0.25 * fs)
            on, to = dec[s + ln:s + ln + wn], dec[s:s + wn]
            res["jump_level_db"] = 20 * math.log10(max(np.sqrt(np.mean(to ** 2)), 1e-12)
                                                   / max(np.sqrt(np.mean(on ** 2)), 1e-12))
            res["jump_same"] = ncorr(on.mean(axis=1), to.mean(axis=1))
            if abs(res["jump_level_db"]) > 1.0 or res["jump_same"] < 0.95:
                faults.append(f"the jump goes to another sound: {res['jump_level_db']:+.1f} dB, "
                              f"likeness {res['jump_same']:.3f}")
    return res, faults


def check_file(path, entry):
    dec, fs = sf.read(path, dtype="float64", always_2d=True)
    faults = []
    if fs != RATE:
        faults.append(f"rate {fs}")
    if dec.shape[1] != 2:
        faults.append(f"{dec.shape[1]} channels")
    res, more = measure(dec, fs, entry)
    faults += more
    res["kbps"] = os.path.getsize(path) * 8 / max(res["seconds"], 1e-9) / 1000
    res["bytes"] = os.path.getsize(path)
    return res, faults


def cmd_check(args):
    with open(os.path.join(args.out, "music.json"), encoding="utf-8") as f:
        data = json.load(f)
    names = args.names or sorted(data)
    bad = 0
    for name in names:
        if name not in data:
            print(f"{name}: not in music.json")
            bad += 1
            continue
        path = os.path.join(args.out, name + ".mp3")
        res, faults = check_file(path, data[name])
        e = data[name]
        head = (f"{name}: {res['seconds']:.3f} s, S {e['start']:.4f} L {e['loop']:.4f}, "
                f"{res['lufs']:.2f} LUFS, TP {res['tp_db']:.2f} dBTP, {res['kbps']:.0f} kbit/s, "
                f"{res['bytes'] / 1024:.0f} kB, silence {res['silence_s']:.2f} s")
        if "click_db" in res:
            head += f", click {res['click_db']:+.1f} dB, jump {res['jump_level_db']:+.2f} dB, likeness {res['jump_same']:.3f}"
        if not -16.5 <= res["lufs"] <= -15.5:
            faults.append(f"loudness {res['lufs']:.2f} LUFS, not near -16")
        print(head)
        for f_ in faults:
            print(f"  FAULT {f_}")
        bad += len(faults) > 0
    print("all good" if bad == 0 else f"{bad} tune(s) with faults")
    return 1 if bad else 0


# ---------------------------------------------------------------- beat

def beat_grid(m, bpm):
    """m: mono at 44.1 kHz. Returns (first beat, first downbeat, bar) in seconds.

    Low-band energy rises (10 ms frames) are added up along the grid for each phase. The downbeat
    is the beat of the four with the most low-band rise in the whole piece."""
    b, a = sps.butter(2, 150 / (RATE / 2))
    low = sps.lfilter(b, a, m)
    fr = RATE // 100                                         # 10 ms frames
    nfr = len(low) // fr
    env = np.sqrt(np.mean(low[:nfr * fr].reshape(nfr, fr) ** 2, axis=1))
    flux = np.maximum(np.diff(env, prepend=env[0]), 0.0)
    per = 60.0 / bpm / 0.01                                  # frames a beat
    nb = int(nfr // per)
    best = (-1.0, 0.0)
    for ph in np.arange(0.0, per, 0.5):
        idx = np.round(ph + per * np.arange(nb)).astype(int)
        idx = idx[idx < nfr]
        sc = float(flux[idx].sum())
        if sc > best[0]:
            best = (sc, ph)
    ph = best[1]
    beat_idx = np.round(ph + per * np.arange(nb)).astype(int)
    beat_idx = beat_idx[beat_idx < nfr]
    group = [float(flux[beat_idx[k::4]].sum()) for k in range(4)]
    j = int(np.argmax(group))
    return ph * 0.01, (ph + j * per) * 0.01, 4 * per * 0.01


def cmd_beat(args):
    m = to_rate(load_wav(args.wav)).mean(axis=1)
    beat, down, bar = beat_grid(m, args.bpm)
    print(f"first beat {beat:.3f} s; first downbeat {down:.3f} s (the bar is {bar:.3f} s)")
    return 0


# ---------------------------------------------------------------- main

def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    pm = sub.add_parser("make", help="build tunes from the recipe")
    pm.add_argument("names", nargs="*")
    pm.add_argument("--recipe", default=RECIPE)
    pm.add_argument("--wav", default=None, help="WAV to use instead of the recipe's (one name only)")
    pm.add_argument("--out", default=FULL)
    pm.set_defaults(fn=cmd_make)
    pc = sub.add_parser("check", help="decode and measure")
    pc.add_argument("names", nargs="*")
    pc.add_argument("--out", default=FULL)
    pc.set_defaults(fn=cmd_check)
    pb = sub.add_parser("beat", help="beat grid and downbeat of a WAV")
    pb.add_argument("wav")
    pb.add_argument("bpm", type=float)
    pb.set_defaults(fn=cmd_beat)
    args = p.parse_args(argv)
    return args.fn(args) or 0


if __name__ == "__main__":
    sys.exit(main())
