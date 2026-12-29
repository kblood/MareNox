"""Everything the C64's film player shows, as cartridge banks: pictures, faces, moving parts, and each scene in both languages
as a row of small commands. tools/scene.py reads the scenes and says how they look; this file only finds their C64 form.

    banks, header = pack(first_bank, tune_banks)      called by c64/game/build.py

A picture (half a bank, $8000 or $A000): 19 rows of 40 cells of 8 bytes, then 760 bytes for the screen, 760 for the colours.
A dot of 2 bits: 0 black, 1 and 2 the screen's upper and lower half, 3 the colours. A cell all black has 0 for its colours.
A face: 4 looks of 8 rows of 64 bytes, 64 for the screen, 64 for the colours. A part: 64 bytes a sprite.
The commands are written down in film.c."""
import hashlib
import sys
from itertools import combinations
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import scene as S  # noqa: E402

OUT = HERE / "built"
BANK = 0x4000
SIDES = ("quorum", "mandate", "remnant")
SCENES = ["intro", "defeat"] + [f"win-{s}" for s in SIDES] + [f"{s}-{n}" for s in SIDES for n in range(1, 7)] \
    + [f"end-{s}" for s in SIDES] + ["end-hidden"]
END, MUSIC, PIC, PART, STARS, SAY, WAIT, FACE, EFFECT, SOUND, CLEAR, CHOOSE, HINT = range(13)
TRANS = ["cut", "fade", "wipe", "dissolve", "scan"]
EFFECTS = ["glitch", "flash", "shake", "tint", "shadow"]
HINTS = {"en": "Hold the button to skip", "da": "Hold knappen for at springe over"}
KEYS = "Enter: "                                                 # the line of the intro that names the PC's keys; the C64 has one button
BUTTON = {"en": "Button or Space: next. Hold: skip all.", "da": "Knap/mellemrum: næste. Hold: spring alt."}
SPRITES = 32


def load_scene(name, rep):
    sc = S.load_scene(name, rep)
    for c in sc["commands"]:
        if c["op"] == "say" and c["text"]["en"].startswith(KEYS):
            c["text"] = BUTTON
    return sc


def cached(kind, name, path, make):
    """The colours of a picture take a second each to choose: kept until the picture, scene.py, this file or the C64 logo's
    cells (the title picture carries them) changes."""
    h = hashlib.sha1(path.read_bytes() + Path(S.__file__).read_bytes() + Path(__file__).read_bytes()
                     + S.LOGO_C64.read_bytes()).hexdigest()[:16]
    f = OUT / "cache" / f"{kind}-{name}-{h}.bin"
    if not f.exists():
        f.parent.mkdir(parents=True, exist_ok=True)
        for old in f.parent.glob(f"{kind}-{name}-*.bin"):
            old.unlink()
        f.write_bytes(make())
    return f.read_bytes()


def cells(rgb):
    """RGB in the 16 colours, twice as wide as its dots: bitmap, screen, colours."""
    idx = S.palette_index(rgb)[:, 0::2]
    rows, cols = idx.shape[0] // 8, idx.shape[1] // 4
    bitmap, screen, colour = bytearray(), bytearray(), bytearray()
    for r in range(rows):
        for c in range(cols):
            cell = idx[r * 8:r * 8 + 8, c * 4:c * 4 + 4]
            used = sorted(set(cell.ravel().tolist()) - {0})
            assert len(used) <= 3
            code = {0: 0, **{v: k + 1 for k, v in enumerate(used)}}
            for line in cell.tolist():
                bitmap.append(sum(code[v] << (6 - 2 * x) for x, v in enumerate(line)))
            used += [0] * (3 - len(used))
            screen.append(used[0] << 4 | used[1])
            colour.append(used[2])
    return bytes(bitmap + screen + colour)


