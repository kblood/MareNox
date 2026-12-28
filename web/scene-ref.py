#!/usr/bin/env python3
"""The reference frames of the web's story test, computed live by tools/scene.py (never stored by hand).

  python web/scene-ref.py web/test/story-ref.json

Reads the moments (scene, lang, picks, frame) and prints one line per moment: the sha1 of the 320 x 200 RGB screen
that tools/scene.py draws at that frame. web/test/story.test.mjs compares the web's frames with these lines, so a
changed scene is compared with what the tool draws now. Needs numpy and Pillow (the build machine has both).
"""
import hashlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tools"))
import scene as S  # noqa: E402


def frame_sha1(sc, lang, picks, frame, assets):
    tl = S.compile_timeline(sc, lang, picks)
    for i, _T, screen in S.film_frames(tl, assets, 1):
        if i == frame:
            return hashlib.sha1(screen.tobytes()).hexdigest()
        if i > frame:
            break
    raise SystemExit("no frame %d" % frame)


def main():
    moments = json.load(open(sys.argv[1], encoding="utf-8"))["moments"]
    rep = S.Report()
    assets = S.Assets(rep)
    cache = {}
    for m in moments:
        if m["scene"] not in cache:
            cache[m["scene"]] = S.load_scene(m["scene"], rep)
        print(frame_sha1(cache[m["scene"]], m["lang"], m["picks"], m["frame"], assets))


if __name__ == "__main__":
    main()
