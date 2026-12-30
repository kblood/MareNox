#!/usr/bin/env python3
"""The scene player's test on the PC: every scene of the story in both languages, played by the PC's story (pc/story.c)
and by the Amiga's player (amiga/game/scene.c, scene_pic.c, text.c) on the same fake clock, and their traces compared.

  python amiga/test-scene/run.py

It also builds and runs face_test.c (the face's frame change: at most one row of the face is neither frame at a time).

For each scene and language it prints the length on both sides (the difference must be at most 3 %), and checks that the
words, the pictures, the parts and the faces come in the same order, and that the words' dots are lit the same frame by
frame (the text area). The player is the same on both: an answer one second after a choice, Enter one second after a
wait for a key. Output in amiga/test-scene/built/ (not in git). Exit 1 when a check fails or the build does.

Needs clang (PC_CLANG, else clang) and the Python packages of the packer (numpy); about a minute for the packer."""
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILT = HERE / "built"
DISK = BUILT / "disk"
PCDATA = BUILT / "pc"
TRACE = BUILT / "trace"
CLANG = os.environ.get("PC_CLANG", "clang")
GAME = ROOT / "amiga" / "game"
FLAGS = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-D_CRT_SECURE_NO_WARNINGS"]
MAX_LENGTH_DIFF = 3.0                 # per cent


def run(args, **kw):
    print("$ " + " ".join(str(a) for a in args)[:240], flush=True)
    return subprocess.run([str(a) for a in args], **kw)


def make_data():
    """The story's files as the disk has them (amiga/disk/assets.py's list, without its second packing of the story)."""
    sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "pc"), str(ROOT / "amiga" / "disk")]
    import pack_story
    import assets
    import campaign_files
    stpic, stscn, _ = pack_story.build()
    palette, pictures, parts, faces, font = assets.split_stpic(stpic)
    files = [("palette8", bytes(v for rgb in palette for v in rgb)), ("palette", assets.ocs_palette(palette))]
    files += [("pic-%02d" % i, assets.picture_planes(p)) for i, p in enumerate(pictures)]
    files += [("part-%02d" % i, assets.part_planes(p)) for i, p in enumerate(parts)]
    files += [("face-%02d" % i, assets.face_planes(p)) for i, p in enumerate(faces)]
    files += [("font", font), ("scenes", stscn), ("words", campaign_files.words_file())]
    DISK.mkdir(parents=True, exist_ok=True)
    PCDATA.mkdir(parents=True, exist_ok=True)
    for name, data in files:
        (DISK / name).write_bytes(data)
    (PCDATA / "stpic").write_bytes(stpic)
    (PCDATA / "stscn").write_bytes(stscn)
    (BUILT / "words_ids.h").write_text(campaign_files.words_header(), encoding="utf-8")
    return sorted(p.stem for p in (ROOT / "scenes").glob("*.scene"))


def build(exe, sources, extra):
    r = run([CLANG, *FLAGS, *extra, *sources, "-o", exe])
    return r.returncode == 0


def parse(path):
    """The blocks of a trace: {(scene, lang): {'end': T, 'f': [...], 'w': [...]}}"""
    blocks, cur = {}, None
    for line in path.read_text(encoding="utf-8").splitlines():
        part = line.split(" ")
        if part[0] == "scene":
            cur = blocks.setdefault((part[1], int(part[2])), {"f": [], "w": [], "end": None})
        elif part[0] == "end":
            cur["end"] = int(part[1])
        elif part[0] == "f":
            cur["f"].append([int(v) for v in part[1:6]] + [int(v) for v in part[6:]])
        elif part[0] == "w":
            cur["w"].append((int(part[1]), int(part[2]), " ".join(part[3:])))
    return blocks


def distinct(seq):
    out = []
    for v in seq:
        if not out or out[-1] != v:
            out.append(v)
    return out


def first_diff(a, b):
    for i in range(min(len(a), len(b))):
        if a[i] != b[i]:
            return i
    return None if len(a) == len(b) else min(len(a), len(b))


