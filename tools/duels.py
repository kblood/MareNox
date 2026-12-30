#!/usr/bin/env python3
"""The duel lines of docs/UNITS.md, computed from rules/roster.toml and its [versus] table.

  python tools/duels.py [--no-arena]

For every unit the page gets these bullet lines, and only these are touched:
  - Beats, Beaten by: 1 against 1, no range, no bonuses, no shadow. Opponents are the units of the other sides.
  - Even: only when two units kill each other at the same time (written only when there are any).
  - Same price, whole armies: fighters only (damage, role fast, heavy or long). From balance/arena.py: the
    whole army of this kind against the whole mixed army of each other side, at equal worth. Needs clang
    (PC_CLANG, default C:/Program Files/LLVM/bin/clang.exe). --no-arena keeps the lines already in the page.

Rules (docs/UNITS.md, section 1):
  eff = max(1, damage x versus[attacker role][target role] / 100), rounded to the nearest, halves up
  (core/tables.py dmg_row: (damage x v + 50) // 100).
  shots = ceil(hp / eff); ticks = shots x reload; the side that kills first (fewer ticks) wins.
  "(no return)" when the unit that is hit has no weapon.
"""
import os
import re
import sys
import tomllib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGE = os.path.join(ROOT, "docs", "UNITS.md")
ROSTER = os.path.join(ROOT, "rules", "roster.toml")
ROLES = ["fast", "heavy", "long", "support", "collector", "building"]  # column order of [versus], as tables.py
SIDES = ["quorum", "mandate", "remnant"]
FIGHTER_ROLES = ("fast", "heavy", "long")
LABEL = re.compile(r"^- \*\*(Beats|Beaten by|Even|Same price, whole armies):\*\*")
HEAD = re.compile(r"^### (.+?)(?: \(.*)?$")


def load_roster():
    with open(ROSTER, "rb") as f:
        return tomllib.load(f)


def armed(u):
    return u["damage"] > 0 and u["reload"] > 0


def eff(r, att, tgt):
    row = r["versus"][att["role"]]
    return max(1, (att["damage"] * row[ROLES.index(tgt["role"])] + 50) // 100)


def shots(r, att, tgt):
    return -(-tgt["hp"] // eff(r, att, tgt))  # ceil


def ticks(r, att, tgt):
    return shots(r, att, tgt) * att["reload"]


def seconds(t):
    return "%d.%d" % (t // 10, t % 10)  # ticks are whole tenths of a second


def shot_word(n):
    return "1 shot" if n == 1 else "%d shots" % n


def duel_lines(r, key):
    """The Beats, Beaten by, Even and (fighters) Same price texts of one unit, without the arena part."""
    me = r["units"][key]
    beats, beaten, even = [], [], []
    for other_key, o in r["units"].items():
        if o["side"] == me["side"]:
            continue
        name = o["en"]
        mine = ticks(r, me, o) if armed(me) else None
        its = ticks(r, o, me) if armed(o) else None
        if mine is None and its is None:
            continue
        if its is None or (mine is not None and mine < its):
            # I kill it first (it cannot hit back)
            n = shots(r, me, o)
            if armed(o):
                beats.append("%s (you %s %s s; it %s %s s)" % (name, shot_word(n), seconds(mine), shot_word(shots(r, o, me)), seconds(its)))
            else:
                beats.append("%s %s %s s (no return)" % (name, shot_word(n), seconds(mine)))
        elif mine is None or its < mine:
            # it kills me first
            n = shots(r, o, me)
            if armed(me):
                beaten.append("%s (you %s %s s; it %s %s s)" % (name, shot_word(shots(r, me, o)), seconds(mine), shot_word(n), seconds(its)))
            else:
                beaten.append("%s %s %s s (no return)" % (name, shot_word(n), seconds(its)))
        else:
            even.append("%s (%s s each)" % (name, seconds(mine)))
    beats_txt = "; ".join(beats) + "." if beats else "none."
    if not armed(me):
        beats_txt = "none (no weapon)."
    beaten_txt = "; ".join(beaten) + "." if beaten else "none."
    return beats_txt, beaten_txt, ("; ".join(even) + ".") if even else None


def fighter(u):
    return bool(u["damage"]) and u["role"] in FIGHTER_ROLES


def arena_results(r, keys):
    """Same price, whole armies: {(unit, side): (mean, worst, best)} from balance/arena.py, percent of worth left."""
    sys.path.insert(0, os.path.join(ROOT, "balance"))
    import arena  # noqa: E402  (needs clang; builds into core/built and removes it again)

    tag = "duels%d" % os.getpid()
    rr, (exe, _) = arena.build([], tag)
    out = {}
    try:
        for key in keys:
            for side in SIDES:
                if side == rr["units"][key]["side"]:
                    continue
                out[(key, side)] = arena.fight(exe, rr, {key: 10}, arena.MIXED[side])
    finally:
        d = os.path.join(ROOT, "core", "built", "arena-" + tag)
        for f in os.listdir(d):
            os.remove(os.path.join(d, f))
        os.rmdir(d)
    return out


def unit_block(r, key, arena_res, old_same):
    """The new bullet lines of one unit. arena_res: {(unit, side): (mean, worst, best)}; without arena
    the old same-price line of the page is kept (old_same)."""
    beats, beaten, even = duel_lines(r, key)
    block = ["- **Beats:** " + beats, "- **Beaten by:** " + beaten]
    if even:
        block.append("- **Even:** " + even)
    parts = []
    for side in SIDES:
        if (key, side) in arena_res:
            mean, low, high = arena_res[(key, side)]
            parts.append("against %s's army %d %% of its worth left (range %d..%d)" % (r["sides"][side]["en"], mean, low, high))
    if parts:
        block.append("- **Same price, whole armies:** " + "; ".join(parts)
                     + ". Minus: the other army wins. From balance/arena.py, equal worth.")
    elif old_same:
        block.append(old_same)
    return block


def section_of(lines, by_name):
    """The unit key of each line of the page (None outside a unit's section)."""
    key, keys = None, []
    for line in lines:
        m = HEAD.match(line)
        if m:
            key = by_name.get(m.group(1))
        elif line.startswith("## "):
            key = None
        keys.append(key)
    return keys


def main():
    use_arena = "--no-arena" not in sys.argv[1:]
    r = load_roster()
    by_name = {u["en"]: k for k, u in r["units"].items()}
    keys = [k for k, u in r["units"].items() if fighter(u)]
    arena_res = arena_results(r, keys) if use_arena else {}

    with open(PAGE, encoding="utf-8") as f:
        lines = f.read().split("\n")
    where = section_of(lines, by_name)
    old_same = {}
    for line, key in zip(lines, where):
        if key and line.startswith("- **Same price, whole armies:**"):
            old_same[key] = line

    out, done = [], set()
    for line, key in zip(lines, where):
        if key is not None and LABEL.match(line):
            if key not in done:
                out.extend(unit_block(r, key, arena_res, old_same.get(key)))
                done.add(key)
            continue  # the old duel lines of this unit are replaced
        out.append(line)

    missing = sorted(set(r["units"]) - done)
    if missing:
        sys.exit("no duel lines written for: " + ", ".join(missing))
    with open(PAGE, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print("units: %d; fighters: %d; same-price results: %d" % (len(done), len(keys), len(arena_res)))


if __name__ == "__main__":
    main()
