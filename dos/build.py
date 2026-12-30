#!/usr/bin/env python3
"""Builds the DOS programs of dos/ with Open Watcom v2 (C89 core, 32-bit, DOS/32A extender).

Usage: python dos/build.py [bench | game]     the default is bench
  bench   the core's bench as three DOS programs and their host reference (see docs/DOS.md)
  game    MARENOX.EXE and MARENOX.DAT in dos/built/, and marenox-dos.zip (for a MiSTer ao486: docs/DOS.md)
Needs WATCOM_ROOT: the folder of an Open Watcom v2 snapshot (tar of the dated release 2026-12-05-Build, see docs/DOS.md).
On Windows the binnt tools are used, on Linux binl64. Output: dos/built/.

The game is the PC's parts (pc/*.c) with dos/dos.c as its platform. Until pc/game.c exists the game is
pc/test/ground.c (and pc/test/quiet.c for the sound that is not there yet), as pc/build.py test ground does.
The data file is made first by pc/words.py and pc/pack.py (Python with numpy and Pillow, as pack needs).
Nothing here runs a program.
"""
import os
import re
import shutil
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(HERE, "built")
CORE = os.path.join(ROOT, "core")
PC = os.path.join(ROOT, "pc")
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables".split()]
CORE_GAME = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables mission save link".split()]
# the engine of a war (net/, docs/MULTIPLAYER.md), with the same sizes as on the PC
NET_GAME = [os.path.join(ROOT, "net", "net.c")]
DOS_NET = ["-DNOX_LINK", "-DPC_NET_SUMS=50"]   # sums every 50 steps as the Amiga and DOS do
PARTS = {0: 300, 1: 300, 2: 1500}  # ticks, as in core/test/run.py

# the licence texts in the DOS zip's licences/ folder, under 8.3 names (a DOS unzip stores only those):
# Open Watcom (OW public licence) and the DOS/32A extender (its BSD-style licence) from dos/licences/, and the
# repository's own two from the root. dos/README.TXT names the four.
LICENCES = [
    (os.path.join(HERE, "licences", "OPEN-WATCOM-LICENSE.txt"), "WATCOM.TXT"),
    (os.path.join(HERE, "licences", "DOS32A-LICENSE.txt"), "DOS32A.TXT"),
    (os.path.join(ROOT, "LICENSE-MIT"), "MIT.TXT"),
    (os.path.join(ROOT, "LICENSE-APACHE"), "APACHE.TXT"),
]

# Watcom flags: flat 32-bit code for 486 and later, DOS/32A extender (BSD licence, see docs/DOS.md)
WATCOM_FLAGS = ["-bt=dos", "-l=dos32a", "-4r", "-ox", "-zq", "-w3", "-wcd=202", "-za"]  # 202: maps.h keeps unused maps


def watcom_env(root):
    root = os.path.normpath(os.path.abspath(root))
    win = sys.platform == "win32"
    bins = [os.path.join(root, "binnt" if win else "binl64"), os.path.join(root, "binw")]
    env = dict(os.environ)
    env["WATCOM"] = root
    env["INCLUDE"] = os.pathsep.join([os.path.join(root, "h"), os.path.join(root, "h", "nt")])
    env["PATH"] = os.pathsep.join(bins + [env.get("PATH", "")])
    # the driver is named by full path: CreateProcess looks in the parent's PATH, not in env
    return env, os.path.join(bins[0], "wcl386.exe" if win else "wcl386")


def run(cmd, cwd=None, env=None):
    print("$ " + " ".join(cmd), flush=True)
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, timeout=600)
    text = r.stdout + r.stderr
    if r.returncode:
        raise SystemExit("failed (%d):\n%s" % (r.returncode, text))
    return text


def build_dos_bench(root):
    env, tool = watcom_env(root)
    exes = []
    for part, ticks in PARTS.items():
        name = "bench%d" % part
        opts = ["-DPART=%d" % part, "-DTICKS=%d" % ticks]
        text = run([tool] + WATCOM_FLAGS + opts + ["-fe=" + os.path.join(OUT, name + ".exe"),
                    os.path.join(HERE, "bench.c")] + SRC, cwd=OUT, env=env)
        if text.strip():
            print(text.strip())
        if "Error" in text:
            raise SystemExit("Watcom reported an error for " + name)
        exes.append(name + ".exe")
    return exes


WARS = os.path.join(ROOT, "core", "test", "wars")


