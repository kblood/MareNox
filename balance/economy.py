#!/usr/bin/env python3
"""Mare Nox economy model: the first 20 minutes of one side.

Reads rules/roster.toml. With balance/proposal-economy.toml the proposed
numbers are laid over the roster, and both are checked. Each side is run
through three opening plans (rush, middle, late) and a search for the
fastest big weapon. Beam search over build orders; a fluid model in steps
of one second. Standard library only. Deterministic: same input, same output.

Run:  python balance/economy.py            (roster and proposal)
      python balance/economy.py --no-proposal
Prints a Markdown report on stdout. Model assumptions are in ASSUMED below
and are NOT roster numbers; docs/BALANCE-ECONOMY.md says what is left out.
"""
import argparse
import os
import tomllib
from collections import Counter
from multiprocessing import Pool

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ROSTER = os.path.join(ROOT, "rules", "roster.toml")
PROPOSAL = os.path.join(HERE, "proposal-economy.toml")

SIDES = ("quorum", "mandate", "remnant")
HQS = {"core", "landing", "minehead"}      # standing at the start, keep 400 sand
BIG = {"glass", "driver", "thumper"}       # the big weapons
EXCLUDED = {"shaft"}                       # tunnels only, no economy role here
CAP_B = {"hive": 4, "foundry": 2, "mast": 2, "petals": 4, "thorn": 3,
         "refinery": 3, "bay": 2, "barracks": 2, "panels": 4, "gatekeeper": 3,
         "burrow": 2, "yard": 2, "kettle": 3, "nailer": 3, "lattice": 1,
         "pad": 1, "den": 1, "glass": 1, "driver": 1, "thumper": 1}
CAP_U = 16                                 # per unit name in one order
END = 1200                                 # 20 minutes in seconds
PLAN_T = {"rush": 240, "middle": 480, "late": 900}  # eco: value by 12:00
DEPTH = {"rush": 12, "middle": 20, "late": 26, "bigtime": 24, "eco": 22}
PLAN_KINDS = ("rush", "middle", "late", "bigtime", "eco")
BEAM = 8
DT = 1.0

# Model assumptions (not roster numbers). Each is named in the paper.
ASSUMED = {
    "MAP_H": 64,            # tiles; GAME.md map size
    "BASE_Y": 24,           # the base lies on rows 24..35 (12 tiles)
    "BASE_H": 12,
    "FIELD_TILES": 16,      # a sand field is 4 x 4 tiles, 60 loads each
    "TILE_SAND": 60,
    "FIELD_DIST": 6,        # field distance from the base, tiles
    "MOTE_LOAD": 10.0,      # sand a mote takes on per second (8 in 0.8 s)
    "HAUL_LOAD": 8.0,       # sand a hauler loads per second (48 in 6 s)
    "REF_RATE": 8.0,        # refinery unload, GAME.md: "unloads 8 a second"
    "BORER_RATE": 1.25,     # GAME.md: 1 sand every 8 ticks
    "BORER_DIG": 6.0,       # s to dig in; assumed equal to "comes up (6 s)"
    "BORER_UP": 6.0,        # s to come up out of an empty field
    "INTER_FIELD": 6,       # tiles a borer moves between two fields
    "MOTE_PER_HIVE": 4,     # GAME.md: a hive keeps up to four motes
    "HIVE_FREE_MOTES": 2,   # roster: hive comes with 2 motes
    "REF_FREE_HAULER": 1,   # roster: refinery comes with 1 hauler
    "HE_PER_SAND": 0.25,    # dark sand: 1 helium for every 4 sand
    "HE_VALUE": 4,          # army worth: 1 helium counts as 4 sand
}
HIVE_FREE = ASSUMED["HIVE_FREE_MOTES"]
MOTE_CAP = ASSUMED["MOTE_PER_HIVE"]


def default_fields():
    """Default map: 16 fields at distance 6, one in four dark (3, 7, 11, 15).

    The 5-field test takes the first five: one of them dark (field 3).
    """
    sand = ASSUMED["FIELD_TILES"] * ASSUMED["TILE_SAND"]
    d = ASSUMED["FIELD_DIST"]
    dark = {3, 7, 11, 15}
    return [(sand, i in dark, d) for i in range(16)]


# ---------------------------------------------------------------- roster

