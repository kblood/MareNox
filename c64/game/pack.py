#!/usr/bin/env python3
"""Turns the art, the words and the maps into the banks of the cartridge, and the tables that go with them.

    python c64/game/pack.py [--out DIR]        (default c64/game/built/pack)

Reads art/<side>/c64/units/<id>.png (32 x 48: N E S W across; move a, move b, shoot down),
art/<side>/c64/buildings/<id>.png (8 stages in a row), art/ground/c64/, art/effects/c64/, core/maps/*.txt,
rules/roster.toml, texts.toml and the alphabet of tools/scene.py. Writes:

  pics.bin    records of 64 bytes (36 used): a tile of 2 x 2 letters, 8 bytes each, and their 4 colours.
              Units first, 12 each in the roster's order; then the buildings' tiles, equal ones shared
  misc.bin    one bank: words in English ($8000) and Danish ($9000), 24 bytes each; the alphabet ($A000); the
              ground's letters ($A400) and colours ($A5C0); maps of 256 letters ($A800); sprites ($B000)
  gen.c gen.h the tables

A letter is 4 x 8 dots of multicolour (docs/ART.md): 00 the ground's colour ($D021), 01 black ($D022), 10 light
grey ($D023), 11 the cell's one free colour (0 to 7)."""
import argparse
import os
import sys
import textwrap
import tomllib
from collections import Counter
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
ART = ROOT / "art"
sys.path.insert(0, str(ROOT / "tools"))

RECORD = 64
WORD = 24
BLACK, GREY = (0, 0, 0), (0xB2, 0xB2, 0xB2)
FREE = {1: (0xFF, 0xFF, 0xFF), 2: (0x84, 0x2F, 0x2A), 3: (0x78, 0xCB, 0xC6), 4: (0x99, 0x4D, 0xA6),
        5: (0x5A, 0xA3, 0x4C), 6: (0x3E, 0x31, 0xA2), 7: (0xEA, 0xDA, 0x70)}
# 14 grounds of 4 letters, in the order view.c counts them: 4 dust, 3 sand, dark sand, rock alone and among rock,
# boulder, ice, scorch, rim. (sheet, tile)
GROUND = [("dust", 0), ("dust", 1), ("dust", 2), ("dust", 3), ("sand", 0), ("sand", 1), ("sand", 2), ("dark", 0),
          ("rock", 0), ("rock", 15), ("boulder", 0), ("ice", 0), ("scorch", 0), ("rim", 0)]
# sprites: (sheet, frames)
SPRITES = [("cursor", 4), ("spark", 4), ("boom", 6), ("bigboom", 8), ("beam", 4)]
MISSION, MISSION_WORDS = 0x2000, 28             # bytes of a mission in its bank: 256 map, 768 rules, 28 words English, 28 Danish
WORD_ROWS, WORD_WIDE = 4, 31                    # words of a mission on the panel
FRAME_SPRITE = 30                              # the window on the small map
CORNER_SPRITE = 31                             # where a drag began
GOAL_SPRITE = 29                               # round the task's place


def key_of(rgb, keys):
    ref = {"k": BLACK, "g": GREY, **FREE}
    return min(keys, key=lambda k: sum((a - b) ** 2 for a, b in zip(rgb, ref[k])))


def letter(img, x0, y0):
    """The 4 x 8 dots at (x0, y0): 8 bytes, and the cell's free colour."""
    dots = [[img.getpixel((x0 + i, y0 + j)) for i in range(4)] for j in range(8)]
    keys = [[None if p[3] < 128 else key_of(p[:3], ["k", "g", *FREE]) for p in row] for row in dots]
    votes = Counter(k for row in keys for k in row if k not in (None, "k", "g"))
    free = votes.most_common(1)[0][0] if votes else 1
    out = bytearray()
    for row, ks in zip(dots, keys):
        value = 0
        for p, k in zip(row, ks):
            if k not in (None, "k", "g", free):
                k = key_of(p[:3], ["k", "g", free])
            value = value << 2 | (0 if k is None else 1 if k == "k" else 2 if k == "g" else 3)
        out.append(value)
    return bytes(out), free


def tile(img, x0, y0):
    bits, colours = b"", b""
    for ly, lx in ((0, 0), (0, 1), (1, 0), (1, 1)):
        b, c = letter(img, x0 + lx * 4, y0 + ly * 8)
        bits += b
        colours += bytes([c | 8])
    return bits + colours


