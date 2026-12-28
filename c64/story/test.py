#!/usr/bin/env python3
"""Run the story cartridge in VICE without sound, and compare the screen with tools/scene.py, dot for dot.

Usage: python c64/story/test.py [--out DIR]     (needs built/story.crt and built/pack/layout.json: run build.py first;
x64sc and xvfb-run, as the CI has them)

Each sample is taken with the machine stopped (VICE's monitor): the frame counter, the frame the scene started at, the
picture number and the VIC registers are read, then the picture. Scene time is (frame - start) / 50 s. The expected
screen is tools/scene.py's render at that time, the same numbers as `scene.py frames`. The C64's colours are compared
through the colours VICE shows: each of the scene's 16 colours must give one VICE colour, and only that one.

Writes DIR/NN-<frame>.png for each sample and DIR/diag.txt. Exit code 1 when a picture is missing, or a sample that is
not blank differs from the expected screen. Nothing plays: VICE runs with -sound."""
import argparse
import json
import sys
import tempfile
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
LIB = HERE.parent / "lib"
sys.path.insert(0, str(LIB))
sys.path.insert(0, str(ROOT / "tools"))

import vice  # noqa: E402  (c64/lib/vice.py)
import scene as S  # noqa: E402  (tools/scene.py)

FRAMES_AT, START_AT, SHOWN_AT = 0x0334, 0x0336, 0x0338   # the program's state (c64/story/main.c)
VIC_CTRL1 = 0xD011
VIC_REGS = (("D011", 0xD011), ("D016", 0xD016), ("D018", 0xD018), ("DD00", 0xDD00), ("D020", 0xD020), ("D021", 0xD021))
FIRST_AT = 2.0          # seconds after VICE starts: the boot, the first picture
EVERY = 0.4             # seconds between the samples
SAMPLES = 24
FRAME_RATE = 50.0


def word(v, at):
    return int.from_bytes(bytes(v.peek(at, 2)), "little")


def expected_screen(layout, sample_t):
    rep = S.Report()
    scene = S.load_scene(layout["scene"], rep)
    tl = S.compile_timeline(scene, layout["lang"], S.parse_picks("", scene["chooses"]))
    for msg in rep.errors:
        raise SystemExit(msg)
    return S.render(tl["events"], sample_t, S.Assets(rep))


# The shown picture starts this many lines above the scene's first line: measured on CI (run 52216479612): VICE's
# picture() starts 4 lines above the VIC's display line 51. The top and bottom 4 lines of the scene are not compared.
SHIFT_Y = -4


def compare(expected, got, dy=SHIFT_Y, dx=0):
    """Dots that differ, with the colour mapping (scene colour -> shown), whether it is one to one, and the first
    differing dots (x, y, scene colour, shown colour), in the scene's coordinates. The shown picture is compared
    shifted by (dy, dx): got[y + dy, x + dx] is expected[y, x]."""
    idx = S.palette_index(expected).astype(np.int64)
    ey = slice(max(0, -dy), min(200, 200 - dy))
    ex = slice(max(0, -dx), min(320, 320 - dx))
    gy = slice(max(0, dy), min(200, 200 + dy))
    gx = slice(max(0, dx), min(320, 320 + dx))
    e = idx[ey, ex]
    g = got[gy, gx]
    flat = g.reshape(-1, 3)
    mapping = {}
    for c in np.unique(e):
        values, counts = np.unique(flat[e.ravel() == c], axis=0, return_counts=True)
        mapping[int(c)] = tuple(int(x) for x in values[np.argmax(counts)])
    one_to_one = len(set(mapping.values())) == len(mapping)
    lut = np.zeros((16, 3), dtype=np.int64)
    for c, rgb in mapping.items():
        lut[c] = rgb
    wrong = np.any(g.astype(np.int64) != lut[e], axis=2)
    bad = int(wrong.sum())
    first = []
    for y, x in zip(*np.nonzero(wrong)):
        if len(first) >= 4:
            break
        first.append((int(x) + max(0, -dx), int(y) + max(0, -dy), int(e[y, x]), tuple(int(c) for c in g[y, x])))
    return bad, mapping, one_to_one, first


def best_offset(expected, got, reach=6):
    """The shift (dy, dx) of the shown picture that agrees best with the expected screen: (differing dots, dy, dx)."""
    idx = S.palette_index(expected).astype(np.int64)
    best = None
    for dy in range(-reach, reach + 1):
        for dx in range(-reach, reach + 1):
            ey = slice(max(0, -dy), min(200, 200 - dy))
            ex = slice(max(0, -dx), min(320, 320 - dx))
            gy = slice(max(0, dy), min(200, 200 + dy))
            gx = slice(max(0, dx), min(320, 320 + dx))
            e = idx[ey, ex].ravel()
            g = got[gy, gx].reshape(-1, 3)
            bad = 0
            for c in np.unique(e):
                values, counts = np.unique(g[e == c], axis=0, return_counts=True)
                bad += int(counts.sum() - counts.max())
            if best is None or bad < best[0]:
                best = (bad, dy, dx)
    return best


