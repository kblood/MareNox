#!/usr/bin/env python3
"""The rules printed as one CRC-32: the rules core, its maps and the missions.

The files, in this order (sorted by their path with forward slashes):
  core/*.c, core/*.h (not core/test), core/maps/*.txt, missions/*.toml
Each file adds its path and a newline, then its bytes with CRLF made into LF, so the same files give
the same print on Windows and Linux (and with git's line ends). Nothing else counts.

Usage:
  python tools/rules_print.py                  print the print, e.g. 0x1A2B3C4D
  python tools/rules_print.py --header OUT.h   also write "#define NOX_RULES 0x1A2B3C4D" to OUT.h
"""
import glob
import os
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATTERNS = ("core/*.c", "core/*.h", "core/maps/*.txt", "missions/*.toml")


def files(root):
    """The files that count, as paths with forward slashes, sorted."""
    names = set()
    for pattern in PATTERNS:
        for path in glob.glob(os.path.join(root, *pattern.split("/"))):
            if os.path.isfile(path):
                names.add(os.path.relpath(path, root).replace(os.sep, "/"))
    return sorted(names)


def rules_print(root=ROOT):
    """The CRC-32 (as an unsigned number) of the rules files under root."""
    crc = 0
    for name in files(root):
        with open(os.path.join(root, *name.split("/")), "rb") as f:
            data = f.read()
        crc = zlib.crc32((name + "\n").encode("utf-8"), crc)
        crc = zlib.crc32(data.replace(b"\r\n", b"\n"), crc)
    return crc & 0xFFFFFFFF


def main(argv):
    crc = rules_print()
    text = "0x%08X" % crc
    print(text)
    if "--header" in argv:
        out = argv[argv.index("--header") + 1]
        with open(out, "w", encoding="utf-8", newline="\n") as f:
            f.write("/* Made by tools/rules_print.py: the rules, maps and missions as one CRC-32. Do not edit. */\n")
            f.write("#define NOX_RULES %s\n" % text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