def part_dots(name, assets):
    """frames x lines x 12 or 24 dots: OKLab colour and whether there is a dot."""
    with S.Image.open(S.PARTS_DIR / f"{name}.png") as im:
        a = np.asarray(im.convert("RGBA")).astype(np.float64)
    h = a.shape[0]
    w = h * 8 // 7
    a = a.reshape(h, a.shape[1] // w, w // 2, 2, 4).transpose(1, 0, 2, 3, 4)
    on = a[..., 3] > 127
    n = on.sum(axis=3)
    rgb = (a[..., :3] * on[..., None]).sum(axis=3) / np.maximum(n, 1)[..., None]
    return S.oklab(rgb), n > 0


def sprites_of(group, assets):
    """The parts that may be seen together share two colours; each has a third of its own.
    -> m1, m2, {name: (own colour, sprites a frame, frames, bytes)}"""
    dots = {n: part_dots(n, assets) for n in group}
    err = {n: (((lab[on][:, None, :] - S.PAL_LAB) ** 2) * S.WEIGHTS).sum(axis=-1) for n, (lab, on) in dots.items()}
    best = None
    for m in combinations(range(16), 2):
        own, total = {}, 0.0
        for n, e in err.items():
            both = e[:, m].min(axis=1)
            sums = np.minimum(both[:, None], e).sum(axis=0)
            own[n] = int(sums.argmin())
            total += sums[own[n]]
        if best is None or total < best[0]:
            best = (total, m, own)
    _, (m1, m2), own = best
    out = {}
    for n, (lab, on) in dots.items():
        three = [m1, own[n], m2]                                  # bits 01, 10, 11
        e = (((lab[..., None, :] - S.PAL_LAB[three]) ** 2) * S.WEIGHTS).sum(axis=-1)
        code = np.where(on, e.argmin(axis=-1) + 1, 0)
        data = bytearray()
        f, h, w = code.shape
        for fr in code:
            for y0 in range(0, h, 21):
                for x0 in range(0, w, 12):
                    for line in fr[y0:y0 + 21, x0:x0 + 12].tolist():
                        for b in range(0, 12, 4):
                            data.append(line[b] << 6 | line[b + 1] << 4 | line[b + 2] << 2 | line[b + 3])
                    data.append(0)
        out[n] = (own[n], h // 21 * (w // 12), f, bytes(data))
    return m1, m2, out


class Store:
    """Things of up to 16 KB laid into banks, the same thing once."""

    def __init__(self, first):
        self.first, self.banks, self.where = first, [], {}

    def put(self, data):
        if data not in self.where:
            for i, b in enumerate(self.banks):
                if len(b) + len(data) <= BANK:
                    break
            else:
                i, b = len(self.banks), bytearray()
                self.banks.append(b)
            self.where[data] = (self.first + i, 0x8000 + len(b))
            b += data
        return self.where[data]


def w16(n):
    return (n & 0xFFFF).to_bytes(2, "little")


def w32(n):
    return (n & 0xFFFFFFFF).to_bytes(4, "little")


def ticks(seconds):
    return max(1, round(seconds * 50))


def line_bytes(text, row, room=40):
    codes = bytes(S.GLYPH_ORDER.index(c) for c in text)
    return bytes([row, (room - len(text)) // 2, len(text)]) + codes


def words(text):
    lines = text.split("|")
    return bytes([len(lines)]) + b"".join(line_bytes(t, y // 8) for t, y in zip(lines, S.TEXT_SLOTS[len(lines)]))


def script(sc, lang, at, tunes, pics, faces, store, assets, tints, notes):
    """One scene's commands; at: the address where they will lie."""
    cmds, out, marks, holes, n_stars = sc["commands"], bytearray(), {}, [], 0
    if sc["name"] == "intro":
        out += bytes([HINT]) + line_bytes(HINTS[lang], 24)
    group = None
    for i, c in enumerate(cmds):
        op = c["op"]
        if op == "mark":
            marks[c["name"]] = at + len(out)
        elif op == "music":
            out += bytes([MUSIC, tunes[c["name"]]])
        elif op == "picture":
            bank, where = pics[c["name"]]
            out += bytes([PIC, TRANS.index(c["trans"]), bank, where >> 8])
        elif op == "part":
            if group is None:
                names = []
                for d in cmds[i:]:
                    if d["op"] == "clear":
                        break
                    if d["op"] == "part" and d["name"] not in names:
                        names.append(d["name"])
                group = sprites_of(names, assets)
                assert sum(v[1] * v[2] for v in group[2].values()) <= SPRITES, f"{sc['name']}: sprites of {names}"
            m1, m2, parts = group
            own, n, frames, data = parts[c["name"]]
            bank, where = store.put(data)
            t = ticks(c["secs"])
            low = max(c["y0"], c["y1"]) + (21 if n == 1 else 42)
            if low > S.PIC_H + 1:
                notes.append(f"{sc['name']}: {c['name']} reaches line {low}")
            out += bytes([PART, n, frames, own, m1, m2, bank]) + w16(where)
            for a, b in ((c["x0"], c["x1"]), (c["y0"], c["y1"])):
                out += w32((a << 16) + 0x8000) + w32(((b - a) << 16) // t)
            out += w16(t) + w16(c["x1"]) + bytes([c["y1"]])
        elif op == "stars":
            seed = (S.zlib.crc32(sc["name"].encode()) + 104729 * n_stars) & 0xFFFFFFFF
            n_stars += 1
            layers = [S.star_points(seed, k) if k <= c["n"] else () for k in (1, 2, 3)]
            out += bytes([STARS] + [len(p) for p in layers]) + bytes(v for p in layers for _, x, y in p for v in (x >> 1, y))
        elif op == "say":
            out += bytes([SAY]) + words(c["text"][lang])
        elif op == "wait":
            out += bytes([WAIT]) + w16(ticks(S.KEY_HOLD if c["key"] else c["secs"]))
        elif op == "face":
            bank, where = faces[c["name"]]
            out += bytes([FACE, 2 if c["side"] == "left" else 30, bank]) + w16(where)
        elif op == "effect":
            tone = 0
            if c["name"] == "tint":
                if c["arg"] not in tints:
                    tints.append(c["arg"])
                tone = tints.index(c["arg"])
            out += bytes([EFFECT, EFFECTS.index(c["name"]), tone]) + w16(ticks(c["dur"]))
        elif op == "scan":
            notes.append(f"{sc['name']}: scanlines are left out")
        elif op == "sound":
            out += bytes([SOUND, S.SOUNDS.index(c["name"]) + 1])
        elif op == "clear":
            out += bytes([CLEAR])
            group = None
        elif op == "choose":
            out += bytes([CHOOSE])
            for k, t in enumerate(c["options"][lang]):
                out += line_bytes(t, S.TEXT_SLOTS[2][k] // 8)
            for f in c["flags"]:
                holes.append((len(out), f))
                out += bytes(2)
        elif op == "end":
            out += bytes([END])
        else:
            raise SystemExit(f"{sc['name']}: {op}?")
    out += bytes([END])
    for where, name in holes:
        out[where:where + 2] = w16(marks[name])
    return bytes(out)


def nearest(rgb):
    return ((np.asarray(rgb)[:, None, :] - S.PALETTE.astype(np.float64)[None]) ** 2).sum(axis=2).argmin(axis=1).tolist()


def pack(first, tunes):
    """-> the banks from number `first` on, the text of scenes.h, notes. tunes: {name: bank}."""
    rep, notes = S.Report(), []
    assets = S.Assets(rep, title_logo=True)
    scenes = [load_scene(n, rep) for n in SCENES]
    used = {op: sorted({c["name"] for s in scenes for c in s["commands"] if c["op"] == op}) for op in ("picture", "face")}
    pics, halves = {}, []
    for n in used["picture"]:
        data = cached("pic", n, S.PIC_DIR / f"{n}.png", lambda: cells(assets.picture(n)[:S.PIC_H]))
        assert len(data) == 7600
        pics[n] = (first + len(halves) // 2, 0x8000 if len(halves) % 2 == 0 else 0xA000)
        halves.append(data.ljust(0x2000, b"\0"))
    if len(halves) % 2:
        halves.append(bytes(0x2000))
    banks = [halves[i] + halves[i + 1] for i in range(0, len(halves), 2)]
    store = Store(first + len(banks))
    faces = {n: store.put(cached("face", n, S.FACES_DIR / f"{n}.png",
                                 lambda: b"".join(cells(f) for f in assets.face(n)))) for n in used["face"]}
    order = sorted(range(760), key=lambda t: (t * 0x9E3779B1) & 0xFFFFFFFF)
    font = np.packbits(np.stack([S.FONT[c] for c in S.GLYPH_ORDER]), axis=2).tobytes()
    font_at = store.put(font)
    order_at = store.put(b"".join(w16(t | t // 40 << 11) for t in order))
    tints, texts, table = [], [], []
    for lang in ("en", "da"):
        text = [bytearray()]
        for s in scenes:
            for _ in range(2):                                    # again in a new bank when it does not fit
                data = script(s, lang, 0x8000 + len(text[-1]), tunes, pics, faces, store, assets, tints, notes)
                if len(text[-1]) + len(data) <= BANK:
                    break
                text.append(bytearray())
            table.append((len(texts) + len(text) - 1, 0x8000 + len(text[-1])))
            text[-1] += data
        texts += text
    first_text = store.first + len(store.banks)
    banks += [bytes(b) for b in store.banks] + [bytes(b) for b in texts]
    pal = S.PALETTE.astype(np.float64)
    fades = [nearest(pal * k / 8) for k in range(8)]
    tint = [nearest(np.floor(pal * 0.6 + pal[S.TINT_COLOURS[t]] * 0.4)) for t in tints]
    shadow = nearest(np.floor(pal * 0.45 + pal[6] * 0.55))

    def rows(vals):
        return ",\n".join("    {" + ", ".join(map(str, v)) + "}" for v in vals)

    text = "/* Written by c64/film/pack.py. */\n"
    text += "".join(f"#define SC_{n.upper().replace('-', '_')} {i}\n" for i, n in enumerate(SCENES))
    text += f"#define N_SCENES {len(SCENES)}\n#define FONT_BANK {font_at[0]}\n#define FONT_AT 0x{font_at[1]:x}\n#define FONT_N {len(font)}\n"
    text += f"#define ORDER_BANK {order_at[0]}\n#define ORDER_AT 0x{order_at[1]:x}\n"
    text += "#ifdef FILM\n"
    text += f"static const unsigned char FADES[8][16] = {{\n{rows(fades)}}};\n"
    text += f"static const unsigned char TINTS[][16] = {{\n{rows(tint)}}};\n"
    text += f"static const unsigned char SHADED[16] = {{{', '.join(map(str, shadow))}}};\n"
    text += f"static const unsigned char SC_BANK[2 * N_SCENES] = {{{', '.join(str(first_text + b) for b, _ in table)}}};\n"
    text += f"static const unsigned SC_AT[2 * N_SCENES] = {{{', '.join(str(a) for _, a in table)}}};\n#endif\n"
    if rep.errors:
        raise SystemExit("\n".join(rep.errors))
    return banks, text, sorted(set(notes + rep.notes))


if __name__ == "__main__":
    import time
    t0 = time.time()
    b, h, n = pack(24, dict.fromkeys(["title", "briefing", "defeat"] + [f"{s}-{k}" for s in SIDES for k in ("calm", "battle", "victory")], 9))
    print(h[:900])
    print(len(b), "banks", [len(x) for x in b], f"{time.time() - t0:.1f} s")
    print("\n".join(n))
