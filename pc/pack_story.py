#!/usr/bin/env python3
"""The story for pc/story.c: all scenes (scenes/*.scene) as timelines of events, the pictures, parts and faces as
dots of the C64's 16 colours, the font of the scenes. Made by tools/scene.py's own rules (parse, compile, C64 pictures),
so the PC plays what `python tools/scene.py frames` draws.

files() -> {"stpic": bytes, "stscn": bytes}, used by pc/pack.py.
  stpic  "STP1", the 16 colours (48 bytes), pictures (RLE of 152 x 160 dots, one byte a dot: control c < 128 is c + 1
         bytes that follow, c >= 128 is c - 125 copies of the byte after it), parts (frames of w x h, 255 = transparent),
         faces (4 frames of 64 x 64), the font (101 glyphs of 8 rows, bit 7 = left column).
  stscn  "STS1", strings (u32 length, then the bytes: glyph numbers for text, ASCII for names), scenes (name string,
         chooses, offset of their table), the tables (index = lang * 2^chooses + answers; lang 0 English, 1 Danish;
         answer bit i = pick i - 1), timelines: u32 duration ms, u32 count, then events of 24 bytes:
         op, k, k2, k3 (bytes), u32 t in ms, u32 f1..f4.
Everything is little endian; offsets are from the start of their blob.

  python pc/pack_story.py     prints the sizes and checks that every scene compiles
"""
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
TOOLS = ROOT / "tools"
if str(TOOLS) not in sys.path:
    sys.path.insert(0, str(TOOLS))
import scene as S  # noqa: E402  (tools/scene.py: the rules of the scenes)

LANG_INDEX = {"en": 0, "da": 1}                        # pc.h: lang 0 English, 1 Danish
OP = {"music": 1, "pic": 2, "part": 3, "stars": 4, "say": 5, "waitkey": 6, "choose": 7, "face": 8, "effect": 9,
      "scan": 10, "sound": 11, "clear": 12}
TRANS = {"cut": 0, "fade": 1, "wipe": 2, "dissolve": 3, "scan": 4}
EFFECT = {"glitch": 0, "flash": 1, "shake": 2, "tint": 3, "shadow": 4}


def ms(seconds):
    return round(seconds * 1000)


def glyph(ch):
    if ch not in S.GLYPH_ORDER:
        raise SystemExit(f"no letter for {ch!r}")
    return S.GLYPH_ORDER.index(ch)


def font_bytes():
    out = bytearray()
    for ch in S.GLYPH_ORDER:
        for y in range(8):
            out.append(sum(0x80 >> x for x in range(8) if S.FONT[ch][y, x]))
    return bytes(out)


def rle(data):
    """Runs of 3 to 130 equal bytes: c = 125 + n, then the byte. Literals of 1 to 128 bytes: c = n - 1, then the bytes."""
    out, i, n = bytearray(), 0, len(data)
    while i < n:
        j = i
        while j < n and data[j] == data[i] and j - i < 130:
            j += 1
        if j - i >= 3:
            out += bytes([125 + (j - i), data[i]])
            i = j
            continue
        k = i
        while k < n and k - i < 128 and not (k + 2 < n and data[k] == data[k + 1] == data[k + 2]):
            k += 1
        out.append(k - i - 1)
        out += data[i:k]
        i = k
    return bytes(out)


class Strings:
    def __init__(self):
        self.items, self.index = [], {}

    def add(self, data):
        if data not in self.index:
            self.index[data] = len(self.items)
            self.items.append(data)
        return self.index[data]

    def text(self, line):
        return self.add(bytes(glyph(ch) for ch in line))

    def name(self, name):
        return self.add(name.encode("ascii"))

    def blob(self):
        """u32 count, u32 offsets (from the start of this blob), then each string as u32 length and its bytes."""
        n = len(self.items)
        pos = 4 + 4 * n
        offs, parts = [], []
        for item in self.items:
            offs.append(pos)
            parts.append(struct.pack("<I", len(item)) + item)
            pos += len(parts[-1])
        return struct.pack("<I", n) + b"".join(struct.pack("<I", o) for o in offs) + b"".join(parts)