def load_roster(proposal=None):
    with open(ROSTER, "rb") as f:
        r = tomllib.load(f)
    changes = []
    if proposal:
        with open(proposal, "rb") as f:
            p = tomllib.load(f)
        for k, v in p.get("start", {}).items():
            changes.append(("start", "", k, r["start"][k], v))
            r["start"][k] = v
        for sect in ("units", "buildings"):
            for name, vals in p.get(sect, {}).items():
                for k, v in vals.items():
                    changes.append((sect, name, k, r[sect][name][k], v))
                    r[sect][name][k] = v
    return r, changes


def prepare(r):
    U = {n: dict(v) for n, v in r["units"].items()}
    B = {n: dict(v) for n, v in r["buildings"].items()}
    sv, wv = {}, {}
    for n, u in U.items():
        dps = u["damage"] * 10 / u["reload"] if u["reload"] else 0.0
        sv[n] = dps * u["hp"]
        if u["role"] != "collector":
            wv[n] = u["sand"] + ASSUMED["HE_VALUE"] * u["helium"]
    for n, b in B.items():
        if b.get("damage", 0) and b.get("reload", 0):
            sv[n] = b["damage"] * 10 / b["reload"] * b["hp"]
    sides = {}
    for s in SIDES:
        hq = [n for n, b in B.items() if b["side"] == s and n in HQS][0]
        items = ([n for n, b in B.items() if b["side"] == s and n not in HQS and n not in EXCLUDED]
                 + [n for n, u in U.items() if u["side"] == s])
        coll = [n for n, u in U.items() if u["side"] == s and u["role"] == "collector"][0]
        sides[s] = {"hq": hq, "items": items, "collector": coll}
    sun = r["sun"]
    sun_s = sun["tile_ticks"] / 10.0
    band_rows = int(sun["band"] * ASSUMED["MAP_H"] / 100 + 0.5)
    return {"U": U, "B": B, "sv": sv, "wv": wv, "sides": sides,
            "start_sand": r["start"]["sand"], "start_he": r["start"]["helium"],
            "sun_s": sun_s, "band_rows": band_rows,
            "period": ASSUMED["MAP_H"] + band_rows}


# ---------------------------------------------------------------- shadow

