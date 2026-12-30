#!/usr/bin/env python3
"""Journals of a war (net/net.h, "the journal"): reads and writes them, and records the wars in core/test/wars/.

  python tools/war_file.py show FILE                 the records of a journal, one per line
  python tools/war_file.py mos [NAME ...]            the first 100 steps of two recorded wars on the 6502 (llvm-mos's simulator, MOS_BIN)
  python tools/war_file.py long [NAME ...]           two wars of 60 minutes with a person's rate of orders from both slots, made and played (BUILT/long)
  python tools/war_file.py record [NAME ...]         builds core/test/wars/rec.c, plays the recorded wars and writes
                                                     core/test/wars/NAME.war and NAME.sums (the checksums every 10 steps, as play prints them)

A journal is the 8 bytes "NOXJRNL1", the rules' fingerprint 4 (tools/rules_print.py, little end first), then records: 1 start (length 2,
the 18 start bytes), 2 bundle (seat, length 2, the body: step 4, flags 1, [step 4 and sum 4 when flags bit 1], orders length 2, orders),
3 progress (count 1, 4 for each seat), 4 end, 5 sum (step 4, the 32-bit sum 4, seat 1; taken where the checksums are: step 0, 10, 20 ...),
6 closed. The orders are the bytes of core/link.h.
The recorder gives its orders through core/link.c (link_do) and writes each one it gave as a line on stderr; a computer taking a slot
is order 12, the computer's own orders are not written (the replay makes them the same way). A line the core refuses makes no journal.
The step of an order is the number of steps run when it was given: the core carries it out before the next tick (core/test/wars/war.c).
"""
import argparse
import importlib.util
import os
import re
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WARS = ROOT / "core" / "test" / "wars"
BUILT = ROOT / "core" / "built" / "wars"
MAGIC = b"NOXJRNL1"
START_BYTES = 18
NOX_UPS = 40                              # units a side (core/nox.h)
NOX_BPS = 24                              # buildings a side
ORDER_BYTES = [6, 8, 8, 8, 4, 4, 5, 5, 2, 2, 1, 2, 3, 3, 6]   # core/link.h, "bytes in all"
CLANG = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe" if os.name == "nt" else "clang")
CORE_SRC = ["nox", "see", "way", "move", "fight", "work", "ai", "tables", "link", "save", "mission"]   # link and save: the orders, the 32-bit sums; mission: the missions
# the core is built with these for the war programs: the orders (link.c), the 32-bit sums (save.c), the missions (mission.c)
CORE_FLAGS = ["-DNOX_LINK", "-DNOX_SAVE", "-DNOX_MISSIONS"]
ZIG = "E:/Devstuff/GameDev/MareNox-tools/zig/ziglang/zig.exe"     # the same compiler web/build.py uses for WebAssembly (zig cc)
if os.path.exists(ZIG):
    WASM_CLANG = [ZIG, "cc", "--target=wasm32-freestanding"]
elif os.environ.get("WASM_CLANG"):             # CI: clang with its wasm32 target and wasm-ld
    WASM_CLANG = [os.environ["WASM_CLANG"], "--target=wasm32"]
else:
    WASM_CLANG = None                           # no WebAssembly compiler: the record skips the wasm check
NODE = os.environ.get("NODE", "node")

# The recorded wars: name, map (core/test/game.c's number), side of slot 0, side of slot 1 (0 Quorum, 1 Mandate, 2 Remnant), seed,
# steps, computer (-1 nobody: both sides are people; 0 or 1 the slot the computer takes; 2 both). One war per map of each pair of sides
# on two maps, and the computer's wars: one side or both sides computer, so the replay must make the computer's orders the same way.
WAR_SPECS = [
    ("qm-open", 0, 0, 1, 3, 1500, -1),
    ("qm-strait", 2, 0, 1, 5, 1500, -1),
    ("qr-open", 0, 0, 2, 7, 1500, -1),
    ("qr-strait", 2, 0, 2, 9, 1500, -1),
    ("mr-open", 0, 1, 2, 11, 1500, -1),
    ("mr-strait", 2, 1, 2, 13, 1500, -1),
    ("qm-open-c1", 0, 0, 1, 15, 1500, 1),
    ("mr-strait-c0", 2, 1, 2, 17, 1500, 0),
    ("qr-open-cb", 0, 0, 2, 19, 1500, 2),
]
EVERY = 40                                # the recorder's orders: every 40 steps

