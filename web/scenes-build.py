#!/usr/bin/env python3
"""Writes web/built/scenes.js: the 27 scenes (scenes/*.scene) for the web player.

  python web/scenes-build.py          writes web/built/scenes.js (pictures, parts, faces, timelines)
  python web/scenes-build.py --ref    writes web/test/story-ref.json: the sha1 of some frames as tools/scene.py draws them

Parsing, timing and the C64 pictures come from tools/scene.py itself, so the web player gets the same data.
Then: node --test web/test/
"""
import base64
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = HERE / "built" / "scenes.js"
REF = HERE / "test" / "story-ref.json"

spec = importlib.util.spec_from_file_location("scene", ROOT / "tools" / "scene.py")
S = importlib.util.module_from_spec(spec)
spec.loader.exec_module(S)

# The frames the test checks: 10 moments of 5 scenes; scene, language, answers, frame number (time = frame / 12.5 s).
# Every frame is a multiple of 10: `python tools/scene.py frames <scene> --lang <lang> --pick <answers> --every 10 --out DIR` writes it.
MOMENTS = [
    ("intro", "da", [], 60),         # 4.8 s: the title
    ("intro", "en", [], 430),        # 34.4 s: tint, the hall
    ("end-quorum", "da", [1], 200),  # 16 s: the shadow, first answer
    ("end-quorum", "da", [2], 260),  # 20.8 s: the second answer
    ("defeat", "da", [], 60),        # 4.8 s: the shadow runs
    ("defeat", "en", [], 30),        # 2.4 s
    ("quorum-2", "en", [], 60),      # 4.8 s
    ("quorum-2", "da", [], 300),     # 24 s
    ("remnant-3", "da", [], 90),     # 7.2 s
    ("remnant-3", "en", [], 200),    # 16 s
]


def b64(arr):
    return base64.b64encode(np.ascontiguousarray(arr, dtype=np.uint8).tobytes()).decode("ascii")


def font_rows():
    out = {}
    for ch, glyph in S.FONT.items():
        rows = []
        for y in range(8):
            v = 0
            for x in range(8):
                if glyph[y, x]:
                    v |= 1 << (7 - x)
            rows.append(v)
        out[ch] = rows
    return out


def picture_index(assets, name):
    """The 160 x 152 dots of a picture (every dot is seen twice as wide, so the web keeps one of each pair)."""
    arr = assets.picture(name)
    top = arr[:S.PIC_H]
    half = top[:, 0::2]
    if not np.array_equal(np.repeat(half, 2, axis=1), top):
        raise SystemExit(f"picture {name}: is not double-wide")
    return S.palette_index(half)


def part_index(assets, name):
    """Frames of a part as palette indices; 255 is transparent."""
    frames = assets.part(name)
    n, fh, fw = frames.shape[:3]
    idx = np.full((n, fh, fw), 255, dtype=np.uint8)
    opaque = frames[..., 3] > 0
    idx[opaque] = S.palette_index(frames[..., :3][opaque])
    return n, fh, fw, idx


def face_index(assets, name):
    frames = assets.face(name)
    return S.palette_index(frames)


def event_for_json(ev):
    # floats are kept exactly (json writes the shortest exact form): a letter count must not move by rounding
    return dict(ev)


def compile_all(scene):
    timelines = {}
    for lang in S.LANGS:
        for picks in S.all_picks(scene):
            tl = S.compile_timeline(scene, lang, picks)
            timelines[S.timeline_key(lang, picks)] = {
                "duration": tl["duration"],
                "events": [event_for_json(e) for e in tl["events"]],
            }
    return timelines


def load_scenes(rep):
    paths = sorted((ROOT / "scenes").glob("*.scene"))
    scenes = []
    for path in paths:
        sc = S.parse_scene(path, rep)
        scenes.append(sc)
    if rep.errors:
        for e in rep.errors:
            print(f"error: {e}", file=sys.stderr)
        raise SystemExit(1)
    return scenes


def build():
    rep = S.Report()
    assets = S.Assets(rep)
    scenes = load_scenes(rep)
    data = {"format": 1, "palette": S.PALETTE.tolist(), "tints": S.TINT_COLOURS, "font": font_rows(),
            "names": [sc["name"] for sc in scenes], "pictures": {}, "parts": {}, "faces": {}, "scenes": {}}
    for sc in scenes:
        entry = {"chooses": sc["chooses"], "timelines": compile_all(sc)}
        for tl in entry["timelines"].values():
            for ev in tl["events"]:
                if ev["op"] == "pic" and ev["name"] not in data["pictures"]:
                    data["pictures"][ev["name"]] = b64(picture_index(assets, ev["name"]))
                elif ev["op"] == "part" and ev["name"] not in data["parts"]:
                    n, fh, fw, idx = part_index(assets, ev["name"])
                    data["parts"][ev["name"]] = {"n": n, "w": fw, "h": fh, "data": b64(idx)}
                elif ev["op"] == "face" and ev["name"] not in data["faces"]:
                    data["faces"][ev["name"]] = b64(face_index(assets, ev["name"]))
        data["scenes"][sc["name"]] = entry
    if rep.errors:
        for e in rep.errors:
            print(f"error: {e}", file=sys.stderr)
        return 1
    for note in rep.notes:
        print(f"note: {note}")
    text = "// made by web/scenes-build.py from scenes/*.scene and art/scenes/ (tools/scene.py rules)\n"
    text += "export const SCENE_DATA = " + json.dumps(data, ensure_ascii=False, separators=(",", ":")) + ";\n"
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(text.encode("utf-8"))
    print(f"{len(scenes)} scenes, {len(data['pictures'])} pictures, {len(data['parts'])} parts, "
          f"{len(data['faces'])} faces -> {OUT} ({OUT.stat().st_size} bytes)")
    return 0


def reference():
    rep = S.Report()
    assets = S.Assets(rep)
    out = []
    for name, lang, picks, frame in MOMENTS:
        sc = S.load_scene(name, rep)
        tl = S.compile_timeline(sc, lang, picks)
        T = frame / S.FILM_FPS
        for e in tl["events"]:
            if e["op"] == "effect" and e["name"] in ("glitch", "shake") and e["t"] <= T < e["t"] + e["dur"]:
                raise SystemExit(f"{name} at {T:.2f} s: {e['name']} runs; its random numbers differ (see the notes)")
        screen = S.render(tl["events"], T, assets)
        out.append({"scene": name, "lang": lang, "picks": picks, "frame": frame, "t": T,
                    "sha1": hashlib.sha1(np.ascontiguousarray(screen).tobytes()).hexdigest()})
    if rep.errors:
        print("\n".join(rep.errors), file=sys.stderr)
        return 1
    REF.parent.mkdir(parents=True, exist_ok=True)
    REF.write_text(json.dumps({"about": "sha1 of the 320 x 200 RGB screen from tools/scene.py render()", "moments": out},
                              indent=1, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(out)} reference frames -> {REF}")
    return 0


if __name__ == "__main__":
    if "--ref" in sys.argv[1:]:
        sys.exit(reference())
    sys.exit(build())
