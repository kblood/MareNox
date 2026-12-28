#!/usr/bin/env python3
"""Mare Nox fight model (balance lane).

Simulates fights tick by tick on a small open field, with the numbers of
rules/roster.toml and the bonuses of docs/GAME.md. Standard library and numpy only.

  python balance/fight.py                 all measurements, roster as it is
  python balance/fight.py --proposal      the same with balance/proposal-fights.toml applied
  python balance/fight.py --only 1        measurement 1, 2, 3 or 4 (default: all)
  python balance/fight.py --seeds 2       number of seeds (default 2)
  python balance/fight.py --signal off    Quorum signal: on (default), off, or relay
  python balance/fight.py --search STATE  coordinate search over proposal numbers (see docs)

Output goes to stdout only. The same code and seeds give the same numbers.
"""

import argparse
import os
import random
import sys
import time
import tomllib
from multiprocessing import Pool

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import HELIUM_VALUE  # noqa: E402  one helium price for both simulators

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ROSTER = os.path.join(ROOT, "rules", "roster.toml")
# The proposal read by --proposal. Env var MARE_PROPOSAL lets a run try another file (workers inherit it).
PROPOSAL = os.environ.get("MARE_PROPOSAL", os.path.join(HERE, "proposal-2.toml"))

# ---- model values: not in the roster; see docs/BALANCE-FIGHTS.md ("model values")
FIELD_W = 48
FIELD_H = 32
MAX_TICKS = 1200            # 120 s; a fight still going then is a draw
MINE_DMG = 30               # rider mine, flat (roster: 30 damage each)
MINES_PER_RIDER = 2         # roster: leaves up to 2 mines (we count per rider's life)
HIDE_TICKS = 30             # 3 s still: hidden (GAME.md: Ambush)
HIDE_SEE_D2 = 4             # a hidden unit is seen from 2 tiles only
WATCH_SEE_D2 = 25           # a watcher sees hidden units within 5 tiles
AMBUSH_PCT = 50             # first shot from hiding
SWARM_PCT = 10              # per other fighting Quorum unit within 2 tiles
SWARM_MAX = 3               # at most +30 %
VET1_KILLS = 2
VET1_PCT = 15
VET2_KILLS = 5
VET_HEAL_TICKS = 50         # model value: slow healing, 1 health per 5 s
CREW_DIV = 3                # crew comes out with a third of a trooper's health
BURST_DMG = 20              # mole coming up, to units within 1 tile
BURST_SEE_D2 = 9            # the mole comes up when an enemy is within 3 tiles
CHANNEL_TICKS = 40          # whisper takes over in 4 s
CHANNEL_D2 = 12             # within 3 tiles
HEAL_AMOUNT = 4             # mender: 4 health to a neighbour
SIGNAL_D2 = 36              # relay: 6 tiles (relay signal mode only)
SUPPORT_STOP_D2 = 4         # support units keep within 2 tiles of their fighters
TURRET_POS = ((FIELD_W - 4, 13), (FIELD_W - 4, 16), (FIELD_W - 4, 19))
DIRS = ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1))
BIG = 10 ** 9

ROLES = ("fast", "heavy", "long", "support", "collector", "building")
ROLE_IX = {r: i for i, r in enumerate(ROLES)}
FACTIONS = ("quorum", "mandate", "remnant")
LIGHTS = ("sun", "shadow")
SEEDS = (1, 2, 3)
BUDGET = 600
SIZES = (300, 600, 1200, 2400)

# Five sensible armies per faction: budget shares by unit (fitted to the budget, rounded down).
RECIPES = {
    "quorum": {
        "Swarm": {"spark": 0.45, "stilt": 0.35, "relay": 0.20},
        "Lance": {"lance": 0.40, "stilt": 0.30, "watcher": 0.30},
        "Line": {"stilt": 0.60, "spark": 0.20, "watcher": 0.20},
        "Eyes": {"watcher": 0.25, "lance": 0.45, "spark": 0.30},
        "Wall": {"stilt": 0.50, "lance": 0.30, "relay": 0.20},
    },
    "mandate": {
        "Crew": {"trooper": 0.40, "bulwark": 0.40, "mender": 0.20},
        "Veteran": {"trooper": 0.30, "petrel": 0.40, "mender": 0.30},
        "Hop": {"hopper": 0.50, "trooper": 0.30, "petrel": 0.20},
        "Armour": {"bulwark": 0.60, "mender": 0.20, "trooper": 0.20},
        "Reach": {"petrel": 0.60, "bulwark": 0.20, "trooper": 0.20},
    },
    "remnant": {
        "Rider": {"rider": 0.50, "ox": 0.30, "whisper": 0.20},
        "Thrower": {"thrower": 0.50, "rider": 0.30, "mole": 0.20},
        "Ox": {"ox": 0.60, "whisper": 0.20, "rider": 0.20},
        "Whisper": {"whisper": 0.30, "ox": 0.35, "rider": 0.35},
        "Burrow": {"mole": 0.30, "thrower": 0.40, "ox": 0.30},
    },
}
TURRETS = {
    "quorum": ["thorn"] * 3,
    "mandate": ["gatekeeper"] * 3,
    "remnant": ["nailer"] * 3,
}


def _entry(d, role, fac, moves):
    return {
        "fac": fac, "role": role, "moves": moves,
        "sand": d.get("sand", 0), "helium": d.get("helium", 0), "pack": d.get("pack", 1),
        "hp": d["hp"], "sight": d["sight"], "range": d.get("range", 0),
        "damage": d.get("damage", 0), "reload": d.get("reload", 0), "pace": d.get("pace", 0),
    }


def load_roster(apply_proposal=False, overrides=()):
    """Return (units, versus, changes). Units are copies: the roster file is never written.

    overrides: (id, field, value) triples applied on top, used by the search; they are reported as changes.
    """
    with open(ROSTER, "rb") as f:
        roster = tomllib.load(f)
    units = {}
    for uid, d in roster["units"].items():
        units[uid] = _entry(d, d["role"], d["side"], d["moves"])
    for uid, d in roster["buildings"].items():
        if "damage" in d:  # turrets only: the rest of the buildings do not fight here
            units[uid] = _entry(d, "building", d["side"], "fixed")
    vs = [[100] * 6 for _ in range(6)]
    for name, row in roster["versus"].items():
        vs[ROLE_IX[name]] = list(row)
    changes = []
    if apply_proposal and os.path.exists(PROPOSAL):
        with open(PROPOSAL, "rb") as f:
            prop = tomllib.load(f)
        for ch in prop.get("change", []):
            if ch["id"] == "versus":
                att, tgt = ch["field"].split(">")
                assert vs[ROLE_IX[att]][ROLE_IX[tgt]] == ch["from"], ch
                vs[ROLE_IX[att]][ROLE_IX[tgt]] = ch["to"]
            else:
                u = units[ch["id"]]
                assert u[ch["field"]] == ch["from"], ch
                u[ch["field"]] = ch["to"]
            changes.append(ch)
    for uid, field, value in overrides:
        changes.append({"id": uid, "field": field, "from": units[uid][field], "to": value})
        units[uid][field] = value
    return units, vs, changes


