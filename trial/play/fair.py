"""Map fairness for two people: compares the two free-war starts (core footprint 3x2 at 3,3 and 26,27) on each core/maps/*.txt."""
import sys, pathlib, math
from collections import deque
ROOT = pathlib.Path("C:/Devstuff/GameDev/temp/mn2-mp")
W = 32
BASE = {"NW": (3, 3), "SE": (26, 27)}           # footprint anchor (north-west corner), core size 3 x 2
FOOT = {k: [(x + i, y + j) for i in range(3) for j in range(2)] for k, (x, y) in BASE.items()}

def load(path):
    rows = path.read_text().split()
    g = [[None] * W for _ in range(W)]
    for y in range(W):
        for x in range(W):
            c = rows[y >> 1][x >> 1]
            g[y][x] = c
    for y in range(W):
        for x in range(W):
            if x in (0, W - 1) or y in (0, W - 1):
                g[y][x] = "wall"
    return rows, g

def sym(rows):
    n = len(rows)
    return sum(1 for r in range(n) for c in range(n) if rows[r][c] != rows[n - 1 - r][n - 1 - c])

def bfs(g, start_tiles, bad):
    dist = {}
    q = deque()
    for t in start_tiles:
        dist[t] = 0
        q.append(t)
    while q:
        x, y = q.popleft()
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                nx, ny = x + dx, y + dy
                if (dx or dy) and 0 <= nx < W and 0 <= ny < W and (nx, ny) not in dist and g[ny][nx] not in bad:
                    dist[(nx, ny)] = dist[(x, y)] + 1
                    q.append((nx, ny))
    return dist

def analyse(name):
    rows, g = load(ROOT / "core/maps" / f"{name}.txt")
    out = {"map": name, "letter_sym_mismatch": sym(rows)}
    for k in BASE:
        fx = [p[0] for p in FOOT[k]]; fy = [p[1] for p in FOOT[k]]
        ctr = (sum(fx) / len(fx), sum(fy) / len(fy))
        def nearest(kind):
            best = None
            for y in range(W):
                for x in range(W):
                    if g[y][x] == kind:
                        d = min(math.hypot(x - a, y - b) for a, b in FOOT[k])
                        best = d if best is None or d < best else best
            return None if best is None else round(best, 1)
        def count(kinds, r):
            return sum(1 for y in range(W) for x in range(W) if g[y][x] in kinds and math.hypot(x - ctr[0], y - ctr[1]) <= r)
        # room for a core-sized (3 x 2) house on dust or rock, anchors within 8 tiles of the centre, no sand or rim or boulder under it
        room = 0
        for y in range(1, W - 2):
            for x in range(1, W - 3):
                if math.hypot(x + 1 - ctr[0], y + 0.5 - ctr[1]) <= 8 and all(g[y + j][x + i] in (".", "r") for i in range(3) for j in range(2)):
                    room += 1
        out[k] = {"sand_near": nearest("s"), "dark_near": nearest("d"), "boulder_near": nearest("b"), "rim_near": nearest("c"),
                  "sand_r8": count("sd", 8), "dark_r8": count("d", 8), "sand_r12": count("sd", 12),
                  "rock_r8": count("r", 8), "boulder_r8": count("b", 8), "rim_r8": count("c", 8), "room_anchors_r8": room}
    # walking and hover path between the two cores
    wm = bfs(g, FOOT["NW"], {"b", "c", "wall"})
    hv = bfs(g, FOOT["NW"], {"b", "wall"})
    tgt = FOOT["SE"]
    out["walk_path"] = min([wm[t] for t in tgt if t in wm], default=None)
    out["hover_path"] = min([hv[t] for t in tgt if t in hv], default=None)
    sand_tiles = sum(1 for y in range(W) for x in range(W) if g[y][x] in ("s", "d"))
    out["sand_tiles"] = sand_tiles
    return out

def night_steps():
    # core: dark tile row y when (uint8)(front + y - 32) < 12, front 0..43; front += 1 every 80 ticks
    first = {}
    for name, y in (("NW", 3), ("SE", 27)):
        dark = [f for f in range(44) if ((f + y - 32) & 0xFF) < 12]
        first[name] = dark
    return first

if __name__ == "__main__":
    names = sorted(p.stem for p in (ROOT / "core/maps").glob("*.txt"))
    for n in names:
        r = analyse(n)
        print(r)
    nf = night_steps()
    print("dark steps (of 44) NW:", nf["NW"], "SE:", nf["SE"])
