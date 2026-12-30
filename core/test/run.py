#!/usr/bin/env python3
"""Test of the rules core on the PC and on the simulated 6502. About half a minute.

  - tables and maps are made again from rules/roster.toml and core/maps/*.txt;
  - every rule in rules.c holds, on the PC and on the 6502;
  - bench.c (a fight of 80 units, 80 units walking, a computer game) has the same checksums on both;
  - cycles a tick on the 6502 stay under the limits below;
  - the hard computer beats the normal one in 60 of 100 games or more, the normal one the easy one in 75;
  - at least 9 of 10 computer games on the PC have a winner within 33 minutes, and each side wins a fifth or more against each other;
  - the computer's choices (ai.c, test/ai.c) hold on the PC, and built as the cartridge builds them (-DNOX_AI_ROM, test/ai_rom_host.c);
  - attack orders (attack.c): every unit that hits buildings shoots within a minute at each enemy building, from eight sides;
  - the goal for a view (goal.c): an "at" goal named at once, a "gone" goal only where it was seen;
  - orders for things that do not exist (junk.py, junk.c): a million calls; the refused ones (an order above the last, a goal on the
    wall, a level or a kind or a target that does not exist) change no checksum, the same on the PC and as WebAssembly, no fault
    under the sanitizers;
  - saved games (save.c, -DNOX_SAVE): every round trip gives the same checksums, every damaged file is refused, on the PC (also with
    the address and undefined-behaviour sanitizers, when clang has them, and with a file read by a second process) and on the 6502.

Usage: python core/test/run.py [--games N]    N seeds for each pair and map (default 3)
Tools: PC_CLANG and MOS_BIN in the environment, else the places on the PC where this was written.
"""
import glob
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(HERE)
OUT = os.path.join(CORE, "built")
PC = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe")
MOS = os.environ.get("MOS_BIN", "E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin")
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables".split()]
PARTS = {0: ("fight", 300, 62000), 1: ("walk", 300, 62000), 2: ("game", 1500, 20000)}  # name, ticks, most cycles (mean)
SIDES = "QMR"
WASM_ZIG = os.environ.get("WASM_ZIG", "E:/Devstuff/GameDev/MareNox-tools/zig/ziglang/zig.exe")


def sh(cmd, limit=120):
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=limit)
    return r.returncode, r.stdout + r.stderr


