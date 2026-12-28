#!/usr/bin/env python3
"""pc/words.toml and the names in rules/roster.toml -> pc/gen/words.h (W_*) and pc/gen/words.c (both languages). build.py runs it."""
import sys
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))


def main():
    load = lambda p: tomllib.loads(p.read_text(encoding="utf-8"))
    roster, words = load(HERE.parent / "rules" / "roster.toml"), load(HERE / "words.toml")
    known = set("".join(chr(c) for c in range(32, 127)) + "æøåÆØÅ")
    rows = [(f"UNIT{i}", u) for i, u in enumerate(roster["units"].values())]
    rows += [(f"BLD{i}", b) for i, b in enumerate(roster["buildings"].values())]
    rows += [(f"WHAT_U{i}", words[f"what_{k}"]) for i, k in enumerate(roster["units"])]    # what each one is for, 40 letters
    rows += [(f"WHAT_B{i}", words[f"what_{k}"]) for i, k in enumerate(roster["buildings"])]
    rows += [(f"SHORT_U{i}", words[f"short_{k}"]) for i, k in enumerate(roster["units"])]    # the name in a war panel cell when the full one does not fit
    rows += [(f"SHORT_B{i}", words[f"short_{k}"]) for i, k in enumerate(roster["buildings"])]
    rows += [(k.upper(), w) for k, w in words.items() if not k.startswith(("what_", "short_"))]
    for k, w in rows:
        for t in (w["en"], w["da"]):
            assert set(t) <= known, f"{k}: a letter the font has not in {t!r}"
            assert len(t) <= 40 or not k.startswith("WHAT_"), f"{k}: more than 40 letters in {t!r}"
            assert len(t) <= 38 or k not in ("HINT_SAND", "HINT_NIGHT"), f"{k}: more than 38 letters in {t!r} (a message is 240 dots wide)"
            assert len(t) <= 40 or not k.startswith("TIP_"), f"{k}: more than 40 letters in {t!r}"
    def piece(t):                                   # one C string: non-ASCII bytes as octal escapes
        return '"' + "".join(ch if 32 <= ord(ch) < 127 and ch not in '"\\' else "\\" + ch if ord(ch) < 127
                             else "".join(f"\\{b:03o}" for b in ch.encode()) for ch in t) + '"'
    # C90 compilers must take 509 characters in a string: a long text is several strings in a row (48 letters each)
    c = lambda t: " ".join(piece(t[i:i + 48]) for i in range(0, max(len(t), 1), 48))
    out = HERE / "gen"
    out.mkdir(exist_ok=True)
    head = "/* Made by pc/words.py: do not edit. */\n"
    texts = {"words.h": head + "enum {\n" + "".join(f"    W_{k},\n" for k, _ in rows) + "    W_COUNT\n};\n",
             "words.c": head + "static const char *const WORDS[W_COUNT][2] = {\n" + "".join(f"    {{{c(w['en'])}, {c(w['da'])}}},\n" for _, w in rows) + "};\n"}
    for name, text in texts.items():
        if not (out / name).exists() or (out / name).read_text(encoding="ascii") != text:
            (out / name).write_text(text, encoding="ascii", newline="\n")


if __name__ == "__main__":
    main()