# The recorded missions: one of each side, played to its end by a made-up person (core/test/person.c, built with -DNOX_REC: its orders go
# through link_do and are written down). name, mission number (missions/ order: Quorum 1-6, Mandate 1-6, Remnant 1-6), the person's kind
# (0 beginner, 1 ordinary, 2 good) and level of the computer (0 easy, 1 normal, 2 hard), the person's seed, the side of the person, the
# side of the computer, the limit in steps. The journal's start has the mission's number and the seed nox_mission gets (person.c).
MISSION_SPECS = [
    ("msn-quorum-5", 4, 1, 1, 3, 0, 1, 20000),
    ("msn-mandate-5", 10, 1, 1, 5, 1, 0, 20000),
    ("msn-remnant-3", 14, 1, 1, 7, 2, 1, 20000),
]
NET_WAR_MISSION_ALONE = 4                 # net/net.h: a mission with one seat (the war byte of the start)

# The long wars (tools/war_file.py long): two wars of 60 minutes (36 000 steps) with a made-up person's rate of orders from both slots
# (core/test/wars/rate.c). Not kept in the repository: made in CI, played natively (-O0, -O2) and as WebAssembly, and compared with the
# recorder's own checksums. name, map, side of slot 0, side of slot 1, seed, steps.
LONG_SPECS = [
    ("long-open", 0, 0, 1, 21, 36000),
    ("long-strait", 2, 1, 2, 22, 36000),
]


