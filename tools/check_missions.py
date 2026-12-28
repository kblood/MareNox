#!/usr/bin/env python3
"""Checks a mission page against its mission files and its scenes.

    python tools/check_missions.py            every side that has a page
    python tools/check_missions.py quorum     one side: quorum, mandate or remnant

For a side the page is docs/missions/<side>.md, the rules are missions/<side>-<n>.toml,
the story scenes are scenes/<side>-<n>.scene and the roster is rules/roster.toml.
Exit code 1 when something differs. A side that agrees prints "<side>: ok".

The form the page must have. The mission heading is "## Q1. ..." for quorum, "## M1 ..."
for mandate, "## R1. ..." for remnant (the letter is the side's first letter).

- The first ```toml block under the heading holds exactly the keys foe, clock, buildings,
  units, win, hold, lose, map, places and timetable, copied from the file. A key the file
  does not give has the value 0 in the block (hold).
- The prose has one line each, starting with:
    - Clock: N s                   N is the file's clock.
    - Start: ...                   `kind` xN for each unit or house of the side at 0 s, and N sand.
    - Allowed units: ...           the file's units in backticks, or the word none.
    - Allowed buildings: ...       the file's buildings in backticks, or the word none.
    - Places: `name` (x, y), ...   every place of the file, x from the west, y from the north.
    - Win: ...                     the file's win conditions in backticks; N s when hold is N.
    - Lose: ...                    the file's lose conditions in backticks.
- Every text of the file ([task], [won], [lost], [say.*], English and Danish) and every
  say line of the mission's scene is quoted in the section, and no other text is quoted
  there. A line starting with "- Found" or "- Later" is not compared: no file gives it.
- The page header (above the first mission heading) has every map letter in backticks.
"""

import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEYS = ("foe", "clock", "buildings", "units", "win", "hold", "lose", "map", "places", "timetable")
SIDES = ("quorum", "mandate", "remnant")
LETTER = {"quorum": "Q", "mandate": "M", "remnant": "R"}
TILES = ".sdrbci"
MISSIONS = range(1, 7)
PROSE_LABELS = ("Clock", "Start", "Allowed units", "Allowed buildings", "Places", "Win", "Lose")
LABEL = re.compile(r"^- (Clock|Start|Allowed units|Allowed buildings|Places|Win|Lose): (.*)$")
EXEMPT = re.compile(r"^- (Found|Later)\b")
SAY = re.compile(r'^say (da|en) "(.*)"\s*$')


def owner_of(kind, roster):
    for table in ("units", "buildings"):
        entry = roster.get(table, {}).get(kind)
        if entry:
            return entry.get("side")
    return None


def sections(text, side):
    """Mission number -> the heading line and the text up to the next '## ' heading."""
    letter = LETTER[side]
    heads = list(re.finditer(r"^## ", text, re.M))
    found = {}
    for i, head in enumerate(heads):
        end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        line_end = text.find("\n", head.start())
        line = text[head.start(): line_end if line_end >= 0 else len(text)]
        match = re.match(rf"## {letter}(\d)\b", line)
        if match:
            found.setdefault(int(match.group(1)), (line, text[head.start(): end]))
    return found


def file_texts(m):
    """Every text the file says or shows: (label, text)."""
    out = []
    for table in ("task", "won", "lost"):
        for lang in ("en", "da"):
            if lang in m.get(table, {}):
                out.append((f"[{table}] {lang}", m[table][lang]))
    for name, entry in m.get("say", {}).items():
        for lang in ("en", "da"):
            if lang in entry:
                out.append((f"[say.{name}] {lang}", entry[lang]))
    return out


def scene_says(path):
    texts = []
    for line in path.read_text(encoding="utf-8").splitlines():
        match = SAY.match(line.strip())
        if match:
            texts.append(match.group(2))
    return texts


