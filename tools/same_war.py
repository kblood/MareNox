#!/usr/bin/env python3
"""Plays the same scripts with the release (v0.2.0) and with this tree, and compares the two dumps tick by tick.

  python tools/same_war.py                      every script that plays a war (pc/test/play.py's generated scripts: the core ones
                                                that give orders, and the missions), each once per program
  python tools/same_war.py NAME [NAME ...]      only these scripts
  python tools/same_war.py --shard I/N          every N-th script from I (CI runs N parallel jobs)
  python tools/same_war.py --list               the scripts and the reason each one was taken
  python tools/same_war.py --build              only builds both programs and keeps the release (CI: built once, handed on)
  python tools/same_war.py --prebuilt --shard I/N   the same comparison with the programs of --build (no build, no release export)

Both programs are the headless build of pc/head.c with NOX_DUMP (core/test/trace.py shows the dump): every tick prints its checksum
and winner, every order, hit, build and make its tick, every mission its seed. The release is `git archive v0.2.0` in a folder under
core/built/same (git-ignored) and is removed afterwards unless --keep. The scripts are the same text for both programs; each runs on
its own data file (made by its own pc/pack.py) and its own save.

The release is compared on this tree's map open (core/maps/open.txt and maps.h are copied into it): the map was mended after v0.2.0,
so the rules are compared on the same map, not on the old one. Nothing else of the tree is taken into the release.

What is compared, per script:
  sums    a checksum differs at some tick (the first tick is given)
  winner  the winner differs at some tick
  seed    a mission's seed differs
  length  the two runs have a different number of ticks
  orders  the orders (with their ticks) differ in content
  shift:N the same orders, all N ticks later (new minus old): the order was carried out one step later, or at the start of the next
An entry in core/test/wars/differs.txt says which of these differences are wanted, for a script, with the commit it came from and why:
  script | sums,winner,shift:+1 | since <commit> | why
A difference that is not listed fails, and a listed one that no longer shows fails too. Exit 0 when all is as listed.
"""
import argparse
import hashlib
import importlib.util
import io
import os
import re
import shutil
import subprocess
import sys
import tarfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRATCH = ROOT / "core" / "built" / "same"                 # git-ignored
RELEASE = "v0.2.0"
MAP_FILES = ["open.txt", "maps.h"]                         # taken from this tree into the release, see export_release
SKIPPED = []                                             # core scripts scripts() leaves out, see --list
DIFFERS = ROOT / "core" / "test" / "wars" / "differs.txt"
TIMEOUT = 900
# The scripts of same.yml on every push: a sample of the core scripts and of the missions (one of each side, a loss, a win, a time-out),
# used by --smoke only (a local check); same.yml compares every script on every push.
SMOKE = ["free-army-quorum", "free-lost-quorum", "remnant-war", "mission-quorum-1", "mission-mandate-1", "mission-remnant-1",
         "mission-quorum-1-idle", "mission-quorum-1-time"]
JOBS = 4
LINES = [
    (re.compile(r"^tick (\d+) sum ([0-9a-f]+) won (\d+)$"), "tick"),
    (re.compile(r"^order tick (\d+) unit (\d+) order (\d+) x (\d+) y (\d+)$"), "order"),
    (re.compile(r"^hit tick (\d+) unit (\d+) target (\d+)$"), "hit"),
    (re.compile(r"^build tick (\d+) kind (\d+) x (\d+) y (\d+)$"), "build"),
    (re.compile(r"^make tick (\d+) bld (\d+) kind (\d+)$"), "make"),
    (re.compile(r"^mission seed (\d+)$"), "seed"),
]


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def export_release(dest):
    """the release's tree, from git (no checkout of this branch): dest is emptied first"""
    if dest.exists():
        shutil.rmtree(dest, ignore_errors=False)
    dest.mkdir(parents=True)
    data = subprocess.run(["git", "-C", str(ROOT), "archive", "--format=tar", RELEASE], capture_output=True, check=True).stdout
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        tar.extractall(dest, filter="data")
    # The map open was mended after v0.2.0 (nine letters changed, docs/BALANCE.md round 10). The rules are compared on the same
    # map, so the release gets this tree's open map: its texts and its maps.h, and nothing else of core/maps.
    for name in MAP_FILES:
        shutil.copyfile(ROOT / "core" / "maps" / name, dest / "core" / "maps" / name)
    return dest


