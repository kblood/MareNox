#!/usr/bin/env python3
"""Layout checks on the host for the Amiga's top bar (panel.c) and How to play (ui.c, ui_help), in English and Danish.

  python amiga/game/layout_test.py

The layout constants are read from the C sources, so the test follows them. The words come from pc/words.toml, as the
disk's words do. The wrap is the one of text.c (txt_wrap): a line breaks at a bar ('|') or at the last space before the
width, and it stops at the line limit (a text that needs more lines is reported, not cut). Exit 1 on a fault.
"""
import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "amiga" / "game"
CHAR_W = 8                                   # dots a glyph cell takes (text.h)
BAR = "|"                                    # G_BAR
LANGS = ("en", "da")
WORDS = tomllib.loads((ROOT / "pc" / "words.toml").read_text(encoding="utf-8"))
FAULTS = []


def constants(path):
    """The numbers of the #define lines of a C file (names with a plain number as value)."""
    found = {}
    for name, value in re.findall(r"^#define\s+(\w+)\s+(\d+)\b", path.read_text(encoding="utf-8"), re.M):
        found[name] = int(value)
    return found


TOP = constants(GAME / "panel.c")
UI = constants(GAME / "ui.c")
PNL_SCR_W = constants(GAME / "panel.h")["PNL_SCR_W"]


def check(ok, message):
    if not ok:
        FAULTS.append(message)
    print(("ok    " if ok else "FAULT ") + message)


def wrap(text, chars, limit):
    """txt_wrap of text.c on a string: the lines as (start, length), and whether the text was cut at the line limit."""
    n, pos, out = len(text), 0, []
    if n == 0:
        return [(0, 0)], False
    while pos < n and len(out) < limit:
        sp, k, limit_pos = -1, pos, pos + chars
        while k < n and k < limit_pos:
            if text[k] == BAR:
                break
            if text[k] == " ":
                sp = k
            k += 1
        if k < n and k < limit_pos:          # stopped at a bar
            end, nxt = k, k + 1
        elif k == n:                         # the rest fits
            end, nxt = n, n
        elif sp > pos:                       # full: break at the last space
            end, nxt = sp, sp + 1
        else:                                # full, no space: cut it
            end, nxt = limit_pos, limit_pos
        out.append((pos, end - pos))
        pos = nxt
    return out, pos < n


def top_bar(lang):
    """The top bar's parts for the widest values: the column ends and starts, and the gaps between them."""
    word = {k: WORDS[k][lang] for k in ("sand", "power", "speed", "paused")}
    step = TOP["TOP_STEP"]
    sand_x, power_x, time_x, edge = TOP["TOP_SAND_X"], TOP["TOP_POWER_X"], TOP["TOP_TIME_X"], TOP["TOP_EDGE"]
    # the widest values: sand 9999, power 999/999, the clock 19:59, the speed 4 (speeds are 1, 2 and 4)
    sand_end = sand_x + step * len(word["sand"]) + 4 + step * len("9999")
    power_start = power_x + step * len(word["power"]) + 4
    power_end = power_start + step * len("999") + 2 + step * len("/999")
    time_start = time_x                      # the clock has no word before it
    time_end = time_start + step * len("19:59")
    speed_text = word["speed"].replace("%d", "4")
    speed_start = PNL_SCR_W - edge - step * len(speed_text)
    paused_start = PNL_SCR_W - edge - step * len(word["paused"])
    print("%s top bar: sand ends %d, power %d..%d, clock %d..%d, speed from %d (paused from %d)"
          % (lang, sand_end, power_start, power_end, time_start, time_end, speed_start, paused_start))
    check(sand_end + step <= power_x, "%s: sand 9999 ends %d, a letter before the power column at %d" % (lang, sand_end, power_x))
    check(power_end + step <= time_x, "%s: power 999/999 ends %d, a letter before the clock at %d" % (lang, power_end, time_x))
    check(time_end + step <= min(speed_start, paused_start),
          "%s: the clock 19:59 ends %d, a letter before the speed (from %d)" % (lang, time_end, min(speed_start, paused_start)))
    check(speed_start >= 0 and paused_start >= 0, "%s: the speed and the paused word fit the bar" % lang)


def top_glyphs():
    """The letter step against the font: the ink of the letters the bar shows (its words in both languages, the digits and
    their marks) must leave two dots between letters at the bar's step. The wide letters (ae, O-slash) are not on it."""
    sys.path.insert(0, str(ROOT / "pc"))
    sys.path.insert(0, str(ROOT / "amiga" / "disk"))
    import pack_story
    data = pack_story.font_bytes()
    shown = set("0123456789/:") | {c for k in ("sand", "power", "speed", "paused") for lang in LANGS for c in WORDS[k][lang]}
    cols = [0] * 8
    for g in sorted(pack_story.glyph(c) for c in shown):
        for row in data[8 * g:8 * g + 8]:
            for x in range(8):
                if row & (0x80 >> x):
                    cols[x] |= 1
    ink = [x for x in range(8) if cols[x]]
    last = max(ink) if ink else 0
    first = min(ink) if ink else 0
    check(last - first + 1 <= TOP["TOP_STEP"] - 2,
          "font: the ink is %d dots wide (columns %d..%d); the bar's step %d leaves two dots between letters"
          % (last - first + 1, first, last, TOP["TOP_STEP"]))


def help_pages(lang):
    lines_max = 40
    body_y = UI["HELP_TEXT_Y"]
    keys_y = UI["HELP_KEYS_Y"]
    for page in range(1, 8):
        text = WORDS["how_%d" % page][lang]
        lines, cut = wrap(text, UI["HELP_CHARS"], lines_max)
        y = body_y
        for i, (start, length) in enumerate(lines):
            if i > 0 and text[start - 1] == BAR:
                y += UI["HELP_GAP"]
            y += UI["HELP_LINE"]
        last_bottom = y - UI["HELP_LINE"] + 8
        widest = max((length for _, length in lines), default=0)
        check(not cut and last_bottom <= keys_y - 4 and widest <= UI["HELP_CHARS"],
              "%s page %d of 7: %d lines, the text ends at dot %d (keys from %d)" % (lang, page, len(lines), last_bottom, keys_y))
    keys = WORDS["how_keys"][lang]
    klines, kcut = wrap(keys, 32, 2)
    check(not kcut and all(length <= 32 for _, length in klines),
          "%s keys: %d lines, each at most 32 glyphs" % (lang, len(klines)))


def main():
    check(bool(TOP) and bool(UI), "the constants are read from panel.c and ui.c")
    for lang in LANGS:
        top_bar(lang)
    top_glyphs()
    for lang in LANGS:
        help_pages(lang)
    if FAULTS:
        print("%d fault(s)" % len(FAULTS))
        return 1
    print("layout: the top bar and all seven pages of How to play fit, in English and Danish")
    return 0


if __name__ == "__main__":
    sys.exit(main())
