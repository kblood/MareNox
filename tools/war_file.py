#!/usr/bin/env python3
"""Journals of a war (net/net.h, "the journal"): reads and writes them, turns a NOX_DUMP dump into one, and records the wars in
core/test/wars/.

  python tools/war_file.py show FILE                 the records of a journal, one per line
  python tools/war_file.py record [NAME ...]         builds core/test/rec.c with NOX_DUMP, plays the recorded wars and writes
                                                     core/test/wars/NAME.war and NAME.sums (the checksums every 10 steps, as play prints them)
  python tools/war_file.py sum32 FILE SUMS           adds the 32-bit sum records (step 4, sum 4, seat 1) from a text file of lines
                                                     "step S sum HEX" (seat 0: the sum is the first seat's); for when the core has nox_checksum32

A journal is the 8 bytes "NOXJRNL1", the fingerprint 4, then records: 1 start (length 2, the 18 start bytes), 2 bundle (seat 1, length 2,
the body: step 4, flags 1, [step 4 and sum 4 when flags bit 1], orders length 2, orders), 3 progress (count 1, 4 for each seat),
4 end, 5 sum, 6 closed. The orders are the bytes of core/link.h. The fingerprint is 0 here: the rules' fingerprint is not written
down anywhere yet (docs/RELAY.md, net/net.h), so the files are for the core only until it is.
The step of an order is the number of steps run when it was given: the core carries it out before the next tick (core/test/wars/war.c).
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WARS = ROOT / "core" / "test" / "wars"
BUILT = ROOT / "core" / "built" / "wars"
MAGIC = b"NOXJRNL1"
FINGERPRINT = b"\0\0\0\0"
START_BYTES = 18
NOX_UPS = 40                              # units a side (core/nox.h)
NOX_BPS = 24                              # buildings a side
ORDER_BYTES = [6, 8, 8, 8, 4, 4, 5, 5, 2, 2, 1, 2, 3, 3, 6]   # core/link.h, "bytes in all"
CLANG = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe" if os.name == "nt" else "clang")
CORE_SRC = ["nox", "see", "way", "move", "fight", "work", "ai", "tables"]
ZIG = "E:/Devstuff/GameDev/MareNox-tools/zig/ziglang/zig.exe"     # the same compiler web/build.py uses for WebAssembly (zig cc)
if os.path.exists(ZIG):
    WASM_CLANG = [ZIG, "cc", "--target=wasm32-freestanding"]
elif os.environ.get("WASM_CLANG"):             # CI: clang with its wasm32 target and wasm-ld
    WASM_CLANG = [os.environ["WASM_CLANG"], "--target=wasm32"]
else:
    WASM_CLANG = None                           # no WebAssembly compiler: the record skips the wasm check
NODE = os.environ.get("NODE", "node")

# The recorded wars: name, map (core/test/game.c's number), side of slot 0, side of slot 1 (0 Quorum, 1 Mandate, 2 Remnant), seed,
# steps. One war per map of each pair of sides: every pair plays on two maps.
WAR_SPECS = [
    ("qm-open", 0, 0, 1, 3, 1500),
    ("qm-strait", 2, 0, 1, 5, 1500),
    ("qr-open", 0, 0, 2, 7, 1500),
    ("qr-strait", 2, 0, 2, 9, 1500),
    ("mr-open", 0, 1, 2, 11, 1500),
    ("mr-strait", 2, 1, 2, 13, 1500),
]
EVERY = 40                                # the recorder's orders: every 40 steps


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


def mask_of(unit_bit):
    m = bytearray(5)
    m[unit_bit // 8] |= 1 << (unit_bit % 8)
    return bytes(m)


def write_journal(start, bundles, steps):
    """bundles: a list of (step, seat, orders bytes) in step order; steps: the steps the war ran (a progress record, then the end)"""
    out = bytearray(MAGIC + FINGERPRINT)
    out += record_bytes(1, start)
    for step, seat, orders in bundles:
        body = bundle_body(step, orders)
        out += bytes([2, seat]) + struct.pack("<H", len(body)) + body
    out += bytes([3, 2]) + struct.pack("<II", steps, steps)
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


EVENT = [
    (re.compile(r"^order tick (\d+) unit (\d+) order (\d+) x (\d+) y (\d+)$"), "order"),
    (re.compile(r"^hit tick (\d+) unit (\d+) target (\d+)$"), "hit"),
    (re.compile(r"^hitkind tick (\d+) target (\d+) kind (\d+)$"), "hitkind"),
    (re.compile(r"^make tick (\d+) bld (\d+) kind (\d+)$"), "make"),
    (re.compile(r"^bldkind tick (\d+) bld (\d+) kind (\d+)$"), "bldkind"),
    (re.compile(r"^build tick (\d+) kind (\d+) x (\d+) y (\d+)$"), "build"),
    (re.compile(r"^end tick (\d+) winner (\d+)$"), "end"),
]


def events(lines):
    """the lines that matter, as (kind, numbers): the dump's own lines and the recorder's extra ones; others are skipped"""
    out = []
    for ln in lines:
        for rx, kind in EVENT:
            m = rx.match(ln.strip())
            if m:
                out.append((kind, tuple(int(g) for g in m.groups())))
                break
    return out


def dump_to_journal_parts(lines):
    """NOX_DUMP lines (plus the recorder's hitkind, bldkind and end lines) -> (bundles, steps, winner).
    Each order becomes one order of core/link.h, in the order it was given; orders of one seat in one step share a bundle."""
    ev = events(lines)
    kinds = {}
    bkinds = {}
    bundles = []
    steps = None
    winner = None
    for kind, n in ev:
        if kind == "hitkind":
            kinds[(n[0], n[1])] = n[2]
        elif kind == "bldkind":
            bkinds[n[1]] = n[2]
        elif kind == "end":
            steps, winner = n[0], n[1]
    for kind, n in ev:
        if kind == "build":
            raise ValueError("a build line needs its seat, which the dump does not give: the recorder must not build")
        if kind == "order":
            tick, unit, order, x, y = n
            seat = unit // NOX_UPS
            bit = unit % NOX_UPS
            if order == 0:
                data = bytes([0]) + mask_of(bit)
            else:
                data = bytes([order]) + mask_of(bit) + bytes([x, y])
        elif kind == "hit":
            tick, unit, target = n
            if (tick, target) not in kinds:
                raise ValueError("hit at tick %d on %d has no hitkind line: the recorder must print it" % (tick, target))
            seat = unit // NOX_UPS
            data = bytes([3]) + mask_of(unit % NOX_UPS) + bytes([target, kinds[(tick, target)]])
        elif kind == "make":
            tick, bld, made = n
            if bld not in bkinds:
                raise ValueError("make at tick %d has no bldkind line" % tick)
            seat = bld // NOX_BPS
            data = bytes([5, bld, bkinds[bld], made])
        else:
            continue
        tick = n[0]
        if bundles and bundles[-1][0] == tick and bundles[-1][1] == seat:
            bundles[-1] = (tick, seat, bundles[-1][2] + data)
        else:
            bundles.append((tick, seat, data))
    if steps is None:
        raise ValueError("the dump has no end line: the recorder must print it")
    return bundles, steps, winner


def show(path):
    for rec in read_journal(Path(path).read_bytes()):
        if rec[0] == "bundle":
            print("bundle seat %d step %d orders %s" % (rec[1], rec[2], rec[3].hex()))
        else:
            print(" ".join(str(x) for x in rec))


def add_sum32(path, sums_path):
    """sum records from lines 'step S sum HEX': the 32-bit sums that the core writes when it has nox_checksum32"""
    data = bytearray(Path(path).read_bytes())
    recs, end = read_journal_at(bytes(data))
    if not recs or recs[-1][0] != "end":
        raise ValueError("no end record")
    add = bytearray()
    for ln in Path(sums_path).read_text(encoding="ascii").splitlines():
        m = re.match(r"^step (\d+) sum ([0-9a-fA-F]+)$", ln.strip())
        if m:
            add += bytes([5]) + struct.pack("<I", int(m.group(1))) + struct.pack("<I", int(m.group(2), 16)) + bytes([0])
    data[end:end] = add
    Path(path).write_bytes(bytes(data))
    return len(add) // 10


def core_sources():
    return [ROOT / "core" / f"{n}.c" for n in CORE_SRC]


def build_rec():
    BUILT.mkdir(parents=True, exist_ok=True)
    exe = BUILT / ("rec.exe" if os.name == "nt" else "rec")
    src = [WARS / "rec.c", WARS / "war.c"]
    subprocess.run([CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-DNOX_DUMP", "-include", "stdio.h",
                    *map(str, src + core_sources()), "-o", str(exe)], check=True)
    return exe


def build_play(opt):
    """the native player at optimisation level opt ("-O0" or "-O2")"""
    BUILT.mkdir(parents=True, exist_ok=True)
    exe = BUILT / ("play%s.exe" % opt if os.name == "nt" else "play%s" % opt)
    src = [WARS / "play.c", WARS / "war.c"]
    subprocess.run([CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-Wno-deprecated-declarations", opt,
                    *map(str, src + core_sources()), "-o", str(exe)], check=True)
    return exe


def build_wasm():
    """the core and war.c as WebAssembly, for play.js (node); the same sources and warnings as the native build"""
    BUILT.mkdir(parents=True, exist_ok=True)
    out = BUILT / "war.wasm"
    subprocess.run([*WASM_CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-ffreestanding", "-nostdlib",
                    "-fno-builtin", *map(str, [WARS / "war.c"] + core_sources()), "-Wl,--no-entry", "-Wl,--strip-all",
                    "-Wl,--export=war_in_ptr", "-Wl,--export=war_out_ptr", "-Wl,--export=war_run", "-o", str(out)], check=True)
    return out


def run_lines(cmd):
    r = subprocess.run(cmd, capture_output=True, text=False)
    if r.returncode:
        raise SystemExit("%s failed: %s" % (cmd[0], r.stderr.decode("utf-8", "replace")))
    return r.stdout


def record(names):
    rec = build_rec()
    play0 = build_play("-O0")
    play2 = build_play("-O2")
    wasm = build_wasm() if WASM_CLANG and NODE else None
    specs = [w for w in WAR_SPECS if not names or w[0] in names]
    for name, map_no, side0, side1, seed, steps in specs:
        front = (seed * 7) % 44              # NOX_SUN_LOOP is 44 (32 tiles and 40 % of them: core/tables.h)
        r = subprocess.run([str(rec), str(map_no), str(side0), str(side1), str(seed), str(front), str(steps), str(EVERY)],
                           capture_output=True, text=True, check=True)
        start = start_bytes(seed, front, map_no, side0, side1)
        bundles, end_steps, winner = dump_to_journal_parts(r.stderr.splitlines())
        WARS.mkdir(parents=True, exist_ok=True)
        war = WARS / f"{name}.war"
        war.write_bytes(write_journal(start, bundles, end_steps))
        with open(WARS / f"{name}.sums", "w", encoding="ascii", newline="\n") as f:
            f.write(r.stdout)
        (BUILT / f"{name}.dump").write_text(r.stderr, encoding="ascii")
        sums = r.stdout.replace("\r\n", "\n")
        o2 = run_lines([str(play2), str(war)]).decode("ascii").replace("\r\n", "\n")
        o0 = run_lines([str(play0), str(war)]).decode("ascii").replace("\r\n", "\n")
        same = o2 == sums and o0 == o2
        js = "not run"
        if wasm:
            js = run_lines([NODE, str(WARS / "play.js"), str(wasm), str(war)]).decode("ascii")
            same = same and js == o2
            js = "yes" if js == o2 else "NO"
        print("%-12s steps %5d winner %3d orders %4d bytes %5d  play -O2 = recorder %s, -O0 = -O2 %s, wasm %s" % (
            name, end_steps, winner, sum(len(b[2]) for b in bundles), war.stat().st_size,
            "yes" if o2 == sums else "NO", "yes" if o0 == o2 else "NO", js))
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
    x = sub.add_parser("sum32")
    x.add_argument("file")
    x.add_argument("sums")
    a = ap.parse_args(argv)
    if a.cmd == "show":
        show(a.file)
    elif a.cmd == "record":
        return record(a.names)
    elif a.cmd == "sum32":
        add_sum32(a.file, a.sums)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
