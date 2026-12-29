#!/usr/bin/env python3
"""Line wraps of the Amiga's texts, on the host: a last line that is one short word is avoided where the paragraph
can be broken one word earlier without needing more lines.

  python amiga/game/wrap_check.py

The wrap is the one of text.c (txt_wrap): a line breaks at a bar ('|', a paragraph break) or at the last space before the
width. The fix (txt_wrap, after the lines are cut): when the last line of a paragraph is one word of at most a third of the
width, and the line before it was cut at a space with a word to spare, that word moves down to the last line. The number of
lines does not change. This script counts the orphans and the lines before (wrap_plain) and after (wrap_fixed), for the
missions' texts (task, won, lost, say, goal) and for every text of pc/words.toml, in English and Danish, at each width the
game wraps at: 27 (the boxes and the say box), 32 (the keys), 36 (the pages and How to play). Exit 1 when a text needs more
lines after the fix, or an orphan is left that the fix can take away.
"""
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "core"))
BAR = "|"
SPACE = " "
WIDTHS = (27, 32, 36)
LANGS = ("en", "da")


def wrap_plain(text, chars, limit=1000):
    """txt_wrap as it was: (start, length) of each line, and the end of the text."""
    n, pos, out = len(text), 0, []
    if n == 0:
        return [(0, 0)]
    while pos < n and len(out) < limit:
        sp, k, lim = -1, pos, pos + chars
        while k < n and k < lim:
            if text[k] == BAR:
                break
            if text[k] == SPACE:
                sp = k
            k += 1
        if k < n and k < lim:
            end, nxt = k, k + 1
        elif k == n:
            end, nxt = n, n
        elif sp > pos:
            end, nxt = sp, sp + 1
        else:
            end, nxt = lim, lim
        out.append([pos, end - pos])
        pos = nxt
    return out


def paragraph_last(text, lines, i):
    """True when line i ends its paragraph: the text's end, or a bar right after it."""
    end = lines[i][0] + lines[i][1]
    return end == len(text) or (end < len(text) and text[end] == BAR)


def move_point(text, lines, i, chars):
    """The space where line i-1 breaks so that its last word moves down to line i, or None when that is not possible:
    line i is not a one-word last line of a paragraph, or line i-1 does not end at a space inside the paragraph, or it
    has one word only, or the word would not fit line i."""
    if i < 1 or not paragraph_last(text, lines, i):
        return None
    s2, l2 = lines[i]
    if l2 == 0 or SPACE in text[s2:s2 + l2] or l2 > chars // 3:
        return None
    s1, l1 = lines[i - 1]
    e1 = s1 + l1
    if e1 >= len(text) or text[e1] != SPACE:          # cut or bar: not inside the paragraph
        return None
    p = text.rfind(SPACE, s1, e1)
    if p <= s1 or (s2 + l2) - (p + 1) > chars:
        return None
    return p


def wrap_fixed(text, chars, limit=1000):
    """txt_wrap with the orphan rule: the same number of lines, a one-word last line of a paragraph takes the word before it."""
    lines = wrap_plain(text, chars, limit)
    for i in range(1, len(lines)):
        p = move_point(text, lines, i, chars)
        if p is None:
            continue
        s2, l2 = lines[i]
        lines[i - 1][1] = p - lines[i - 1][0]
        lines[i] = [p + 1, (s2 + l2) - (p + 1)]
    return lines


def orphan(text, lines, chars):
    """The number of one-word last lines of a multi-line paragraph (a short word, a third of the width or less)."""
    count = 0
    for i in range(1, len(lines)):
        if paragraph_last(text, lines, i):
            s2, l2 = lines[i]
            if 0 < l2 <= chars // 3 and SPACE not in text[s2:s2 + l2] and text[lines[i - 1][0] + lines[i - 1][1]] == SPACE:
                count += 1
    return count


def texts():
    """(name, english, danish) of the texts the game wraps: the missions' and the words of pc/words.toml."""
    import missions as M
    out = []
    names = sorted(p.stem for p in (ROOT / "missions").glob("*-*.toml"))
    for name in names:
        m = M.Mission(name)
        for key, pair in m.words:
            out.append(("%s %s" % (name, key), pair[0], pair[1]))
        out.append(("%s goal" % name, m.goal[0], m.goal[1]))
    words = tomllib.loads((ROOT / "pc" / "words.toml").read_text(encoding="utf-8"))
    for key, v in words.items():
        if isinstance(v, dict) and "en" in v and "da" in v:
            out.append(("word %s" % key, v["en"], v["da"]))
    return out


def main():
    rows = []
    totals = {"lines_before": 0, "lines_after": 0, "orphans_before": 0, "orphans_after": 0}
    faults = []
    for name, *pair in texts():
        # the goal is drawn as one line and the words of the menus are one line each: a wrap at the widths is only a count
        for lang, text in zip(LANGS, pair):
            text = text.replace("\n", BAR)
            for w in WIDTHS:
                before = wrap_plain(text, w)
                after = wrap_fixed(text, w)
                ob = orphan(text, before, w)
                oa = orphan(text, after, w)
                totals["lines_before"] += len(before)
                totals["lines_after"] += len(after)
                totals["orphans_before"] += ob
                totals["orphans_after"] += oa
                if ob or len(after) != len(before):
                    rows.append("%-28s %s %2d: lines %d -> %d, one-word last lines %d -> %d"
                                % (name, lang, w, len(before), len(after), ob, oa))
                if len(after) > len(before):
                    faults.append("%s %s at %d: more lines (%d -> %d)" % (name, lang, w, len(before), len(after)))
                if any(move_point(text, after, i, w) is not None for i in range(1, len(after))):
                    faults.append("%s %s at %d: a one-word last line can still move up" % (name, lang, w))
    for r in rows:
        print(r)
    print("total lines %d -> %d; one-word last lines %d -> %d"
          % (totals["lines_before"], totals["lines_after"], totals["orphans_before"], totals["orphans_after"]))
    for f in faults:
        print("FAULT " + f)
    if faults:
        print("%d fault(s)" % len(faults))
        return 1
    print("wrap: no text needs more lines, no one-word last line is left where a word can move")
    return 0


if __name__ == "__main__":
    sys.exit(main())
