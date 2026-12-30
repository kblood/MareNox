#!/usr/bin/env python3
"""Tests for tools/playcli.py. Run: python tools/test/test_playcli.py   (about a minute at most; no sound, no window).

1. every mission starts in the driver and loads from its toml;
2. a game played in two calls and the same commands in one call end with the same checksum, and a changed game file is refused;
3. the play lines of quorum-1 (translated to playcli commands) win the mission;
4. fog hides an enemy: a free war shows no enemy and no enemy letter on the look map at the start;
5. the words of a mission are shut by close, and an order then goes through;
6. the texts: a mission's own Goal: label is not doubled, several-word names are read, a bad make is refused, an empty list says none,
   the night band and a short power show in status, the hour's end is said, a hidden enemy's kill names no kind;
7. a refused order shows the words that are up and ends the list; a get-out goal shows its progress and its place on the look map.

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
    """one play line of missions/*.toml as playcli commands: the core's 'until' waits for the hive, so it is a wait of up to 60 s.
    Each order is preceded by close: a refused order ends the list, and the words that came up in a wait are read and closed first."""
    w = line.split()
    if not w:
        return []
    if w[0] == "build":
        return ["close", line]
    if w[0] == "field":
        return ["close", f"field hive {w[1]}"]
    if w[0] == "until":
        return ["wait 60"]
    if w[0] == "make":
        return ["close", f"make hive {w[2]} {w[1]}"]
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


def test_close_and_night(work):
    p = str(work / "close_q1.json")
    cli("new", p, "mission", "quorum-1", "seed", "1")
    r = cli(p, "close; build Hive 10,20")
    check(r.returncode == 0 and "The words are closed." in r.stdout and "Placed: building" in r.stdout,
          "close shuts the words and an order goes through", r.stdout + r.stderr)
    r2 = cli(p, "close")
    check("No words are up." in r2.stdout, "close again says that no words are up", r2.stdout + r2.stderr)
    w = str(work / "night_r3.json")
    cli("new", w, "mission", "remnant-3", "seed", "1")
    rs = cli(w, "wait 12; status")
    check("Night: rows 0 to 5 are in shadow now" in rs.stdout, "status names the night band", rs.stdout + rs.stderr)
    check("hidden: no enemy sees it while it stands still" in rs.stdout, "status says a hidden unit is hidden", rs.stdout)
    check("Goal: Goal:" not in rs.stdout and "Goal: Signe" in rs.stdout, "the mission goal has one label", rs.stdout)


def test_refusal_and_goal(work):
    p = str(work / "refuse_q1.json")
    cli("new", p, "mission", "quorum-1", "seed", "1")
    r = cli(p, "build hive 10,20; status")
    check("the words are up, 12 s to go: \"A hive on dust by the dark sand." in r.stdout and "close shuts them at once" in r.stdout,
          "a refused order says the words that are up, on the hint's line", r.stdout + r.stderr)
    check("Stopped at the refusal: the rest of the list is not done." in r.stdout and "Your units:" not in r.stdout,
          "a refused order ends the list", r.stdout + r.stderr)
    g = str(work / "exit_q3.json")
    cli("new", g, "mission", "quorum-3", "seed", "1")
    rl = cli(g, "close; look")
    check(any(ln[:2] == "22" and ln[4 + 27:4 + 28] == "X" for ln in rl.stdout.splitlines()) and "X goal place" in rl.stdout,
          "the look map draws the goal place of an at-win", rl.stdout + rl.stderr)
    rs = cli(g, "status")
    check("At exit: watcher 0 of 1, sparks 0 of 2, stilt 0 of 1; hold 0 of 200 s" in rs.stdout,
          "a get-out goal shows its progress in status", rs.stdout + rs.stderr)


def test_theirs_finished(work):
    w = str(work / "theirs_war.json")
    cli("new", w, "war", "quorum", "mandate", "level", "1", "seed", "5", "map", "crater")
    r = cli(w, "wait 60 quiet; wait 60 quiet; wait 60 quiet; end")
    m = re.search(r"Theirs: units made \d+, units lost \d+; buildings finished (\d+)", r.stdout)
    check(r.returncode == 0 and m is not None and int(m.group(1)) > 0,
          "the end line counts the computer's finished buildings", r.stdout + r.stderr)


def test_texts():
    m = PC.MS.Mission("remnant-3")
    check(PC.mission_goal("en", m) == "Goal: Signe on the pad, clear 60 s", "a goal that has its label keeps one",
          PC.mission_goal("en", m))
    q = PC.MS.Mission("quorum-1")
    check(PC.mission_goal("en", q).startswith("Goal: 200 helium"), "a goal without a label gets one", PC.mission_goal("en", q))
    got = PC.parse_command("build Burning Glass 20,20")
    check(got[0] == "ORD" and got[1].startswith("build ") and got[1].endswith(" 20 20"), "a building name of several words", str(got))
    got = PC.parse_command("make Hive mote 3")
    check(got[1] == f"make k{PC.BLD_IDX['hive']} {PC.UNIT_IDX['mote']} 3", "make reads BLD KIND N", str(got))
    try:
        PC.parse_command("make hive mote x")
        check(False, "make with a bad count is refused", "accepted")
    except PC.Fail:
        check(True, "make with a bad count is refused")
    text = PC.render_can("en", [["CV", "5", "0"]])
    check(text[-1] == "  none", "an empty list of units says none", "\n".join(text))
    text = PC.render_wait("en", 60, 35990, [36000, 5, 5, 0, 0, -1], [], None, 0)
    check("The hour of game time is up (60:00)" in text, "a wait that reaches the hour says so", text)
    ev = PC.event_text("en", "E 3 100 KILL U -1 255 4 5".split(), None)
    check(ev == "You destroyed an enemy unit at 4,5.", "a hidden enemy killed is not named", ev)
    rows = [["V", "0", "500", "0", "20", "0", "0", "0", "-1", "0", "1", "0"], ["DK", "-1", "-1"],
            ["B", "1", str(PC.BLD_IDX["glass"]), "10", "10", "100", "0", "0", "0", "0", "100"]]
    check("big weapon ready in 100 s" in "\n".join(PC.render_status("en", rows, None, None)),
          "the big weapon status gives the time to go (225 charge, 100 in)")
    # hits are counted in a wait and do not stop it
    text = PC.render_wait("en", 12, 0, [120, 5, 5, 0, 0, -1], ["E 3 100 HIT U 2 5 4 5", "E 4 110 HIT B 1 3 4 4"], None, 0)
    check("2 hits on your units and buildings." in text and "Stopped early" not in text, "hits are counted and do not stop a wait", text)
    # the power cause: finished buildings only; a solar building in the shadow makes nothing
    def b_row(i, kind, y, left=0):
        return ["B", str(i), str(PC.BLD_IDX[kind]), "4", str(y), "100", str(left), "0", "0", "0", "0"]
    rows = [b_row(0, "core", 26), b_row(1, "glass", 10), b_row(2, "petals", 31), b_row(3, "hive", 20, left=5)]
    text = PC.power_cause("en", rows, ["DK", "30", "31"])
    check(text.startswith("made 20 (") and "used 30: " in text and text.endswith("; solar gives nothing now"),
          "the power cause counts finished buildings and names the shadow", text)
    text = PC.power_cause("en", rows, ["DK", "-1", "-1"])
    check(text.startswith("made 44 (") and "solar" not in text, "the power cause has no solar line without a shadow", text)


def main():
    keep = os.environ.get("PLAYCLI_TEST_DIR")
    work = Path(keep) if keep else Path(tempfile.mkdtemp(prefix="playcli-test-"))
    work.mkdir(parents=True, exist_ok=True)
    try:
        test_missions_start(work)
        test_replay(work)
        test_play_wins(work)
        test_fog_hides_enemy(work)
        test_close_and_night(work)
        test_refusal_and_goal(work)
        test_theirs_finished(work)
        test_texts()
    finally:
        if not keep:
            shutil.rmtree(work, ignore_errors=True)
    print("all tests passed" if not FAILS else f"{len(FAILS)} test(s) failed: {', '.join(FAILS)}")
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