def main():
    BUILT.mkdir(exist_ok=True)
    TRACE.mkdir(exist_ok=True)
    r = run([sys.executable, ROOT / "pc" / "words.py"])
    if r.returncode:
        return 1
    scenes = make_data()
    pc_exe = BUILT / ("pc_side.exe" if os.name == "nt" else "pc_side")
    am_exe = BUILT / ("amiga_side.exe" if os.name == "nt" else "amiga_side")
    pc_src = [HERE / "pc_side.c"]
    if not build(pc_exe, pc_src, ["-I", ROOT / "pc", "-I", ROOT / "pc" / "gen"]):
        return 1
    am_src = [HERE / "amiga_side.c", GAME / "text.c"]
    if not build(am_exe, am_src, ["-I", ROOT, "-I", BUILT, "-I", GAME, "-I", HERE]):
        return 1
    face_exe = BUILT / ("face_test.exe" if os.name == "nt" else "face_test")
    if not build(face_exe, [HERE / "face_test.c"], []):      # the face's frame change: no row seen half changed
        return 1
    if run([face_exe]).returncode:
        return 1
    pc_trace, am_trace = TRACE / "pc.txt", TRACE / "amiga.txt"
    r = run([pc_exe, PCDATA, pc_trace, *scenes])
    if r.returncode:
        return 1
    r = run([am_exe, DISK, am_trace, *scenes])
    if r.returncode:
        return 1
    pc, am = parse(pc_trace), parse(am_trace)
    bad = 0
    print("%-14s %2s %8s %8s %6s %-22s %-22s %-22s %-22s %s" % (
        "scene", "lg", "pc ms", "amiga ms", "diff%", "words", "pictures", "parts", "faces", "text dots"))
    for key in sorted(pc):
        a, b = pc[key], am.get(key)
        name, lang = key
        if b is None or a["end"] is None or b["end"] is None:
            print("%-14s %2d  missing on one side" % (name, lang))
            bad += 1
            continue
        diff = 100.0 * abs(a["end"] - b["end"]) / max(a["end"], b["end"], 1)
        ok_len = diff <= MAX_LENGTH_DIFF
        wa = [(i, t) for _, i, t in a["w"]]
        wb = [(i, t) for _, i, t in b["w"]]
        pa = distinct([row[2] for row in a["f"]])
        pb = distinct([row[2] for row in b["f"]])
        ka = distinct([tuple(row[5:]) for row in a["f"]])
        kb = distinct([tuple(row[5:]) for row in b["f"]])
        fa = distinct([row[3] for row in a["f"]])
        fb = distinct([row[3] for row in b["f"]])
        ta = [row[2] for row in a["f"]]
        tb = [row[2] for row in b["f"]]
        lit_bad = [i for i in range(min(len(a["f"]), len(b["f"]))) if a["f"][i][1] != b["f"][i][1]]
        same = {"words": wa == wb, "pictures": pa == pb, "parts": ka == kb, "faces": fa == fb,
                "text": not lit_bad and len(a["f"]) == len(b["f"])}
        if not (ok_len and all(same.values())):
            bad += 1
        def cell(label, eq, n):
            return "%s %d %s" % (label, n, "same" if eq else "DIFF")
        print("%-14s %2d %8d %8d %5.2f%% %-22s %-22s %-22s %-22s %s" % (
            name, lang, a["end"], b["end"], diff,
            cell("", same["words"], len(wa)), cell("", same["pictures"], len(pa)),
            cell("", same["parts"], len(ka)), cell("", same["faces"], len(fa)),
            "same" if same["text"] else "%d frames DIFF, first %s" % (len(lit_bad), lit_bad[0] if lit_bad else "-")))
        if not same["words"]:
            i = first_diff(wa, wb)
            print("    words differ at %s: pc %s | amiga %s" % (i, wa[i] if i is not None and i < len(wa) else None,
                                                             wb[i] if i is not None and i < len(wb) else None))
        if not same["pictures"]:
            print("    pictures pc %s | amiga %s" % (pa, pb))
        if not same["parts"] or not same["faces"]:
            print("    parts pc %s | amiga %s" % (ka[:6], kb[:6]))
        if not ok_len:
            print("    length differs by %.2f %%" % diff)
    print("scenes: %d blocks, %d with a check that fails" % (len(pc), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
