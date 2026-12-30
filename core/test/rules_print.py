"""Test of tools/rules_print.py: the print is the same on every run, does not depend on line ends, and changes with a name, a byte or a file.

Usage: python core/test/rules_print.py    exit 0 when all checks hold
"""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
TOOL = os.path.join(ROOT, "tools", "rules_print.py")
sys.path.insert(0, os.path.dirname(TOOL))
import rules_print  # noqa: E402

WORK = os.path.join(ROOT, "core", "built", "rules_print")


def copy_tree(dst, crlf):
    """The files the print counts, copied under dst; crlf: write them with CRLF line ends."""
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    for name in rules_print.files(ROOT):
        src = os.path.join(ROOT, *name.split("/"))
        out = os.path.join(dst, *name.split("/"))
        os.makedirs(os.path.dirname(out), exist_ok=True)
        with open(src, "rb") as f:
            data = f.read().replace(b"\r\n", b"\n")
        if crlf:
            data = data.replace(b"\n", b"\r\n")
        with open(out, "wb") as f:
            f.write(data)


def check(ok, text, bad):
    print(("ok   " if ok else "FAIL ") + text)
    if not ok:
        bad.append(text)


def main():
    bad = []
    first = rules_print.rules_print(ROOT)
    check(rules_print.rules_print(ROOT) == first, "the print is the same on a second run", bad)
    check(len(rules_print.files(ROOT)) >= 40, "the print counts the core, its maps and the missions (%d files)" % len(rules_print.files(ROOT)), bad)
    check(not any("/test/" in n or n.startswith("core/built") for n in rules_print.files(ROOT)), "tests and built files are not counted", bad)

    lf = os.path.join(WORK, "lf")
    crlf = os.path.join(WORK, "crlf")
    copy_tree(lf, crlf=False)
    copy_tree(crlf, crlf=True)
    a = rules_print.rules_print(lf)
    b = rules_print.rules_print(crlf)
    check(a == b, "CRLF and LF line ends give the same print (0x%08X, 0x%08X)" % (a, b), bad)

    one = os.path.join(lf, "core", "nox.c")
    with open(one, "ab") as f:
        f.write(b"\n/* one more byte */\n")
    check(rules_print.rules_print(lf) != a, "one more line in core/nox.c changes the print", bad)

    copy_tree(lf, crlf=False)
    os.rename(os.path.join(lf, "core", "fight.c"), os.path.join(lf, "core", "fight2.c"))
    check(rules_print.rules_print(lf) != a, "a renamed file changes the print (its name counts)", bad)

    copy_tree(lf, crlf=False)
    mission = os.path.join(lf, "missions")
    names = sorted(os.listdir(mission))
    toml = [n for n in names if n.endswith(".toml")]
    with open(os.path.join(mission, toml[0]), "ab") as f:
        f.write(b"# changed\n")
    check(rules_print.rules_print(lf) != a, "a changed mission file changes the print", bad)

    out = os.path.join(WORK, "rules.h")
    res = subprocess.run([sys.executable, TOOL, "--header", out], stdout=subprocess.PIPE, universal_newlines=True)
    text = open(out, encoding="utf-8").read() if os.path.exists(out) else ""
    m = re.search(r"^#define NOX_RULES (0x[0-9A-F]{8})$", text, re.M)
    check(res.returncode == 0 and m is not None and m.group(1) == "0x%08X" % first,
          "--header writes #define NOX_RULES with the same print as the tool prints", bad)

    print("rules print: %s" % ("all checks hold" if not bad else "%d FAILED" % len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
