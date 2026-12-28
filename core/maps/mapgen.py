"""Makes maps.h from the *.txt here: 16 x 16 letters (32 x 32 tiles) or 32 x 32 (64 x 64 tiles)."""
import pathlib
HERE = pathlib.Path(__file__).parent
LETTERS = ".sdrbci"
out = ["/* Made by mapgen.py from the texts here. A letter is 2 x 2 tiles. */"]
for f in sorted(HERE.glob("*.txt")):
    rows = f.read_text().split()
    n = len(rows)
    if n not in (16, 32) or any(len(r) != n for r in rows) or set("".join(rows)) - set(LETTERS):
        raise SystemExit(f"{f.name}: want 16 or 32 rows as long as they are many, of the letters {LETTERS}")
    out.append(f"static const unsigned char map_{f.stem}[{n * n}] = {{")
    out += ["    " + ", ".join(str(ord(c)) for c in r) + "," for r in rows]
    out.append("};")
(HERE / "maps.h").write_text("\n".join(out) + "\n", newline="\n")
