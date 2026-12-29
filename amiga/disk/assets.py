"""The campaign's files for the Amiga disk (make.py game puts them on the disk, as files of layout.py).

From pc/pack_story.py (the story, as the PC and the C64 have it, with the same 16 colours):
  palette            the 16 colours as Amiga OCS words: $0RGB, 4 bits a channel, 32 bytes
  palette8           the same 16 colours, 8 bits a channel (48 bytes): the story's effects are worked out in these
  pic-NN             the film and story pictures, in the order of the story's picture numbers: 160 x 152 dots of colour
                     numbers 0..15, made into the Amiga's planes: 4 planes one after the other, each row 20 bytes (160 dots,
                     first dot in the top bit), 12 160 bytes a picture. Two bytes width and two bytes height come first.
  part-NN            the story's parts: count, width, height as 4-byte words (low byte first), then each frame as planes: the
                     mask (a bit is set where the part has a dot), then planes 0 to 3, each height rows of width / 8 bytes
  face-NN            the story's faces: 4 frames of 64 x 64 dots, each the planes 0 to 3 (64 rows of 8 bytes): 8 192 bytes
  font               the story's font: 101 glyphs of 8 rows, bit 7 of a row is the left column
  scenes             the story's timelines and strings (pack_story.build's stscn, as the PC reads it)
The missions and the words are in campaign_files.py.

Nothing here changes the story: it reads what pc/pack_story.py makes, so the PC and the Amiga show the same pictures.
"""
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "pc"))
sys.path.insert(0, str(HERE))
import pack_story  # noqa: E402
import lz  # noqa: E402

PIC_W, PIC_H = 160, 152


def unrle(data, size):
    """The story's RLE (pack_story.rle): c < 128 is c + 1 bytes that follow, c >= 128 is c - 125 copies of the byte after it."""
    out = bytearray()
    i = 0
    while len(out) < size:
        c = data[i]
        i += 1
        if c < 128:
            out += data[i:i + c + 1]
            i += c + 1
        else:
            out += bytes([data[i]]) * (c - 125)
            i += 1
    if len(out) != size:
        raise ValueError("the picture's RLE gives %d dots, not %d" % (len(out), size))
    return bytes(out)


def split_stpic(stpic):
    """The pieces of pack_story's stpic blob: (palette rgb list, pictures, parts, faces, font)."""
    if stpic[:4] != b"STP1":
        raise ValueError("not a story picture blob")
    at = 4
    palette = [tuple(stpic[at + 3 * i:at + 3 * i + 3]) for i in range(16)]
    at += 48

    def u32():
        nonlocal at
        v = struct.unpack_from("<I", stpic, at)[0]
        at += 4
        return v

    pictures = []
    for _ in range(u32()):
        pos, length = struct.unpack_from("<II", stpic, at)
        at += 8
        pictures.append(stpic[pos:pos + length])
    parts = []
    for _ in range(u32()):
        pos, n, w, h = struct.unpack_from("<IIII", stpic, at)
        at += 16
        parts.append((pos, n, w, h))
    faces = []
    for _ in range(u32()):
        faces.append(struct.unpack_from("<I", stpic, at)[0])
        at += 4
    glyphs = u32()
    font = stpic[at:at + 8 * glyphs]
    at += 8 * glyphs
    end = len(stpic)
    part_data = []
    for i, (pos, n, w, h) in enumerate(parts):
        nxt = parts[i + 1][0] if i + 1 < len(parts) else (faces[0] if faces else end)
        part_data.append(struct.pack("<III", n, w, h) + stpic[pos:nxt])
    face_data = []
    for i, pos in enumerate(faces):
        nxt = faces[i + 1] if i + 1 < len(faces) else end
        face_data.append(stpic[pos:nxt])
    return palette, pictures, part_data, face_data, font


def ocs_palette(palette):
    out = bytearray()
    for r, g, b in palette:
        word = ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4)
        out += word.to_bytes(2, "big")
    return bytes(out)


def picture_planes(rle):
    """160 x 152 dots (the RLE) made into four planes: plane p holds bit p of each dot."""
    dots = np.frombuffer(unrle(rle, PIC_W * PIC_H), dtype=np.uint8).reshape(PIC_H, PIC_W)
    planes = bytearray()
    for p in range(4):
        bits = ((dots >> p) & 1).astype(np.uint8)
        planes += np.packbits(bits, axis=1).tobytes()
    return struct.pack(">HH", PIC_W, PIC_H) + bytes(planes)


def dot_planes(dots, count):
    """Rows of dots made into count planes one after the other: plane p holds bit p of each dot, the first dot in the top bit."""
    return b"".join(np.packbits((dots >> p) & 1, axis=1).tobytes() for p in range(count))


def part_planes(part):
    """A part of split_stpic (a byte a dot, 255 transparent) with its frames as a mask and four planes."""
    n, w, h = struct.unpack_from("<III", part)
    if w % 8:
        raise ValueError("a part is %d dots wide: not whole bytes" % w)
    dots = np.frombuffer(part, dtype=np.uint8, count=n * w * h, offset=12).reshape(n, h, w)
    out = part[:12]
    for frame in dots:
        there = (frame != 255).astype(np.uint8)
        out += dot_planes(there, 1) + dot_planes(np.where(there, frame & 15, 0).astype(np.uint8), 4)
    return out


def face_planes(face):
    """A face of split_stpic (4 frames of 64 x 64 dots, a byte a dot) with each frame as four planes."""
    dots = np.frombuffer(face, dtype=np.uint8, count=4 * 64 * 64).reshape(4, 64, 64)
    return b"".join(dot_planes(frame & 15, 4) for frame in dots)


def files():
    """(name, data) for the disk, in the order the story uses. Calls pack_story.build (about a minute of work on a PC)."""
    stpic, stscn, _ = pack_story.build()
    palette, pictures, parts, faces, font = split_stpic(stpic)
    out = [("palette", ocs_palette(palette)), ("palette8", bytes(v for rgb in palette for v in rgb))]
    out += [("pic-%02d" % i, picture_planes(p)) for i, p in enumerate(pictures)]
    out += [("part-%02d" % i, part_planes(p)) for i, p in enumerate(parts)]
    out += [("face-%02d" % i, face_planes(p)) for i, p in enumerate(faces)]
    out += [("font", font), ("scenes", stscn)]
    return out


def sizes(packed):
    """The size table: (name, unpacked, packed, method) for every file, and the totals."""
    rows = [(name, unpacked, len(data), method) for name, data, unpacked, method in packed]
    return rows, sum(r[2] for r in rows)