def rules_print_value():
    """the fingerprint of the rules (tools/rules_print.py), as the journals carry it"""
    import importlib.util
    spec = importlib.util.spec_from_file_location("rules_print", os.path.join(ROOT, "tools", "rules_print.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod.rules_print(ROOT)


def build_dos_wars(root):
    """WARPLAY.EXE: the recorded wars (core/test/wars/*.war) played by the DOS build of the core: play.c and war.c as on the PC, with
    the core's orders (link.c), the 32-bit sums (save.c) and the missions (mission.c). dos/run.py wars plays them in DOSBox-X."""
    env, tool = watcom_env(root)
    exe = os.path.join(OUT, "WARPLAY.EXE")
    text = run([tool] + WATCOM_FLAGS + ["-DNOX_LINK", "-DNOX_SAVE", "-DNOX_MISSIONS", "-DWAR_RULES=0x%08XUL" % rules_print_value(),
                "-fe=" + exe, os.path.join(WARS, "play.c"), os.path.join(WARS, "war.c")] + CORE_GAME, cwd=OUT, env=env)
    if text.strip():
        print(text.strip())
    if "Error" in text:
        raise SystemExit("Watcom reported an error for WARPLAY")
    return [exe]


def build_host_bench():
    cc = os.environ.get("CC") or next((c for c in ("clang", "gcc", "cc") if shutil.which(c)), None)
    if cc is None:
        raise SystemExit("no C compiler for the host reference")
    exes = []
    for part, ticks in PARTS.items():
        name = "host%d" % part
        exe = os.path.join(OUT, name + (".exe" if sys.platform == "win32" else ""))
        run([cc, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2",
             "-DPART=%d" % part, "-DTICKS=%d" % ticks, os.path.join(CORE, "test", "bench.c"),
             *SRC, "-o", exe])
        exes.append(os.path.basename(exe))
    return exes


def make_data():
    """pc/words.py and pc/pack.py, then the data file next to the program."""
    for script in ("words.py", "pack.py"):
        run([sys.executable, os.path.join(PC, script)], cwd=ROOT)
    shutil.copyfile(os.path.join(PC, "built", "MARENOX.DAT"), os.path.join(OUT, "MARENOX.DAT"))


def game_sources():
    """The PC's parts that exist, the stand-ins for the rest, and the DOS platform."""
    have = [n for n in ("view", "hand", "snd", "story", "game", "saves") if os.path.exists(os.path.join(PC, n + ".c"))]
    srcs = CORE_GAME + NET_GAME + [os.path.join(PC, "base.c")] + [os.path.join(PC, n + ".c") for n in have]
    if "game" not in have:
        srcs.append(os.path.join(PC, "test", "ground.c"))
    if "snd" not in have:
        srcs.append(os.path.join(PC, "test", "quiet.c"))
    srcs.append(os.path.join(HERE, "dos.c"))
    return srcs


def build_game(root):
    env, tool = watcom_env(root)
    exe = os.path.join(OUT, "MARENOX.EXE")
    make_data()
    # pc/*.c say #include "pc.h" from their own folder, as clang finds it with -I pc: Watcom needs the same path
    text = run([tool] + WATCOM_FLAGS + ["-DNOX_MISSIONS", "-DNOX_SAVE"] + DOS_NET + ["-i=" + PC, "-fe=" + exe, "-fm"] + game_sources(), cwd=OUT, env=env)
    if text.strip():
        print(text.strip())
    if "Error" in text or not os.path.exists(exe):
        raise SystemExit("Watcom reported an error for MARENOX.EXE")
    readme = os.path.join(HERE, "README.TXT")
    zip_path = os.path.join(OUT, "marenox-dos.zip")
    # the licence texts of the tools in the program (docs/DOS.md): the zip must not go out without them
    for path, name in LICENCES:
        if not os.path.isfile(path):
            raise SystemExit("missing licence text for the zip: " + path)
        if not re.fullmatch(r"[A-Z0-9]{1,8}\.[A-Z0-9]{1,3}", name):
            raise SystemExit("not an 8.3 name: " + name)
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as z:
        z.write(exe, "MARENOX.EXE")
        z.write(os.path.join(OUT, "MARENOX.DAT"), "MARENOX.DAT")
        z.write(readme, "README.TXT")
        for path, name in LICENCES:
            z.write(path, "licences/" + name)
    # the map file (-fm) lists the segments: the program's code and static data, for docs/DOS.md (memory)
    print("built: MARENOX.EXE %d bytes, MARENOX.DAT %d bytes, %s" % (
        os.path.getsize(exe), os.path.getsize(os.path.join(OUT, "MARENOX.DAT")), os.path.basename(zip_path)))
    return ["MARENOX.EXE", "MARENOX.DAT", "marenox-dos.zip"]


def main(argv):
    os.makedirs(OUT, exist_ok=True)
    root = os.environ.get("WATCOM_ROOT")
    if not root:
        raise SystemExit("set WATCOM_ROOT to the Open Watcom v2 folder")
    what = argv[0] if argv else "bench"
    if what == "bench":
        dos = build_dos_bench(root)
        host = build_host_bench()
        print("built:", ", ".join(dos + host))
    elif what == "game":
        print("built:", ", ".join(build_game(root)))
    elif what == "wars":
        print("built:", ", ".join(build_dos_wars(root)))
    else:
        raise SystemExit("unknown part %r: bench, game or wars" % what)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
