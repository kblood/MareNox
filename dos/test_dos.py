#!/usr/bin/env python3
"""Tests of dos/dos.c that need no DOS, no Open Watcom and no emulator.

Run: python -m unittest discover -s dos -p "test_*.py"

KeysTable: the keys_table(danish) function of dos/dos.c is taken out of the source as it is, compiled with a C compiler
(clang, or gcc or cc) with the K_* values of pc/pc.h, and run once for the US layout (0) and once for the Danish one
(1). The speed keys must reach the game: hand.c calls speed_up() for '+' and '=', and speed_down() for '-'.
"""
import os
import re
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def find_compiler():
    for name in (os.environ.get("PC_CLANG"), os.environ.get("CC"), "clang", "gcc", "cc"):
        if name:
            path = shutil.which(name)
            if path:
                return path
    return None


def read_text(path):
    with open(path, encoding="ascii") as f:
        return f.read()


class KeysTable(unittest.TestCase):
    def setUp(self):
        self.cc = find_compiler()
        if self.cc is None:
            self.skipTest("no C compiler (clang, gcc or cc) on the path")
        self.dir = tempfile.mkdtemp(prefix="dos-keys-")

    def tearDown(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def keys_table_codes(self, danish=0):
        """key_of[] after keys_table(danish), as a dict: scan code -> value (only the non-zero entries)."""
        source = read_text(os.path.join(HERE, "dos.c"))
        m = re.search(r"^static void keys_table\(int danish\)\n\{.*?^\}\n", source, re.M | re.S)
        self.assertIsNotNone(m, "keys_table(int danish) not found in dos/dos.c")
        consts = re.findall(r"^#define (K_[A-Z]+) (\d+)", read_text(os.path.join(ROOT, "pc", "pc.h")), re.M)
        lines = ["#include <stdio.h>", "#include <stdlib.h>", "#include <string.h>", "typedef unsigned char u8;"]
        lines += ["#define %s %s" % (name, value) for name, value in consts]
        lines += ["static u8 key_of[128];", m.group(0),
                  "int main(int argc, char **argv)", "{", "    int i;", "    keys_table(atoi(argv[1]));",
                  "    for (i = 0; i < 128; i++) printf(\"%d %d\\n\", i, (int)key_of[i]);",
                  "    return 0;", "}"]
        src = os.path.join(self.dir, "keys.c")
        exe = os.path.join(self.dir, "keys.exe")
        with open(src, "w", encoding="ascii") as f:
            f.write("\n".join(lines) + "\n")
        build = subprocess.run([self.cc, "-std=c89", "-Wall", "-Werror", src, "-o", exe],
                               capture_output=True, text=True, timeout=120)
        self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
        run = subprocess.run([exe, str(danish)], capture_output=True, text=True, timeout=60)
        self.assertEqual(run.returncode, 0)
        table = {}
        for line in run.stdout.splitlines():
            code, value = line.split()
            if int(value):
                table[int(code)] = int(value)
        return table

    def test_speed_keys_reach_the_game(self):
        table = self.keys_table_codes(0)
        # hand.c: '+' and '=' speed up, '-' slows down; the main keyboard's minus and equals, and the keypad's minus and plus
        self.assertEqual(table.get(0x0C), ord("-"), "main minus (scan 0x0C)")
        self.assertEqual(table.get(0x0D), ord("="), "main equals (scan 0x0D)")
        self.assertEqual(table.get(0x4A), ord("-"), "keypad minus (scan 0x4A)")
        self.assertEqual(table.get(0x4E), ord("="), "keypad plus (scan 0x4E)")

    def test_danish_speed_keys(self):
        # a Danish keyboard: the '+' key is at 0x0C, the '-' key at 0x35, the acute accent at 0x0D (no speed key)
        table = self.keys_table_codes(1)
        self.assertEqual(table.get(0x0C), ord("+"), "Danish plus (scan 0x0C) speeds up")
        self.assertEqual(table.get(0x35), ord("-"), "Danish minus (scan 0x35) slows down")
        self.assertNotIn(0x0D, table, "the acute accent key does nothing")
        self.assertEqual(table.get(0x4A), ord("-"), "keypad minus (scan 0x4A)")
        self.assertEqual(table.get(0x4E), ord("="), "keypad plus (scan 0x4E)")

    def test_other_keys_unchanged(self):
        for danish in (0, 1):
            self.check_other_keys(self.keys_table_codes(danish))

    def check_other_keys(self, table):
        self.assertEqual(table.get(0x11), ord("W"))
        self.assertEqual(table.get(0x19), ord("P"))
        self.assertEqual(table.get(0x02), ord("1"))
        self.assertEqual(table.get(0x0B), ord("0"))
        self.assertEqual(table.get(0x01), 27)      # K_ESC
        self.assertEqual(table.get(0x39), 32)      # K_SPACE


if __name__ == "__main__":
    unittest.main()
