#!/usr/bin/env python3
"""Test of pc/sdl.c's code_of(): the keys of the war speed reach the game.

Run: python -m unittest discover -s pc/test -p "test_*.py"

code_of() is taken out of pc/sdl.c as it is and compiled with a C compiler (clang, or gcc or cc), with the K_* values
of pc/pc.h and the SDL2 keycodes that matter here (SDL_keycode.h: a key with a character is its character; the keypad
keys are the scan code 86 and 87 with bit 30 set). hand.c calls speed_up() for '+' and '=', speed_down() for '-'.
"""
import os
import re
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

# the SDL2 keycodes with their real values; any other SDLK_ name the function uses gets a distinct dummy value
SDL_VALUES = {
    "PLUS": 0x2B,
    "MINUS": 0x2D,
    "EQUALS": 0x3D,
    "KP_MINUS": 0x40000056,
    "KP_PLUS": 0x40000057,
}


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


class CodeOf(unittest.TestCase):
    def setUp(self):
        self.cc = find_compiler()
        if self.cc is None:
            self.skipTest("no C compiler (clang, gcc or cc) on the path")
        self.dir = tempfile.mkdtemp(prefix="sdl-keys-")

    def tearDown(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def code_of(self, names):
        """code_of() of pc/sdl.c, compiled; returns a dict: SDLK_ name -> the value it maps to."""
        source = read_text(os.path.join(HERE, "..", "sdl.c"))
        m = re.search(r"^static int code_of\(SDL_Keycode k\)\n\{.*?^\}\n", source, re.M | re.S)
        self.assertIsNotNone(m, "code_of() not found in pc/sdl.c")
        used = sorted(set(re.findall(r"SDLK_([A-Z0-9_]+)", m.group(0))) | set(names))
        consts = re.findall(r"^#define (K_[A-Z]+) (\d+)", read_text(os.path.join(ROOT, "pc", "pc.h")), re.M)
        header = ["#include <stdio.h>", "typedef int SDL_Keycode;"]
        header += ["#define %s %s" % (name, value) for name, value in consts]
        for i, name in enumerate(used):
            header.append("#define SDLK_%s ((SDL_Keycode)0x%X)" % (name, SDL_VALUES.get(name, 0x40001000 + i)))
        out = {}
        for name in names:
            src = os.path.join(self.dir, "key_%s.c" % name)
            exe = os.path.join(self.dir, "key_%s.exe" % name)
            with open(src, "w", encoding="ascii") as f:
                f.write("\n".join(header) + "\n" + m.group(0))
                f.write("int main(void)\n{\n    printf(\"%%d\\n\", code_of((SDL_Keycode)SDLK_%s));\n    return 0;\n}\n" % name)
            build = subprocess.run([self.cc, "-std=c89", "-Wall", "-Werror", src, "-o", exe],
                                   capture_output=True, text=True, timeout=120)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            run = subprocess.run([exe], capture_output=True, text=True, timeout=60)
            self.assertEqual(run.returncode, 0)
            out[name] = int(run.stdout.strip())
        return out

    def test_speed_keys(self):
        got = self.code_of(["PLUS", "MINUS", "EQUALS", "KP_MINUS", "KP_PLUS"])
        self.assertEqual(got["PLUS"], ord("+"))
        self.assertEqual(got["MINUS"], ord("-"))
        self.assertEqual(got["KP_MINUS"], ord("-"))
        self.assertEqual(got["EQUALS"], ord("="))
        self.assertEqual(got["KP_PLUS"], ord("+"))   # sdl.c: the keypad plus is '+', hand.c speeds up on it too

    def test_other_keys(self):
        got = self.code_of(["ESCAPE", "SPACE", "TAB"])
        self.assertEqual(got["ESCAPE"], 27)
        self.assertEqual(got["SPACE"], 32)
        self.assertEqual(got["TAB"], 9)


if __name__ == "__main__":
    unittest.main()