def build_head(tree):
    """the headless program of this tree, with NOX_DUMP and NOX_WAY_OLD (core/way.c: the way fields keep the release's order, so a
    free war is the release's war too; a mission is the same without it); its data file is made by the tree's own pack.py"""
    subprocess.run([sys.executable, str(tree / "pc" / "words.py")], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([sys.executable, str(tree / "pc" / "pack.py")], check=True, stdout=subprocess.DEVNULL)
    bld = load(tree / "pc" / "build.py", "same_build_" + hashlib.sha1(str(tree).encode()).hexdigest()[:8])
    exe = tree / "pc" / "built" / ("head-dump.exe" if os.name == "nt" else "head-dump")
    net = getattr(bld, "NET", [])                       # the engine of a war (net/): this tree has it, the release does not
    bld.build("head-dump", bld.CORE + net + bld.GAME + [bld.HERE / "head.c"], flags=["-DNOX_DUMP", "-DNOX_WAY_OLD"], exe=exe)
    return exe


def plays_war(text):
    """a script plays a war: it gives orders (army, group, hunt, or a click, tile or unit on the map) for a long while, or waits
    for the war to end (until ...); menus and the words of a page are left out"""
    lines = [ln.split() for ln in text.splitlines() if ln.strip()]
    if any(w[:1] in (["army"], ["group"], ["hunt"]) or w[:1] == ["until"] for w in lines):
        return True
    waits = sum(int(w[1]) for w in lines if w[:1] == ["wait"] and len(w) > 1 and w[1].isdigit())
    acts = any(w[:1] in (["click"], ["rclick"], ["tile"], ["own"], ["unit"]) for w in lines)
    return acts and waits >= 600


# head's commands that came with the holds and with the player in slot 1 (docs/MULTIPLAYER.md): a script with one of them cannot run on the release
NEWER = re.compile(r"^(lead \d|set sand |check (sand|core|waits|pale|says|chosen|view) |until (waits|near|says) |me \d|own unit |put \d|give enemy)", re.M)
NEWER_LEFT = set()                                    # the scripts NEWER leaves out: named in the report


def scripts():
    """(name, text, save, extra files, why) of the scripts this compares: the same for both programs"""
    play = load(ROOT / "pc" / "test" / "play.py", "same_play")
    play.TITLE_UP = 0                       # both programs here are without the line for two (no PC_MEET): the title has the release's ten rows
    core, missions = play.generated()
    out = []
    global SKIPPED
    SKIPPED = []
    for s in core:
        if NEWER.search(s.text()):          # the commands of the holds (pc/head.c) are not in the release: nothing to compare with
            SKIPPED.append(s.name)
            NEWER_LEFT.add(s.name)
        elif plays_war(s.text()):
            out.append((s.name, s.text(), play.CORE_SAVE.get(s.name, ""), play.CORE_FILES.get(s.name, {}), "core script gives orders"))
        else:
            SKIPPED.append(s.name)          # menus and pages: listed by --list, so nothing is left out quietly
    for s in missions:
        if isinstance(s, play.PlanScript):
            save = s.save
        else:
            side_k = s.name.split("-")
            side = "quorum mandate remnant".split().index(side_k[1])
            save = play.save_for(side, int(side_k[2]) - 1, 0 if s.name.endswith("-en") else 1)
        out.append((s.name, s.text(), save or "", {}, "mission"))
    seen = {}
    unique = []
    for name, text, save, files, why in out:       # the same text in two languages is run once
        key = hashlib.sha1((text + save).encode("utf-8")).hexdigest()
        if key in seen:
            continue
        seen[key] = name
        unique.append((name, text, save, files, why))
    return unique


def run_one(exe, tree, label, job):
    """one script on one program: its own folder with the tree's data file and the save; returns (returncode, stdout, dump lines)"""
    name, text, save, files, _ = job
    d = SCRATCH / "runs" / label / name
    if d.exists():
        shutil.rmtree(d)
    (d / "data").mkdir(parents=True)
    (d / "test-results" / "pc").mkdir(parents=True)
    shutil.copyfile(tree / "pc" / "built" / "MARENOX.DAT", d / "data" / "MARENOX.DAT")
    if save:
        (d / "data" / "MARENOX.SAV").write_text(save, encoding="ascii")
    for fname, blob in files.items():
        (d / "data" / fname).write_bytes(blob)
    script = d / "script.txt"
    script.write_text(text, encoding="ascii", newline="\n")
    env = dict(os.environ, NOX_DATA=str(d / "data"))
    r = subprocess.run([str(exe), str(script)], env=env, cwd=str(d), capture_output=True, timeout=TIMEOUT)
    err = r.stderr.decode("utf-8", "replace")
    (d / "dump.txt").write_text(err, encoding="utf-8")
    ok = r.returncode == 0 and b"the script says" not in r.stdout
    return ok, err.splitlines()


def parse(lines):
    """the dump as: ticks (tick -> (sum, winner)), the orders and the rest in dump order (tick first), and the mission seeds"""
    ticks, rest, seeds = {}, [], []
    for ln in lines:
        for rx, kind in LINES:
            m = rx.match(ln.strip())
            if m:
                g = m.groups()
                if kind == "tick":
                    ticks[int(g[0])] = (g[1], int(g[2]))
                elif kind == "seed":
                    seeds.append(int(g[0]))
                else:
                    rest.append((kind,) + tuple(int(x) for x in g))
                break
    return ticks, rest, seeds


def compare(a, b):
    """the set of differences between two dumps (see the module's text); '' when they are the same"""
    (ta, ra, sa), (tb, rb, sb) = a, b
    tokens = set()
    info = []
    if len(ta) != len(tb):
        tokens.add("length")
        info.append("ticks %d and %d" % (len(ta), len(tb)))
    common = [t for t in ta if t in tb]
    first = [t for t in common if ta[t][0] != tb[t][0]]
    if first:
        tokens.add("sums")
        info.append("first sum differs at tick %d" % first[0])
    first = [t for t in common if ta[t][1] != tb[t][1]]
    if first:
        tokens.add("winner")
        info.append("first winner differs at tick %d" % first[0])
    if sa != sb:
        tokens.add("seed")
    if ra != rb:
        if len(ra) == len(rb) and all(x[0] == y[0] and x[2:] == y[2:] for x, y in zip(ra, rb)):
            deltas = set(y[1] - x[1] for x, y in zip(ra, rb))
            if len(deltas) == 1:
                d = deltas.pop()
                tokens.add("shift:%+d" % d)
                info.append("the %d orders are the same, %+d ticks later" % (len(ra), d))
            else:                        # some orders later than others: the list says which ticks moved how many orders
                tokens.add("orders")
                moved = {}
                for x, y in zip(ra, rb):
                    moved[y[1] - x[1]] = moved.get(y[1] - x[1], 0) + 1
                info.append("the %d orders are the same, moved by %s" % (len(ra), ", ".join("%+d ticks x%d" % (k, moved[k]) for k in sorted(moved))))
        else:
            tokens.add("orders")
            n = next((i for i, (x, y) in enumerate(zip(ra, rb)) if x != y), min(len(ra), len(rb)))
            info.append("orders differ from order %d (%d against %d)" % (n, len(ra), len(rb)))
    return tokens, info


def expected():
    """core/test/wars/differs.txt: script -> the tokens listed for it"""
    out = {}
    if not DIFFERS.exists():
        return out
    for ln in DIFFERS.read_text(encoding="utf-8").splitlines():
        if not ln.strip() or ln.lstrip().startswith("#"):
            continue
        parts = [p.strip() for p in ln.split("|")]
        if len(parts) != 4 or not parts[0] or not parts[2].startswith("since ") or not parts[3]:
            raise SystemExit("differs.txt: a line needs script | tokens | since <commit> | why: " + ln)
        out.setdefault(parts[0], set()).update(t.strip() for t in parts[1].split(",") if t.strip())
    return out


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--keep", action="store_true", help="keep the release's folder and the runs")
    ap.add_argument("--smoke", action="store_true", help="only the SMOKE scripts")
    ap.add_argument("--shard", metavar="I/N", help="only every N-th script from I (0 to N-1): CI runs the scripts in N parallel jobs")
    ap.add_argument("--build", action="store_true", help="build both programs and keep the release: nothing is run")
    ap.add_argument("--prebuilt", action="store_true", help="use the programs of --build (core/built/same/release and pc/built)")
    a = ap.parse_args(argv)
    jobs = scripts()
    if a.names:
        jobs = [j for j in jobs if j[0] in a.names]
    if a.smoke:
        jobs = [j for j in jobs if j[0] in SMOKE]
    if a.shard:
        i, n = (int(x) for x in a.shard.split("/"))
        jobs = jobs[i::n]
    if a.list:
        for j in jobs:
            print("%-28s %s" % (j[0], j[4]))
        for name in SKIPPED:
            why = "the release cannot run its commands (holds, slot 1)" if name in NEWER_LEFT else "plays_war says it gives no orders (menus, pages, saves)"
            print("%-28s not compared: %s" % (name, why))
        return 0
    SCRATCH.mkdir(parents=True, exist_ok=True)
    if a.prebuilt:
        old_tree = SCRATCH / "release"
        exe_name = "head-dump.exe" if os.name == "nt" else "head-dump"
        old_exe, new_exe = old_tree / "pc" / "built" / exe_name, ROOT / "pc" / "built" / exe_name
        if not (old_exe.exists() and new_exe.exists() and (old_tree / "pc" / "built" / "MARENOX.DAT").exists()):
            raise SystemExit("--prebuilt: the programs of --build are not there")
    else:
        old_tree = export_release(SCRATCH / "release")
        old_exe = build_head(old_tree)
        new_exe = build_head(ROOT)
    if a.build:
        return 0
    want = expected()
    results = {}

    def both(job):
        ok_o, lo = run_one(old_exe, old_tree, "old", job)
        ok_n, ln = run_one(new_exe, ROOT, "new", job)
        return job[0], ok_o, parse(lo), ok_n, parse(ln)

    with ThreadPoolExecutor(JOBS) as pool:
        for name, ok_o, old, ok_n, new in pool.map(both, jobs):
            results[name] = (ok_o, old, ok_n, new)
    failures = 0
    for name, ok_o, old, ok_n, new in ((n,) + results[n] for n in [j[0] for j in jobs]):
        tokens, info = compare(old, new)
        listed = want.get(name, set())
        note = ""
        if not ok_o or not ok_n:
            note = "a program did not run to the end (old %s, new %s)" % (ok_o, ok_n)
            failures += 1
        elif tokens == listed:
            note = "same as listed" if tokens else "same"
        else:
            failures += 1
            if tokens - listed:
                note += " NOT LISTED: %s" % ",".join(sorted(tokens - listed))
            if listed - tokens:
                note += " LISTED BUT NOT SHOWN: %s" % ",".join(sorted(listed - tokens))
        print("%-28s %-40s %s" % (name, ",".join(sorted(tokens)) or "-", note.strip() + ("" if not info else "  (" + "; ".join(info) + ")")))
    known = set(j[0] for j in jobs)
    for name in sorted(want):
        if name not in known and not a.names and not a.shard and not a.smoke:
            failures += 1
            print("%-28s LISTED but no such script runs: %s" % (name, ",".join(sorted(want[name]))))
    print("%d scripts, %d failures" % (len(jobs), failures))
    if not a.keep and not a.prebuilt:
        shutil.rmtree(SCRATCH / "release", ignore_errors=True)
        shutil.rmtree(SCRATCH / "runs", ignore_errors=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