def annotate(level, lines):
    """GitHub's workflow command: the text is kept with the job's check run, where the public API shows it."""
    text = "\n".join(lines).replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")
    print(f"::{level} title=C64 story verdict::{text}", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=str(HERE / "shots"))
    args = parser.parse_args()
    crt = HERE / "built" / "story.crt"
    layout_path = HERE / "built" / "pack" / "layout.json"
    if not crt.exists() or not layout_path.exists():
        print("no built/story.crt or layout.json: run build.py first", file=sys.stderr)
        return 2
    layout = json.loads(layout_path.read_text(encoding="utf-8"))
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    diag = []
    matched = {}
    failed = []
    with tempfile.TemporaryDirectory() as tmp:
        rom_dir = Path(tmp)
        vice.roms(rom_dir)
        v = vice.Vice(crt, rom_dir, more=("-sound",), system="-pal")
        try:
            time.sleep(FIRST_AT)
            for k in range(SAMPLES):
                if k:
                    time.sleep(EVERY)
                frames = word(v, FRAMES_AT)
                start = word(v, START_AT)
                shown = bytes(v.peek(SHOWN_AT, 1))[0]
                ctrl = bytes(v.peek(VIC_CTRL1, 1))[0]
                vic = {name: bytes(v.peek(at, 1))[0] for name, at in VIC_REGS}
                bitmap = bytes(v.ram(0x2000, 8000))
                screen_ram = bytes(v.ram(0x0400, 1000))
                colour_ram = bytes(v.ram(0xD800, 1000))
                schedule_ram = bytes(v.ram(0x0340, 16)).hex(" ")
                w, rows, colours = v.picture()
                v.go()
                if shown == 0xFF or (frames - start) & 0xFFFF >= 0x8000:
                    diag.append(f"sample {k}: the scene has not started (frame {frames}, start {start})")
                    continue
                at = (frames - start) & 0xFFFF
                regs = " ".join(f"{n} {x:02x}" for n, x in vic.items())
                diag.append(f"  regs {regs}; schedule ram {schedule_ram}")
                if shown < len(layout["schedule"]):
                    pic_bank = bytes((HERE / "built" / "pack" / f"bank-{layout['banks'][layout['schedule'][shown][1]]}.bin").read_bytes())
                    diff = sum(1 for a, b in zip(bitmap, pic_bank[:8000]) if a != b)
                    diag.append(f"  bitmap at $2000 differs from its bank in {diff} of 8000 bytes")
                    for label, mem, part in (("screen $0400", screen_ram, pic_bank[8000:9000]),
                                             ("colour $D800", colour_ram, pic_bank[9000:10000])):
                        mask = 0xFF if label.startswith("screen") else 0x0F
                        first = next((q for q in range(len(part)) if (mem[q] & mask) != (part[q] & mask)), None)
                        diag.append(f"  {label}: {'same' if first is None else f'first differs at +{first}: {mem[first]:02x} not {part[first]:02x}'}")
                label = f"{k:02d}-{at:04d}"
                (out / f"{label}.png").write_bytes(vice.png(w, rows, colours))
                if not ctrl & 0x10:
                    diag.append(f"sample {k}: frame {at}, screen off (a cut is being loaded)")
                    continue
                dots = np.frombuffer(b"".join(bytes(r) for r in rows), dtype=np.uint8).reshape(len(rows), -1)
                got = np.array(colours, dtype=np.uint8)[dots.astype(np.int64)]
                if w != 320 or got.shape[:2] != (200, 320):
                    diag.append(f"sample {k}: picture is {w} wide, {got.shape[0]} rows: not 320 x 200")
                    failed.append(label)
                    continue
                name = layout["schedule"][shown][1] if shown < len(layout["schedule"]) else f"#{shown}"
                expected = expected_screen(layout, at / FRAME_RATE)
                bad, mapping, one_to_one, first = compare(expected, got)
                ok = bad == 0 and one_to_one
                diag.append(f"sample {k}: frame {at} ({at / FRAME_RATE:.2f} s) picture {name}: "
                            f"{'SAME' if ok else 'DIFFERENT'}, {bad} dots differ, one to one {one_to_one}")
                if not ok:
                    bad_shift, dy, dx = best_offset(expected, got)
                    diag.append(f"  best offset of the shown picture: dy {dy} dx {dx}: {bad_shift} dots differ")
                    diag.append(f"  colours scene -> shown: {mapping}")
                    for x, y, e, shown_rgb in first:
                        diag.append(f"  dot x {x} y {y}: scene colour {e}, shown {shown_rgb}")
                if ok:
                    matched[name] = matched.get(name, 0) + 1
                else:
                    failed.append(label)
        finally:
            v.close()
    for name in layout["banks"]:
        diag.append(f"picture {name}: {matched.get(name, 0)} samples the same")
    missing = [n for n in layout["banks"] if matched.get(n, 0) == 0]
    (out / "diag.txt").write_text("\n".join(diag) + "\n", encoding="utf-8")
    print("\n".join(diag), flush=True)
    if missing or failed:
        verdict = f"FAILED: pictures not seen the same: {missing}; samples that differ: {failed}"
        print(verdict, flush=True)
        annotate("error", [verdict] + diag)
        return 1
    verdict = "PASSED: every picture of the schedule is on the screen dot for dot"
    print(verdict, flush=True)
    annotate("notice", [verdict] + diag)
    return 0


if __name__ == "__main__":
    sys.exit(main())