def check_mission(tag, side, name, m, section, roster, faults):
    """Checks one mission. Returns how many quoted texts were left out of the comparison."""
    blocks = re.findall(r"```toml\n(.*?)```", section, re.S)
    visible = re.sub(r"```.*?```", "", section, flags=re.S)

    if not blocks:
        faults.append(f"{tag}: no ```toml block under the heading")
    else:
        try:
            block = tomllib.loads(blocks[0])
        except tomllib.TOMLDecodeError as err:
            faults.append(f"{tag}: the toml block does not parse: {err}")
            block = None
        if block is not None:
            if set(block) != set(KEYS):
                faults.append(f"{tag}: toml block has keys {sorted(block)}; it must have the ten keys")
            want = {k: m.get(k) for k in KEYS}
            want["hold"] = m.get("hold", 0)
            for key in KEYS:
                if key not in block:
                    continue
                if key == "timetable":
                    same = [x.rstrip() for x in str(block[key]).splitlines()] == \
                           [x.rstrip() for x in str(want[key]).splitlines()]
                else:
                    same = block[key] == want[key]
                if not same:
                    faults.append(f"{tag}: block {key} differs from missions/{name}.toml")

    rows = [t.split() for t in m.get("timetable", "").splitlines() if t.split()]
    map_rows = m.get("map", "").splitlines()
    if len(map_rows) != 16 or any(len(r) != 16 or not set(r) <= set(TILES) for r in map_rows):
        faults.append(f"{tag}: map in missions/{name}.toml is not 16 lines of 16 letters from {TILES}")

    used = {t[2] for t in rows if len(t) >= 3 and t[1] == "say"}
    says = m.get("say", {})
    for say in sorted(used - set(says)):
        faults.append(f"{tag}: timetable says {say}, and there is no [say.{say}]")
    for say in sorted(set(says) - used):
        faults.append(f"{tag}: [say.{say}] is never said in the timetable")

    start = {}
    for t in rows:
        if t[0] != "0" or len(t) < 3:
            continue
        if t[1] == "house":
            kind, count = t[2], 1
        elif t[1] == "unit" and len(t) >= 4:
            kind, count = t[3], int(t[2])
        else:
            continue
        if owner_of(kind, roster) == side:
            start[kind] = start.get(kind, 0) + count

    labels = {}
    for line in visible.splitlines():
        match = LABEL.match(line)
        if match:
            labels.setdefault(match.group(1), []).append(match.group(2))
    for lab in PROSE_LABELS:
        if len(labels.get(lab, [])) != 1:
            faults.append(f"{tag}: needs one '- {lab}:' line, has {len(labels.get(lab, []))}")
    if any(len(labels.get(lab, [])) != 1 for lab in PROSE_LABELS):
        return 0

    def one(lab):
        return labels[lab][0]

    clock = re.match(r"(\d+) s\b", one("Clock"))
    if not clock or int(clock.group(1)) != m.get("clock"):
        faults.append(f"{tag}: Clock line does not say {m.get('clock')} s")

    line = one("Start")
    sand = m.get("sand", 0)
    if not re.search(rf"\b{sand} sand\b", line):
        faults.append(f"{tag}: Start line does not say {sand} sand")
    got = {k: int(v) for k, v in re.findall(r"`([a-z-]+)` x(\d+)", line)}
    if got != start:
        faults.append(f"{tag}: Start line lists {got}, the file's start for the side is {start}")

    for lab, key in (("Allowed units", "units"), ("Allowed buildings", "buildings")):
        line = one(lab)
        ids = set(re.findall(r"`([a-z-]+)`", line))
        want_ids = set(m.get(key, []))
        if want_ids:
            if ids != want_ids:
                faults.append(f"{tag}: {lab} lists {sorted(ids)}, the file has {sorted(want_ids)}")
        elif ids or "none" not in line:
            faults.append(f"{tag}: {lab} must say none, the file has no {key}")

    got_places = {n: [int(x), int(y)] for n, x, y in re.findall(r"`([A-Za-z0-9]+)` \((\d+), (\d+)\)", one("Places"))}
    if got_places != {k: list(v) for k, v in m.get("places", {}).items()}:
        faults.append(f"{tag}: Places line differs from the file's [places]")

    for lab, key in (("Win", "win"), ("Lose", "lose")):
        line = one(lab)
        if sorted(re.findall(r"`([^`]+)`", line)) != sorted(m.get(key, [])):
            faults.append(f"{tag}: {lab} line differs from the file's {key}")
    hold = m.get("hold", 0)
    if hold and f"{hold} s" not in one("Win"):
        faults.append(f"{tag}: Win line does not say {hold} s (the file's hold)")

    known = {}
    for label, text in file_texts(m):
        known[text] = f"missions/{name}.toml {label}"
    scene = ROOT / "scenes" / f"{name}.scene"
    if not scene.exists():
        faults.append(f"{tag}: scenes/{name}.scene is missing")
    else:
        for text in scene_says(scene):
            known.setdefault(text, f"scenes/{name}.scene")

    kept = "\n".join(x for x in visible.splitlines() if not EXEMPT.match(x))
    left_out = sum(len(re.findall(r'"([^"\n]*)"', x)) for x in visible.splitlines() if EXEMPT.match(x))
    quoted = set(re.findall(r'"([^"\n]*)"', kept))
    for text, where in known.items():
        if text not in quoted:
            faults.append(f"{tag}: not quoted on the page ({where}): {text}")
    for text in sorted(quoted - set(known)):
        faults.append(f"{tag}: quoted, but in no file or scene: {text}")
    return left_out


def check_side(side, roster, faults, notes):
    page = ROOT / "docs" / "missions" / f"{side}.md"
    if not page.exists():
        faults.append(f"{side}: docs/missions/{side}.md is missing")
        return
    text = page.read_text(encoding="utf-8")
    letter = LETTER[side]
    first = re.search(rf"^## {letter}\d\b", text, re.M)
    header = text[: first.start()] if first else text
    for ch in TILES:
        if f"`{ch}`" not in header:
            faults.append(f"{side}: the page header does not explain the map letter `{ch}`")
    secs = sections(text, side)
    left_out = 0
    for n in MISSIONS:
        name = f"{side}-{n}"
        tag = f"{side} {letter}{n}"
        if n not in secs:
            faults.append(f"{tag}: no heading '## {letter}{n}'")
            continue
        path = ROOT / "missions" / f"{name}.toml"
        if not path.exists():
            faults.append(f"{tag}: missions/{name}.toml is missing")
            continue
        m = tomllib.loads(path.read_text(encoding="utf-8"))
        left_out += check_mission(tag, side, name, m, secs[n][1], roster, faults)
    if left_out:
        notes.append(f"{side}: {left_out} quoted texts under Found or Later lines were not compared")


def main(argv):
    roster = tomllib.loads((ROOT / "rules" / "roster.toml").read_text(encoding="utf-8"))
    sides = argv or [s for s in SIDES if (ROOT / "docs" / "missions" / f"{s}.md").exists()]
    exit_code = 0
    for side in sides:
        if side not in SIDES:
            print(f"unknown side {side}; use one of {', '.join(SIDES)}")
            exit_code = 1
            continue
        faults, notes = [], []
        check_side(side, roster, faults, notes)
        for fault in faults:
            print(f"FAULT {fault}")
        for note in notes:
            print(f"note: {note}")
        if faults:
            print(f"{side}: {len(faults)} faults")
            exit_code = 1
        else:
            print(f"{side}: ok")
    return exit_code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