UNITS, VS, CHANGES = load_roster(False)
UNITS_BASE = load_roster(False)[0]
COMBAT = [u for u in UNITS if UNITS[u]["role"] not in ("collector", "building")]


def init_worker(apply_proposal, overrides=()):
    global UNITS, VS, CHANGES
    UNITS, VS, CHANGES = load_roster(apply_proposal, overrides)


def pack_price(uid):
    u = UNITS[uid]
    return u["sand"] + HELIUM_VALUE * u["helium"]


def worth(uid):
    return pack_price(uid) / UNITS[uid]["pack"]


def options(uid, budget):
    """(units, spent) for the packs just below and just above the budget."""
    pp = pack_price(uid)
    pack = UNITS[uid]["pack"]
    f = budget // pp
    out = []
    for packs in sorted({max(1, f), f + 1}):
        out.append((packs * pack, packs * pp))
    return out


def equal_counts(a, b, budget):
    """Counts of a and b whose spent worth is as equal as possible."""
    best = None
    for na in options(a, budget):
        for nb in options(b, budget):
            key = (abs(na[1] - nb[1]), max(na[1], nb[1]))
            if best is None or key < best[0]:
                best = (key, na, nb)
    return best[1], best[2]


def army(recipe, budget):
    """List of (uid, count) and spent worth for a budget share recipe (rounded down)."""
    out = []
    spent = 0
    for uid, share in recipe.items():
        pp = pack_price(uid)
        packs = int(budget * share // pp)
        if packs:
            out.append((uid, packs * UNITS[uid]["pack"]))
            spent += packs * pp
    return out, spent


def uids_of(lst):
    res = []
    for uid, n in lst:
        res.extend([uid] * n)
    return res


class Battle:
    """One fight. Team 0 stands on the left, team 1 on the right (or in a base: turrets)."""

    def __init__(self, sides, light, seed, signal):
        self.rng = random.Random(seed * 7919 + 17)
        self.shadow = light == "shadow"
        self.signal = signal
        U = UNITS
        ents = []
        for team, lst in enumerate(sides):
            for uid in lst:
                ents.append((uid, team))
        vehicles = [k for k, (uid, team) in enumerate(ents)
                    if U[uid]["fac"] == "mandate" and U[uid]["moves"] == "wheels"]
        N = len(ents) + len(vehicles)
        self.N = N
        self.uid = [None] * N
        self.st = [None] * N
        self.team = [0] * N
        self.fac = [None] * N
        self.role = [None] * N
        self.hp = [0] * N
        self.maxhp = [0] * N
        self.dmg = [0] * N
        self.reload_cd = [0] * N
        self.move_cd = [0] * N
        self.still = [0] * N
        self.kills = [0] * N
        self.mines_left = [0] * N
        self.progress = [0] * N
        self.wtarget = [-1] * N
        self.mole_used = [False] * N
        self.crew = [-1] * N
        self.px = [-100] * N
        self.py = [-100] * N
        self.alive = [False] * N
        self.rng2 = [0] * N
        self.minr2 = [1] * N
        self.s2 = [0] * N
        self.mines = []
        self.ev = {}
        self.occ = [[-1] * FIELD_W for _ in range(FIELD_H)]
        for i, (uid, team) in enumerate(ents):
            self._set_unit(i, uid, team)
        for k, vi in enumerate(vehicles):
            c = len(ents) + k
            self._set_unit(c, "trooper", ents[vi][1])
            self.crew[vi] = c
        self.mines_left = [MINES_PER_RIDER if self.uid[i] == "rider" else 0 for i in range(N)]
        self.start_worth = [0.0, 0.0]
        self._place(len(ents), sides)
        self.A = np.array(self.alive, dtype=bool)
        self.T = np.array(self.team, dtype=np.int64)
        self.X = np.array(self.px, dtype=np.int64)
        self.Y = np.array(self.py, dtype=np.int64)
        self.DMGPOS = np.array([self.dmg[i] > 0 or self.uid[i] == "whisper" for i in range(N)], dtype=bool)
        self.WATCH = np.array([self.uid[i] == "watcher" for i in range(N)], dtype=bool)
        self.RELAY = np.array([self.uid[i] == "relay" for i in range(N)], dtype=bool)
        self.D2 = None
        self.VIS = [None, None]
        self.VISA = [None, None]
        self.sig = [True] * N

    def _ev(self, key, n=1):
        self.ev[key] = self.ev.get(key, 0) + n

    def _set_unit(self, i, uid, team):
        st = UNITS[uid]
        self.uid[i] = uid
        self.st[i] = st
        self.team[i] = team
        self.fac[i] = st["fac"]
        self.role[i] = st["role"]
        self.hp[i] = st["hp"]
        self.maxhp[i] = st["hp"]
        self.dmg[i] = st["damage"]
        self.rng2[i] = st["range"] * st["range"] + st["range"] if st["range"] > 0 else 0
        self.minr2[i] = 4 if st["role"] == "long" else 1
        self.s2[i] = self._sight2(i)

    def _sight2(self, i):
        s = self.st[i]["sight"]
        if self.shadow:
            s = max(1, s - (2 if self.fac[i] == "mandate" else 1))
        return s * s + s

    def _place(self, n_ents, sides):
        """Turrets on their fixed spots; other units on the nearest free tiles of their block."""
        W, H = FIELD_W, FIELD_H
        tur_k = 0
        for i in range(n_ents):
            if self.role[i] == "building":
                x, y = TURRET_POS[tur_k]
                tur_k += 1
                self._put(i, x, y)
        rest = [i for i in range(n_ents) if self.role[i] != "building"]
        self.rng.shuffle(rest)

        def ordered(team, ax, ay_x_span):
            tiles = []
            xs = range(0, 15) if team == 0 else range(W - 15, W)
            for x in xs:
                for y in range(H):
                    d = (x - ax) ** 2 + (y - H // 2) ** 2
                    tiles.append((d + self.rng.random() * 3, x, y))
            tiles.sort()
            return [(x, y) for _, x, y in tiles]

        fight_tiles = {0: ordered(0, 6, 0), 1: ordered(1, W - 7, 0)}
        sup_tiles = {0: ordered(0, 2, 0), 1: ordered(1, W - 3, 0)}
        ptr = {("f", 0): 0, ("f", 1): 0, ("s", 0): 0, ("s", 1): 0}
        for i in rest:
            team = self.team[i]
            kind = "s" if self.role[i] == "support" else "f"
            tiles = (sup_tiles if kind == "s" else fight_tiles)[team]
            k = ptr[(kind, team)]
            while self.occ[tiles[k][1]][tiles[k][0]] >= 0:
                k += 1
            ptr[(kind, team)] = k + 1
            x, y = tiles[k]
            self._put(i, x, y)
        for i in range(n_ents):
            self.start_worth[self.team[i]] += worth(self.uid[i]) if self.role[i] != "building" else 0.0

    def _put(self, i, x, y):
        self.px[i] = x
        self.py[i] = y
        self.alive[i] = True
        self.hp[i] = self.hp[i] if self.hp[i] else self.maxhp[i]
        self.occ[y][x] = i

    # ------------------------------------------------------------------ per tick
    def refresh(self):
        """Per tick: distances, what each team sees, signal, and the centroids the units march to."""
        N = self.N
        A = self.A
        X, Y, T = self.X, self.Y, self.T
        dx = X[:, None] - X[None, :]
        dy = Y[:, None] - Y[None, :]
        D2 = dx * dx + dy * dy
        self.D2 = D2
        S2 = np.array(self.s2, dtype=np.int64)
        hid = [self.fac[i] == "remnant" and self.role[i] != "building" and self.still[i] >= HIDE_TICKS
               for i in range(N)]
        HID = np.array(hid, dtype=bool)
        self.QF = np.array([self.fac[i] == "quorum" and self.role[i] != "building" for i in range(N)], dtype=bool)
        self.FIGHT = A & self.DMGPOS
        LE = (D2 <= S2[:, None]).astype(np.float64)        # row sees column (own sight)
        LE4 = (D2 <= HIDE_SEE_D2).astype(np.float64)       # row is within 2 tiles of column
        LEW = (D2 <= WATCH_SEE_D2).astype(np.float64)      # row is within 5 tiles of column
        Af = A.astype(np.float64)
        for t in (0, 1):
            friend = (A & (T == t)).astype(np.float64)
            enemy = A & (T != t)
            normal = np.dot(friend, LE) > 0
            near = np.dot(friend, LE4) > 0
            watch = friend * self.WATCH
            rev = np.dot(watch, LEW) > 0
            self.VIS[t] = np.where(HID, near | rev, normal) & enemy
            if HID.any():
                self._ev("reveal_by_watcher", int(np.count_nonzero(HID & rev & ~near & enemy)))
            self.VISA[t] = self.VIS[t] & A
        del Af
        if self.signal == "on":
            self.sig = [True] * N
        elif self.signal == "off":
            self.sig = [False] * N
        else:
            sig = np.zeros(N, dtype=bool)
            for t in (0, 1):
                rel = A & self.RELAY & (T == t)
                sig |= ((D2 <= SIGNAL_D2) & rel[:, None]).any(axis=0) & (T == t)
            self.sig = sig.tolist()
        sx = [[0.0, 0.0], [0.0, 0.0]]
        n_f = [0, 0]
        n_a = [0, 0]
        sx_a = [[0.0, 0.0], [0.0, 0.0]]
        sy_a = [[0.0, 0.0], [0.0, 0.0]]
        alive = self.alive
        for i in range(N):
            if not alive[i]:
                continue
            t = self.team[i]
            if self.dmg[i] > 0:
                sx[t][0] += self.px[i]
                sx[t][1] += self.py[i]
                n_f[t] += 1
            for o in (0, 1):
                if o != t:
                    sx_a[o][0] += self.px[i]
                    sx_a[o][1] += self.py[i]
                    n_a[o] += 1
        self.fcent = [None, None]
        self.ecent = [None, None]
        for t in (0, 1):
            if n_f[t]:
                self.fcent[t] = (sx[t][0] / n_f[t], sx[t][1] / n_f[t])
            if n_a[t]:
                self.ecent[t] = (sx_a[t][0] / n_a[t], sx_a[t][1] / n_a[t])

    def winner_now(self):
        f = [False, False]
        for i in range(self.N):
            if self.alive[i] and self.dmg[i] > 0 or (self.alive[i] and self.uid[i] == "whisper"):
                f[self.team[i]] = True
        if f[0] and f[1]:
            return None
        if not f[0] and not f[1]:
            return -1
        return 1 if not f[0] else 0

    def pace_eff(self, i):
        p = self.st[i]["pace"]
        if self.fac[i] == "quorum" and self.role[i] != "building" and not self.sig[i]:
            p = (p * 3 + 1) // 2
        return max(1, p)

    def reload_eff(self, i):
        r = self.st[i]["reload"]
        if r <= 0:
            return 0
        if self.fac[i] == "quorum" and self.role[i] != "building":
            if self.shadow:
                r = (r * 3 + 3) // 4
            if not self.sig[i]:
                r = (r * 3 + 1) // 2
        return max(1, r)

    def act(self, i):
        self.still[i] += 1
        if self.role[i] == "building":
            self.fighter(i)
            return
        if self.uid[i] == "mole" and not self.mole_used[i]:
            self.mole_burst(i)
        if self.dmg[i] > 0:
            self.fighter(i)
        else:
            self.support(i)

    def targets(self, i):
        row = self.D2[i]
        m = self.VISA[self.team[i]] & (row <= self.rng2[i])
        if self.minr2[i] > 1:
            m &= row >= self.minr2[i]
        if not m.any():
            return []
        return np.flatnonzero(m).tolist()

    def fighter(self, i):
        cands = self.targets(i) if self.rng2[i] > 0 else []
        if cands and self.reload_cd[i] == 0:
            self.fire(i, self.pick(i, cands))
            return
        if self.role[i] == "long" and self.move_cd[i] == 0:
            j = self.threat(i)
            if j >= 0 and self.step(i, self.px[j], self.py[j], away=True):
                self._ev("long_backs_off")
                return
        if cands or self.role[i] == "building":
            return
        if self.move_cd[i] == 0:
            goal = self.goal(i)
            if goal is not None:
                self.step(i, goal[0], goal[1])

    def threat(self, i):
        """Nearest seen armed enemy whose reach plus one tile covers this unit (long units back off)."""
        m = self.VIS[self.team[i]] & self.A
        best = -1
        bd = BIG
        for j in np.flatnonzero(m).tolist():
            if self.dmg[j] > 0:
                r = self.st[j]["range"] + 1
                d = int(self.D2[i, j])
                if d <= r * r and d < bd:
                    best = j
                    bd = d
        return best

    def nearest_seen(self, i):
        m = self.VIS[self.team[i]] & self.A
        if not m.any():
            return -1
        return int(np.argmin(np.where(m, self.D2[i], BIG)))

    def goal(self, i):
        j = self.nearest_seen(i)
        if j >= 0:
            return (self.px[j], self.py[j])
        return self.ecent[self.team[i]]

    def pick(self, i, cands):
        ri = ROLE_IX[self.role[i]]
        best = None
        for j in cands:
            key = (-VS[ri][ROLE_IX[self.role[j]]], self.hp[j], int(self.D2[i, j]), j)
            if best is None or key < best:
                best = key
        return best[3]

    def fire(self, i, j):
        ri = ROLE_IX[self.role[i]]
        rj = ROLE_IX[self.role[j]]
        dmg = self.dmg[i] * VS[ri][rj] // 100
        bonus = 0
        n = 0
        isq = self.fac[i] == "quorum" and self.role[i] != "building"
        if isq:
            n = int(np.count_nonzero(self.A & self.FIGHT & self.QF & (self.T == self.team[i])
                                     & (self.D2[i] <= HIDE_SEE_D2)))
            bonus += SWARM_PCT * min(SWARM_MAX, max(0, n - 1))
        if self.fac[i] == "mandate" and self.kills[i] >= VET1_KILLS:
            bonus += VET1_PCT
        ambush = self.fac[i] == "remnant" and self.role[i] != "building" and self.still[i] >= HIDE_TICKS
        if ambush:
            bonus += AMBUSH_PCT
            self.still[i] = 0          # the shot gives it away; it must stand still again
        dmg = max(1, dmg * (100 + bonus) // 100)
        if self.uid[i] == "rider" and self.mines_left[i] > 0:
            # a rider leaves its mines where it fights; enemies that come to the fight walk onto them
            x, y = self.px[i], self.py[i]
            if not any(m[0] == x and m[1] == y for m in self.mines):
                self.mines.append((x, y, self.team[i], i))
                self.mines_left[i] -= 1
                self._ev("mine_laid")
        if isq:
            self._ev("quorum_shot")
            if self.shadow:
                self._ev("quorum_shot_shadow")
            if not self.sig[i]:
                self._ev("quorum_shot_out_of_signal")
            if bonus and n - 1 > 0:
                self._ev("swarm_shot")
        if self.fac[i] == "mandate" and self.kills[i] >= VET1_KILLS:
            self._ev("veteran_shot")
        if ambush:
            self._ev("ambush_shot")
        if self.role[i] == "building":
            self._ev("turret_shot")
        self.hp[j] -= dmg
        self.reload_cd[i] = self.reload_eff(i)
        if self.hp[j] <= 0:
            self.kill(j, i)

    def step(self, i, gx, gy, away=False):
        x, y = self.px[i], self.py[i]
        cur = (x - gx) ** 2 + (y - gy) ** 2
        best = None
        bd = cur
        for dx, dy in DIRS:
            nx, ny = x + dx, y + dy
            if 0 <= nx < FIELD_W and 0 <= ny < FIELD_H and self.occ[ny][nx] < 0:
                d = (nx - gx) ** 2 + (ny - gy) ** 2
                if (d > bd) if away else (d < bd):
                    best = (nx, ny)
                    bd = d
        if best is None and not away:
            # blocked by its own side: slide sideways at the same distance, so that a blob spreads
            blocked = False
            side = []
            for dx, dy in DIRS:
                nx, ny = x + dx, y + dy
                if 0 <= nx < FIELD_W and 0 <= ny < FIELD_H:
                    d = (nx - gx) ** 2 + (ny - gy) ** 2
                    if self.occ[ny][nx] >= 0 and d < cur:
                        blocked = True
                    elif self.occ[ny][nx] < 0 and d == cur:
                        side.append((nx, ny))
            if blocked and side:
                best = self.rng.choice(side)
                self._ev("slide_sideways")
        if best is None:
            return False
        self.move(i, best[0], best[1])
        return True

    def move(self, i, nx, ny):
        ox, oy = self.px[i], self.py[i]
        self.occ[oy][ox] = -1
        self.occ[ny][nx] = i
        self.px[i] = nx
        self.py[i] = ny
        self.X[i] = nx
        self.Y[i] = ny
        dx = self.X - nx
        dy = self.Y - ny
        row = dx * dx + dy * dy
        self.D2[i, :] = row
        self.D2[:, i] = row
        self.move_cd[i] = self.pace_eff(i)
        self.still[i] = 0
        self.trigger_mines(i)

    def trigger_mines(self, i):
        if self.moves_fly(i) or not self.mines:
            return
        for m in list(self.mines):
            if m[0] == self.px[i] and m[1] == self.py[i] and m[2] != self.team[i]:
                self.mines.remove(m)
                self._ev("mine_hit")
                self.hp[i] -= MINE_DMG
                if self.hp[i] <= 0:
                    self.kill(i, m[3])
                return

    def moves_fly(self, i):
        return self.st[i]["moves"] in ("hover", "hop")

    def kill(self, j, killer):
        if not self.alive[j]:
            return
        self.alive[j] = False
        self.A[j] = False
        self.VISA[0][j] = False
        self.VISA[1][j] = False
        self.occ[self.py[j]][self.px[j]] = -1
        if killer >= 0 and self.role[killer] != "building":
            self.kills[killer] += 1
        c = self.crew[j]
        if c >= 0 and self.fac[j] == "mandate":
            self.spawn_crew(c, j)
            if self.alive[c]:
                self._ev("crew_out")

    def spawn_crew(self, c, j):
        """The crew of a destroyed vehicle gets out as one trooper with a third of the health."""
        bx, by = self.px[j], self.py[j]
        best = None
        for y in range(max(0, by - 3), min(FIELD_H, by + 4)):
            for x in range(max(0, bx - 3), min(FIELD_W, bx + 4)):
                if self.occ[y][x] < 0:
                    d = (x - bx) ** 2 + (y - by) ** 2
                    if best is None or d < best[0]:
                        best = (d, x, y)
        if best is None:
            return
        _, x, y = best
        self.team[c] = self.team[j]
        self.T[c] = self.team[j]
        self.fac[c] = "mandate"
        self.s2[c] = self._sight2(c)
        self.maxhp[c] = self.st[c]["hp"]
        self.hp[c] = max(1, self.st[c]["hp"] // CREW_DIV)
        self._put(c, x, y)
        self.A[c] = True
        self.X[c] = x
        self.Y[c] = y

    def mole_burst(self, i):
        row = self.D2[i]
        m = self.VIS[self.team[i]] & self.A & (row <= BURST_SEE_D2)
        if not m.any():
            return
        self.mole_used[i] = True
        self._ev("mole_burst")
        for k in range(self.N):
            if k != i and self.alive[k] and row[k] <= 2:
                self._ev("mole_burst_hit")
                self.hp[k] -= BURST_DMG
                if self.hp[k] <= 0:
                    self.kill(k, -1)

    def support(self, i):
        uid = self.uid[i]
        t = self.team[i]
        if uid == "mender" and self.reload_cd[i] == 0:
            best = None
            for k in range(self.N):
                if (k != i and self.alive[k] and self.team[k] == t and self.role[k] != "building"
                        and self.hp[k] < self.maxhp[k] and self.D2[i, k] <= 2):
                    if best is None or self.hp[k] < self.hp[best]:
                        best = k
            if best is not None:
                self.hp[best] = min(self.maxhp[best], self.hp[best] + HEAL_AMOUNT)
                self._ev("mender_heal")
                self.reload_cd[i] = self.st[i]["reload"]
        if uid == "whisper":
            if self.channel(i):
                return
            j = self.wounded(i)
            if j >= 0 and self.move_cd[i] == 0 and self.step(i, self.px[j], self.py[j]):
                return
        if self.move_cd[i] == 0:
            goal = self.fcent[t]
            if goal is not None:
                dx = goal[0] - self.px[i]
                dy = goal[1] - self.py[i]
                if dx * dx + dy * dy > SUPPORT_STOP_D2:
                    self.step(i, goal[0], goal[1])

    def wounded(self, i):
        """Nearest seen enemy machine below half health (a whisper goes for it)."""
        t = self.team[i]
        best = -1
        bd = BIG
        for j in range(self.N):
            if (self.VISA[t][j] and self.uid[j] != "trooper" and self.role[j] != "building"
                    and self.hp[j] * 2 < self.maxhp[j] and self.D2[i, j] < bd):
                best = j
                bd = self.D2[i, j]
        return best

    def channel(self, i):
        t = self.team[i]
        tgt = self.wtarget[i]

        def eligible(j):
            return (self.alive[j] and self.team[j] != t and self.uid[j] != "trooper"
                    and self.role[j] != "building" and self.hp[j] * 2 < self.maxhp[j]
                    and self.D2[i, j] <= CHANNEL_D2 and bool(self.VIS[t][j]))

        if tgt >= 0 and eligible(tgt):
            self.progress[i] += 1
        else:
            tgt = -1
            bh = None
            for j in range(self.N):
                if eligible(j) and (bh is None or self.hp[j] < bh):
                    tgt = j
                    bh = self.hp[j]
            self.wtarget[i] = tgt
            self.progress[i] = 1 if tgt >= 0 else 0
        if tgt >= 0 and self.progress[i] >= CHANNEL_TICKS:
            self.team[tgt] = t
            self.T[tgt] = t
            self.VISA[t][tgt] = False
            self.fac[tgt] = "remnant"
            self.s2[tgt] = self._sight2(tgt)
            self.wtarget[i] = -1
            self.progress[i] = 0
            self._ev("whisper_takeover")
            return False
        return tgt >= 0

    def run(self):
        N = self.N
        for t in range(MAX_TICKS):
            for i in range(N):
                if self.alive[i]:
                    if self.reload_cd[i] > 0:
                        self.reload_cd[i] -= 1
                    if self.move_cd[i] > 0:
                        self.move_cd[i] -= 1
            self.refresh()
            order = [i for i in range(N) if self.alive[i]]
            self.rng.shuffle(order)
            for i in order:
                if self.alive[i]:
                    self.act(i)
            if t % VET_HEAL_TICKS == 0:
                for i in range(N):
                    if (self.alive[i] and self.fac[i] == "mandate" and self.kills[i] >= VET2_KILLS
                            and self.hp[i] < self.maxhp[i]):
                        self.hp[i] += 1
                        self._ev("veteran_heal")
            w = self.winner_now()
            if w is not None:
                return self.result(w, t + 1)
        return self.result(-1, MAX_TICKS)

    def result(self, winner, ticks):
        left = [0.0, 0.0]
        tur = [0, 0]
        for i in range(self.N):
            if not self.alive[i]:
                continue
            if self.role[i] == "building":
                tur[self.team[i]] += 1
                continue
            if self.hp[i] <= 0:
                continue
            left[self.team[i]] += worth(self.uid[i]) * self.hp[i] / self.maxhp[i]
        for t in (0, 1):
            left[t] = left[t] / self.start_worth[t] if self.start_worth[t] else 0.0
        return (winner, ticks, round(left[0], 4), round(left[1], 4), tur[0], tur[1], self.ev)


def run_job(job):
    b = Battle(job["sides"], job["light"], job["seed"], job["signal"])
    return b.run()


def score(winner, team):
    """1 for a win, 0.5 for a draw, 0 for a loss, for the given team."""
    if winner == -1:
        return 0.5
    return 1.0 if winner == team else 0.0


def pct(x):
    return f"{100 * x:5.1f}"


# ---------------------------------------------------------------- measurements

def measure_pairs(pool, seeds, signal):
    """1: every combat unit against every other, equal price, both lights, both sides, seeds."""
    from itertools import combinations
    jobs, meta = [], []
    for a, b in combinations(COMBAT, 2):
        ca, cb = equal_counts(a, b, BUDGET)
        for light in LIGHTS:
            for swap in (False, True):
                for seed in seeds:
                    sa, sb = uids_of([(a, ca[0])]), uids_of([(b, cb[0])])
                    sides = [sb, sa] if swap else [sa, sb]
                    jobs.append({"sides": sides, "light": light, "seed": seed, "signal": signal})
                    meta.append((a, b, light, swap, seed, ca, cb))
    res = pool.map(run_job, jobs, chunksize=8)
    rec = {}
    for (a, b, light, swap, seed, ca, cb), (win, ticks, l0, l1, _, _, _) in zip(meta, res):
        ta = 1 if swap else 0
        tb = 1 - ta
        lefts = (l0, l1)
        rec.setdefault((a, b), []).append((seed, light, score(win, ta), lefts[ta] if win == ta else 0.0, ticks, ca, cb))
        rec.setdefault((b, a), []).append((seed, light, score(win, tb), lefts[tb] if win == tb else 0.0, ticks, cb, ca))
    return rec


def mean(xs):
    xs = list(xs)
    return sum(xs) / len(xs) if xs else float("nan")


def m1_tables(rec, seeds):
    out = {}
    win = {}
    seedwin = {}
    for a in COMBAT:
        win[a] = {}
        seedwin[a] = {}
        for b in COMBAT:
            if a == b:
                continue
            e = rec[(a, b)]
            win[a][b] = mean(x[2] for x in e)
            seedwin[a][b] = {s: mean(x[2] for x in e if x[0] == s) for s in seeds}
    out["win"] = win
    out["seedwin"] = seedwin
    solo = {a: mean(win[a][b] for b in COMBAT if b != a) for a in COMBAT}
    solo_seed = {a: {s: mean(seedwin[a][b][s] for b in COMBAT if b != a) for s in seeds} for a in COMBAT}
    solo_light = {a: {L: mean(x[2] for b in COMBAT if b != a for x in rec[(a, b)] if x[1] == L)
                      for L in LIGHTS} for a in COMBAT}
    left = {a: mean(x[3] for b in COMBAT if b != a for x in rec[(a, b)] if x[2] == 1.0) for a in COMBAT}
    out.update(solo=solo, solo_seed=solo_seed, solo_light=solo_light, left=left)
    return out


def triads(win, seeds=None):
    """Role triads on all 9 side pairings: fast > long, long > heavy, heavy > fast (win share > 50 %)."""
    rows = []
    def members(fac, role):
        return [u for u in COMBAT if UNITS[u]["fac"] == fac and UNITS[u]["role"] == role]
    for X in FACTIONS:
        for Y in FACTIONS:
            for r1, r2 in (("fast", "long"), ("long", "heavy"), ("heavy", "fast")):
                vals = [win[u][v] for u in members(X, r1) for v in members(Y, r2) if u != v]
                rows.append((X, Y, r1, r2, mean(vals)))
    return rows


def measure_mixed(pool, seeds, signal, budget, base=True, swap_open=True):
    """2/3: five armies a side, every faction pair, open field and base with 3 turrets."""
    jobs, meta = [], []
    for fa, fb in [(FACTIONS[0], FACTIONS[1]), (FACTIONS[0], FACTIONS[2]), (FACTIONS[1], FACTIONS[2])]:
        for na, (ra, _) in [(n, army(RECIPES[fa][n], budget)) for n in RECIPES[fa]]:
            pass
        arm_a = {n: army(RECIPES[fa][n], budget) for n in RECIPES[fa]}
        arm_b = {n: army(RECIPES[fb][n], budget) for n in RECIPES[fb]}
        for na in RECIPES[fa]:
            for nb in RECIPES[fb]:
                for light in LIGHTS:
                    for swap in ((False, True) if swap_open else (False,)):
                        for seed in seeds:
                            A, B = uids_of(arm_a[na][0]), uids_of(arm_b[nb][0])
                            sides = [B, A] if swap else [A, B]
                            jobs.append({"sides": sides, "light": light, "seed": seed, "signal": signal})
                            meta.append(("open", fa, na, fb, nb, light, swap, seed))
    if base:
        for X in FACTIONS:
            for Y in FACTIONS:
                if X == Y:
                    continue
                arm = {n: army(RECIPES[X][n], budget) for n in RECIPES[X]}
                for na in RECIPES[X]:
                    for light in LIGHTS:
                        for seed in seeds:
                            sides = [uids_of(arm[na][0]), TURRETS[Y]]
                            jobs.append({"sides": sides, "light": light, "seed": seed, "signal": signal})
                            meta.append(("base", X, na, Y, None, light, False, seed))
    res = pool.map(run_job, jobs, chunksize=8)
    return meta, res, [j for j in jobs]


def summarize_mixed(meta, res):
    army_sc = {}      # (faction, army) -> list of (kind, light, seed, score) for the open and base fights
    open_pair = {}    # (fa, na, fb, nb) -> list of (light, swap, seed, score_a)
    base_sc = {}      # (X, na, Y) -> list of (light, seed, score)
    side_sc = {f: [] for f in FACTIONS}   # faction -> (kind, light, seed, score)
    for m, (win, ticks, l0, l1, t0, t1, _) in zip(meta, res):
        if m[0] == "open":
            _, fa, na, fb, nb, light, swap, seed = m
            ta = 1 if swap else 0
            sa, sb = score(win, ta), score(win, 1 - ta)
            open_pair.setdefault((fa, na, fb, nb), []).append((light, swap, seed, sa))
            army_sc.setdefault((fa, na), []).append(("open", light, seed, sa))
            army_sc.setdefault((fb, nb), []).append(("open", light, seed, sb))
            side_sc[fa].append(("open", light, seed, sa))
            side_sc[fb].append(("open", light, seed, sb))
        else:
            _, X, na, Y, _, light, _, seed = m
            s = score(win, 0)
            base_sc.setdefault((X, na, Y), []).append((light, seed, s))
            army_sc.setdefault((X, na), []).append(("base", light, seed, s))
            side_sc[X].append(("base", light, seed, s))
            side_sc[Y].append(("base", light, seed, 1.0 - s))
    return army_sc, open_pair, base_sc, side_sc


def print_m1(t, seeds):
    names = COMBAT
    print("Measure 1: win share (%) of the row unit against the column unit, equal price, sun and shadow, both sides.")
    print("          " + "".join(f"{n[:5]:>6}" for n in names) + "   solo  sun   shd  spread(seed)")
    for a in names:
        cells = []
        for b in names:
            cells.append("   -- " if a == b else f"{100 * t['win'][a][b]:6.0f}")
        ss = [t["solo_seed"][a][s] for s in seeds]
        print(f"{a:<10}" + "".join(cells) + f"  {100*t['solo'][a]:5.1f} {100*t['solo_light'][a]['sun']:5.1f} "
              f"{100*t['solo_light'][a]['shadow']:5.1f}  {100*(max(ss)-min(ss)):5.1f}")
    print("Left over (worth still alive, share of the start worth, mean of the unit's wins):")
    print("  " + "  ".join(f"{a}:{t['left'][a]:.2f}" for a in names if t['left'][a] == t['left'][a]))
    print()


def print_triads(rows):
    print("Role triads on the 9 side pairings (mean win share of the first role's units vs the second's):")
    ok = 0
    for X, Y, r1, r2, v in rows:
        flag = "ok" if v > 0.5 else "NO"
        ok += v > 0.5
        print(f"  {X:>8} vs {Y:<8} {r1:>5} > {r2:<5} {100*v:6.1f} % {flag}")
    print(f"  holds in {ok} of {len(rows)} checks")
    print()


def print_mixed(army_sc, open_pair, base_sc, side_sc, seeds, title):
    print(title)
    for fa, fb in [(FACTIONS[0], FACTIONS[1]), (FACTIONS[0], FACTIONS[2]), (FACTIONS[1], FACTIONS[2])]:
        print(f"  open field, {fa} (rows) vs {fb} (columns), win share %:")
        print("     " + "".join(f"{nb:>9}" for nb in RECIPES[fb]))
        for na in RECIPES[fa]:
            cells = []
            for nb in RECIPES[fb]:
                e = open_pair[(fa, na, fb, nb)]
                cells.append(f"{100*mean(x[3] for x in e):9.1f}")
            print(f"  {na:>3}" + "".join(cells))
    print("  base (3 turrets of the defender), attacker win share % by light:")
    for X in FACTIONS:
        for Y in FACTIONS:
            if X == Y:
                continue
            line = []
            for na in RECIPES[X]:
                e = base_sc[(X, na, Y)]
                line.append(f"{na}:{100*mean(x[2] for x in e):.0f}"
                            f"(s{100*mean(x[2] for x in e if x[0]=='sun'):.0f}/d{100*mean(x[2] for x in e if x[0]=='shadow'):.0f})")
            print(f"    {X} vs {Y}: " + "  ".join(line))
    print("  side win share % over all mixed fights (open and base), sun / shadow, seed spread:")
    for f in FACTIONS:
        e = side_sc[f]
        allv = mean(x[3] for x in e)
        sun = mean(x[3] for x in e if x[1] == "sun")
        shd = mean(x[3] for x in e if x[1] == "shadow")
        per_seed = [mean(x[3] for x in e if x[2] == s) for s in seeds]
        print(f"    {f:<8} all {100*allv:5.1f}  sun {100*sun:5.1f}  shadow {100*shd:5.1f}  "
              f"seed spread {100*(max(per_seed)-min(per_seed)):4.1f}")
    print()


def measure_marginal(pool, signal, budget=BUDGET, seed=1):
    """Each recipe with one unit taken out (its share given to the others), against all 10 rivals."""
    jobs, keys = [], []
    armies = {}
    for f in FACTIONS:
        for n, R in RECIPES[f].items():
            armies[(f, n)] = uids_of(army(R, budget)[0])
            for X in R:
                Rp = {u: s_ for u, s_ in R.items() if u != X}
                tot = sum(Rp.values())
                armies[(f, n, X)] = uids_of(army({u: s_ / tot for u, s_ in Rp.items()}, budget)[0])
    for f in FACTIONS:
        for n, R in RECIPES[f].items():
            for g in FACTIONS:
                if g == f:
                    continue
                for m in RECIPES[g]:
                    for light in LIGHTS:
                        B = armies[(g, m)]
                        jobs.append({"sides": [armies[(f, n)], B], "light": light, "seed": seed, "signal": signal})
                        keys.append(("base", f, n, g, m, light))
                        for X in R:
                            jobs.append({"sides": [armies[(f, n, X)], B], "light": light, "seed": seed,
                                         "signal": signal})
                            keys.append(("var", f, n, X, g, m, light))
    res = pool.map(run_job, jobs, chunksize=8)
    got = {k: score(r[0], 0) for k, r in zip(keys, res)}
    per_inc = {}
    for f in FACTIONS:
        for n, R in RECIPES[f].items():
            for X in R:
                base, var = [], []
                for g in FACTIONS:
                    if g == f:
                        continue
                    for m in RECIPES[g]:
                        for light in LIGHTS:
                            base.append(got[("base", f, n, g, m, light)])
                            var.append(got[("var", f, n, X, g, m, light)])
                per_inc[(f, n, X)] = (mean(base), mean(var))
    return per_inc


def print_marginal(per_inc, solo):
    print("Measure 4: what one unit is worth inside its army (win share of the army with it minus the same army")
    print("  with its budget share given to the other units; 10 rivals, sun and shadow, seed 1):")
    print(f"  {'unit':<9}{'solo 1v1':>9}{'marginal':>10}   armies (with -> without)")
    perunit = {}
    for (f, n, X), (b, v) in per_inc.items():
        perunit.setdefault(X, []).append((f, n, b, v))
    rows = []
    for X in COMBAT:
        if X not in perunit:
            continue
        ds = [b - v for _, _, b, v in perunit[X]]
        rows.append((mean(ds), X))
    for md, X in sorted(rows):
        det = "; ".join(f"{f[:2]} {n} {100*b:.0f}->{100*v:.0f}" for f, n, b, v in perunit[X])
        print(f"  {X:<9}{100*solo[X]:8.1f}%{100*md:+9.1f} pts   {det}")
    print()
    return rows


def run_size(pool, seeds, signal, budget):
    meta, res, _ = measure_mixed(pool, seeds, signal, budget, base=False, swap_open=False)
    army_sc, open_pair, base_sc, side_sc = summarize_mixed(meta, res)
    out = {f: [] for f in FACTIONS}
    for f in FACTIONS:
        out[f] = [(x[3], x[2]) for x in side_sc[f]]
    # swarm of one cheap type against the same type's rival at this size
    sw = []
    for a, b in (("spark", "trooper"), ("spark", "rider"), ("trooper", "rider")):
        ca, cb = equal_counts(a, b, budget)
        for light in LIGHTS:
            for seed in seeds:
                sw.append(({"sides": [uids_of([(a, ca[0])]), uids_of([(b, cb[0])])], "light": light, "seed": seed,
                            "signal": signal}, a, b))
    rs = pool.map(run_job, [x[0] for x in sw], chunksize=4)
    swarm = {}
    for (job, a, b), (win, *_rest) in zip(sw, rs):
        swarm.setdefault((a, b), []).append(score(win, 0))
    return army_sc, out, swarm


def print_size(budget, out, swarm, army_sc, seeds):
    shares = {f: 100 * mean(x[0] for x in out[f]) for f in FACTIONS}
    best = max(((mean(x[3] for x in v if x[0] == "open"), k) for k, v in army_sc.items()), key=lambda z: z[0])
    worst = min(((mean(x[3] for x in v if x[0] == "open"), k) for k, v in army_sc.items()), key=lambda z: z[0])
    sw = "  ".join(f"{a}-{b}: {100*mean(v):.0f}" for (a, b), v in swarm.items())
    per = "  ".join(f"{f} {shares[f]:.1f}" for f in FACTIONS)
    print(f"  size {budget:5d}: side share % (open) {per}; best army {best[1][0]} {best[1][1]} {100*best[0]:.0f} %, "
          f"worst {worst[1][0]} {worst[1][1]} {100*worst[0]:.0f} %")
    print(f"              single-type swarms (win % of the first): {sw}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--proposal", action="store_true", help="apply balance/proposal-fights.toml")
    ap.add_argument("--only", type=int, choices=[1, 2, 3, 4])
    ap.add_argument("--seeds", type=int, default=2)
    ap.add_argument("--signal", default="on", choices=["on", "off", "relay"])
    ap.add_argument("--sizes", default="300,600,1200,2400")
    ap.add_argument("--events", action="store_true", help="count how often each bonus fires (mixed armies)")
    ap.add_argument("--search", metavar="STATE", help="coordinate search; state kept in this JSON file")
    ap.add_argument("--search-seconds", type=float, default=45.0)
    args = ap.parse_args()
    seeds = tuple(range(1, args.seeds + 1))
    init_worker(args.proposal)
    if args.search:
        run_search(args.search, args.search_seconds, args.signal)
        return
    t0 = time.time()
    print(f"Mare Nox fight model. proposal={args.proposal} signal={args.signal} seeds={seeds} "
          f"field={FIELD_W}x{FIELD_H} max {MAX_TICKS} ticks")
    if args.proposal:
        for ch in CHANGES:
            print(f"  change {ch['id']}.{ch['field']}: {ch['from']} -> {ch['to']}")
    print()
    with Pool(processes=6, initializer=init_worker, initargs=(args.proposal,)) as pool:
        if args.events:
            meta, res, _ = measure_mixed(pool, seeds, args.signal, BUDGET)
            tot = {}
            for r in res:
                for k, v in r[6].items():
                    tot[k] = tot.get(k, 0) + v
            fights = len(res)
            draws = sum(1 for r in res if r[0] == -1)
            print(f"Bonus events over {fights} mixed fights ({draws} draws at the time limit):")
            for k in sorted(tot):
                print(f"  {k:<28} {tot[k]:8d}")
            print()
        win = None
        if args.only in (None, 1, 4):
            rec = measure_pairs(pool, seeds, args.signal)
            t1 = m1_tables(rec, seeds)
            win = t1["win"]
            print_m1(t1, seeds)
            print_triads(triads(win))
        if args.only in (None, 2, 4):
            meta, res, _ = measure_mixed(pool, seeds, args.signal, BUDGET)
            army_sc, open_pair, base_sc, side_sc = summarize_mixed(meta, res)
            print_mixed(army_sc, open_pair, base_sc, side_sc, seeds,
                        f"Measure 2: mixed armies of {BUDGET} worth, 5 a side, in sun and shadow.")
            if win is not None and args.only in (None, 4):
                per_inc = measure_marginal(pool, args.signal)
                print_marginal(per_inc, t1["solo"])
        if args.only in (None, 3):
            print("Measure 3: army sizes (worth per side); open field, mixed armies and cheap single-type swarms:")
            for size in [int(s) for s in args.sizes.split(",")]:
                sd = seeds if size <= 600 else seeds[:1]
                army_sc, out, swarm = run_size(pool, sd, args.signal, size)
                print_size(size, out, swarm, army_sc, sd)
            print()
    print(f"done in {time.time() - t0:.1f} s")




# ---------------------------------------------------------------- search (coordinate descent)

KNOBS = [
    ("stilt", "hp"), ("bulwark", "hp"), ("bulwark", "reload"), ("ox", "reload"), ("spark", "hp"),
    ("trooper", "hp"), ("petrel", "pace"), ("lance", "damage"), ("thrower", "reload"),
    ("hopper", "hp"), ("whisper", "hp"), ("mole", "sand"),
]
MAX_CHANGED = 12
MAX_STEP = 0.30


def objective(pool_size_seeds=(1,), signal="on", detail=False):
    """Penalty of the quick evaluation: failed triads, side shares off 45-55 %, single-type armies over 60 %."""
    with Pool(processes=6, initializer=init_worker, initargs=(False, OVERRIDES[0])) as pool:
        rec = measure_pairs(pool, pool_size_seeds, signal)
        t1 = m1_tables(rec, pool_size_seeds)
        meta, res, _ = measure_mixed(pool, pool_size_seeds, signal, BUDGET, base=False, swap_open=True)
    army_sc, open_pair, base_sc, side_sc = summarize_mixed(meta, res)
    tri = triads(t1["win"])
    failed = sum(1 for r in tri if r[4] <= 0.5)
    shares = {f: mean(x[3] for x in side_sc[f]) for f in FACTIONS}
    solo = t1["solo"]
    over_units = [u for u in COMBAT if solo[u] > 0.6]
    pen_share = sum(100 * max(0.0, abs(shares[f] - 0.5) - 0.05) for f in FACTIONS)
    pen_single = sum(100 * max(0.0, solo[u] - 0.6) for u in COMBAT)
    J = 4 * failed + pen_share + pen_single
    if detail:
        return J, {"failed": failed, "shares": shares, "over": over_units,
                   "solo": {u: round(solo[u], 3) for u in COMBAT}}
    return J


OVERRIDES = [()]


def run_search(path, budget_s, signal):
    import json
    t0 = time.time()
    if os.path.exists(path):
        with open(path) as f:
            st = json.load(f)
    else:
        st = {"base": {f"{u}.{k}": UNITS_BASE[u][k] for u, k in KNOBS}, "cur": {}, "J": None,
              "queue": [], "sweep": 0, "improved_in_sweep": False, "log": []}
        st["cur"] = dict(st["base"])
    def over_of(cur):
        out = []
        for key, v in sorted(cur.items()):
            u, k = key.split(".")
            if v != st["base"][key]:
                out.append((u, k, v))
        return tuple(out)
    def check(cur):
        assert sum(1 for key in cur if cur[key] != st["base"][key]) <= MAX_CHANGED
        for key in cur:
            b = st["base"][key]
            assert abs(cur[key] - b) <= MAX_STEP * b + 1e-9, key
    def evaluate(cur):
        check(cur)
        OVERRIDES[0] = over_of(cur)
        return objective(signal=signal, detail=False)
    if st["J"] is None:
        st["J"] = evaluate(st["cur"])
        st["log"].append(["start", st["J"]])
        print(f"start objective {st['J']:.2f}")
    while time.time() - t0 < budget_s - 20:
        if not st["queue"]:
            if st["sweep"] > 0 and not st["improved_in_sweep"]:
                print("converged: a full sweep gave no improvement")
                break
            st["sweep"] += 1
            st["improved_in_sweep"] = False
            st["queue"] = [[key, f] for key in st["base"] for f in (0.8, 1.2)]
        key, f = st["queue"].pop(0)
        b = st["base"][key]
        cand = dict(st["cur"])
        v = round(st["cur"][key] * f)
        v = int(min(b * (1 + MAX_STEP), max(b * (1 - MAX_STEP), v)))
        v = max(1, v)
        if v == st["cur"][key]:
            continue
        cand[key] = v
        try:
            J = evaluate(cand)
        except AssertionError:
            continue
        st["log"].append([key, v, round(J, 3)])
        print(f"  sweep {st['sweep']} {key} -> {v}: objective {J:.2f} (best {st['J']:.2f})")
        if J < st["J"]:
            st["J"] = J
            st["cur"] = cand
            st["improved_in_sweep"] = True
        with open(path, "w") as fh:
            json.dump(st, fh, indent=1)
        if time.time() - t0 > budget_s - 25:
            break
    with open(path, "w") as fh:
        json.dump(st, fh, indent=1)
    changed = {k: (st["base"][k], st["cur"][k]) for k in st["base"] if st["cur"][k] != st["base"][k]}
    print("best objective", round(st["J"], 3), "changed", changed, "queue left", len(st["queue"]))


if __name__ == "__main__":
    main()
