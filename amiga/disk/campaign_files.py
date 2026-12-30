"""The campaign's files for the Amiga disk: the words of the menus, the missions, the logo (make.py game puts them on the disk).

  words        the words of pc/words.toml (menus, the task, the results, How to play), Danish and English, as glyph numbers.
               u16 count, then for each word (in the order of words.toml, the keys of words_ids()): u16 length and the glyphs
               of English, then u16 length and the glyphs of Danish. A glyph is the font's number (font: GLYPH_ORDER below).
  mission-NN   the mission of side * 6 + number (NN = 00 .. 17), from missions/*.toml through core/missions.py:
               u16 length of the rules, the rules (core/mission.h), the map (256 bytes), u16 count of the words, then each
               word (task, won, lost, then the numbered words): u16 length and glyphs in English, the same in Danish; then
               the goal, English and Danish the same way.
  logo         u16 width, u16 height, then a byte a dot: 0 transparent, 1..5 the colour 16..20 of logo-palette
  logo-palette the five colours of the logo as Amiga OCS words ($0RGB)

Nothing here is the story: the story is pack_story's (assets.py). The glyphs are the same as the story's font.
"""
import re
import struct
import sys
import tomllib
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
CORE = ROOT / "core"
sys.path.insert(0, str(CORE))

GLYPH_ORDER = "".join(chr(c) for c in range(32, 127)) + "æøåÆØÅ"
LOGO = ROOT / "art" / "logo" / "fine" / "logo.png"
LOGO_COLOURS = 5          # the logo's colours: index 1..5 of the logo file, drawn as colours 16..20 of the Amiga's 32


def glyph(ch):
    if ch not in GLYPH_ORDER:
        raise SystemExit("no glyph for %r" % ch)
    return GLYPH_ORDER.index(ch)


def glyphs(text):
    return bytes(glyph(ch) for ch in text)


DISK_WORDS = {
    "dk_read": {"en": "Could not read the game file.", "da": "Spilfilen kunne ikke læses."},
    "dk_write": {"en": "Could not save your progress.", "da": "Spillet kunne ikke gemmes."},
    "dk_no_disk": {"en": "Insert the Mare Nox disk in DF0.", "da": "Sæt Mare Nox-disken i DF0."},
    "dk_wrong_disk": {"en": "This is the wrong disk.", "da": "Det er den forkerte disk."},
    "dk_protected": {"en": "The disk is write-protected.", "da": "Disken er skrivebeskyttet."},
    "dk_verify": {"en": "The disk did not read back the save.", "da": "Det gemte spil kunne ikke læses."},
    "war_slot": {"en": "Save %d", "da": "Plads %d"},
    "war_campaign": {"en": "Continue campaign", "da": "Fortsæt felttog"},
    "war_no_save": {"en": "No wars have been saved.", "da": "Der er ingen gemte krige."},
    "war_read": {"en": "Could not read the saved war.", "da": "Den gemte krig kunne ikke læses."},
    "war_write": {"en": "Could not save the war.", "da": "Krigen kunne ikke gemmes."},
    "dk_skip_save": {"en": "Go on without saving", "da": "Fortsæt uden at gemme"},
    "war_old_read": {"en": "The old save in this place could not be read. Try again may write over it.",
                     "da": "Det gamle gemte spil på pladsen kunne ikke læses. Prøv igen kan skrive over det."},
}


TOGETHER = ("tg_", "tw_")           # the words of the war for two (pc/ and web/ only): they would take memory here for nothing


def words_ids():
    """The keys of pc/words.toml in their order, the ids the Amiga's code uses (words_ids.h)."""
    words = tomllib.loads((ROOT / "pc" / "words.toml").read_text(encoding="utf-8"))
    kept = [(k, w) for k, w in words.items() if not k.startswith(TOGETHER)]
    return kept + list(DISK_WORDS.items())


def words_header():
    lines = ["/* Made by amiga/disk/campaign_files.py from pc/words.toml: do not edit. */", "#ifndef AMIGA_WORDS_IDS_H",
             "#define AMIGA_WORDS_IDS_H", ""]
    for i, (key, _) in enumerate(words_ids()):
        lines.append("#define AW_%s %d" % (key.upper(), i))
    lines += ["#define AW_COUNT %d" % len(words_ids()), "", "#endif", ""]
    return "\n".join(lines)


def words_file():
    out = bytearray(struct.pack(">H", len(words_ids())))
    for _, w in words_ids():
        for text in (w["en"], w["da"]):
            g = glyphs(text)
            if len(g) > 0xFFFF:
                raise SystemExit("a word is too long")
            out += struct.pack(">H", len(g)) + g
    return bytes(out)


def mission_names():
    return ["%s-%d" % (side, i) for side in ("quorum", "mandate", "remnant") for i in range(1, 7)]


def text_blob(lines):
    out = bytearray()
    for text in lines:
        g = glyphs(text.replace("\n", "|"))
        out += struct.pack(">H", len(g)) + g
    return bytes(out)


def mission_file(m):
    """One mission's blob (the format in the docstring). m: core/missions.py's Mission."""
    if len(m.bytes) > 0xFFFF:
        raise SystemExit("the rules of %s are too long" % m.name)
    out = bytearray(struct.pack(">H", len(m.bytes)) + bytes(m.bytes))
    out += bytes(m.map)
    out += struct.pack(">H", len(m.words))
    for _, pair in m.words:
        out += text_blob([pair[0], pair[1]])
    out += text_blob([m.goal[0], m.goal[1]])
    return bytes(out)


def missions_files():
    import missions as M       # core/missions.py: the rules and the texts of missions/*.toml
    out = []
    for i, name in enumerate(mission_names()):
        if not (ROOT / "missions" / (name + ".toml")).exists():
            continue
        out.append(("mission-%02d" % i, mission_file(M.Mission(name))))
    return out


def logo_files():
    im = Image.open(LOGO).convert("RGBA")
    arr = np.array(im)
    colours = {}
    for y in range(arr.shape[0]):
        for x in range(arr.shape[1]):
            r, g, b, a = (int(v) for v in arr[y, x])
            if a >= 128:
                colours[(r, g, b)] = colours.get((r, g, b), 0) + 1
    ranked = sorted(colours, key=lambda c: -colours[c])
    if len(ranked) > LOGO_COLOURS:
        raise SystemExit("the logo has %d colours, the disk has room for %d" % (len(ranked), LOGO_COLOURS))
    index = {c: i + 1 for i, c in enumerate(ranked)}
    dots = bytearray()
    for y in range(arr.shape[0]):
        for x in range(arr.shape[1]):
            r, g, b, a = (int(v) for v in arr[y, x])
            dots.append(index[(r, g, b)] if a >= 128 else 0)
    palette = b"".join(struct.pack(">H", ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4)) for r, g, b in ranked)
    palette += bytes(2 * (LOGO_COLOURS - len(ranked)))
    return [("logo", struct.pack(">HH", arr.shape[1], arr.shape[0]) + bytes(dots)), ("logo-palette", palette)]


def files():
    """(name, data) for the disk: the words, the missions and the logo."""
    return [("words", words_file())] + missions_files() + logo_files()