def pc(main, name, *opts):
    exe = os.path.join(OUT, name + ".exe")
    code, text = sh([PC, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", *opts, os.path.join(HERE, main), *SRC, "-o", exe])
    if code:
        raise SystemExit("PC build of %s failed:\n%s" % (main, text))
    return exe


def mos(main, name, *opts):
    out = os.path.join(OUT, name + ".sim")
    code, text = sh([MOS + "/clang.exe", "--config=mos-sim.cfg", "-Os", *opts, os.path.join(HERE, main), *SRC, "-o", out])
    if code:
        raise SystemExit("6502 build of %s failed:\n%s" % (main, text))
    return out


def rules(where):
    """Every rule, on the PC in one program, on the 6502 in two (-DPART): one program no longer fits its 64 KB."""
    if where == "PC":
        texts = [sh([pc("rules.c", "rules")])[1]]
    else:
        texts = [sh([MOS + "/mos-sim.exe", mos("rules.c", "rules%d" % n, "-DPART=%d" % n)])[1] for n in (1, 2)]
    text = "\n".join(texts)
    fails = re.findall(r"^FAIL .*$", text, re.M)
    good = len(re.findall(r"^ok ", text, re.M))
    done = all(re.search(r"^0 wrong$", t, re.M) for t in texts) and good and not fails   # "10 wrong" contains "0 wrong"
    return bool(done), "rules on the %s: %d hold%s" % (where, good, "" if done else "\n  " + "\n  ".join(fails or [text[-400:]]))


def bench(part):
    name, ticks, most = PARTS[part]
    opts = ["-DNOX_PROF", "-DPART=%d" % part, "-DTICKS=%d" % ticks]
    _, a = sh([pc("bench.c", "bench-" + name, *opts)])
    out = mos("bench.c", "bench-" + name, *opts)
    _, b = sh([MOS + "/mos-sim.exe", out])
    ta, tb = (re.findall(r"^T \d+ \w{4}$", t, re.M) for t in (a, b))
    m = re.search(r"mean (\d+) worst (\d+)", b)
    mean, worst = (int(m.group(1)), int(m.group(2))) if m else (10 ** 9, 10 ** 9)
    ok = ta == tb and len(ta) == ticks // 25 and mean <= most
    text = "%-5s checksums %s, cycles a tick: mean %d (limit %d), worst %d\n     %s" % (
        name, "same" if ta == tb and ta else "DIFFER", mean, most, worst, b.strip().splitlines()[-1].strip())
    if part == 2:
        _, s = sh([MOS + "/llvm-size.exe", "-A", out + ".elf"])
        size = dict(re.findall(r"^\.(text|rodata|bss)\S*\s+(\d+)", s, re.M))
        text += "\n     bytes with the test's own printf: " + ", ".join("%s %s" % kv for kv in size.items())
    return ok, text


def attacks(_):
    """Attack orders (test/attack.c): every unit that hits buildings, sent at each enemy building from eight sides, shoots within a minute."""
    code, text = sh([pc("attack.c", "attack")], limit=300)
    _, out = sh([os.path.join(OUT, "attack.exe")], limit=300)
    ok = "ok   attacks" in out and code == 0
    line = [x for x in out.splitlines() if x.startswith("attack orders")]
    return ok, "attack orders: %s" % (line[0][len("attack orders: "):] if line else "FAILED\n" + out[-400:])


def goal(_):
    """The goal for a view (test/goal.c): the place of an "at" line at once, of a "gone" line only once it was seen."""
    code, text = sh([pc("goal.c", "goal", "-DNOX_MISSIONS", os.path.join(CORE, "mission.c"))])
    _, out = sh([os.path.join(OUT, "goal.exe")], limit=300)
    ok = code == 0 and out.count("ok  ") == 12 and "FAIL" not in out
    return ok, "goal: " + ("12 ok" if ok else "FAILED\n" + out[-400:])


def computer(_):
    """The computer's choices (test/ai.c) on the PC, and built as the cartridge builds it (-DNOX_AI_ROM, the calls of test/ai_rom_host.c)."""
    code, out = sh([pc("ai.c", "ai")])
    rom = os.path.join(OUT, "ai-rom.exe")
    b, berr = sh([PC, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-DNOX_AI_ROM",
                  "-I", os.path.join(os.path.dirname(CORE), "c64", "game"), "-I", CORE, os.path.join(HERE, "ai.c"),
                  os.path.join(HERE, "ai_rom_host.c"), *SRC, "-o", rom])
    r, rout = sh([rom]) if b == 0 else (1, berr)
    ok = code == 0 and b == 0 and r == 0
    return ok, "computer choices: %d hold, %d with the cartridge's calls%s" % (
        out.count("ok  "), rout.count("ok  "), "" if ok else "\n" + out + berr + rout)


def missions(_):
    """The missions of missions/: the same on both machines; that they can be won is core/missions.py test."""
    opts = ["-DNOX_MISSIONS", "-DTICKS=600", os.path.join(CORE, "mission.c")]
    _, a = sh([pc("mission.c", "mission", *opts)])
    _, b = sh([MOS + "/mos-sim.exe", mos("mission.c", "mission", *opts)])
    same = a == b and a.count(" ends ") > 0
    words = subprocess.run([sys.executable, os.path.join(CORE, "missions.py"), "words"], capture_output=True, text=True).returncode == 0
    ok = same and words
    return ok, "missions: %d, checksums %s, words %s" % (a.count(" ends "), "same" if same else "DIFFER\n%s\n%s" % (a[-300:], b[-300:]), "ok" if words else "FAIL")


def junk(_):
    """A million orders for things that do not exist (junk.py): no fault, nothing changed by a refused call, the same on the PC and as WebAssembly."""
    code, out = sh([sys.executable, os.path.join(HERE, "junk.py")], limit=900)
    text = re.sub(r"^(ok|FAIL)\s+", "", out.strip())
    return code == 0, text or "junk orders: FAILED"


def games(exe, seeds):
    jobs = [(a, b, m, s) for a in range(3) for b in range(3) if a != b for m in range(8) for s in range(1, seeds + 1)]
    with ThreadPoolExecutor(8) as pool:
        res = list(pool.map(lambda j: sh([exe, *map(str, j), "20000"])[1].strip().splitlines()[-1], jobs))
    wins, open_, draws, length = {}, 0, 0, []
    for (a, b, _, _), line in zip(jobs, res):
        w = re.search(r": (\w+) at (\d+)", line)
        if w.group(1) == "none":
            open_ += 1
            continue
        if w.group(1) == "draw":
            draws += 1
            length.append(int(w.group(2)))
            continue
        length.append(int(w.group(2)))
        win = a if w.group(1) == "first" else b
        key = tuple(sorted((a, b)))
        wins.setdefault(key, {a: 0, b: 0})[win] += 1
    text = "computer games: %d, without a winner: %d, draws: %d, minutes: %.1f to %.1f" % (
        len(jobs), open_, draws, min(length or [0]) / 600, max(length or [0]) / 600)
    for (a, b), w in sorted(wins.items()):
        text += "\n     %s %d - %d %s" % (SIDES[a], w[a], w[b], SIDES[b])
    fair = all(min(w.values()) * 5 >= sum(w.values()) for w in wins.values()) and len(wins) == 3
    return open_ * 10 <= len(jobs) and fair, text


SAVE_SRC = [os.path.join(CORE, n + ".c") for n in ("mission", "save")]
SAVE_PC = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-D_CRT_SECURE_NO_WARNINGS", "-DNOX_SAVE", "-DNOX_MISSIONS"]


def save_check(text):
    m = re.search(r"saves: (\d+) cases, (\d+) wrong, (\d+) still going, (\d+) bytes a save", text)
    d = re.search(r"damaged: (\d+) files, (\d+) refused", text)
    if not (m and d and int(m.group(2)) == 0 and d.group(1) == d.group(2) and int(m.group(1)) > 0):
        return None
    return "%s cases, %s wrong, %s still going; %s files damaged, all %s refused; %s bytes a save" % (
        m.group(1), m.group(2), m.group(3), d.group(1), d.group(2), m.group(4))


def saves(_):
    """Saved games: the PC with files between two processes, the same with the sanitizers, and the 6502 (fewer cases)."""
    lines, ok = [], True
    src = os.path.join(HERE, "save.c")
    exe = os.path.join(OUT, "save.exe")
    code, text = sh([PC, *SAVE_PC, "-DSAVE_FILES", "-O2", src, *SRC, *SAVE_SRC, "-o", exe])
    if code:
        raise SystemExit("PC build of save.c failed:\n%s" % text)
    _, full = sh([exe], limit=600)
    got = save_check(full)
    ok = ok and got is not None
    lines.append("PC: " + (got or "FAILED\n" + full[-400:]))
    for nr in ("-1", "0", "17"):                       # a war, and two missions: written by one process, read by another
        path = os.path.join(OUT, "save%s.sav" % nr.replace("-", "w"))
        _, w = sh([exe, "write", path, nr])
        _, r = sh([exe, "read", path, nr])
        same = re.findall(r"^C .*$", w, re.M) == re.findall(r"^C .*$", r, re.M) and len(re.findall(r"^C .*$", w, re.M)) == 15
        ok = ok and same and "L 0" in r
        lines.append("files %s: second process reads it %s" % (nr, "the same" if same and "L 0" in r else "DIFFERENT\n" + r[-200:]))
    lib = sorted(glob.glob("C:/Program Files/LLVM/lib/clang/*/lib/windows"))
    asan = os.path.join(OUT, "save-asan.exe")
    code, text = sh([PC, *SAVE_PC, "-DSAVE_FILES", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                     src, *SRC, *SAVE_SRC, "-o", asan])
    if code:
        lines.append("sanitizers: clang without them here (%s)" % text.strip().splitlines()[-1][:80])
    else:
        env = dict(os.environ, PATH=(lib[0] if lib else "") + os.pathsep + os.environ.get("PATH", ""))
        r = subprocess.run([asan], capture_output=True, text=True, timeout=600, env=env)
        got = save_check(r.stdout + r.stderr)
        ok = ok and got is not None and r.returncode == 0
        lines.append("PC with address and undefined sanitizers: " + (got or "FAILED\n" + (r.stdout + r.stderr)[-400:]))
    sim = os.path.join(OUT, "save-small.sim")
    code, text = sh([MOS + "/clang.exe", "--config=mos-sim.cfg", "-Oz", "-Wl,-mllvm,-inline-threshold=0",
                     "-DSMALL", "-DNOX_UPS=20", "-DNOX_BPS=12", "-DNOX_SAVE",
                     "-DNOX_MISSIONS", os.path.join(HERE, "save.c"), *SRC, *SAVE_SRC, "-o", sim])
    if code:
        raise SystemExit("6502 build of save.c failed:\n%s" % text)
    _, b = sh([MOS + "/mos-sim.exe", sim], limit=600)
    got = save_check(b)
    ok = ok and got is not None
    lines.append("6502 (20 units, 12 buildings a side): " + (got or "FAILED\n" + b[-400:]))
    return ok, "saved games\n     " + "\n     ".join(lines)


def levels(exe):
    ok, text = True, "levels, 384 games each:"
    for up, low, least in ((2, 1, 60), (1, 0, 75)):
        with ThreadPoolExecutor(4) as pool:
            r = list(pool.map(lambda s: list(map(int, sh([exe, str(up), str(low), str(s)])[1].split())), range(1, 5)))
        n, q, m, rem, none = map(sum, zip(*r))
        share = 100 * (q + m + rem) // n
        ok = ok and share >= least
        text += "\n     %s beats %s in %d of 100 (at least %d); Q %d M %d R %d; %d without a winner" % (
            ("easy", "normal", "hard")[up], ("easy", "normal", "hard")[low], share, least, q, m, rem, none)
    return ok, text


def link_junk(_):
    """The orders as bytes (link.c, test/link.c): the checks, and a million random bytes into running wars, the same sum on the PC
    (-O0 and -O2), under the address and undefined-behaviour sanitizers and as WebAssembly, with no check wrong."""
    srcs = sorted(os.path.join(CORE, n) for n in os.listdir(CORE) if n.endswith(".c"))
    main = os.path.join(HERE, "link.c")
    flags = ["-DNOX_LINK", "-DNOX_SAVE", "-DNOX_MISSIONS", "-DLINK_MAIN", "-I" + CORE]
    base = [PC, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror"]
    runs = {}
    for name, opt in (("PC -O0", ["-O0"]), ("PC -O2", ["-O2"])):
        exe = os.path.join(OUT, "link%s.exe" % opt[0][1:])
        code, text = sh(base + opt + flags + [main, *srcs, "-o", exe], limit=300)
        if code:
            return False, "link build failed (%s):\n%s" % (name, text[-2000:])
        code, text = sh([exe], limit=300)
        runs[name] = text
    code, text = sh(base + ["-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"] + flags + [main, *srcs, "-o", os.path.join(OUT, "link_san.exe")], limit=300)
    if code:
        return False, "link sanitizer build failed:\n" + text[-2000:]
    libs = sorted(glob.glob("C:/Program Files/LLVM/lib/clang/*/lib/windows"))
    env = dict(os.environ, PATH=(libs[-1] + os.pathsep if libs else "") + os.environ.get("PATH", ""))
    r = subprocess.run([os.path.join(OUT, "link_san.exe")], capture_output=True, text=True, timeout=600, env=env)
    runs["PC sanitizers"] = r.stdout + r.stderr
    if r.returncode:
        return False, "link under the sanitizers failed:\n" + runs["PC sanitizers"][-2000:]
    sums = {}
    for name, text in runs.items():
        m = re.search(r"link junk: \d+ bytes, sum ([0-9a-f]+)", text)
        c = re.search(r"link checks (\d+), wrong (\d+)", text)
        if not (m and c and int(c.group(2)) == 0 and int(c.group(1)) > 0):
            return False, "link (%s): no clean result:\n%s" % (name, text[-1500:])
        sums[name] = m.group(1)
    wasm = None
    if os.path.exists(WASM_ZIG) and shutil.which("node"):
        wfile = os.path.join(OUT, "link.wasm")
        code, text = sh([WASM_ZIG, "cc", "--target=wasm32-freestanding", "-std=c89", "-O2", *flags[:3], "-I" + CORE,
                         "-Wl,--no-entry", "-Wl,--export=link_junk", os.path.join(HERE, "link.c"), *srcs, "-o", wfile], limit=300)
        if code:
            return False, "link WebAssembly build failed:\n" + text[-2000:]
        js = ("const fs=require('fs');WebAssembly.instantiate(fs.readFileSync(process.argv[1]),{}).then(r=>"
              "console.log((r.instance.exports.link_junk(1000000)>>>0).toString(16)));")
        code, text = sh(["node", "-e", js, wfile], limit=300)
        wasm = text.strip()
        sums["WebAssembly"] = wasm
        if code or not wasm:
            return False, "link WebAssembly run failed:\n" + text[-1500:]
    if len(set(sums.values())) != 1:
        return False, "link: the sums differ: " + ", ".join("%s %s" % kv for kv in sums.items())
    checks = re.search(r"link checks (\d+)", runs["PC -O2"]).group(1)
    ms = re.search(r"nox_checksum32 \S+, ([0-9.]+) ms", runs["PC -O2"])
    return True, "link: %s checks, 0 wrong; junk sum %s the same on %s%s" % (
        checks, sums["PC -O2"], ", ".join(sorted(k for k in sums if k != "PC -O2")),
        "" if wasm is not None else " (WebAssembly not run here: no zig or node)") + (
        "; nox_checksum32 %s ms a call (native -O2)" % ms.group(1) if ms else "")


def coverage_check(_):
    """Every variable of core/*.c is saved or named in coverage.py's EXCEPT with its reason."""
    code, text = sh([sys.executable, os.path.join(HERE, "coverage.py")], limit=600)
    if code:
        return False, "coverage: " + text.strip()[-1500:]
    m = re.search(r"coverage: (\d+) symbols of the core, (\d+) saved items", text)
    return True, "coverage: %s variables of the core, all saved or named with a reason (%s saved items)" % (m.group(1), m.group(2)) if m else text.strip()


def rules_print_check(_):
    """The rules print (tools/rules_print.py): the same on repeat, line ends do not count, names and bytes do."""
    code, text = sh([sys.executable, os.path.join(HERE, "rules_print.py")], limit=300)
    return code == 0, text.strip().splitlines()[-1] if text.strip() else "rules print: no output"


def wars_faults_check(_):
    """Three faults in a recorded war (a late order, two orders swapped, an order from the other seat) are seen by play (wars_faults.py)."""
    code, text = sh([sys.executable, os.path.join(HERE, "wars_faults.py")], limit=600)
    lines = [ln.strip() for ln in text.splitlines() if ln.strip()]
    return code == 0, "wars faults: " + " | ".join(lines[-4:]) if lines else "wars faults: no output"


def main():
    seeds = int(sys.argv[sys.argv.index("--games") + 1]) if "--games" in sys.argv else 3
    os.makedirs(OUT, exist_ok=True)
    for script in ("tables.py", "maps/mapgen.py", "missions.py"):
        subprocess.run([sys.executable, os.path.join(CORE, script)], check=True, stdout=subprocess.DEVNULL)
    exe = pc("game.c", "game")
    lev = pc("levels.c", "levels")
    with ThreadPoolExecutor(6) as pool:
        jobs = [pool.submit(rules, "PC"), pool.submit(rules, "6502")]
        jobs += [pool.submit(bench, p) for p in PARTS] + [pool.submit(missions, 0), pool.submit(games, exe, seeds), pool.submit(levels, lev)]
        jobs.append(pool.submit(attacks, 0))
        jobs.append(pool.submit(goal, 0))
        jobs.append(pool.submit(computer, 0))
        jobs.append(pool.submit(saves, 0))
        jobs.append(pool.submit(junk, 0))
        jobs.append(pool.submit(link_junk, 0))
        jobs.append(pool.submit(coverage_check, 0))
        jobs.append(pool.submit(rules_print_check, 0))
        jobs.append(pool.submit(wars_faults_check, 0))
        res = [j.result() for j in jobs]
    for ok, text in res:
        print("ok  " if ok else "FAIL", text)
    return 0 if all(ok for ok, _ in res) else 1


if __name__ == "__main__":
    sys.exit(main())
