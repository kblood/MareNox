"""Check the C player's register output against tools/music.py and render WAVs silently."""
import argparse
import math
import os
import shutil
import subprocess
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy.signal import butter, sosfilt

import convert
from convert import music

HERE = convert.HERE
BUILT = HERE / "built"
OUT = convert.ROOT / "test-results" / "amiga-sound"
RATE = music.RATE
SAMPLES = music.PER_FRAME
CLOCK = convert.CLOCK
LINE = 227.0
FRAME = CLOCK / 50
PITCH_CENTS = 12
MAX_GAIN_DB = 3
LOUD_MEAN_DB = 3
LOUD_P95_DB = 6


def compiler():
    for name in (os.environ.get("PC_CC"), "clang", "gcc", "C:/Program Files/LLVM/bin/clang.exe"):
        if name and shutil.which(name):
            return name
    raise SystemExit("set PC_CC to a host C compiler")


def compile_harness():
    exe = BUILT / ("harness.exe" if os.name == "nt" else "harness")
    subprocess.run([compiler(), "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-DSND_PC_TEST",
                    "-I", str(BUILT), "-I", str(HERE), str(HERE / "music.c"), str(HERE / "test" / "harness.c"),
                    str(BUILT / "sound_data.c"), "-o", str(exe)], check=True)
    return exe


def run_harness(exe, frames, events):
    args = [str(x) for event in events for x in event]
    result = subprocess.run([str(exe), str(frames), *args], check=True, capture_output=True, text=True)
    trace = [[] for _ in range(frames)]
    frame = 0
    for line in result.stdout.splitlines():
        tag, *values = line.split()
        values = tuple(map(int, values))
        if tag == 'f':
            frame, = values
        else:
            trace[frame].append((tag, *values))
    return trace


@dataclass
class Channel:
    addr: int = 0
    size: int = 0
    period: int = 0
    vol: int = 0
    pos: int = 0
    active_addr: int = 0
    active_size: int = 0
    live: bool = False
    tick: float = 0
    sample: float = 0


class Paula:
    """Audio DMA latches LC/LEN at block reload and PER at each sample.

    This signal model accounts for the two scanlines of startup and for the
    player's DMA restart wait. It does not simulate the bus, DAC, or CPU.
    """

    def __init__(self, wave):
        self.wave = np.frombuffer(wave, dtype=np.int8).astype(float) / 128
        self.channels = [Channel() for _ in range(4)]
        self.dma = 0
        self.wave_lead = {}

    def run(self, trace, audio):
        n = len(trace)
        registers = np.zeros((n, 4, 4), dtype=int)
        notes = []
        onset = np.full((n, 4), np.nan)
        signal = np.zeros((4, n * SAMPLES)) if audio else None
        time_grid = np.arange(SAMPLES) * CLOCK / RATE
        for f, writes in enumerate(trace):
            t0 = f * FRAME
            t = t0
            for tag, *values in writes:
                if tag == 'h':
                    t += values[0] * LINE
                elif tag == 'n':
                    notes.append((f, values[0]))
                else:
                    reg, val = values
                    if reg == 0x096:
                        old = self.dma
                        self.dma = old | val & 0x7fff if val & 0x8000 else old & ~val
                        for v, ch in enumerate(self.channels):
                            live = bool(self.dma & 0x200 and self.dma & (1 << v))
                            if live and not ch.live:
                                assert ch.size and ch.period >= convert.MIN_PERIOD and ch.addr + ch.size <= len(self.wave), (f, v, ch, writes)
                                ch.active_addr, ch.active_size, ch.pos = ch.addr, ch.size, -1
                                ch.sample = 0
                                ch.tick = t + 2 * LINE
                                key = ch.addr, ch.size
                                if key not in self.wave_lead:
                                    sounding = np.flatnonzero(self.wave[ch.addr:ch.addr+ch.size])
                                    assert len(sounding), key
                                    self.wave_lead[key] = int(sounding[0])
                                onset[f, v] = ch.tick - t0 + self.wave_lead[key] * ch.period
                            ch.live = live
                    elif reg >= 0x0a0:
                        ch = self.channels[(reg - 0x0a0) >> 4]
                        which = reg & 15
                        if which == 0:
                            ch.addr = (ch.addr & 0xffff) | (val << 16)
                        elif which == 2:
                            ch.addr = (ch.addr & ~0xffff) | (val & 0xfffe)
                        elif which == 4:
                            ch.size = val * 2
                        elif which == 6:
                            ch.period = val
                        elif which == 8:
                            ch.vol = val
            for v, ch in enumerate(self.channels):
                registers[f, v] = ch.addr, ch.size, ch.period, ch.vol if ch.live else 0
                if not audio or not ch.live:
                    continue
                samples = [ch.sample]
                ticks = []
                while ch.tick < t0 + FRAME:
                    ticks.append(ch.tick)
                    ch.pos += 1
                    if ch.pos == ch.active_size:
                        ch.pos = 0
                        ch.active_addr, ch.active_size = ch.addr, ch.size
                    ch.sample = self.wave[ch.active_addr + ch.pos]
                    samples.append(ch.sample)
                    ch.tick += ch.period
                j = np.searchsorted(ticks, t0 + time_grid, side="right")
                signal[v, f*SAMPLES:(f+1)*SAMPLES] = np.asarray(samples)[j] * (ch.vol / 64)
        return registers, notes, onset, signal