def event(op, t, k=0, k2=0, k3=0, f=()):
    assert 0 <= k < 256 and 0 <= k2 < 256 and 0 <= k3 < 256, (op, k, k2, k3)
    f = (tuple(f) + (0, 0, 0, 0))[:4]
    return struct.pack("<BBBBI4I", op, k, k2, k3, int(t), *(int(v) & 0xFFFFFFFF for v in f))


def encode_events(tl, strings, pic_id, part_id, face_id):
    out = []
    for e in tl["events"]:
        op = e["op"]
        t = ms(e["t"])
        if op == "music":
            out.append(event(OP[op], t, f=(strings.name(e["name"]),)))
        elif op == "pic":
            out.append(event(OP[op], t, k=TRANS[e["trans"]], f=(pic_id[e["name"]], ms(e["dur"]))))
        elif op == "part":
            if e["id"] > 255:
                raise SystemExit("more than 255 parts in a scene")
            out.append(event(OP[op], t, k=e["id"], f=(part_id[e["name"]], e["x0"] | e["y0"] << 16,
                                                       e["x1"] | e["y1"] << 16, ms(e["dur"]))))
        elif op == "stars":
            out.append(event(OP[op], t, k=e["n"], f=(e["seed"],)))
        elif op == "say":
            ids = [strings.text(line) for line in e["lines"]]
            out.append(event(OP[op], t, k=len(ids), f=(ids + [0, 0])[:3] + [e["n"]]))
        elif op == "waitkey":
            out.append(event(OP[op], t, f=(ms(e["hold"]),)))
        elif op == "choose":
            a, b = (strings.text(x) for x in e["options"])
            out.append(event(OP[op], t, k=e["id"], f=(a, b, e["pick"], ms(S.CHOOSE_HOLD))))
        elif op == "face":
            out.append(event(OP[op], t, k=0 if e["side"] == "left" else 1, f=(face_id[e["name"]],)))
        elif op == "effect":
            k2 = S.TINT_COLOURS[e["arg"]] if e["name"] == "tint" else 0
            out.append(event(OP[op], t, k=EFFECT[e["name"]], k2=k2, f=(ms(e["dur"]),)))
        elif op == "scan":
            out.append(event(OP[op], t, k=1 if e["on"] else 0))
        elif op == "sound":
            out.append(event(OP[op], t, k=S.SOUNDS.index(e["name"])))
        elif op == "clear":
            out.append(event(OP[op], t))
        elif op in ("flag", "end"):
            continue                                   # a mark goes nowhere on screen; the end is the duration
        else:
            raise SystemExit(f"no event {op}")
    return out


def picture_dots(assets, name):
    """152 x 160 colour numbers 0..15: every second dot of the double-wide picture."""
    arr = assets.picture(name)
    top = arr[:S.PIC_H]
    half = top[:, 0::2]
    if not np.array_equal(np.repeat(half, 2, axis=1), top):
        raise SystemExit(f"picture {name}: is not double-wide")
    return S.palette_index(half).astype(np.uint8)


def part_frames(assets, name):
    frames = assets.part(name)
    n, fh, fw = frames.shape[:3]
    idx = np.full((n, fh, fw), 255, dtype=np.uint8)
    opaque = frames[..., 3] > 0
    idx[opaque] = S.palette_index(frames[..., :3][opaque])
    return n, fw, fh, idx


def face_frames(assets, name):
    frames = assets.face(name)
    if frames.shape[0] != 4:
        raise SystemExit(f"face {name}: must have 4 frames")
    return S.palette_index(frames).astype(np.uint8)


