"""Makes maps.h from the *.txt here: 16 x 16 letters (32 x 32 tiles) or 32 x 32 (64 x 64 tiles).

Before it writes, every map is checked to be the same seen from both ends: letter (row, col) equals letter (n-1-row, n-1-col),
which is tile (x, y) against (31-x, 31-y) on a 16-letter map. The start places are checked too: a main building is 3 x 2 tiles
and its top-left tile is the anchor, so the north-west base at 3,3 turns into the south-east one at 26,27 (31-5, 31-4).
A map that fails stops the build. `python mapgen.py` checks and writes maps.h; `python mapgen.py --check` only checks."""
import pathlib
import sys
HERE = pathlib.Path(__file__).parent
LETTERS = ".sdrbci"
NW_BASE = (3, 3)                        # the anchor of a 3 x 2 main building in the north-west (core/test/game.c, pc/game.c)
SE_BASE = (26, 27)                      # the same building seen from the south-east
BASE_SIZE = (3, 2)
SAND = "sd"                             # sand and dark sand: both hold loads (nox_start)


def check(name, rows):
    """Returns the list of faults, and a short report of sand and dark sand per end."""
    n = len(rows)
    bad = []
    for r in range(n):
        for c in range(n):
            if (r, c) < (n - 1 - r, n - 1 - c) and rows[r][c] != rows[n - 1 - r][n - 1 - c]:     # each pair once
                bad.append(f"letter {r},{c} is {rows[r][c]!r}, its turn {n - 1 - r},{n - 1 - c} is {rows[n - 1 - r][n - 1 - c]!r}")
    if n == 16:
        tiles = 2 * n - 1                # 31: tile x is seen as 31 - x from the other end
        turn = (tiles - (NW_BASE[0] + BASE_SIZE[0] - 1), tiles - (NW_BASE[1] + BASE_SIZE[1] - 1))
        if turn != SE_BASE:
            bad.append(f"the south-east base {SE_BASE} is not the turn of the north-west one {NW_BASE} (it should be {turn})")
    nw = sum(1 for r in range(n // 2) for c in range(n // 2) for ch in rows[r][c] if ch in SAND)
    se = sum(1 for r in range(n // 2, n) for c in range(n // 2, n) for ch in rows[r][c] if ch in SAND)
    return bad, f"{name}: sand letters north-west {nw}, south-east {se}; dark {sum(r.count('d') for r in rows)}"


def main():
    faults = []
    out = ["/* Made by mapgen.py from the texts here. A letter is 2 x 2 tiles. */"]
    for f in sorted(HERE.glob("*.txt")):
        rows = f.read_text().split()
        n = len(rows)
        if n not in (16, 32) or any(len(r) != n for r in rows) or set("".join(rows)) - set(LETTERS):
            raise SystemExit(f"{f.name}: want 16 or 32 rows as long as they are many, of the letters {LETTERS}")
        bad, report = check(f.name, rows)
        print(report + ("" if bad else "  (same from both ends)"))
        faults += [f"{f.name}: {b}" for b in bad]
        out.append(f"static const unsigned char map_{f.stem}[{n * n}] = {{")
        out += ["    " + ", ".join(str(ord(c)) for c in r) + "," for r in rows]
        out.append("};")
    if faults:
        raise SystemExit("maps that are not the same from both ends:\n  " + "\n  ".join(faults[:40]))
    if "--check" not in sys.argv:
        (HERE / "maps.h").write_text("\n".join(out) + "\n", newline="\n")


if __name__ == "__main__":
    main()