def reference(tune, n):
    """Trace the renderer's input and its actual envelope calculation."""
    score = music.encode(tune)
    model = music.Model()
    model.start(score)
    frames = []
    notes = []
    env = [(0, 0)] * 3
    envelope = np.zeros((n, 3, 2), dtype=int)
    waveform = np.zeros((n, 3), dtype=bool)
    clocks = np.arange(SAMPLES) * music.FRAME_CLOCKS // SAMPLES
    for f in range(n):
        if not model.ended:
            for v in range(3):
                if model.fr == model.rf[v] and score[model.rp + 3 * v] > 1:
                    notes.append((f, v))
        regs = model.frame()
        frames.append(regs)
        for v in range(3):
            r = regs[7*v:7*v+7]
            levels, env[v] = music._env(env[v], r[4] & 1, r[5], r[6], clocks)
            envelope[f, v] = env[v][0], round(np.sqrt(np.mean(levels * levels)))
            waveform[f, v] = bool(r[4] & 0xf0)
    return np.asarray(frames), envelope, notes, waveform


def nominal_lengths():
    wave, offsets = convert.waves()
    nominal = {}
    i = 0
    for family in range(convert.FAMILIES):
        for _ in convert.BANDS:
            for length in convert.LENGTHS:
                size = length * (2 if family == convert.NOISE else 1)
                key = offsets[i], size
                assert nominal.setdefault(key, length) == length
                i += 1
    return wave, nominal


def verify_registers(name, tune, n, trace, bank, nominal, tables, effect, audio):
    sid, env, notes, waveform = reference(tune, n)
    regs, starts, onset, signal = Paula(bank).run(trace, audio)
    base, voices = (3, 1) if effect else (0, 3)
    starts = [(f, v - base) for f, v in starts]
    assert notes == starts, f"{name}: score onset events differ from the player's consumed notes"
    expected = (env[:, :voices, 1] > 0) & waveform[:, :voices] & bool(tune.volume)
    actual = regs[:, base:base+voices, 3] > 0
    assert np.array_equal(actual, expected), f"{name}: an unexpected audible/silent frame"
    reference_hz = (sid[:, :voices*7:7] + 256 * sid[:, 1:voices*7:7]) * music.CLOCK / 2**24
    # The converter applies the reference frame's envelope RMS to the sample
    # gain. Compare every resulting volume register, and the sample bank/length
    # while that voice is audible. Pitch is checked independently below.
    resolved = np.asarray(convert.ScoreFrames(tune, effect, tables).frames(n), dtype=int)
    physical = regs[:, base:base+voices]
    assert np.array_equal(physical[:, :, 3], resolved[:, :, 3]), f"{name}: volume-register envelope differs"
    assert np.array_equal(physical[expected, :2], resolved[expected, :2] * (1, 2)), f"{name}: sample pointer or length differs"
    errors = []
    for f, v in zip(*np.nonzero(expected)):
        addr, size, per, vol = regs[f, base + v]
        length = nominal[addr, size]
        ideal = CLOCK / (length * reference_hz[f, v])
        assert convert.MIN_PERIOD <= per and 1 <= vol <= 64
        optimal = max(convert.MIN_PERIOD, round(ideal))
        error = abs(1200 * math.log2(ideal / per))
        unavoidable = abs(1200 * math.log2(ideal / optimal))
        assert error <= max(PITCH_CENTS, unavoidable + 1e-8), (name, f, v, error)
        errors.append(error)
    latest = 0.0
    for v in range(voices):
        voice_notes = [f for f, channel in notes if channel == v]
        for f, end in zip(voice_notes, voice_notes[1:] + [n]):
            # Some authored gates release before the SID envelope can rise.
            # Such an event is still tested above, and must stay silent here.
            targets = np.flatnonzero(expected[f:end, v])
            if not len(targets):
                continue
            first = f + targets[0]
            delay = onset[first, base+v]
            delay = 0 if np.isnan(delay) else delay
            elapsed = (first - f) * FRAME + delay
            limit = FRAME + 2 * LINE + regs[first, base+v, 2]
            assert elapsed <= limit, (name, f, v, elapsed)
            latest = max(latest, elapsed * 1000 / CLOCK)
    return sid, signal, (len(notes), len(errors), max(errors, default=0), latest)


# Compare audible contours on 100 ms windows, per voice. Both renderers go
# through the same DC blocker and listening-band filter for this measurement.
# Very quiet windows remain covered by the exact frame/register silence check.
BAND = butter(2, (20, 3300), btype="bandpass", fs=RATE, output="sos")