def covered(t, R):
    """Share of the base (12 rows) lying in the shadow band at second t."""
    k = int(t // R["sun_s"])
    pos = (k % R["period"]) - R["band_rows"]
    lo = max(pos, ASSUMED["BASE_Y"])
    hi = min(pos + R["band_rows"], ASSUMED["BASE_Y"] + ASSUMED["BASE_H"])
    return max(0, hi - lo) / ASSUMED["BASE_H"]


# ---------------------------------------------------------------- simulation

def simulate(R, side, order, horizon, fields, kills=()):
    """Run one side's build order for `horizon` seconds.

    order: names of buildings and units, started strictly in this order.
    fields: (sand, dark, distance) per field. kills: (second, collector kind).
    """
    S = R["sides"][side]
    U, B = R["U"], R["B"]
    hq, coll = S["hq"], S["collector"]
    nf = len(fields)
    rem = [float(f[0]) for f in fields]
    dark = [bool(f[1]) for f in fields]
    dist = [int(f[2]) for f in fields]
    sand = float(R["start_sand"])
    he = float(R["start_he"])
    done = Counter({hq: 1})
    producers = {U[n]["made_at"] for n in S["items"] if n in U}
    queues = [[hq, []]] if hq in producers else []
    bjobs = []
    m = 0          # motes alive (quorum)
    h = 0          # haulers alive (mandate)
    borers = []    # [phase, timer, field index, first trip]
    alive = Counter()
    cum_s = cum_h = 0.0
    short_s = 0.0
    big_t = None
    first = {}
    empty_t = [None] * nf
    map_empty = None
    samples = {0: {"cum_s": 0.0, "cum_h": 0.0, "strength": 0.0, "worth": 0.0,
                   "short_s": 0.0, "motes": 0, "haulers": 0, "borers": 0,
                   "units": 0, "big": None}}
    kq = sorted(kills)
    ki = 0
    idx = 0
    cpace = U[coll]["pace"] / 10.0
    ccarry = float(U[coll]["carries"])
    bpace = U["borer"]["pace"] / 10.0
    sv, wv = R["sv"], R["wv"]
    fa = ASSUMED
    nsteps = int(round(horizon / DT))
    pdirty = True
    bucket = -1          # sun bucket (one tile of shadow travel) of the last power check
    cov = 0.0
    short = False
    cur = 0              # first field not empty; fields only ever empty

    for k in range(nsteps):
        tn = k + 1
        while ki < len(kq) and kq[ki][0] <= k:
            kind = kq[ki][1]
            ki += 1
            if kind == coll == "mote":
                m = max(0, m - 1)
            elif kind == coll == "hauler":
                h = max(0, h - 1)
            elif kind == coll == "borer" and borers:
                borers.pop(0)

        kb = int(k // R["sun_s"])
        if kb != bucket or pdirty:
            bucket = kb
            pdirty = False
            cov = covered(k, R)
            supply = demand = 0.0
            for n, c in done.items():
                p = B[n]["power"]
                if p > 0:
                    supply += c * p * ((1.0 - cov) if B[n].get("solar") else 1.0)
                elif p < 0:
                    demand -= c * p
            short = supply < demand
        if short:
            short_s += DT
        rate = 0.5 if short else 1.0

        # building and unit progress
        if bjobs:
            keep = []
            for job in bjobs:
                job[1] -= DT * rate
                if job[1] <= 1e-9:
                    n = job[0]
                    done[n] += 1
                    pdirty = True
                    if n == "hive":
                        m += HIVE_FREE
                    if n == "refinery":
                        h += ASSUMED["REF_FREE_HAULER"]
                    if n in producers:
                        queues.append([n, []])
                    if n in BIG and big_t is None:
                        big_t = tn
                    if B[n]["power"] > 0:
                        first.setdefault("power", tn)
                else:
                    keep.append(job)
            bjobs = keep
        for qq in queues:
            q = qq[1]
            if q:
                q[0][1] -= DT * rate
                if q[0][1] <= 1e-9:
                    u = q.pop(0)[0]
                    if u == "mote":
                        m += 1
                    elif u == "hauler":
                        h += 1
                    elif u == "borer":
                        j = next((i for i in range(nf) if rem[i] > 1e-9), -1)
                        if j >= 0:
                            borers.append(["to", dist[j] * bpace, j, True])
                    else:
                        alive[u] += 1
                        first.setdefault("unit", tn)
                        if U[u]["role"] == "long":
                            first.setdefault("long", tn)
                        if U[u]["damage"] > 0:
                            first.setdefault("combat", tn)
                            if sum(c for n2, c in alive.items() if U[n2]["damage"] > 0) >= 3:
                                first.setdefault("squad3", tn)
        if coll != "borer" and "collector" not in first and (m > 0 or h > 0):
            first["collector"] = tn
        if coll == "borer" and "collector" not in first and borers:
            first["collector"] = tn

        # start orders strictly in sequence
        while idx < len(order):
            n = order[idx]
            if n in U:
                u = U[n]
                if u.get("needs") and not done[u["needs"]]:
                    break
                if n == "mote":
                    queued = sum(1 for qq in queues for it in qq[1] if it[0] == "mote")
                    if m + queued >= MOTE_CAP * done["hive"]:
                        break
                if sand < u["sand"] or he < u["helium"]:
                    break
                cands = [qq for qq in queues if qq[0] == u["made_at"]]
                if not cands:
                    break
                qq = min(cands, key=lambda q: len(q[1]))
                sand -= u["sand"]
                he -= u["helium"]
                qq[1].append([n, float(u["seconds"])])
            else:
                b = B[n]
                if b.get("needs") and not done[b["needs"]]:
                    break
                if sand < b["sand"] or he < b["helium"]:
                    break
                sand -= b["sand"]
                he -= b["helium"]
                bjobs.append([n, float(b["seconds"])])
            idx += 1

        # gathering: fluid draws from the first field not empty
        pend = []
        while cur < nf and rem[cur] <= 1e-9:
            cur += 1
        if cur < nf:
            d = dist[cur]
            if coll == "mote" and m > 0:
                cyc = 2 * d * cpace + ccarry / fa["MOTE_LOAD"]
                pend.append((cur, m * ccarry / cyc * DT))
            elif coll == "hauler" and h > 0:
                nref = done["refinery"]
                if nref > 0:
                    cyc = 2 * d * cpace + ccarry / fa["HAUL_LOAD"] + ccarry / fa["REF_RATE"]
                    pend.append((cur, min(h * ccarry / cyc, fa["REF_RATE"] * nref) * DT))
        for b in borers:
            if b[0] == "work":
                pend.append((b[2], fa["BORER_RATE"] * DT))
        for s0, a in pend:
            j = s0
            while a > 1e-9 and j < nf:
                if rem[j] > 1e-9:
                    tk = min(a, rem[j])
                    rem[j] -= tk
                    a -= tk
                    sand += tk
                    cum_s += tk
                    if dark[j]:
                        he += tk * fa["HE_PER_SAND"]
                        cum_h += tk * fa["HE_PER_SAND"]
                    if rem[j] <= 1e-9:
                        rem[j] = 0.0
                        if empty_t[j] is None:
                            empty_t[j] = tn
                        if map_empty is None and all(x <= 1e-9 for x in rem):
                            map_empty = tn
                j += 1

        # borers: dig in, work, come up, move on
        for b in borers:
            ph = b[0]
            if ph == "to":
                b[1] -= DT
                if b[1] <= 1e-9:
                    b[0], b[1] = "dig", fa["BORER_DIG"]
            elif ph == "dig":
                b[1] -= DT
                if b[1] <= 1e-9:
                    if rem[b[2]] > 1e-9:
                        b[0] = "work"
                    else:
                        b[0], b[1] = "up", fa["BORER_UP"]
            elif ph == "work":
                if rem[b[2]] <= 1e-9:
                    b[0], b[1] = "up", fa["BORER_UP"]
            elif ph == "up":
                b[1] -= DT
                if b[1] <= 1e-9:
                    j = next((i for i in range(nf) if rem[i] > 1e-9), -1)
                    if j < 0:
                        b[0] = "idle"
                    else:
                        b[2] = j
                        b[0] = "to"
                        b[1] = (dist[j] if b[3] else fa["INTER_FIELD"]) * bpace
                        b[3] = False

        if short and "short" not in first:
            first["short"] = tn
        if tn % 60 == 0:
            strength = sum(c * sv[n] for n, c in alive.items() if n in sv)
            worth = sum(c * wv[n] for n, c in alive.items() if n in wv)
            samples[tn // 60] = {"cum_s": cum_s, "cum_h": cum_h, "strength": strength,
                                 "worth": worth, "short_s": short_s, "motes": m,
                                 "haulers": h, "borers": len(borers),
                                 "units": sum(alive.values()), "big": big_t}
    return {"samples": samples, "first": first, "big_t": big_t, "empty_t": empty_t,
            "map_empty": map_empty, "cum_s": cum_s, "cum_h": cum_h,
            "short_s": short_s, "done": dict(done), "alive": dict(alive),
            "left": sum(rem), "idx": idx, "sand": sand, "he": he}


# ---------------------------------------------------------------- build order search

def legal_items(R, side, prefix):
    S = R["sides"][side]
    cnt = Counter(prefix)
    have = set(prefix) | {S["hq"]}
    out = []
    for n in S["items"]:
        if n in R["U"]:
            u = R["U"][n]
            if cnt[n] >= CAP_U:
                continue
            if u["made_at"] not in have:
                continue
            if u.get("needs") and u["needs"] not in have:
                continue
            if n == "mote" and cnt["mote"] >= (MOTE_CAP - HIVE_FREE) * cnt["hive"]:
                continue
        else:
            if cnt[n] >= CAP_B.get(n, 2):
                continue
            b = R["B"][n]
            if b.get("needs") and b["needs"] not in have:
                continue
        out.append(n)
    return out


def chain_of(R, big):
    """Buildings the big weapon needs, direct and indirect (not the weapon)."""
    out, todo = [], [big]
    while todo:
        n = todo.pop()
        need = (R["B"].get(n) or R["U"].get(n) or {}).get("needs")
        if need and need not in out:
            out.append(need)
            todo.append(need)
    return out


def evaluate(R, side, pre, kind, fields):
    if kind == "eco":
        res = simulate(R, side, list(pre), 720, fields)
        return (res["cum_s"] + ASSUMED["HE_VALUE"] * res["cum_h"], 0)
    if kind == "bigtime":
        res = simulate(R, side, list(pre), END, fields)
        if res["big_t"] is not None:
            return (1, -res["big_t"], 0.0)
        # not there yet: chain progress, then how close the stock is to the cost
        big = [n for n in R["sides"][side]["items"] if n in BIG][0]
        bcost = R["B"][big]
        chain = chain_of(R, big)
        prog = sum(1 for n in chain if res["done"].get(n))
        near = min(1.0, res["sand"] / bcost["sand"]) + min(1.0, res["he"] / max(1, bcost["helium"]))
        return (0, prog + near / 2.0, res["cum_s"])
    T = PLAN_T[kind]
    res = simulate(R, side, list(pre), T, fields)
    s = res["samples"][T // 60]
    if kind == "late":
        ok = 1 if (res["big_t"] is not None and res["big_t"] <= T) else 0
        # progress toward the big weapon counts too, or the search never gets there
        big = [n for n in R["sides"][side]["items"] if n in BIG][0]
        chain = chain_of(R, big)
        prog = sum(1 for n in chain if res["done"].get(n))
        near = min(1.0, res["sand"] / R["B"][big]["sand"]) + min(1.0, res["he"] / max(1, R["B"][big]["helium"]))
        return (ok, prog + near / 2.0, s["strength"], s["cum_s"])
    return (s["strength"], s["cum_s"])


def beam(R, side, kind, fields):
    depth = DEPTH[kind]
    cur = [()]
    best = (None, ())
    seen = set()
    for _ in range(depth):
        cands = []
        for pre in cur:
            for it in legal_items(R, side, pre):
                new = pre + (it,)
                if new in seen:
                    continue
                seen.add(new)
                cands.append((evaluate(R, side, new, kind, fields), new))
        if not cands:
            break
        cands.sort(key=lambda c: c[0], reverse=True)
        cur = [p for _, p in cands[:BEAM]]
        if best[0] is None or cands[0][0] > best[0]:
            best = cands[0]
    return list(best[1])


def search_task(args):
    R, side, kind, fields = args
    return side, kind, beam(R, side, kind, fields)


# ---------------------------------------------------------------- metrics

def per_minute(res, key):
    s = res["samples"]
    return [s[mi][key] - s[mi - 1][key] for mi in range(1, 21)]


def plan_metrics(R, side, order, fields):
    coll = R["sides"][side]["collector"]
    base = simulate(R, side, order, END, fields)
    # the loss test runs on a map with ample sand, so that an empty map does
    # not hide the cost of a lost collector
    ample = [(f[0] * 100, f[1], f[2]) for f in fields]
    ab = simulate(R, side, order, END, ample)
    k3 = simulate(R, side, order, END, ample, kills=[(180, coll)])
    k6 = simulate(R, side, order, END, ample, kills=[(360, coll)])
    inc_after5 = ab["cum_s"] - ab["samples"][5]["cum_s"]
    out = {"base": base, "coll": coll}
    for tag, kr in (("k3", k3), ("k6", k6)):
        cost10 = ab["samples"][10]["cum_s"] - kr["samples"][10]["cum_s"]
        cost20 = ab["cum_s"] - kr["cum_s"]
        out[tag] = {"cost10": cost10, "cost20": cost20,
                    "share": cost20 / inc_after5 if inc_after5 > 0 else 0.0}
    return out


def map5_test(R, side, order):
    res = simulate(R, side, order, END, default_fields()[:5])
    return res


def fmt_t(t):
    if t is None:
        return "none"
    return "%d:%02d" % (t // 60, t % 60)


# ---------------------------------------------------------------- report

def run_tasks(proposal):
    r, changes = load_roster(proposal)
    R = prepare(r)
    fields = default_fields()
    return R, changes, fields, [(R, s, k, fields) for s in SIDES for k in PLAN_KINDS]


def assemble(label, R, changes, fields, found):
    orders = {(s, k): o for s, k, o in found}
    out = {"label": label, "changes": changes, "orders": orders, "R": R, "fields": fields,
           "plans": {}, "map5": {}}
    for s in SIDES:
        for k in PLAN_KINDS:
            out["plans"][(s, k)] = plan_metrics(R, s, orders[(s, k)], fields)
        out["map5"][s] = map5_test(R, s, orders[(s, "middle")])
    return out


def table_plan(rep, s, k):
    pm = rep["plans"][(s, k)]
    b = pm["base"]
    sand = per_minute(b, "cum_s")
    he = per_minute(b, "cum_h")
    lines = ["| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |",
             "|---:|---:|---:|---:|---:|---:|---|"]
    for mi in (1, 2, 3, 4, 6, 8, 10, 12, 15, 20):
        smp = b["samples"][mi]
        lines.append("| %d | %.0f | %.1f | %.0f | %.0f | %d | %d / %d / %d |" % (
            mi, sand[mi - 1], he[mi - 1], smp["worth"], smp["strength"], smp["units"],
            smp["motes"], smp["haulers"], smp["borers"]))
    return "\n".join(lines)


def order_text(order):
    return " > ".join(order) if order else "(none)"


def report(rep):
    out = []
    out.append("### Set: %s" % rep["label"])
    out.append("")
    for s in SIDES:
        out.append("**%s** (collector: %s)" % (s, rep["R"]["sides"][s]["collector"]))
        for k in PLAN_KINDS:
            out.append("- %s: %s" % (k, order_text(rep["orders"][(s, k)])))
        out.append("")
    out.append("| side | plan | first unit | first combat | 3 combat units | first long | big weapon | first collector | first power | short 0-10 min | short 10-20 min |")
    out.append("|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for s in SIDES:
        for k in PLAN_KINDS:
            b = rep["plans"][(s, k)]["base"]
            f = b["first"]
            s10 = b["samples"][10]["short_s"] / 600
            s20 = (b["short_s"] - b["samples"][10]["short_s"]) / 600
            out.append("| %s | %s | %s | %s | %s | %s | %s | %s | %s | %.0f%% | %.0f%% |" % (
                s, k, fmt_t(f.get("unit")), fmt_t(f.get("combat")), fmt_t(f.get("squad3")),
                fmt_t(f.get("long")), fmt_t(b["big_t"]), fmt_t(f.get("collector")),
                fmt_t(f.get("power")), 100 * s10, 100 * s20))
    out.append("")
    for s in SIDES:
        for k in ("eco", "rush", "middle", "late"):
            out.append("**%s, %s plan**" % (s, k))
            out.append("")
            out.append(table_plan(rep, s, k))
            out.append("")
    out.append("Loss test on a map with ample sand (100 times the fields), so that an empty map does not hide the cost.")
    out.append("")
    out.append("| side | plan | lose 1 collector at 3:00: sand lost by 10:00 | by 20:00 | share of income from 5:00 | lose at 6:00: by 20:00 | share from 5:00 |")
    out.append("|---|---|---:|---:|---:|---:|---:|")
    for s in SIDES:
        for k in ("eco", "rush", "middle", "late"):
            pm = rep["plans"][(s, k)]
            out.append("| %s | %s | %.0f | %.0f | %.0f%% | %.0f | %.0f%% |" % (
                s, k, pm["k3"]["cost10"], pm["k3"]["cost20"], 100 * pm["k3"]["share"],
                pm["k6"]["cost20"], 100 * pm["k6"]["share"]))
    out.append("")
    out.append("| side | sand left at 20:00 (middle) | map of 5 fields empty at | sand gathered by then |")
    out.append("|---|---:|---:|---:|")
    for s in SIDES:
        m5 = rep["map5"][s]
        left = m5["left"]
        out.append("| %s | %.0f | %s | %.0f |" % (s, left, fmt_t(m5["map_empty"]),
                                                  m5["cum_s"]))
    out.append("")
    return "\n".join(out)


def sun_report(R, fields):
    full = part = 0
    for t in range(END):
        c = covered(t, R)
        if c >= 1.0:
            full += 1
        elif c > 0:
            part += 1
    return "base fully in shadow %.0f%% of 20 min, partly %.0f%%, in full sun %.0f%%" % (
        100.0 * full / END, 100.0 * part / END, 100.0 * (END - full - part) / END)


def checks(rep):
    res = []
    for mi in (4, 8, 12):
        vals = [per_minute(rep["plans"][(s, "eco")]["base"], "cum_s")[mi - 1] for s in SIDES]
        spread = max(vals) / min(vals) - 1 if min(vals) > 0 else float("inf")
        res.append(("income spread, economy orders, min %d (sand/min %s)" % (
            mi, " / ".join("%.0f" % v for v in vals)), spread <= 0.15,
            "%.0f%%" % (100 * spread)))
    for s in SIDES:
        sq = rep["plans"][(s, "rush")]["base"]["first"].get("squad3")
        res.append(("3 combat units, rush, %s, in 2:30 to 3:30" % s,
                    sq is not None and 150 <= sq <= 210, fmt_t(sq)))
    for s in SIDES:
        bt = rep["plans"][(s, "bigtime")]["base"]["big_t"]
        res.append(("fastest big weapon, %s, not before 11:00" % s,
                    bt is not None and bt >= 660, fmt_t(bt)))
    for s in SIDES:
        pm = rep["plans"][(s, "eco")]
        worst = max(pm["k3"]["share"], pm["k6"]["share"])
        res.append(("lose 1 collector, economy orders, %s, never > 25%% of income from 5:00" % s,
                    worst <= 0.25, "%.0f%%" % (100 * worst)))
    for s in SIDES:
        fc = rep["plans"][(s, "eco")]["base"]["first"].get("collector")
        res.append(("first income by 1:00, economy orders, %s" % s,
                    fc is not None and fc <= 60, fmt_t(fc)))
    for s, name, c1, c2, need, ok in start_check(rep["R"]):
        res.append(("start pays first income (%s) and cheapest power, %s" % (name, s), ok,
                    "%d + %d = %d of 400" % (c1, c2, need)))
    return res


FIRST_INCOME = {"quorum": "hive", "mandate": "refinery", "remnant": "borer"}


def start_check(R):
    """Can the start pay the first income building and the cheapest power source?"""
    out = []
    for s in SIDES:
        inc = R["B"].get(FIRST_INCOME[s]) or R["U"][FIRST_INCOME[s]]
        power = [b["sand"] for n, b in R["B"].items()
                 if b["side"] == s and b.get("solar")]
        power.append(R["B"]["kettle"]["sand"] if s == "remnant" else 10 ** 9)
        cheap = min(power)
        need = inc["sand"] + cheap
        out.append((s, FIRST_INCOME[s], inc["sand"], cheap, need, need <= R["start_sand"]))
    return out


def changes_text(changes):
    if not changes:
        return "(no changes)"
    lines = ["| table | name | key | roster | proposal | change |", "|---|---|---|---:|---:|---:|"]
    for sect, name, k, old, new in changes:
        pct = 100.0 * (new - old) / old if old else float("inf")
        lines.append("| %s | %s | %s | %s | %s | %+.0f%% |" % (sect, name, k, old, new, pct))
    big = max(abs(100.0 * (n - o) / o) for _, _, _, o, n in changes if o)
    lines.append("")
    lines.append("%d changes, largest %.0f%%." % (len(changes), big))
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--no-proposal", action="store_true")
    args = ap.parse_args()
    sets = [("roster", None)]
    if not args.no_proposal and os.path.exists(PROPOSAL):
        sets.append(("proposal " + os.path.basename(PROPOSAL), PROPOSAL))
    print("# Economy model run")
    print("")
    print("Model assumptions (not roster numbers):")
    for k, v in ASSUMED.items():
        print("- %s = %s" % (k, v))
    print("- plans: rush (strength at 4:00), middle (8:00), late (15:00, big weapon and strength), bigtime (fastest big weapon), eco (sand + 4 x helium by 12:00)")
    print("- field map: 16 fields of 960 sand at distance 6, one in four dark (3, 7, 11, 15, counting from 0); 5-field test: fields 0-4")
    print("- caps (model, not in GAME): hives 4, refineries 3, foundries 2, motes 4 per hive, 16 of one unit")
    print("- sun: band and speed from roster [sun]; map rows %d; base rows %d-%d"
          % (ASSUMED["MAP_H"], ASSUMED["BASE_Y"], ASSUMED["BASE_Y"] + ASSUMED["BASE_H"] - 1))
    print("")
    prepared = [(label,) + run_tasks(path) for label, path in sets]
    all_tasks = [t for _, _, _, _, tasks in prepared for t in tasks]
    with Pool(6) as pool:
        found = pool.map(search_task, all_tasks)
    k = 0
    reps = []
    for label, R, changes, fields, tasks in prepared:
        n = len(tasks)
        reps.append(assemble(label, R, changes, fields, found[k:k + n]))
        k += n
    for rep in reps:
        label = rep["label"]
        print(report(rep))
        print("Shadow: " + sun_report(rep["R"], rep["fields"]))
        print("")
        print("Checks, %s:" % label)
        print("")
        print("| check | result | value |")
        print("|---|---|---|")
        for name, ok, val in checks(rep):
            print("| %s | %s | %s |" % (name, "pass" if ok else "FAIL", val))
        print("")
        print("Changes, %s:" % label)
        print("")
        print(changes_text(rep["changes"]))
        print("")
        for s in SIDES:
            for kk in PLAN_KINDS:
                print("order %s %s: %s" % (s, kk, order_text(rep["orders"][(s, kk)])))
        print("")


if __name__ == "__main__":
    main()