def sprite(img, x0):
    """8 x 16 dots at the upper left of a multicolour sprite: 01 black, 11 grey, 10 the sprite's own colour."""
    out = bytearray(64)
    for y in range(16):
        value = 0
        for x in range(8):
            r, g, b, a = img.getpixel((x0 + x, y))
            k = None if a < 128 else key_of((r, g, b), ["k", "g", *FREE])
            value = value << 2 | (0 if k is None else 1 if k == "k" else 3 if k == "g" else 2)
        out[y * 3], out[y * 3 + 1] = value >> 8, value & 255
    return bytes(out)


def open_art(*parts):
    return Image.open(ART.joinpath(*parts)).convert("RGBA")


def table(kind, name, values):
    rows = [", ".join(str(v) for v in values[i:i + 24]) for i in range(0, len(values), 24)]
    return f"const {kind} {name}[{len(values)}] = {{\n    " + ",\n    ".join(rows) + "};"


def missions(code):
    """missions/*.toml through core/missions.py: 18 times MISSION bytes."""
    sys.path.insert(0, str(ROOT / "core"))
    import missions as M
    out, lost = [], []
    for name in M.NAMES:
        try:
            m = M.Mission(name)
        except (M.Bad, KeyError, OSError, M.tomllib.TOMLDecodeError):
            if "CI" in os.environ and (M.SRC / f"{name}.toml").exists():
                raise
            lost.append(name)                   # somebody is writing it, or will
            m = M.Mission(name[:-1] + "1")
        assert len(m.bytes) <= 768 and len(m.words) <= MISSION_WORDS, f"{name}: {len(m.bytes)} bytes, {len(m.words)} words"
        data = m.map + m.bytes.ljust(768, b"\0")
        for lang in (0, 1):
            rec = b""
            for key, w in m.words:
                rows = textwrap.wrap(w[lang].replace("|", " "), WORD_WIDE - 1)   # the menu does not draw over the last letter
                assert len(rows) <= WORD_ROWS, f"{name}, {key}: {len(rows)} rows on the panel"
                rec += b"".join(bytes(code[c] for c in r.ljust(WORD_WIDE)) for r in rows + [""] * (WORD_ROWS - len(rows))).ljust(128, b"\0")
            data += rec.ljust(128 * MISSION_WORDS, b"\0")
        assert len(data) == MISSION
        out.append(data)
    if lost:
        print("missions with faults or not written; their side's first stands in:", ", ".join(lost))
    return b"".join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=str(HERE / "built" / "pack"))
    out = Path(ap.parse_args().out)
    out.mkdir(parents=True, exist_ok=True)
    roster = tomllib.loads((ROOT / "rules" / "roster.toml").read_text(encoding="utf-8"))
    units, blds = roster["units"], roster["buildings"]
    assert len(units) == 18 and len(blds) == 24

    recs = []
    for uid, u in units.items():
        img = open_art(u["side"], "c64", "units", f"{uid}.png")
        recs += [tile(img, d * 8, f * 16) for d in range(4) for f in range(3)]
    n_units = len(recs)
    seen, off, index = {}, [], []
    for bid, b in blds.items():
        img = open_art(b["side"], "c64", "buildings", f"{bid}.png")
        w, h = b["size"]
        off.append(len(index))
        for stage in range(8):
            for ty in range(h):
                for tx in range(w):
                    r = tile(img, stage * w * 8 + tx * 8, ty * 16)
                    if r not in seen:
                        seen[r] = len(recs)
                        recs.append(r)
                    index.append(seen[r])
    (out / "pics.bin").write_bytes(b"".join(r.ljust(RECORD, b"\0") for r in recs))

    from scene import FONT, GLYPH_ORDER      # tools/scene.py: 5 x 7 letters in 8 x 8, æøåÆØÅ too
    code = {ch: i for i, ch in enumerate(GLYPH_ORDER)}
    texts = tomllib.loads((HERE / "texts.toml").read_text(encoding="utf-8"))
    short, what = texts.pop("_short"), texts.pop("_what")
    assert list(what) == [*units, *blds], "texts.toml, _what: every unit, then every building, in the roster's order"
    ids, lang = [], {"en": [], "da": []}
    for prefix, group in (("U", units), ("B", blds), ("T", texts), ("D", what)):
        for name, t in group.items():
            ids.append(f"{prefix}_{name.upper()}")
            for lg in lang:
                s = t[lg] if prefix in "TD" else short.get(name, {}).get(lg, t[lg])
                assert prefix in "TD" or len(s) <= 9, f"too long for the menu: {s}: texts.toml, _short"
                if len(s) >= WORD:
                    raise SystemExit(f"too long for the panel ({WORD - 1} letters): {s!r}")
                lang[lg].append(bytes(code[c] for c in s).ljust(WORD, b"\xff"))
    misc = bytearray(b"\0" * 0x4000)

    def put(at, data, room):
        assert len(data) <= room, f"misc at {at:04x}: {len(data)} bytes, room for {room}"
        misc[at - 0x8000:at - 0x8000 + len(data)] = data

    put(0x8000, b"".join(lang["en"]), 0x1000)
    put(0x9000, b"".join(lang["da"]), 0x1000)
    glyphs = bytearray()
    for ch in GLYPH_ORDER:
        for row in FONT[ch]:
            glyphs.append(sum(128 >> i for i in range(8) if row[i]))
    put(0xA000, glyphs, 0x400)
    bits, colours = b"", b""
    for sheet, n in GROUND:
        img = open_art("ground", "c64", f"{sheet}.png")
        across = img.width // 8
        r = tile(img, n % across * 8, n // across * 16)
        bits, colours = bits + r[:32], colours + r[32:36]
    put(0xA400, bits, 0x1C0)
    put(0xA5C0, colours, 0x40)
    maps, names = [], []
    for p in sorted((ROOT / "core" / "maps").glob("*.txt")):
        t = "".join(p.read_text().split())
        if len(t) == 256 and len(maps) < 8:
            maps.append(t.encode("ascii"))
            names.append(p.stem)
    put(0xA800, b"".join(maps), 0x800)
    sprites, first = [], {}
    for sheet, n in SPRITES:
        img = open_art("effects", "c64", f"{sheet}.png")
        first[sheet] = len(sprites)
        sprites += [sprite(img, i * 8) for i in range(n)]
    assert len(sprites) <= GOAL_SPRITE
    sprites += [bytes(64)] * (32 - len(sprites))
    frame = bytearray(64)                       # 20 x 10 dots (seen 40 wide)
    for y in range(10):
        row = 0xFFFFF0 if y in (0, 9) else 0x800010
        frame[y * 3:y * 3 + 3] = row.to_bytes(3, "big")
    corner = bytearray(64)
    for y in range(4):                          # seen twice as large
        corner[y * 3] = 0xF0 if y < 1 else 0x80
    goal = bytearray(64)                        # four corners, seen 48 x 42: three tiles
    for y in range(21):
        row = 0xFC003F if y in (0, 20) else 0x800001 if y < 5 or y > 15 else 0
        goal[y * 3:y * 3 + 3] = row.to_bytes(3, "big")
    sprites[GOAL_SPRITE] = bytes(goal)
    sprites[FRAME_SPRITE], sprites[CORNER_SPRITE] = bytes(frame), bytes(corner)
    put(0xB000, b"".join(sprites), 0x800)
    put(0xB800, b"".join(i.to_bytes(2, "little") for i in index), 0x800)
    (out / "misc.bin").write_bytes(misc)

    (out / "missions.bin").write_bytes(missions(code))

    head = ["/* Written by c64/game/pack.py: do not edit. */", "#ifndef GEN_H", "#define GEN_H", '#include "nox_types.h"',
            f"#define DEMO_MAP {names.index('boulders')}", f"#define N_RECS {len(recs)}", f"#define N_UNIT_RECS {n_units}", f"#define N_MAPS {len(maps)}",
            "extern const nox_u16 gen_bld_off[24];        /* a kind's first place in the list at $B800 of the bank: stage, row, column */",
            ]
    head += [f"#define SPR_{k.upper()} {v}" for k, v in first.items()]
    head += [f"#define SPR_FRAME {FRAME_SPRITE}", f"#define SPR_CORNER {CORNER_SPRITE}", f"#define SPR_GOAL {GOAL_SPRITE}",
             "enum { " + ", ".join(ids) + ", N_TEXTS };", "#endif", ""]
    (out / "gen.h").write_text("\n".join(head), encoding="utf-8")
    (out / "gen.c").write_text("\n".join(["/* Written by c64/game/pack.py: do not edit. */", '#include "gen.h"',
                               table("nox_u16", "gen_bld_off", off), ""]),
                               encoding="utf-8")
    print(f"pictures {len(recs)} ({n_units} of units), words {len(ids)}, maps {len(maps)}, sprites "
          f"{sum(n for _, n in SPRITES)}", flush=True)


if __name__ == "__main__":
    main()