def bandpass(x):
    return sosfilt(BAND, x)


def loudness(sid, signal, voices):
    stats = []
    for v in range(voices):
        solo = sid.copy()
        for w in range(3):
            if w != v:
                solo[:, 7*w+4] &= 6
        ref = bandpass(music.render(solo))
        paula = bandpass(signal[v] / (2 * convert.OUTPUT_GAIN))
        window = 5 * SAMPLES
        count = len(ref) // window
        rms = lambda y: np.sqrt(np.mean(y[:count*window].reshape(count, window) ** 2, axis=1))
        r, p = rms(ref), rms(paula)
        active = r >= max(0.004, np.max(r) * 0.035)
        db = 20 * np.log10(np.maximum(p[active], 1e-6) / r[active])
        if np.any(active):
            # The existing lane uses fixed mean/p95 contour limits after gain
            # alignment. Global voice gain is printed separately and never hidden.
            centre = float(np.median(db))
            err = np.abs(db - centre)
            stats.append((centre, float(np.mean(err)), float(np.percentile(err, 95))))
    return stats


def check_api(exe, bank):
    # Queue and cancel, then switch at the next title pattern. Music keeps
    # running at master 0. Effect replacement, stop, and restart are independent.
    regs, notes, _, _ = Paula(bank).run(run_harness(exe, 165, [
        (0, 't', 11), (1, 't', 0), (2, 't', 11), (51, 't', 0),
        (80, 'v', 0), (81, 'e', 0), (85, 'v', 4), (90, 'e', 0),
        (123, 't', 255), (124, 'e', 1), (125, 's', 0), (126, 'b', 0), (126, 't', 0)
    ]), False)
    tunes, _ = convert.inputs()
    title = reference(tunes[11][1], 100)[2]
    briefing = reference(tunes[0][1], 65)[2]
    want = title + [(100 + f, v) for f, v in briefing if f < 23]
    want += [(126 + f, v) for f, v in briefing if f < 39]
    assert [(f, v) for f, v in notes if v < 3] == want
    assert (81, 3) in notes and (90, 3) in notes and (124, 3) in notes
    assert regs[81, 3, 3] == 0 and np.all(regs[[90, 124], 3, 3] > 0) and regs[125, :, 3].sum() == 0
    regs, _, _, _ = Paula(bank).run(run_harness(exe, 22, [
        (0, 't', 0), (5, 'v', 0), (10, 'v', 4), (15, 'v', 8), (20, 't', 255)
    ]), False)
    assert np.all(regs[5:10, :, 3] == 0) and np.all(regs[20:, :3, 3] == 0)
    assert np.any(regs[10:20, :3, 3])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=OUT)
    parser.add_argument("--wav", action="store_true", help="write full, paired WAVs")
    parser.add_argument("--only", nargs="+", help="check the named scores")
    parser.add_argument("--registers-only", action="store_true", help="skip audio contour rendering")
    args = parser.parse_args()
    sizes, _ = convert.build(BUILT)
    exe = compile_harness()
    bank, nominal = nominal_lengths()
    tunes, effects = convert.inputs()
    _, wave_offsets = convert.waves()
    tables = convert.score_tables(wave_offsets, tunes + effects)
    check_api(exe, bank)
    failed = []
    for is_effect, scores in enumerate((tunes, effects)):
        for index, (name, tune) in enumerate(scores):
            if args.only and name not in args.only:
                continue
            first = tune.speed * tune.rows * len(tune.play)
            n = first + (60 if tune.once else tune.speed * tune.rows)
            trace = run_harness(exe, n, [(0, 'e' if is_effect else 't', index)])
            audio = args.wav or not (args.registers_only or is_effect)
            sid, signal, (notes, pitches, cents, late) = verify_registers(name, tune, n, trace, bank, nominal, tables, is_effect, audio)
            print(f"{name:16s} {sizes[name]:4d} B  {notes:4d} notes  {pitches:5d} pitches  {cents:5.2f} cents  {late:5.2f} ms",
                  end="", flush=True)
            if audio and not is_effect:
                contours = loudness(sid[:first], signal[:, :first*SAMPLES], 3)
                print("  gain / MAE / p95 dB " + ", ".join("%+.1f / %.1f / %.1f" % x for x in contours), end="")
                if any(abs(g) > MAX_GAIN_DB or m > LOUD_MEAN_DB or p > LOUD_P95_DB for g, m, p in contours):
                    failed.append(name)
            print(flush=True)
            if args.wav:
                args.out.mkdir(parents=True, exist_ok=True)
                samples = signal[:, :first*SAMPLES].sum(axis=0) / (2 * convert.OUTPUT_GAIN)
                music.write_wav(args.out / f"{name}-paula.wav", bandpass(samples))
                music.write_wav(args.out / f"{name}-sid.wav", music.render(sid[:first]))
    if failed:
        raise SystemExit("loudness contour limit: " + ", ".join(failed))


if __name__ == "__main__":
    main()
