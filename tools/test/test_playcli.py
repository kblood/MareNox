#!/usr/bin/env python3
"""Tests for tools/playcli.py. Run: python tools/test/test_playcli.py   (about a minute at most; no sound, no window).

1. every mission starts in the driver and loads from its toml;
2. a game played in two calls and the same commands in one call end with the same checksum, and a changed game file is refused;
3. the play lines of quorum-1 (translated to playcli commands) win the mission;
4. fog hides an enemy: a free war shows no enemy and no enemy letter on the look map at the start.

The games are written to PLAYCLI_TEST_DIR (default: a new temporary folder, removed at the end).
"""
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = HERE.parent / "playcli.py"
ROOT = HERE.parent.parent
MISSIONS = sorted(p.stem for p in (ROOT / "missions").glob("*.toml"))
FAILS = []


def load_tool():
    spec = importlib.util.spec_from_file_location("playcli", TOOL)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


PC = load_tool()


def check(ok, name, detail=""):
    if ok:
        print(f"ok   {name}")
    else:
        print(f"FAIL {name}: {detail}")
        FAILS.append(name)


def cli(*args):
    env = dict(os.environ, PYTHONUTF8="1")
    return subprocess.run([sys.executable, str(TOOL), *args], capture_output=True, text=True, encoding="utf-8", env=env)


def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def test_missions_start(work):
    PC.ensure_driver()
    bad = []
    for name in MISSIONS:
        start = {"type": "mission", "name": name, "seed": 1}
        try:
            PC.mission_of(start)                       # the mission file loads with the core's checks
            out = PC.Out(PC.run_driver([PC.start_line(start), "ADV 0"]))
            if out.sums.get(0) is None:
                bad.append(f"{name}: no start line")
        except (PC.Fail, AssertionError, ValueError, KeyError) as e:
            bad.append(f"{name}: {e}")
    check(not bad, f"all {len(MISSIONS)} missions start", "; ".join(bad))


def test_replay(work):
    a, b = str(work / "replay_a.json"), str(work / "replay_b.json")
    r = cli("new", a, "mission", "quorum-1", "seed", "2")
    check(r.returncode == 0, "new game for the replay test", r.stderr)
    r1 = cli(a, "wait 12; build hive 10,20")
    r2 = cli(a, "wait 30")
    check(r1.returncode == 0 and r2.returncode == 0, "game A: two calls", r1.stderr + r2.stderr)
    cli("new", b, "mission", "quorum-1", "seed", "2")
    r3 = cli(b, "wait 12; build hive 10,20; wait 30")
    check(r3.returncode == 0, "game B: one call", r3.stderr)
    ga, gb = load(a), load(b)
    check(ga["sum"] == gb["sum"] and ga["tick"] == gb["tick"] > 120,
          "two calls and one call give the same checksum at the same tick", f"A {ga['sum']} {ga['tick']} B {gb['sum']} {gb['tick']}")
    # a game file that was changed does not replay: the call stops and the file stays as it is
    ga["entries"][0]["sum"] = "0000"
    Path(a).write_text(json.dumps(ga), encoding="utf-8")
    before = Path(a).read_text(encoding="utf-8")
    r4 = cli(a, "status")
    check(r4.returncode != 0 and "does not replay" in r4.stderr, "a changed game file is refused", r4.stdout + r4.stderr)
    check(Path(a).read_text(encoding="utf-8") == before, "a refused game file is not changed")


def translate(line):
    """one play line of missions/*.toml as playcli commands: the core's 'until' waits for the hive, so it is a wait of up to 60 s"""
    w = line.split()
    if not w:
        return []
    if w[0] == "build":
        return [line]
    if w[0] == "field":
        return [f"field hive {w[1]}"]
    if w[0] == "until":
        return ["wait 60"]
    if w[0] == "make":
        return [f"make hive {w[2]} {w[1]}"]
    if w[0] == "wait":
        return [f"wait {w[1]}"]
    raise AssertionError(f"play line not translated: {line}")


def test_play_wins(work):
    p = str(work / "play_q1.json")
    cli("new", p, "mission", "quorum-1", "seed", "1")
    toml = tomllib.loads((ROOT / "missions" / "quorum-1.toml").read_text(encoding="utf-8"))
    steps = ["wait 12"]                                 # the words at the start: a click is refused until they are read
    for block in toml["play"]:
        for line in block.strip().split("\n"):
            steps += translate(line)
    steps += ["wait 60"] * 13                          # the rest of the clock (800 s): the win stops the game
    r = cli(p, "; ".join(steps))
    won = "THE WAR IS OVER: you won." in r.stdout
    check(r.returncode == 0 and won, "the quorum-1 play lines win the mission", (r.stderr or r.stdout)[-600:])
    if won:
        check("Two hundred helium in the bank." in r.stdout, "the mission's won text is said")


def test_fog_hides_enemy(work):
    w = str(work / "fog_war.json")
    r0 = cli("new", w, "war", "quorum", "mandate", "level", "1", "seed", "5", "map", "crater")
    check(r0.returncode == 0, "new free war", r0.stderr)
    rs = cli(w, "status")
    check(rs.returncode == 0 and "Enemies in sight now:\n  none" in rs.stdout, "status shows no enemy at the start", rs.stdout + rs.stderr)
    rl = cli(w, "look")
    grid = [ln[4:] for ln in rl.stdout.splitlines() if re.match(r"^\s?\d+[~ ] ", ln)]
    check(len(grid) == 32, "the look map has 32 rows", rl.stdout[:300])
    enemy = [c for row in grid for c in row if c.isalpha() and c.islower()]
    check(not enemy, "the look map shows no enemy letter at the start", "".join(enemy)[:40])


def main():
    keep = os.environ.get("PLAYCLI_TEST_DIR")
    work = Path(keep) if keep else Path(tempfile.mkdtemp(prefix="playcli-test-"))
    work.mkdir(parents=True, exist_ok=True)
    try:
        test_missions_start(work)
        test_replay(work)
        test_play_wins(work)
        test_fog_hides_enemy(work)
    finally:
        if not keep:
            shutil.rmtree(work, ignore_errors=True)
    print("all tests passed" if not FAILS else f"{len(FAILS)} test(s) failed: {', '.join(FAILS)}")
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
