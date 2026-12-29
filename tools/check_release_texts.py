#!/usr/bin/env python3
"""Checks the texts that go into the players' packages (docs/RELEASE.md), and the changelog section of the version.

The texts: packages/windows-linux.txt (the Windows and Linux packages), packages/c64.txt, packages/amiga.txt (Latin-1, as
the Amiga reads it), packages/web.txt (the web zip), and dos/README.TXT (the DOS zip: plain ASCII with ae, oe and aa for the
Danish letters, CRLF line ends, as DOS reads it).

Each text: the first line names the version; a line ENGLISH comes first, then a line DANSK; the Danish part uses the
Danish letters (not in the DOS text); no line is longer than 78 characters; no tabs, no control characters; the licence
is named as MIT or Apache-2.0; no e-mail address. A text that comes with the recorded tunes (music/full) names their
origin, OpenAI's sound generation, in both languages. The changelog has its section ## VERSION with some text under it.
The player texts, CHANGELOG.md and README.md must not repeat the claims that were checked wrong (BANNED below).

Usage: python tools/check_release_texts.py [VERSION]     (default 0.1.0). Exit 1 on any fault, the faults are printed.
Only standard library."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
MAX_WIDTH = 78

# path, encoding, DOS (CRLF and plain ASCII)
TEXTS = [
    ("packages/windows-linux.txt", "utf-8", False),
    ("packages/c64.txt", "utf-8", False),
    ("packages/amiga.txt", "latin-1", False),
    ("packages/web.txt", "utf-8", False),
    ("dos/README.TXT", "ascii", True),
]
DANISH_LETTERS = "æøåÆØÅ"
MOJIBAKE = ("Ã", "Â", "\ufffd")
# claims that were checked and found wrong; the text must not come back with them
BANNED = [
    ("1903", "a Windows version nobody has tested"),
    ("small C64 of our own", "the small C64 is a Python model, not a machine"),
    ("our small C64", "the small C64 is a Python model, not a machine"),
    ("a number of times", "the shadow is not a win condition"),
    ("tunes are our own", "the recorded tunes were made with OpenAI's sound generation"),
    ("no panel for building", "the Amiga has the BUILD and MAKE tabs"),
    ("not drawn yet", "the Amiga draws the story's parts, faces and stars"),
]


def fault(problems, path, msg):
    problems.append("%s: %s" % (path, msg))


def check_bytes(problems, path, raw, encoding, dos):
    if dos:
        if any(b > 127 for b in raw):
            fault(problems, path, "not plain ASCII (the DOS text uses ae, oe, aa)")
        lf_only = raw.count(b"\n") - raw.count(b"\r\n")
        if lf_only or raw.count(b"\r") != raw.count(b"\r\n"):
            fault(problems, path, "line ends must be CRLF throughout (%d LF without CR)" % lf_only)
    if b"\t" in raw:
        fault(problems, path, "tabs in the text")
    for b in raw:
        if b < 32 and b not in (9, 10, 13, 26):
            fault(problems, path, "control character %d in the text" % b)
            break
    if b"@" in raw:
        fault(problems, path, "an '@' (an address?) in the text")


def check_banned(problems, path, text):
    for phrase, why in BANNED:
        if phrase in text:
            fault(problems, path, "says %r, but %s" % (phrase, why))


def check_text(problems, path, text, version, dos):
    lines = [ln.rstrip("\r") for ln in text.split("\n")]
    check_banned(problems, path, text)
    if "music/full" in text and "OpenAI" not in text:
        fault(problems, path, "the recorded tunes need their origin (OpenAI's sound generation) in the text")
    if any(m in text for m in MOJIBAKE):
        fault(problems, path, "a mojibake sign (Ã, Â or U+FFFD): the file is not in its encoding")
    first = next((ln for ln in lines if ln.strip()), "")
    if version not in first:
        fault(problems, path, "the first line does not name the version %s" % version)
    for n, ln in enumerate(lines, 1):
        if len(ln) > MAX_WIDTH:
            fault(problems, path, "line %d is %d characters (the limit is %d)" % (n, len(ln), MAX_WIDTH))
    try:
        en = lines.index("ENGLISH")
        da = lines.index("DANSK")
    except ValueError:
        fault(problems, path, "a line ENGLISH and a line DANSK are needed")
        return
    if not en < da:
        fault(problems, path, "English must come first, then Danish")
    body_en = [ln for ln in lines[en + 1:da] if ln.strip()]
    body_da = [ln for ln in lines[da + 1:] if ln.strip()]
    if len(body_en) < 10 or len(body_da) < 10:
        fault(problems, path, "each language needs its text (%d and %d lines)" % (len(body_en), len(body_da)))
    danish = "\n".join(lines[da + 1:])
    if not dos and not any(ch in danish for ch in DANISH_LETTERS):
        fault(problems, path, "the Danish part has no Danish letters (æ ø å): check the encoding and the spelling")
    if dos and "Maanen" not in danish:
        fault(problems, path, "the Danish part of the DOS text must spell the Danish letters as ae, oe, aa")
    if "MIT or Apache-2.0" not in text:
        fault(problems, path, "the licence line 'MIT or Apache-2.0' is missing")


def check_changelog(problems, version):
    path = "CHANGELOG.md"
    try:
        with open(os.path.join(ROOT, path), encoding="utf-8") as f:
            lines = f.read().split("\n")
    except OSError as e:
        fault(problems, path, "cannot read: %s" % e)
        return
    heading = "## " + version
    if heading not in [ln.strip() for ln in lines]:
        fault(problems, path, "no section '%s'" % heading)
        return
    start = [ln.strip() for ln in lines].index(heading)
    rest = lines[start + 1:]
    end = next((i for i, ln in enumerate(rest) if ln.startswith("## ")), len(rest))
    if not any(ln.strip() for ln in rest[:end]):
        fault(problems, path, "the section '%s' is empty" % heading)


def main(argv):
    version = argv[0] if argv else "0.1.0"
    if not version.count(".") == 2 or not all(p.isdigit() for p in version.split(".")):
        sys.exit("the version must be like 0.1.0, not %r" % version)
    problems = []
    for rel, encoding, dos in TEXTS:
        path = os.path.join(ROOT, rel)
        try:
            with open(path, "rb") as f:
                raw = f.read()
        except OSError as e:
            fault(problems, rel, "missing: %s" % e)
            continue
        before = len(problems)
        check_bytes(problems, rel, raw, encoding, dos)
        try:
            text = raw.decode(encoding)
        except UnicodeDecodeError as e:
            fault(problems, rel, "not %s: %s" % (encoding, e))
            continue
        check_text(problems, rel, text, version, dos)
        if len(problems) == before:
            print("ok   %s (%s, %d bytes)" % (rel, encoding, len(raw)))
    check_changelog(problems, version)
    for rel in ("README.md", "CHANGELOG.md"):
        with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
            check_banned(problems, rel, f.read())
    if problems:
        print("\n".join(problems))
        sys.exit(1)
    print("ok   CHANGELOG.md section ## %s" % version)
    print("all release texts pass for %s" % version)


if __name__ == "__main__":
    main(sys.argv[1:])