def rules_print():
    """the fingerprint of the rules (tools/rules_print.py): the journal's, and the programs' WAR_RULES"""
    spec = importlib.util.spec_from_file_location("rules_print", ROOT / "tools" / "rules_print.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod.rules_print(str(ROOT))


def start_bytes(seed, front, map_no, side0, side1, war=0, level=1, pace=10, sums=10):
    """the 18 start bytes (net/net.h, struct net_start), slot 0 is seat 0 and slot 1 is seat 1"""
    s = bytearray(START_BYTES)
    s[0] = 0                              # flags: the relay draws nothing
    s[1:3] = struct.pack("<H", seed)
    s[7] = pace
    s[8] = war
    s[9] = map_no
    s[10] = side0
    s[11] = side1
    s[12] = 0
    s[13] = 1
    s[14] = level
    s[15] = front
    s[16] = sums
    s[17] = 0
    return bytes(s)


def record_bytes(kind, body):
    return bytes([kind]) + struct.pack("<H", len(body)) + body


def bundle_body(step, orders):
    return struct.pack("<I", step) + bytes([0]) + struct.pack("<H", len(orders)) + orders


def write_journal(start, bundles, steps, sums, fingerprint):
    """bundles: a list of (step, seat, orders bytes) in step order; steps: the steps the war ran (a progress record, then the end);
    sums: (step, 32-bit sum) for the sum records, written before the end record"""
    out = bytearray(MAGIC + struct.pack("<I", fingerprint))
    out += record_bytes(1, start)
    for step, seat, orders in bundles:
        body = bundle_body(step, orders)
        out += bytes([2, seat]) + struct.pack("<H", len(body)) + body
    out += bytes([3, 2]) + struct.pack("<II", steps, steps)
    for step, value in sums:
        out += bytes([5]) + struct.pack("<II", step, value) + bytes([0])
    out += bytes([4])
    return bytes(out)


def read_journal(data):
    """the records of a journal as a list of (type, fields); raises ValueError on a broken one"""
    return read_journal_at(data)[0]


def read_journal_at(data):
    """(records, offset of the end record or of the last byte): the end is where the sums of add_sum32 go"""
    if data[:8] != MAGIC or len(data) < 12:
        raise ValueError("not a journal")
    p = 12
    recs = []
    end = len(data)
    while p < len(data):
        t = data[p]
        if t == 1:
            n = struct.unpack_from("<H", data, p + 1)[0]
            recs.append(("start", data[p + 3:p + 3 + n]))
            p += 3 + n
        elif t == 2:
            seat = data[p + 1]
            n = struct.unpack_from("<H", data, p + 2)[0]
            body = data[p + 4:p + 4 + n]
            step = struct.unpack_from("<I", body, 0)[0]
            k = 13 if body[4] & 2 else 5
            olen = struct.unpack_from("<H", body, k)[0]
            if k + 2 + olen != n:
                raise ValueError("bundle at %d: its length is wrong" % p)
            recs.append(("bundle", seat, step, body[k + 2:]))
            p += 4 + n
        elif t == 3:
            count = data[p + 1]
            steps = [struct.unpack_from("<I", data, p + 2 + 4 * i)[0] for i in range(count)]
            recs.append(("progress", steps))
            p += 2 + 4 * count
        elif t == 4:
            recs.append(("end",))
            end = p
            p += 1
        elif t == 5:
            recs.append(("sum", struct.unpack_from("<I", data, p + 1)[0], struct.unpack_from("<I", data, p + 5)[0], data[p + 9]))
            p += 10
        elif t == 6:
            recs.append(("closed", data[p + 1], struct.unpack_from("<I", data, p + 2)[0]))
            p += 6
        else:
            raise ValueError("record %d at %d is not known" % (t, p))
    return recs, end


def read_journal_fingerprint(data):
    return struct.unpack_from("<I", data, 8)[0]


def link_lines(lines):
    """the recorder's lines: the orders it gave (tick, slot, bytes), the 32-bit sums (tick, sum), the refused ones and the end"""
    orders, sums, refused, end = [], [], [], None
    for ln in lines:
        m = re.match(r"^link tick (\d+) slot (\d) hex ([0-9a-f]*)$", ln.strip())
        if m:
            orders.append((int(m.group(1)), int(m.group(2)), bytes.fromhex(m.group(3))))
            continue
        m = re.match(r"^sum32 tick (\d+) hex ([0-9a-f]+)$", ln.strip())
        if m:
            sums.append((int(m.group(1)), int(m.group(2), 16)))
            continue
        m = re.match(r"^refused tick (\d+) slot (\d)$", ln.strip())
        if m:
            refused.append((int(m.group(1)), int(m.group(2))))
            continue
        m = re.match(r"^end tick (\d+) winner (\d+)$", ln.strip())
        if m:
            end = (int(m.group(1)), int(m.group(2)))
    return orders, sums, refused, end


def orders_to_bundles(orders):
    """the orders in the order they were given, as journal bundles: orders of one seat in one step share a bundle"""
    bundles = []
    for tick, seat, data in orders:
        if bundles and bundles[-1][0] == tick and bundles[-1][1] == seat:
            bundles[-1] = (tick, seat, bundles[-1][2] + data)
        else:
            bundles.append((tick, seat, data))
    return bundles


def show(path):
    for rec in read_journal(Path(path).read_bytes()):
        if rec[0] == "bundle":
            print("bundle seat %d step %d orders %s" % (rec[1], rec[2], rec[3].hex()))
        else:
            print(" ".join(str(x) for x in rec))


def core_sources():
    return [ROOT / "core" / f"{n}.c" for n in CORE_SRC]


def war_flags():
    """the defines of every war program: the core's, and the rules' fingerprint the journals are checked against"""
    return CORE_FLAGS + ["-DWAR_RULES=0x%08XUL" % rules_print()]


def build_person():
    """core/test/person.c as the mission recorder: its orders through link_do, written to stderr (core/test/rec_person.h)"""
    BUILT.mkdir(parents=True, exist_ok=True)
    exe = BUILT / ("person-rec.exe" if os.name == "nt" else "person-rec")
    src = [WARS.parent / "person.c"]
    subprocess.run([CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-DNOX_REC", "-D_CRT_SECURE_NO_WARNINGS",
                    *CORE_FLAGS, *map(str, src + core_sources()), "-o", str(exe)], check=True)
    return exe


def build_rate():
    """core/test/wars/rate.c: the long wars' recorder (a person's rate of orders from both slots)"""
    BUILT.mkdir(parents=True, exist_ok=True)
    exe = BUILT / ("rate.exe" if os.name == "nt" else "rate")
    src = [WARS / "rate.c", WARS / "war.c"]
    subprocess.run([CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", *war_flags(),
                    *map(str, src + core_sources()), "-o", str(exe)], check=True)
    return exe


def long_wars(names):
    """the long wars: recorded, played as in record() (natively at -O0 and -O2 and as WebAssembly), and the time of each play is printed.
    The journals and their sums are made in BUILT/long, not in the repository."""
    rate = build_rate()
    play0 = build_play("-O0")
    play2 = build_play("-O2")
    wasm = build_wasm() if WASM_CLANG and NODE else None
    fingerprint = rules_print()
    out = BUILT / "long"
    out.mkdir(parents=True, exist_ok=True)
    ok = True
    for name, map_no, side0, side1, seed, steps in LONG_SPECS:
        if names and name not in names:
            continue
        front = (seed * 7) % 44
        t0 = time.perf_counter()
        r = subprocess.run([str(rate), str(map_no), str(side0), str(side1), str(seed), str(front), str(steps)],
                           capture_output=True, text=True)
        t_rec = time.perf_counter() - t0
        if r.returncode:
            raise SystemExit("%s: the recorder failed: %s" % (name, r.stderr))
        orders, sums, refused, end = link_lines(r.stderr.splitlines())
        if refused or end is None:
            raise SystemExit("%s: %d orders refused, or no end: no journal is made" % (name, len(refused)))
        start = start_bytes(seed, front, map_no, side0, side1)
        bundles = orders_to_bundles(orders)
        war = out / f"{name}.war"
        war.write_bytes(write_journal(start, bundles, end[0], sums, fingerprint))
        (out / f"{name}.sums").write_text(r.stdout, encoding="ascii")
        per_slot = [sum(1 for o in orders if o[1] == k) for k in (0, 1)]
        if end[0] != steps or not all(per_slot):
            raise SystemExit("%s: the war must run %d steps with orders from both slots (it ran %d, orders %s)" % (
                name, steps, end[0], per_slot))
        print("%-12s recorded in %.2f s: %d steps, winner %d, orders %d (slot 0: %d, slot 1: %d), sums32 %d, journal %d bytes" % (
            name, t_rec, end[0], end[1], len(orders), per_slot[0], per_slot[1], len(sums), war.stat().st_size))
        same = True
        for label, exe in (("-O0", play0), ("-O2", play2)):
            t0 = time.perf_counter()
            text = run_lines([str(exe), str(war)]).decode("ascii").replace("\r\n", "\n")
            print("    play %s: %.2f s, same as the recorder: %s" % (label, time.perf_counter() - t0, "yes" if text == r.stdout else "NO"))
            same = same and text == r.stdout
        if wasm:
            t0 = time.perf_counter()
            js = run_lines([NODE, str(WARS / "play.js"), str(wasm), str(war)]).decode("ascii")
            print("    play WebAssembly: %.2f s, same as the recorder: %s" % (time.perf_counter() - t0, "yes" if js == r.stdout else "NO"))
            same = same and js == r.stdout
        ok = ok and same
    return 0 if ok else 1


# The 6502 (llvm-mos's simulator, as core/test/run.py runs the rules): the first MOS_STEPS steps of two recorded wars are played by the
# core's orders (core/test/wars/play6502.c, -DNOX_LINK, no 32-bit sums, no missions), and the 16-bit checksums must be those of the .sums.
MOS_SPECS = ["qm-open", "mr-strait"]
MOS_STEPS = 100            # 300 took more than 40 minutes for mr-strait in mos-sim (qm-open: all 31 checksums equal at 300)
MOS_CORE = ["nox", "see", "way", "move", "fight", "work", "ai", "tables", "link"]


def mos_tool(name):
    """a tool of llvm-mos: MOS_BIN (default the one on this PC), its .exe on Windows"""
    bin_dir = os.environ.get("MOS_BIN", "E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin")
    return os.path.join(bin_dir, name + (".exe" if os.name == "nt" else ""))


def mos_check(names):
    """the two journals on the 6502: each is built with its own header (the journal's bytes), run in the simulator, and its
    "step S sum XXXX won W" lines up to MOS_STEPS must be the recorder's own (the .sums file)"""
    ok = True
    out = BUILT / "mos"
    for name in MOS_SPECS:
        if names and name not in names:
            continue
        d = out / name
        d.mkdir(parents=True, exist_ok=True)
        data = (WARS / f"{name}.war").read_bytes()
        body = ", ".join("0x%02x" % b for b in data)
        (d / "journal6502.h").write_text("static const unsigned char JOURNAL[] = {%s};\n#define JOURNAL_LEN %d\n" % (body, len(data)),
                                       encoding="ascii")
        sim = d / (name + ".sim")
        subprocess.run([mos_tool("clang"), "--config=mos-sim.cfg", "-Os", "-DNOX_LINK", "-DPLAY_STEPS=%d" % MOS_STEPS,
                        "-I" + str(d), "-I" + str(WARS), str(WARS / "play6502.c"),
                        *[str(ROOT / "core" / (n + ".c")) for n in MOS_CORE], "-o", str(sim)], check=True)
        r = subprocess.run([mos_tool("mos-sim"), str(sim)], capture_output=True, text=True, timeout=2400)
        got = [ln.strip() for ln in r.stdout.splitlines() if ln.startswith("step ")]
        want = [ln.strip() for ln in (WARS / f"{name}.sums").read_text(encoding="ascii").splitlines()
                if ln.startswith("step ") and int(ln.split()[1]) <= MOS_STEPS]
        same = r.returncode == 0 and got == want and len(want) > 1
        ok = ok and same
        print("%-10s 6502: %d checksums up to step %d, the same as the recorder: %s (simulator exit %d)" % (
            name, len(got), MOS_STEPS, "yes" if same else "NO", r.returncode))
        if not same:
            print("  got  " + " | ".join(got[:4]) + " ...\n  want " + " | ".join(want[:4]) + " ...")
    return 0 if ok else 1


def build_rec():
    BUILT.mkdir(parents=True, exist_ok=True)
    exe = BUILT / ("rec.exe" if os.name == "nt" else "rec")
    src = [WARS / "rec.c", WARS / "war.c"]
    subprocess.run([CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", *war_flags(),
                    *map(str, src + core_sources()), "-o", str(exe)], check=True)
    return exe


def build_play(opt):
    """the native player at optimisation level opt ("-O0" or "-O2")"""
    BUILT.mkdir(parents=True, exist_ok=True)
    exe = BUILT / ("play%s.exe" % opt if os.name == "nt" else "play%s" % opt)
    src = [WARS / "play.c", WARS / "war.c"]
    subprocess.run([CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-Wno-deprecated-declarations", opt, *war_flags(),
                    *map(str, src + core_sources()), "-o", str(exe)], check=True)
    return exe


def build_wasm():
    """the core and war.c as WebAssembly, for play.js (node); the same sources and warnings as the native build"""
    BUILT.mkdir(parents=True, exist_ok=True)
    out = BUILT / "war.wasm"
    subprocess.run([*WASM_CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-ffreestanding", "-nostdlib",
                    "-fno-builtin", *war_flags(), *map(str, [WARS / "war.c"] + core_sources()), "-Wl,--no-entry", "-Wl,--strip-all",
                    "-Wl,--export=war_in_ptr", "-Wl,--export=war_out_ptr", "-Wl,--export=war_run", "-o", str(out)], check=True)
    return out


def run_lines(cmd):
    """the program's stdout; a program that writes to stderr (a warning, a refused order, a sum that differs) is a failure"""
    r = subprocess.run(cmd, capture_output=True, text=False)
    if r.returncode or r.stderr:
        raise SystemExit("%s failed: %s" % (cmd[0], r.stderr.decode("utf-8", "replace")))
    return r.stdout


def record_mission(person, play0, play2, wasm, fingerprint, spec):
    """one recorded mission: the person plays it to its end (or the limit); the journal is checked like the wars' ones"""
    name, nr, kind, level, seed, side0, side1, limit = spec
    r = subprocess.run([str(person), "mission", str(kind), str(level), str(nr), str(seed), str(limit)], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("%s: the person failed: %s" % (name, r.stderr))
    orders, sums, refused, end = link_lines(r.stderr.splitlines())
    if refused or end is None:
        raise SystemExit("%s: %d orders refused, or no end (%s): no journal is made" % (name, len(refused), refused[:3]))
    mission_seed = (seed * 7919 + nr) & 0xFFFF          # person.c: nox_mission(rules, map, seed * 7919 + nr)
    start = start_bytes(mission_seed, 0, nr, side0, side1, war=NET_WAR_MISSION_ALONE, level=level)
    bundles = orders_to_bundles(orders)
    steps_run, winner = end
    war = WARS / f"{name}.war"
    war.write_bytes(write_journal(start, bundles, steps_run, sums, fingerprint))
    with open(WARS / f"{name}.sums", "w", encoding="ascii", newline="\n") as f:
        f.write(r.stdout)
    BUILT.mkdir(parents=True, exist_ok=True)
    (BUILT / f"{name}.rec").write_text(r.stderr, encoding="ascii")
    return check_journal(name, war, r.stdout, play0, play2, wasm, steps_run, winner, bundles, sums)


def check_journal(name, war, sums_text, play0, play2, wasm, steps_run, winner, bundles, sums):
    """the journal played natively at -O2 and -O0 and as WebAssembly: the same lines as the recorder's checksums"""
    sums16 = sums_text.replace("\r\n", "\n")
    o2 = run_lines([str(play2), str(war)]).decode("ascii").replace("\r\n", "\n")
    o0 = run_lines([str(play0), str(war)]).decode("ascii").replace("\r\n", "\n")
    same = o2 == sums16 and o0 == o2
    js = "not run"
    if wasm:
        js = run_lines([NODE, str(WARS / "play.js"), str(wasm), str(war)]).decode("ascii")
        same = same and js == o2
        js = "yes" if js == o2 else "NO"
    print("%-14s steps %5d winner %3d orders %4d sums32 %4d bytes %6d  play -O2 = recorder %s, -O0 = -O2 %s, wasm %s" % (
        name, steps_run, winner, sum(len(b[2]) for b in bundles), len(sums), war.stat().st_size,
        "yes" if o2 == sums16 else "NO", "yes" if o0 == o2 else "NO", js))
    return same


def record(names):
    rec = build_rec()
    play0 = build_play("-O0")
    play2 = build_play("-O2")
    wasm = build_wasm() if WASM_CLANG and NODE else None
    fingerprint = rules_print()
    person = build_person()
    for spec in MISSION_SPECS:
        if names and spec[0] not in names:
            continue
        if not record_mission(person, play0, play2, wasm, fingerprint, spec):
            return 1
    specs = [w for w in WAR_SPECS if not names or w[0] in names]
    for name, map_no, side0, side1, seed, steps, computer in specs:
        front = (seed * 7) % 44              # NOX_SUN_LOOP is 44 (32 tiles and 40 % of them: core/tables.h)
        r = subprocess.run([str(rec), str(map_no), str(side0), str(side1), str(seed), str(front), str(steps), str(EVERY),
                            str(computer)], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit("%s: the recorder failed: %s" % (name, r.stderr))
        orders, sums, refused, end = link_lines(r.stderr.splitlines())
        if refused or end is None:
            raise SystemExit("%s: %d orders refused by the core (%s): no journal is made" % (name, len(refused), refused[:3]))
        start = start_bytes(seed, front, map_no, side0, side1, war=0 if computer < 0 else 1)
        bundles = orders_to_bundles(orders)
        steps_run, winner = end
        war = WARS / f"{name}.war"
        war.write_bytes(write_journal(start, bundles, steps_run, sums, fingerprint))
        with open(WARS / f"{name}.sums", "w", encoding="ascii", newline="\n") as f:
            f.write(r.stdout)
        BUILT.mkdir(parents=True, exist_ok=True)
        (BUILT / f"{name}.rec").write_text(r.stderr, encoding="ascii")
        sums16 = r.stdout.replace("\r\n", "\n")
        o2 = run_lines([str(play2), str(war)]).decode("ascii").replace("\r\n", "\n")
        o0 = run_lines([str(play0), str(war)]).decode("ascii").replace("\r\n", "\n")
        same = o2 == sums16 and o0 == o2
        js = "not run"
        if wasm:
            js = run_lines([NODE, str(WARS / "play.js"), str(wasm), str(war)]).decode("ascii")
            same = same and js == o2
            js = "yes" if js == o2 else "NO"
        print("%-14s steps %5d winner %3d orders %4d sums32 %3d bytes %5d  play -O2 = recorder %s, -O0 = -O2 %s, wasm %s" % (
            name, steps_run, winner, sum(len(b[2]) for b in bundles), len(sums), war.stat().st_size,
            "yes" if o2 == sums16 else "NO", "yes" if o0 == o2 else "NO", js))
        if not same:
            return 1
    return 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("show")
    s.add_argument("file")
    r = sub.add_parser("record")
    r.add_argument("names", nargs="*")
    lg = sub.add_parser("long")
    lg.add_argument("names", nargs="*")
    mo = sub.add_parser("mos")
    mo.add_argument("names", nargs="*")
    a = ap.parse_args(argv)
    if a.cmd == "show":
        show(a.file)
    elif a.cmd == "record":
        return record(a.names)
    elif a.cmd == "long":
        return long_wars(a.names)
    elif a.cmd == "mos":
        return mos_check(a.names)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