def build():
    rep = S.Report()
    names = sorted(p.stem for p in (ROOT / "scenes").glob("*.scene"))
    scenes = [S.load_scene(n, rep) for n in names]
    if rep.errors:
        raise SystemExit("\n".join(rep.errors))
    assets = S.Assets(rep)

    # every timeline of every scene: index = lang * 2^chooses + answers
    compiled = []
    for sc in scenes:
        chooses = sc["chooses"]
        tls = [None] * (2 << chooses)
        for lang in ("en", "da"):
            for picks in S.all_picks(sc):
                combo = sum((p - 1) << i for i, p in enumerate(picks))
                tls[LANG_INDEX[lang] * (1 << chooses) + combo] = S.compile_timeline(sc, lang, picks)
        compiled.append((sc, tls))
    if rep.errors:
        raise SystemExit("\n".join(rep.errors))

    pics, parts, faces = {}, {}, {}
    for _, tls in compiled:
        for tl in tls:
            for e in tl["events"]:
                if e["op"] == "pic":
                    pics.setdefault(e["name"], len(pics))
                elif e["op"] == "part":
                    parts.setdefault(e["name"], len(parts))
                elif e["op"] == "face":
                    faces.setdefault(e["name"], len(faces))

    # ---- stscn: the events first (they add the strings), then the table of scenes
    strings = Strings()
    scene_recs = []                                    # (name string, chooses, [timeline bytes ...])
    for sc, tls in compiled:
        blobs = []
        for tl in tls:
            evs = encode_events(tl, strings, pics, parts, faces)
            blobs.append(struct.pack("<II", ms(tl["duration"]), len(evs)) + b"".join(evs))
        scene_recs.append((strings.name(sc["name"]), sc["chooses"], blobs))
    str_blob = strings.blob()                          # its offsets count from its own start
    scene_base = 8 + len(str_blob)                     # absolute, from the start of stscn: "STS1", scene_base
    pos = scene_base + 4 + 12 * len(scene_recs)        # the scene table: count, then name, chooses, table offset
    table_pos = []
    for _, _, blobs in scene_recs:
        table_pos.append(pos)
        pos += 4 * len(blobs)
    offset_tables, tl_data = [], []
    for _, _, blobs in scene_recs:
        row = []
        for b in blobs:
            row.append(pos)
            pos += len(b)
            tl_data.append(b)
        offset_tables.append(struct.pack("<%dI" % len(row), *row))
    scene_table = struct.pack("<I", len(scene_recs)) + b"".join(
        struct.pack("<III", name_i, chooses, tbl) for (name_i, chooses, _), tbl in zip(scene_recs, table_pos))
    stscn = b"STS1" + struct.pack("<I", scene_base) + str_blob + scene_table + b"".join(offset_tables) + b"".join(tl_data)
    assert len(stscn) == pos, (len(stscn), pos)

    # ---- stpic: the 16 colours, pictures, parts, faces, font
    palette = b"".join(bytes(int(v) for v in c) for c in S.PALETTE)
    pic_rows = [rle(picture_dots(assets, n).tobytes()) for n in sorted(pics, key=pics.get)]
    part_rows = [part_frames(assets, n) for n in sorted(parts, key=parts.get)]
    face_rows = [face_frames(assets, n).tobytes() for n in sorted(faces, key=faces.get)]
    font = font_bytes()
    body = bytearray()
    head_len = 4 + 48 + 4 + 8 * len(pic_rows) + 4 + 16 * len(part_rows) + 4 + 4 * len(face_rows) + 4 + len(font)
    pos = head_len
    pic_dir = b""
    for data in pic_rows:
        pic_dir += struct.pack("<II", pos, len(data))
        body += data
        pos += len(data)
    part_dir = b""
    for n, fw, fh, idx in part_rows:
        data = idx.tobytes()
        part_dir += struct.pack("<IIII", pos, n, fw, fh)
        body += data
        pos += len(data)
    face_dir = b""
    for data in face_rows:
        face_dir += struct.pack("<I", pos)
        body += data
        pos += len(data)
    stpic = (b"STP1" + palette + struct.pack("<I", len(pic_rows)) + pic_dir + struct.pack("<I", len(part_rows))
             + part_dir + struct.pack("<I", len(face_rows)) + face_dir + struct.pack("<I", len(S.GLYPH_ORDER)) + font
             + bytes(body))
    assert len(stpic) == pos, (len(stpic), pos)
    info = {"scenes": len(scenes), "pictures": len(pic_rows), "parts": len(part_rows), "faces": len(face_rows),
            "timelines": sum(len(b) for _, _, b in scene_recs), "strings": len(strings.items)}
    return stpic, stscn, info


def files():
    stpic, stscn, _ = build()
    return {"stpic": stpic, "stscn": stscn}


if __name__ == "__main__":
    stpic, stscn, info = build()
    print(f"stpic {len(stpic)} bytes, stscn {len(stscn)} bytes; " + ", ".join(f"{k} {v}" for k, v in info.items()))
    print(f"together {len(stpic) + len(stscn)} bytes (limit 1 500 000)")
