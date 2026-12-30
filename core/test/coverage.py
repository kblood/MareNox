"""Every variable of core/*.c is saved, or it is named below with the reason it is not.

How: each core file is compiled to an object (with the save and link switches), the test program
prints where every saved item lies (save_list), and the linker map gives the address of every
variable of each object. A variable that starts inside no saved item and is not in EXCEPT fails.
The map is read in the Windows (lld-link /MAP) format; elsewhere the test says it did not run.
Run: python core/test/coverage.py   (exit 0: all covered; prints the uncovered ones otherwise)
"""
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(HERE)
OUT = os.path.join(CORE, "built", "cov")
CLANG = os.environ.get("CC") or "C:/Program Files/LLVM/bin/clang.exe"
FLAGS = ["-std=c89", "-O0", "-DNOX_SAVE", "-DNOX_MISSIONS", "-DNOX_LINK", "-I" + CORE]

# Variables that are not saved, with the reason. Key: "file.c:name".
EXCEPT = {
    "nox.c:ck1": "scratch of nox_checksum: set at the start of each call",
    "nox.c:ck2": "scratch of nox_checksum: set at the start of each call",
    "save.c:ck1": "scratch of the save check: set at the start of each save or load",
    "save.c:ck2": "scratch of the save check: set at the start of each save or load",
    "save.c:total": "bytes written so far by one save; reset at each save",
    "save.c:s_put": "the caller's byte writer for a save; not game state",
    "save.c:s_get": "the caller's byte reader for a load; not game state",
    "save.c:fault": "the result of the last save or load (a code of save.h); not game state",
    "save.c:s32_a": "scratch of nox_checksum32: set at the start of each call",
    "save.c:s32_b": "scratch of nox_checksum32: set at the start of each call",
    "save.c:empty_war.plain": "the ground of the fault war: a map buffer nox_start reads, the war keeps its own copy",
    "ai.c:plan_next.have": "scratch of plan_next: cleared at each call before it is read",
    "mission.c:m_nr": "the number the caller gave for this mission (save.h); not part of the war",
    "mission.c:m_keep": "set to 1 only while nox_mission calls nox_start, then 0 again; at rest it is always 0",
    "mission.c:m_all": "the pointer to the mission data the caller gave; the data is read, not state",
}

MAP_LINE = re.compile(r"^\s*(\d+):([0-9a-fA-F]+)\s+(\S+)\s+([0-9a-fA-F]{16})\s+(?:\S+\s+)?(\S+\.o)\s*$")
CODE_SECTION = "1"              # lld-link: the first section is the code (.text); the rest hold data
SECTION = re.compile(r"^\s*(\d+):([0-9a-fA-F]+)\s+([0-9a-fA-F]+)H\s+(\S+)")   # index:start length name


def run(cmd):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    return p.returncode, p.stdout


def main():
    os.makedirs(OUT, exist_ok=True)
    srcs = sorted(f for f in glob.glob(os.path.join(CORE, "*.c")))
    objs = []
    for src in srcs:
        obj = os.path.join(OUT, os.path.basename(src)[:-2] + ".o")
        code, text = run([CLANG, "-c", *FLAGS, src, "-o", obj])
        if code:
            print("coverage: compile failed for %s\n%s" % (src, text))
            return 1
        objs.append(obj)
    main_obj = os.path.join(OUT, "coverage_main.o")
    code, text = run([CLANG, "-c", *FLAGS, os.path.join(HERE, "coverage.c"), "-o", main_obj])
    if code:
        print("coverage: compile failed for coverage.c\n" + text)
        return 1
    exe = os.path.join(OUT, "coverage.exe")
    mapf = os.path.join(OUT, "coverage.map")
    # /DYNAMICBASE:NO: the program loads where the map says, so the addresses of the items match the map.
    code, text = run([CLANG, *objs, main_obj, "-o", exe, "-Wl,/MAP:" + mapf, "-Wl,/DYNAMICBASE:NO"])
    if code or not os.path.exists(mapf):
        print("coverage: did not link (no map file to read)\n" + text)
        return 1
    code, out = run([exe])
    items = []
    for line in out.splitlines():
        if line.startswith("ITEM "):
            _, a, n = line.split()
            items.append((int(a.lower().replace("0x", ""), 16), int(n)))
    if not items:
        print("coverage: the save list is empty")
        return 1

    # The map: symbol, address, object. Variables are the data symbols of each core object.
    syms = []
    sections = []                            # (index, start, length, name)
    with open(mapf, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    for line in lines:
        sec = SECTION.match(line)
        if sec:
            sections.append((int(sec.group(1)), int(sec.group(2), 16), int(sec.group(3), 16), sec.group(4)))
    for line in lines:
        m = MAP_LINE.match(line)
        if not m or int(m.group(1)) == int(CODE_SECTION):
            continue
        idx, off = int(m.group(1)), int(m.group(2), 16)
        where = [name for i, st, ln, name in sections if i == idx and st <= off < st + ln]
        if where and where[0].startswith(".rdata"):
            continue                         # read-only data: a const table, it does not change in a war
        syms.append((m.group(5), m.group(3), int(m.group(4), 16)))
    if not syms:
        print("coverage: the map is not in the expected format; not run")
        return 1

    saved = lambda a: any(s <= a < s + n for s, n in items)
    # The data symbols: in the map every object's variables are in its .o file name.
    seen = 0
    missing = []
    names_seen = set()
    for obj_path, name, addr in syms:
        obj = os.path.basename(obj_path)
        src = obj[:-2] + ".c"
        if not os.path.exists(os.path.join(CORE, src)) or name.startswith((".", "@")):
            continue
        if name.startswith("_") or name in ("main",):
            continue
        key = src + ":" + name
        if key in names_seen:
            continue
        names_seen.add(key)
        seen += 1
        if saved(addr) or key in EXCEPT:
            continue
        missing.append(key)
    print("coverage: %d symbols of the core, %d saved items" % (seen, len(items)))
    for key in missing:
        print("  not saved, not in EXCEPT: " + key)
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
