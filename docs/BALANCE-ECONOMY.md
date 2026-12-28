# Economy balance: first 20 minutes

Status: proposal only. Nothing is written into `rules/roster.toml`. The coordinator decides.

## Round 2 status (2026-12-28): not worked on yet
- The economy model is unchanged in this round. `balance/economy.py` (owned by the economy lane) still has its own `HE_VALUE = 4`; `balance/common.py` holds the same value (4) and the fight model now reads it. The economy model does not yet import it: one line for the economy lane to change.
- Open, not solved here: (1) Mandate income at minutes 8 and 12 (about 1440 a minute, others 800 to 870); (2) the Remnant's first three combat units at 0:36 (rider after a 14 s burrow). The round-1 proposal makes (1) worse at minute 8 (43 % to 80 % spread), see the summary below.
- Tunnels (2 s plus 2 ticks a tile) are in `balance/common.py` as `tunnel_ticks`; neither model simulates tunnels yet.
- Measured this round: `python balance/economy.py --no-proposal` on the roster, exit 0, 7.5 s. Output copy in `test-results/eco-base.txt` (not committed).

The text below is round 1 and describes the roster before round 2.

Source: `python balance/economy.py` (stdlib only, one pool of 6 processes, about 14 s on this PC). The proposed values are in `balance/proposal-economy.toml`. Every number below is copied from one fresh run; the full run output is in the appendix at the end.

## Summary

- Proposal: 10 changes, the largest +30 %. Found by hand tuning with the model; no formal minimum search was run.
- Met by the proposal: income spread at minute 4 (9 %); first income by 1:00 on all three sides; losing one collector on economy orders costs 7 % of income after 5:00 on all three sides; fastest big weapon not before 11:00 on all three sides; starting 400 sand pays for first income and the cheapest power on all three sides.
- Not met by the proposal:
  - income spread at minute 8 (80 %) and minute 12 (67 %). Mandate holds 1440 sand/min from minute 8 (three refineries at 8 sand/s each); Quorum reaches 873 and Remnant 800 to 860;
  - first three combat units on rush orders: Mandate at 3:56 and Remnant at 0:36 (aim 2:30 to 3:30).
- Not met at plan level: losing one collector on rush and middle orders (plans with 1 to 4 collectors) costs 29 to 52 % of income for Quorum, 45 to 57 % for Mandate and 48 to 113 % for Remnant. The check in the aims is for economy orders only; see the loss table.
- The roster as it stands fails the minute 4 spread (337 %), the minute 8 and 12 spreads, and the rush combat check on all three sides (Quorum 2:28, Mandate none, Remnant 0:36). It passes the big weapon, collector loss on economy orders, first income and start checks.

Shadow: base fully in shadow 20% of 20 min, partly 28%, in full sun 52%

## The model

- One side at a time, on a fixed map, in 1 s steps.
- Collectors (motes, haulers, borers) run as continuous flows. A trip takes its travel time from distance and pace, plus load and unload time. Sand goes to the first field that still has sand, then spills to the next.
- Buildings and units are jobs with a build time. A producer makes one job at a time. Orders are strict lists: items start in list order, once their cost is paid.
- Power is binary. When supply is below demand, every job runs at half pace. Solar output is scaled by how much of the base is in shadow. The shadow band is 40 % of the 64 map rows (26 rows), moves one tile every 8 s (roster tile_ticks 80) and covers the base rows 24 to 35 (12 rows).
- The search is a beam search (width 8) over the legal next items, per side and per plan kind:
  - rush: army strength at 4:00;
  - middle: army strength at 8:00;
  - late: big weapon by 15:00, then army strength;
  - bigtime: fastest big weapon;
  - eco: sand plus 4 times helium gathered by 12:00.
- Army worth is sand plus 4 times helium of living units other than collectors. Fighting strength is dps times hp of living combat units; turrets are excluded. Both are proxies. No combat is simulated.
- The checks, as coded:
  - Income spread: sand per minute at minutes 4, 8 and 12 on economy orders, default map, all three sides. Spread = (max - min) / min. Aim: 15 % or less.
  - Combat timing: the time of the third combat unit on rush orders. This is a proxy for "first fight about minute 3". Window 2:30 to 3:30.
  - Big weapon: fastest big weapon on bigtime orders. Not before 11:00.
  - Collector loss: lose one collector at 3:00 on a map with ample sand. Sand lost by 20:00 divided by sand gathered from 5:00 to 20:00. Aim: 25 % or less from 5:00.
  - First income: first collector done by 1:00 on economy orders.
  - Start: cost of the first income building plus the cheapest power building, against 400 start sand.
  - Five-field map: fields 0 to 4 (4800 sand), middle orders. Time the map is empty.

## Assumptions (not in the roster)

These are model values. The roster does not give them. Each one should be checked before the numbers are used.

- MAP_H = 64
- BASE_Y = 24
- BASE_H = 12
- FIELD_TILES = 16
- TILE_SAND = 60
- FIELD_DIST = 6
- MOTE_LOAD = 10.0
- HAUL_LOAD = 8.0
- REF_RATE = 8.0
- BORER_RATE = 1.25
- BORER_DIG = 6.0
- BORER_UP = 6.0
- INTER_FIELD = 6
- MOTE_PER_HIVE = 4
- HIVE_FREE_MOTES = 2
- REF_FREE_HAULER = 1
- HE_PER_SAND = 0.25
- HE_VALUE = 4
- plans: rush (strength at 4:00), middle (8:00), late (15:00, big weapon and strength), bigtime (fastest big weapon), eco (sand + 4 x helium by 12:00)
- field map: 16 fields of 960 sand at distance 6, one in four dark (3, 7, 11, 15, counting from 0); 5-field test: fields 0-4
- caps (model, not in GAME): hives 4, refineries 3, foundries 2, motes 4 per hive, 16 of one unit
- sun: band and speed from roster [sun]; map rows 64; base rows 24-35

## What the model leaves out

- Combat. No damage is traded, no unit dies except in the collector loss test, and no army is lost. Army worth and fighting strength are proxies.
- Raids and interference. Nothing attacks collectors, except the one-collector loss test. The two sides do not share fields, and each side is run alone.
- Caps. The per-building caps (hives 4, refineries 3, foundries 2, and so on) and the unit cap of 16 are model values. The roster has no caps.
- Power detail. Power is binary. There is no battery, no brownout curve and no per-building priority.
- Kettle helium burn is not modeled.
- Builders and placement. Builders are unlimited. There is no walking time for builders, no placement and no signal range.
- Refinery. The refinery queue is a throughput cap of 8 sand/s per refinery. Haulers are a flow with fixed trip time.
- Borers. The dig time (6 s) and the rise time (6 s) are assumed. The rate (1 borer per 8 ticks) is from the GAME text.
- Map. The field size (960 sand, 16 fields), the distance (6) and the dark field placement (every fourth field) are assumed. Dark fields give 1 helium per 4 sand.
- Search. Beam width 8. Orders are the best found, not the optimum. Results depend on the width; see the weak points.
- Player behaviour. Orders are fixed lists. There is no reaction, scouting or retreat.

## Opening orders

Order = build list from the start. Items are in the order they are started.

**Roster orders**

**quorum** (collector: mote)
- rush: hive > hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > petals > stilt > stilt
- middle: hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt
- late: hive > foundry > stilt > hive > lattice > glass > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > petals > stilt > spark > petals > petals > stilt > stilt > stilt > stilt > stilt > stilt
- bigtime: hive > hive > foundry > lattice > mote > glass > petals
- eco: hive > hive > mote > mote > hive > hive > mote > mote > mote > mote > mote > mote
**mandate** (collector: hauler)
- rush: refinery > bay > bulwark > bulwark
- middle: refinery > bay > bulwark > hauler > bulwark > bulwark > bulwark > bulwark > bulwark > bulwark
- late: refinery > refinery > bay > hauler > pad > bulwark > driver > bulwark > bulwark > bulwark > bulwark > bulwark > bulwark > panels > bulwark > panels > bulwark > bulwark > bulwark > bulwark > panels > barracks > trooper > trooper > trooper > trooper
- bigtime: refinery > refinery > bay > hauler > pad > driver > panels
- eco: refinery > refinery > bay > hauler > hauler > hauler > refinery > hauler > hauler > hauler > hauler > hauler > hauler > panels > panels > panels > panels
**remnant** (collector: borer)
- rush: borer > burrow > rider > rider > rider > rider > rider > rider > rider > rider
- middle: borer > burrow > rider > rider > rider > rider > rider > rider > borer > rider > rider > rider > rider > rider > rider > rider > rider > borer > rider > rider
- late: burrow > borer > yard > ox > ox > ox > ox > rider > borer > ox > ox > rider > borer > rider > borer
- bigtime: burrow > borer > yard > borer > borer > borer > den > kettle > hammer
- eco: borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > kettle > borer > borer > borer

**Proposal orders**

**quorum** (collector: mote)
- rush: hive > foundry > stilt > mote > stilt > stilt > stilt > mote
- middle: hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > stilt > spark > mote
- late: hive > hive > foundry > hive > lattice > stilt > glass > stilt > stilt > stilt > stilt > stilt > stilt > hive > mote > mote > mote > petals > petals > stilt > petals > stilt > stilt > stilt > stilt > spark
- bigtime: hive > hive > foundry > hive > lattice > glass > petals > petals
- eco: hive > mote > mote > hive > hive > hive > mote > mote > mote > mote > mote > mote
**mandate** (collector: hauler)
- rush: refinery > bay > bulwark > hauler > bulwark > barracks > trooper
- middle: refinery > bay > bulwark > hauler > bulwark > bulwark > bulwark > bulwark > bulwark > hauler > bulwark > bulwark > bulwark > bulwark
- late: refinery > refinery > bay > bulwark > pad > bulwark > bulwark > bulwark > bulwark > bulwark > panels > bulwark > driver > hauler > bulwark > bulwark > panels > bulwark > panels > barracks > trooper > trooper > trooper > trooper > trooper > trooper
- bigtime: refinery > refinery > bay > hauler > pad > driver > panels
- eco: refinery > bay > hauler > hauler > hauler > refinery > hauler > hauler > refinery > hauler > hauler > hauler
**remnant** (collector: borer)
- rush: borer > burrow > rider > rider > rider > rider > rider > rider > rider > rider > rider
- middle: borer > burrow > rider > rider > rider > rider > rider > rider > borer > rider > rider > rider > rider > rider > rider > rider > rider > rider > borer > rider
- late: burrow > borer > yard > ox > ox > ox > ox > rider > borer > ox > ox > ox > borer > borer > ox > borer
- bigtime: burrow > borer > yard > borer > borer > borer > den > borer > hammer > kettle
- eco: borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer

## First events, roster

Time columns are m:ss. "none" = not reached in 20 minutes. "first long" is the first unit with role long. "big weapon" is the first big weapon done. "short" is the share of seconds in which supply is below demand (half pace).

| side | plan | first unit | first combat | 3 combat units | first long | big weapon | first collector | first power | short 0-10 min | short 10-20 min |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| quorum | rush | 1:32 | 1:32 | 2:28 | none | none | 0:19 | 3:04 | 45% | 25% |
| quorum | middle | 0:57 | 0:57 | 2:04 | none | none | 0:19 | none | 0% | 0% |
| quorum | late | 0:57 | 0:57 | 11:49 | none | 12:21 | 0:19 | 11:33 | 81% | 57% |
| quorum | bigtime | none | none | none | none | 11:19 | 0:19 | 10:31 | 89% | 92% |
| quorum | eco | none | none | none | none | none | 0:19 | none | 90% | 100% |
| mandate | rush | 2:37 | 2:37 | none | none | none | 0:27 | none | 0% | 0% |
| mandate | middle | 2:37 | 2:37 | 5:13 | none | none | 0:27 | none | 0% | 0% |
| mandate | late | 10:23 | 10:23 | 11:32 | none | 12:11 | 0:27 | 11:23 | 72% | 55% |
| mandate | bigtime | none | none | none | none | 12:11 | 0:27 | 11:23 | 72% | 92% |
| mandate | eco | none | none | none | none | none | 0:27 | 6:17 | 43% | 25% |
| remnant | rush | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | middle | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | late | 2:29 | 2:29 | 5:41 | none | none | 0:15 | none | 0% | 0% |
| remnant | bigtime | none | none | none | none | 16:09 | 0:15 | 13:47 | 0% | 38% |
| remnant | eco | none | none | none | none | none | 0:15 | 3:59 | 0% | 0% |

## First events, proposal

| side | plan | first unit | first combat | 3 combat units | first long | big weapon | first collector | first power | short 0-10 min | short 10-20 min |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| quorum | rush | 1:38 | 1:38 | 3:15 | none | none | 0:24 | none | 0% | 0% |
| quorum | middle | 1:38 | 1:38 | 3:28 | none | none | 0:24 | none | 0% | 0% |
| quorum | late | 11:05 | 11:05 | 12:45 | none | 13:17 | 0:24 | 12:29 | 79% | 70% |
| quorum | bigtime | none | none | none | none | 13:17 | 0:24 | 12:29 | 79% | 92% |
| quorum | eco | none | none | none | none | none | 0:24 | none | 79% | 100% |
| mandate | rush | 1:48 | 1:48 | 3:56 | none | none | 0:27 | none | 63% | 100% |
| mandate | middle | 1:48 | 1:48 | 4:01 | none | none | 0:27 | none | 0% | 0% |
| mandate | late | 2:22 | 2:22 | 12:15 | none | 14:41 | 0:27 | 11:47 | 85% | 59% |
| mandate | bigtime | none | none | none | none | 11:03 | 0:27 | 10:15 | 85% | 92% |
| mandate | eco | none | none | none | none | none | 0:27 | none | 69% | 100% |
| remnant | rush | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | middle | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | late | 2:13 | 2:13 | 5:25 | none | none | 0:15 | none | 0% | 0% |
| remnant | bigtime | none | none | none | none | 15:40 | 0:15 | 14:54 | 0% | 58% |
| remnant | eco | none | none | none | none | none | 0:15 | none | 0% | 0% |

## Checks: roster (before) and proposal (after)

**Roster**

| check | result | value |
|---|---|---|
| income spread, economy orders, min 4 (sand/min 1371 / 314 / 540) | FAIL | 337% |
| income spread, economy orders, min 8 (sand/min 1371 / 1341 / 960) | FAIL | 43% |
| income spread, economy orders, min 12 (sand/min 1371 / 1440 / 800) | FAIL | 80% |
| 3 combat units, rush, quorum, in 2:30 to 3:30 | FAIL | 2:28 |
| 3 combat units, rush, mandate, in 2:30 to 3:30 | FAIL | none |
| 3 combat units, rush, remnant, in 2:30 to 3:30 | FAIL | 0:36 |
| fastest big weapon, quorum, not before 11:00 | pass | 11:19 |
| fastest big weapon, mandate, not before 11:00 | pass | 12:11 |
| fastest big weapon, remnant, not before 11:00 | pass | 16:09 |
| lose 1 collector, economy orders, quorum, never > 25% of income from 5:00 | pass | 7% |
| lose 1 collector, economy orders, mandate, never > 25% of income from 5:00 | pass | 8% |
| lose 1 collector, economy orders, remnant, never > 25% of income from 5:00 | pass | 7% |
| first income by 1:00, economy orders, quorum | pass | 0:19 |
| first income by 1:00, economy orders, mandate | pass | 0:27 |
| first income by 1:00, economy orders, remnant | pass | 0:15 |
| start pays first income (hive) and cheapest power, quorum | pass | 160 + 80 = 240 of 400 |
| start pays first income (refinery) and cheapest power, mandate | pass | 250 + 80 = 330 of 400 |
| start pays first income (borer) and cheapest power, remnant | pass | 110 + 100 = 210 of 400 |

**Proposal**

| check | result | value |
|---|---|---|
| income spread, economy orders, min 4 (sand/min 847 / 780 / 781) | pass | 9% |
| income spread, economy orders, min 8 (sand/min 873 / 1440 / 800) | FAIL | 80% |
| income spread, economy orders, min 12 (sand/min 873 / 1440 / 860) | FAIL | 67% |
| 3 combat units, rush, quorum, in 2:30 to 3:30 | pass | 3:15 |
| 3 combat units, rush, mandate, in 2:30 to 3:30 | FAIL | 3:56 |
| 3 combat units, rush, remnant, in 2:30 to 3:30 | FAIL | 0:36 |
| fastest big weapon, quorum, not before 11:00 | pass | 13:17 |
| fastest big weapon, mandate, not before 11:00 | pass | 11:03 |
| fastest big weapon, remnant, not before 11:00 | pass | 15:40 |
| lose 1 collector, economy orders, quorum, never > 25% of income from 5:00 | pass | 7% |
| lose 1 collector, economy orders, mandate, never > 25% of income from 5:00 | pass | 7% |
| lose 1 collector, economy orders, remnant, never > 25% of income from 5:00 | pass | 7% |
| first income by 1:00, economy orders, quorum | pass | 0:24 |
| first income by 1:00, economy orders, mandate | pass | 0:27 |
| first income by 1:00, economy orders, remnant | pass | 0:15 |
| start pays first income (hive) and cheapest power, quorum | pass | 208 + 80 = 288 of 400 |
| start pays first income (refinery) and cheapest power, mandate | pass | 200 + 80 = 280 of 400 |
| start pays first income (borer) and cheapest power, remnant | pass | 90 + 100 = 190 of 400 |

## Income per minute, economy orders

Sand per minute and helium per minute at each minute, on the default 16-field map. Units are counts. These tables drive the income spread checks.

### Roster

**Quorum**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 351 | 0.0 | 0 | 0 | 0 | 8 / 0 / 0 |
| 2 | 1036 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 3 | 1371 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 4 | 1371 | 240.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 6 | 1371 | 38.2 | 0 | 0 | 0 | 16 / 0 / 0 |
| 8 | 1371 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 10 | 1371 | 133.2 | 0 | 0 | 0 | 16 / 0 / 0 |
| 12 | 1371 | 175.4 | 0 | 0 | 0 | 16 / 0 / 0 |
| 15 | 0 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 20 | 0 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |

**Mandate**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 72 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 168 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 3 | 253 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 4 | 314 | 0.0 | 0 | 0 | 0 | 0 / 3 / 0 |
| 6 | 804 | 0.0 | 0 | 0 | 0 | 0 / 8 / 0 |
| 8 | 1341 | 158.9 | 0 | 0 | 0 | 0 / 12 / 0 |
| 10 | 1440 | 176.4 | 0 | 0 | 0 | 0 / 12 / 0 |
| 12 | 1440 | 0.0 | 0 | 0 | 0 | 0 / 12 / 0 |
| 15 | 1440 | 56.4 | 0 | 0 | 0 | 0 / 12 / 0 |
| 20 | 0 | 0.0 | 0 | 0 | 0 | 0 / 12 / 0 |

**Remnant**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 68 | 0.0 | 0 | 0 | 0 | 0 / 0 / 3 |
| 2 | 289 | 0.0 | 0 | 0 | 0 | 0 / 0 / 6 |
| 3 | 488 | 0.0 | 0 | 0 | 0 | 0 / 0 / 9 |
| 4 | 540 | 0.0 | 0 | 0 | 0 | 0 / 0 / 13 |
| 6 | 800 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 8 | 960 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 10 | 800 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 12 | 800 | 100.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 15 | 880 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 20 | 800 | 120.0 | 0 | 0 | 0 | 0 / 0 / 16 |

### Proposal

**Quorum**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 118 | 0.0 | 0 | 0 | 0 | 4 / 0 / 0 |
| 2 | 296 | 0.0 | 0 | 0 | 0 | 6 / 0 / 0 |
| 3 | 503 | 0.0 | 0 | 0 | 0 | 12 / 0 / 0 |
| 4 | 847 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 6 | 873 | 157.5 | 0 | 0 | 0 | 16 / 0 / 0 |
| 8 | 873 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 10 | 873 | 70.2 | 0 | 0 | 0 | 16 / 0 / 0 |
| 12 | 873 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 15 | 873 | 201.1 | 0 | 0 | 0 | 16 / 0 / 0 |
| 20 | 505 | 126.1 | 0 | 0 | 0 | 16 / 0 / 0 |

**Mandate**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 77 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 210 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 3 | 440 | 0.0 | 0 | 0 | 0 | 0 / 4 / 0 |
| 4 | 780 | 0.0 | 0 | 0 | 0 | 0 / 7 / 0 |
| 6 | 1371 | 240.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 8 | 1440 | 40.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 10 | 1440 | 0.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 12 | 1440 | 80.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 15 | 0 | 0.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 20 | 0 | 0.0 | 0 | 0 | 0 | 0 / 11 / 0 |

**Remnant**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 68 | 0.0 | 0 | 0 | 0 | 0 / 0 / 4 |
| 2 | 351 | 0.0 | 0 | 0 | 0 | 0 / 0 / 7 |
| 3 | 552 | 0.0 | 0 | 0 | 0 | 0 / 0 / 12 |
| 4 | 781 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 6 | 800 | 115.9 | 0 | 0 | 0 | 0 / 0 / 16 |
| 8 | 800 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 10 | 960 | 0.9 | 0 | 0 | 0 | 0 / 0 / 16 |
| 12 | 860 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 15 | 800 | 95.9 | 0 | 0 | 0 | 0 / 0 / 16 |
| 20 | 940 | 235.0 | 0 | 0 | 0 | 0 / 0 / 16 |

## Losing one collector

Collector lost at 3:00 (and at 6:00). Map with 100 times the fields, so an empty map does not hide the cost. Share = sand lost by 20:00 divided by sand gathered from 5:00 to 20:00.

### Roster

| side | plan | lose 1 collector at 3:00: sand lost by 10:00 | by 20:00 | share of income from 5:00 | lose at 6:00: by 20:00 | share from 5:00 |
|---|---|---:|---:|---:|---:|---:|
| quorum | eco | 600 | 1457 | 7% | 1200 | 6% |
| quorum | rush | 600 | 1457 | 28% | 1200 | 23% |
| quorum | middle | 600 | 1457 | 57% | 1200 | 47% |
| quorum | late | 600 | 1457 | 28% | 1200 | 23% |
| mandate | eco | 1190 | 1695 | 8% | 836 | 4% |
| mandate | rush | 884 | 2147 | 113% | 1768 | 93% |
| mandate | middle | 1674 | 4200 | 111% | 1768 | 47% |
| mandate | late | 884 | 2147 | 38% | 1768 | 31% |
| remnant | eco | 525 | 1275 | 7% | 1050 | 6% |
| remnant | rush | 525 | 1275 | 113% | 1050 | 93% |
| remnant | middle | 1172 | 3422 | 107% | 1128 | 35% |
| remnant | late | 555 | 3115 | 105% | 2890 | 97% |

### Proposal

| side | plan | lose 1 collector at 3:00: sand lost by 10:00 | by 20:00 | share of income from 5:00 | lose at 6:00: by 20:00 | share from 5:00 |
|---|---|---:|---:|---:|---:|---:|
| quorum | eco | 381 | 926 | 7% | 764 | 6% |
| quorum | rush | 405 | 950 | 29% | 764 | 23% |
| quorum | middle | 496 | 1188 | 52% | 861 | 37% |
| quorum | late | 382 | 927 | 19% | 764 | 16% |
| mandate | eco | 739 | 1591 | 7% | 1192 | 6% |
| mandate | rush | 948 | 2303 | 57% | 1897 | 47% |
| mandate | middle | 1337 | 2692 | 45% | 1897 | 32% |
| mandate | late | 948 | 2303 | 57% | 1897 | 47% |
| remnant | eco | 525 | 1275 | 7% | 1050 | 6% |
| remnant | rush | 525 | 1275 | 113% | 1050 | 93% |
| remnant | middle | 738 | 1552 | 48% | 1102 | 34% |
| remnant | late | 595 | 3681 | 104% | 3456 | 98% |

## Five-field map

Fields 0 to 4 (4800 sand, one dark field), middle orders.

### Roster

| side | sand left at 20:00 (middle) | map of 5 fields empty at | sand gathered by then |
|---|---:|---:|---:|
| quorum | 1423 | none | 3377 |
| mandate | 276 | none | 4524 |
| remnant | 1412 | none | 3388 |

### Proposal

| side | sand left at 20:00 (middle) | map of 5 fields empty at | sand gathered by then |
|---|---:|---:|---:|
| quorum | 2000 | none | 2800 |
| mandate | 0 | 14:54 | 4800 |
| remnant | 1348 | none | 3452 |

## Proposal table

Before and after. Change = (proposal - roster) / roster.

| table | name | key | roster | proposal | change |
|---|---|---|---:|---:|---:|
| units | mote | pace | 4 | 5 | +25% |
| units | mote | carries | 8 | 6 | -25% |
| units | hauler | sand | 150 | 120 | -20% |
| units | hauler | carries | 48 | 56 | +17% |
| units | borer | sand | 110 | 90 | -18% |
| buildings | hive | sand | 160 | 208 | +30% |
| buildings | hive | seconds | 18 | 23 | +28% |
| buildings | refinery | sand | 250 | 200 | -20% |
| buildings | bay | sand | 220 | 176 | -20% |
| buildings | driver | helium | 120 | 156 | +30% |

Total: 10 changes, none more than 30 %. Not checked: whether a smaller set would pass the same checks.

## Weak points

- Income spread at minutes 8 and 12 is not met. Mandate's income is held at 1440 sand/min by the refinery throughput (3 refineries x 8 sand/s x 60). To pull Mandate to about 900 would need a refinery rate of about 5 sand/s, a cut of 37 %, which is outside the 30 % limit. Lowering the rate to 6 sand/s gives 1080 (earlier scratch run, not in the appendix), still too high for the 15 % spread.
- The Remnant rush puts three combat units on the field at 0:36, paid from the 400 start stock. No change tried within the 30 % limit moved this to 2:30 or later.
- The Mandate third combat unit lands at 3:56 on the rush order. This was not fixed within the limit; the bay and bulwark costs are untested levers.
- The Mandate fastest big weapon is 11:03, just above the 11:00 floor. The driver helium cost (156 here) sets it, so a small change moves it below 11:00.
- Rush and middle orders lose a large share of income when one collector dies, because these plans have 1 to 4 collectors. The aim is written for the economy plan; if it should cover every plan, these plans fail.
- The search is sensitive to beam width. An earlier scratch run at width 12 gave Mandate 376 sand/min at minute 4 on the roster (314 here). Numbers at minutes 8 and 12 are not stable across widths either.
- First combat is at 0:22 to 2:37 on the roster and at 0:22 to 1:48 on the proposal. The aim was about minute 3 for the first fight. The three-combat-unit check is a proxy, not a fight.
- The five-field map is empty by 14:54 on Mandate in the proposal, and not by 20:00 on Quorum or Remnant. The Mandate result depends on the assumed field size and dark field count.
- The "first long" column is none in every run. No long-range unit is built in the first 20 minutes by these orders.
- The fastest big weapon checks use the bigtime order search. A late order can reach its big weapon later; Quorum and Mandate late plans reach it at 12:11 to 14:41; Remnant late never does.
- The model runs one side at a time. A real match has two sides competing for fields and for power.

## Wishes for the coordinator

- Give refinery unload rate as a number in the roster. It is in the text only ("unloads 8 a second"). The model reads a constant.
- Give the refinery cap and the hive cap in the roster or in GAME. The model's caps (refinery 3, hive 4) decide the Mandate and Quorum plateaus.
- Decide whether the minute 8 and 12 spread aim (15 %) applies to all three sides at the same time. Mandate's refinery plateau is a design point, not a number to tune away with 12 changes.
- Give the field size, field count and dark field placement in the roster or in the map rules. The results depend on them.
- Give the kettle helium burn rate. It is not in the model.
- Decide the first fight time. The current proxy is the third combat unit on rush orders; the aim was about minute 3.
- Confirm the collector loss aim applies to economy orders only, or to every plan. Rush and middle plans fail it.

## Appendix: full run output

Copied from `python balance/economy.py`, one fresh run. Includes the per-plan minute tables for every side and both sets.

```text
# Economy model run

Model assumptions (not roster numbers):
- MAP_H = 64
- BASE_Y = 24
- BASE_H = 12
- FIELD_TILES = 16
- TILE_SAND = 60
- FIELD_DIST = 6
- MOTE_LOAD = 10.0
- HAUL_LOAD = 8.0
- REF_RATE = 8.0
- BORER_RATE = 1.25
- BORER_DIG = 6.0
- BORER_UP = 6.0
- INTER_FIELD = 6
- MOTE_PER_HIVE = 4
- HIVE_FREE_MOTES = 2
- REF_FREE_HAULER = 1
- HE_PER_SAND = 0.25
- HE_VALUE = 4
- plans: rush (strength at 4:00), middle (8:00), late (15:00, big weapon and strength), bigtime (fastest big weapon), eco (sand + 4 x helium by 12:00)
- field map: 16 fields of 960 sand at distance 6, one in four dark (3, 7, 11, 15, counting from 0); 5-field test: fields 0-4
- caps (model, not in GAME): hives 4, refineries 3, foundries 2, motes 4 per hive, 16 of one unit
- sun: band and speed from roster [sun]; map rows 64; base rows 24-35

### Set: roster

**quorum** (collector: mote)
- rush: hive > hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > petals > stilt > stilt
- middle: hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt
- late: hive > foundry > stilt > hive > lattice > glass > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > petals > stilt > spark > petals > petals > stilt > stilt > stilt > stilt > stilt > stilt
- bigtime: hive > hive > foundry > lattice > mote > glass > petals
- eco: hive > hive > mote > mote > hive > hive > mote > mote > mote > mote > mote > mote

**mandate** (collector: hauler)
- rush: refinery > bay > bulwark > bulwark
- middle: refinery > bay > bulwark > hauler > bulwark > bulwark > bulwark > bulwark > bulwark > bulwark
- late: refinery > refinery > bay > hauler > pad > bulwark > driver > bulwark > bulwark > bulwark > bulwark > bulwark > bulwark > panels > bulwark > panels > bulwark > bulwark > bulwark > bulwark > panels > barracks > trooper > trooper > trooper > trooper
- bigtime: refinery > refinery > bay > hauler > pad > driver > panels
- eco: refinery > refinery > bay > hauler > hauler > hauler > refinery > hauler > hauler > hauler > hauler > hauler > hauler > panels > panels > panels > panels

**remnant** (collector: borer)
- rush: borer > burrow > rider > rider > rider > rider > rider > rider > rider > rider
- middle: borer > burrow > rider > rider > rider > rider > rider > rider > borer > rider > rider > rider > rider > rider > rider > rider > rider > borer > rider > rider
- late: burrow > borer > yard > ox > ox > ox > ox > rider > borer > ox > ox > rider > borer > rider > borer
- bigtime: burrow > borer > yard > borer > borer > borer > den > kettle > hammer
- eco: borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > kettle > borer > borer > borer

| side | plan | first unit | first combat | 3 combat units | first long | big weapon | first collector | first power | short 0-10 min | short 10-20 min |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| quorum | rush | 1:32 | 1:32 | 2:28 | none | none | 0:19 | 3:04 | 45% | 25% |
| quorum | middle | 0:57 | 0:57 | 2:04 | none | none | 0:19 | none | 0% | 0% |
| quorum | late | 0:57 | 0:57 | 11:49 | none | 12:21 | 0:19 | 11:33 | 81% | 57% |
| quorum | bigtime | none | none | none | none | 11:19 | 0:19 | 10:31 | 89% | 92% |
| quorum | eco | none | none | none | none | none | 0:19 | none | 90% | 100% |
| mandate | rush | 2:37 | 2:37 | none | none | none | 0:27 | none | 0% | 0% |
| mandate | middle | 2:37 | 2:37 | 5:13 | none | none | 0:27 | none | 0% | 0% |
| mandate | late | 10:23 | 10:23 | 11:32 | none | 12:11 | 0:27 | 11:23 | 72% | 55% |
| mandate | bigtime | none | none | none | none | 12:11 | 0:27 | 11:23 | 72% | 92% |
| mandate | eco | none | none | none | none | none | 0:27 | 6:17 | 43% | 25% |
| remnant | rush | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | middle | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | late | 2:29 | 2:29 | 5:41 | none | none | 0:15 | none | 0% | 0% |
| remnant | bigtime | none | none | none | none | 16:09 | 0:15 | 13:47 | 0% | 38% |
| remnant | eco | none | none | none | none | none | 0:15 | 3:59 | 0% | 0% |

**quorum, eco plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 351 | 0.0 | 0 | 0 | 0 | 8 / 0 / 0 |
| 2 | 1036 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 3 | 1371 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 4 | 1371 | 240.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 6 | 1371 | 38.2 | 0 | 0 | 0 | 16 / 0 / 0 |
| 8 | 1371 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 10 | 1371 | 133.2 | 0 | 0 | 0 | 16 / 0 / 0 |
| 12 | 1371 | 175.4 | 0 | 0 | 0 | 16 / 0 / 0 |
| 15 | 0 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 20 | 0 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |

**quorum, rush plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 240 | 0.0 | 0 | 0 | 0 | 4 / 0 / 0 |
| 2 | 343 | 0.0 | 200 | 2200 | 2 | 4 / 0 / 0 |
| 3 | 343 | 0.0 | 400 | 4400 | 4 | 4 / 0 / 0 |
| 4 | 343 | 0.0 | 800 | 8800 | 8 | 4 / 0 / 0 |
| 6 | 343 | 0.0 | 800 | 8800 | 8 | 4 / 0 / 0 |
| 8 | 343 | 0.0 | 800 | 8800 | 8 | 4 / 0 / 0 |
| 10 | 343 | 85.7 | 800 | 8800 | 8 | 4 / 0 / 0 |
| 12 | 343 | 42.9 | 800 | 8800 | 8 | 4 / 0 / 0 |
| 15 | 343 | 0.0 | 800 | 8800 | 8 | 4 / 0 / 0 |
| 20 | 343 | 8.6 | 800 | 8800 | 8 | 4 / 0 / 0 |

**quorum, middle plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 120 | 0.0 | 100 | 1100 | 1 | 2 / 0 / 0 |
| 2 | 171 | 0.0 | 200 | 2200 | 2 | 2 / 0 / 0 |
| 3 | 171 | 0.0 | 400 | 4400 | 4 | 2 / 0 / 0 |
| 4 | 171 | 0.0 | 600 | 6600 | 6 | 2 / 0 / 0 |
| 6 | 171 | 0.0 | 900 | 9900 | 9 | 2 / 0 / 0 |
| 8 | 171 | 0.0 | 1300 | 14300 | 13 | 2 / 0 / 0 |
| 10 | 171 | 0.0 | 1300 | 14300 | 13 | 2 / 0 / 0 |
| 12 | 171 | 0.0 | 1300 | 14300 | 13 | 2 / 0 / 0 |
| 15 | 171 | 0.0 | 1300 | 14300 | 13 | 2 / 0 / 0 |
| 20 | 171 | 42.9 | 1300 | 14300 | 13 | 2 / 0 / 0 |

**quorum, late plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 120 | 0.0 | 100 | 1100 | 1 | 2 / 0 / 0 |
| 2 | 191 | 0.0 | 100 | 1100 | 1 | 4 / 0 / 0 |
| 3 | 343 | 0.0 | 100 | 1100 | 1 | 4 / 0 / 0 |
| 4 | 343 | 0.0 | 100 | 1100 | 1 | 4 / 0 / 0 |
| 6 | 343 | 0.0 | 100 | 1100 | 1 | 4 / 0 / 0 |
| 8 | 343 | 0.0 | 100 | 1100 | 1 | 4 / 0 / 0 |
| 10 | 343 | 43.6 | 100 | 1100 | 1 | 4 / 0 / 0 |
| 12 | 343 | 85.7 | 300 | 3300 | 3 | 4 / 0 / 0 |
| 15 | 343 | 0.0 | 1660 | 17800 | 17 | 4 / 0 / 0 |
| 20 | 343 | 0.0 | 1660 | 17800 | 17 | 4 / 0 / 0 |

**mandate, eco plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 72 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 168 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 3 | 253 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 4 | 314 | 0.0 | 0 | 0 | 0 | 0 / 3 / 0 |
| 6 | 804 | 0.0 | 0 | 0 | 0 | 0 / 8 / 0 |
| 8 | 1341 | 158.9 | 0 | 0 | 0 | 0 / 12 / 0 |
| 10 | 1440 | 176.4 | 0 | 0 | 0 | 0 / 12 / 0 |
| 12 | 1440 | 0.0 | 0 | 0 | 0 | 0 / 12 / 0 |
| 15 | 1440 | 56.4 | 0 | 0 | 0 | 0 / 12 / 0 |
| 20 | 0 | 0.0 | 0 | 0 | 0 | 0 / 12 / 0 |

**mandate, rush plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 72 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 126 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 3 | 126 | 0.0 | 160 | 2750 | 1 | 0 / 1 / 0 |
| 4 | 126 | 0.0 | 320 | 5500 | 2 | 0 / 1 / 0 |
| 6 | 126 | 0.0 | 320 | 5500 | 2 | 0 / 1 / 0 |
| 8 | 126 | 0.0 | 320 | 5500 | 2 | 0 / 1 / 0 |
| 10 | 126 | 0.0 | 320 | 5500 | 2 | 0 / 1 / 0 |
| 12 | 126 | 0.0 | 320 | 5500 | 2 | 0 / 1 / 0 |
| 15 | 126 | 0.0 | 320 | 5500 | 2 | 0 / 1 / 0 |
| 20 | 126 | 0.0 | 320 | 5500 | 2 | 0 / 1 / 0 |

**mandate, middle plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 72 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 126 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 3 | 126 | 0.0 | 160 | 2750 | 1 | 0 / 1 / 0 |
| 4 | 158 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 6 | 253 | 0.0 | 640 | 11000 | 4 | 0 / 2 / 0 |
| 8 | 253 | 0.0 | 1120 | 19250 | 7 | 0 / 2 / 0 |
| 10 | 253 | 0.0 | 1120 | 19250 | 7 | 0 / 2 / 0 |
| 12 | 253 | 0.0 | 1120 | 19250 | 7 | 0 / 2 / 0 |
| 15 | 253 | 63.2 | 1120 | 19250 | 7 | 0 / 2 / 0 |
| 20 | 253 | 0.0 | 1120 | 19250 | 7 | 0 / 2 / 0 |

**mandate, late plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 72 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 168 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 3 | 253 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 4 | 314 | 0.0 | 0 | 0 | 0 | 0 / 3 / 0 |
| 6 | 379 | 0.0 | 0 | 0 | 0 | 0 / 3 / 0 |
| 8 | 379 | 0.0 | 0 | 0 | 0 | 0 / 3 / 0 |
| 10 | 379 | 50.0 | 0 | 0 | 0 | 0 / 3 / 0 |
| 12 | 379 | 94.7 | 640 | 9450 | 7 | 0 / 3 / 0 |
| 15 | 379 | 0.0 | 2080 | 34200 | 16 | 0 / 3 / 0 |
| 20 | 379 | 37.4 | 2080 | 34200 | 16 | 0 / 3 / 0 |

**remnant, eco plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 68 | 0.0 | 0 | 0 | 0 | 0 / 0 / 3 |
| 2 | 289 | 0.0 | 0 | 0 | 0 | 0 / 0 / 6 |
| 3 | 488 | 0.0 | 0 | 0 | 0 | 0 / 0 / 9 |
| 4 | 540 | 0.0 | 0 | 0 | 0 | 0 / 0 / 13 |
| 6 | 800 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 8 | 960 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 10 | 800 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 12 | 800 | 100.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 15 | 880 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 20 | 800 | 120.0 | 0 | 0 | 0 | 0 / 0 / 16 |

**remnant, rush plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 40 | 0.0 | 200 | 1707 | 4 | 0 / 0 / 1 |
| 2 | 75 | 0.0 | 250 | 2133 | 5 | 0 / 0 / 1 |
| 3 | 75 | 0.0 | 350 | 2987 | 7 | 0 / 0 / 1 |
| 4 | 75 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 1 |
| 6 | 75 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 1 |
| 8 | 75 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 1 |
| 10 | 75 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 1 |
| 12 | 75 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 1 |
| 15 | 75 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 1 |
| 20 | 75 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 1 |

**remnant, middle plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 40 | 0.0 | 200 | 1707 | 4 | 0 / 0 / 1 |
| 2 | 75 | 0.0 | 250 | 2133 | 5 | 0 / 0 / 1 |
| 3 | 75 | 0.0 | 300 | 2560 | 6 | 0 / 0 / 1 |
| 4 | 85 | 0.0 | 300 | 2560 | 6 | 0 / 0 / 2 |
| 6 | 150 | 0.0 | 600 | 5120 | 12 | 0 / 0 / 2 |
| 8 | 188 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 10 | 225 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 12 | 225 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 15 | 225 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 20 | 225 | 56.2 | 800 | 6827 | 16 | 0 / 0 / 3 |

**remnant, late plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 40 | 0.0 | 0 | 0 | 0 | 0 / 0 / 1 |
| 2 | 75 | 0.0 | 0 | 0 | 0 | 0 / 0 / 1 |
| 3 | 75 | 0.0 | 120 | 3157 | 1 | 0 / 0 / 1 |
| 4 | 75 | 0.0 | 120 | 3157 | 1 | 0 / 0 / 1 |
| 6 | 75 | 0.0 | 360 | 9471 | 3 | 0 / 0 / 1 |
| 8 | 75 | 0.0 | 530 | 13055 | 5 | 0 / 0 / 1 |
| 10 | 105 | 0.0 | 530 | 13055 | 5 | 0 / 0 / 2 |
| 12 | 100 | 0.0 | 820 | 19796 | 8 | 0 / 0 / 2 |
| 15 | 300 | 0.0 | 870 | 20223 | 9 | 0 / 0 / 4 |
| 20 | 200 | 31.2 | 870 | 20223 | 9 | 0 / 0 / 4 |

Loss test on a map with ample sand (100 times the fields), so that an empty map does not hide the cost.

| side | plan | lose 1 collector at 3:00: sand lost by 10:00 | by 20:00 | share of income from 5:00 | lose at 6:00: by 20:00 | share from 5:00 |
|---|---|---:|---:|---:|---:|---:|
| quorum | eco | 600 | 1457 | 7% | 1200 | 6% |
| quorum | rush | 600 | 1457 | 28% | 1200 | 23% |
| quorum | middle | 600 | 1457 | 57% | 1200 | 47% |
| quorum | late | 600 | 1457 | 28% | 1200 | 23% |
| mandate | eco | 1190 | 1695 | 8% | 836 | 4% |
| mandate | rush | 884 | 2147 | 113% | 1768 | 93% |
| mandate | middle | 1674 | 4200 | 111% | 1768 | 47% |
| mandate | late | 884 | 2147 | 38% | 1768 | 31% |
| remnant | eco | 525 | 1275 | 7% | 1050 | 6% |
| remnant | rush | 525 | 1275 | 113% | 1050 | 93% |
| remnant | middle | 1172 | 3422 | 107% | 1128 | 35% |
| remnant | late | 555 | 3115 | 105% | 2890 | 97% |

| side | sand left at 20:00 (middle) | map of 5 fields empty at | sand gathered by then |
|---|---:|---:|---:|
| quorum | 1423 | none | 3377 |
| mandate | 276 | none | 4524 |
| remnant | 1412 | none | 3388 |

Shadow: base fully in shadow 20% of 20 min, partly 28%, in full sun 52%

Checks, roster:

| check | result | value |
|---|---|---|
| income spread, economy orders, min 4 (sand/min 1371 / 314 / 540) | FAIL | 337% |
| income spread, economy orders, min 8 (sand/min 1371 / 1341 / 960) | FAIL | 43% |
| income spread, economy orders, min 12 (sand/min 1371 / 1440 / 800) | FAIL | 80% |
| 3 combat units, rush, quorum, in 2:30 to 3:30 | FAIL | 2:28 |
| 3 combat units, rush, mandate, in 2:30 to 3:30 | FAIL | none |
| 3 combat units, rush, remnant, in 2:30 to 3:30 | FAIL | 0:36 |
| fastest big weapon, quorum, not before 11:00 | pass | 11:19 |
| fastest big weapon, mandate, not before 11:00 | pass | 12:11 |
| fastest big weapon, remnant, not before 11:00 | pass | 16:09 |
| lose 1 collector, economy orders, quorum, never > 25% of income from 5:00 | pass | 7% |
| lose 1 collector, economy orders, mandate, never > 25% of income from 5:00 | pass | 8% |
| lose 1 collector, economy orders, remnant, never > 25% of income from 5:00 | pass | 7% |
| first income by 1:00, economy orders, quorum | pass | 0:19 |
| first income by 1:00, economy orders, mandate | pass | 0:27 |
| first income by 1:00, economy orders, remnant | pass | 0:15 |
| start pays first income (hive) and cheapest power, quorum | pass | 160 + 80 = 240 of 400 |
| start pays first income (refinery) and cheapest power, mandate | pass | 250 + 80 = 330 of 400 |
| start pays first income (borer) and cheapest power, remnant | pass | 110 + 100 = 210 of 400 |

Changes, roster:

(no changes)

order quorum rush: hive > hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > petals > stilt > stilt
order quorum middle: hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt
order quorum late: hive > foundry > stilt > hive > lattice > glass > stilt > stilt > stilt > stilt > stilt > stilt > stilt > stilt > petals > stilt > spark > petals > petals > stilt > stilt > stilt > stilt > stilt > stilt
order quorum bigtime: hive > hive > foundry > lattice > mote > glass > petals
order quorum eco: hive > hive > mote > mote > hive > hive > mote > mote > mote > mote > mote > mote
order mandate rush: refinery > bay > bulwark > bulwark
order mandate middle: refinery > bay > bulwark > hauler > bulwark > bulwark > bulwark > bulwark > bulwark > bulwark
order mandate late: refinery > refinery > bay > hauler > pad > bulwark > driver > bulwark > bulwark > bulwark > bulwark > bulwark > bulwark > panels > bulwark > panels > bulwark > bulwark > bulwark > bulwark > panels > barracks > trooper > trooper > trooper > trooper
order mandate bigtime: refinery > refinery > bay > hauler > pad > driver > panels
order mandate eco: refinery > refinery > bay > hauler > hauler > hauler > refinery > hauler > hauler > hauler > hauler > hauler > hauler > panels > panels > panels > panels
order remnant rush: borer > burrow > rider > rider > rider > rider > rider > rider > rider > rider
order remnant middle: borer > burrow > rider > rider > rider > rider > rider > rider > borer > rider > rider > rider > rider > rider > rider > rider > rider > borer > rider > rider
order remnant late: burrow > borer > yard > ox > ox > ox > ox > rider > borer > ox > ox > rider > borer > rider > borer
order remnant bigtime: burrow > borer > yard > borer > borer > borer > den > kettle > hammer
order remnant eco: borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > kettle > borer > borer > borer

### Set: proposal proposal-economy.toml

**quorum** (collector: mote)
- rush: hive > foundry > stilt > mote > stilt > stilt > stilt > mote
- middle: hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > stilt > spark > mote
- late: hive > hive > foundry > hive > lattice > stilt > glass > stilt > stilt > stilt > stilt > stilt > stilt > hive > mote > mote > mote > petals > petals > stilt > petals > stilt > stilt > stilt > stilt > spark
- bigtime: hive > hive > foundry > hive > lattice > glass > petals > petals
- eco: hive > mote > mote > hive > hive > hive > mote > mote > mote > mote > mote > mote

**mandate** (collector: hauler)
- rush: refinery > bay > bulwark > hauler > bulwark > barracks > trooper
- middle: refinery > bay > bulwark > hauler > bulwark > bulwark > bulwark > bulwark > bulwark > hauler > bulwark > bulwark > bulwark > bulwark
- late: refinery > refinery > bay > bulwark > pad > bulwark > bulwark > bulwark > bulwark > bulwark > panels > bulwark > driver > hauler > bulwark > bulwark > panels > bulwark > panels > barracks > trooper > trooper > trooper > trooper > trooper > trooper
- bigtime: refinery > refinery > bay > hauler > pad > driver > panels
- eco: refinery > bay > hauler > hauler > hauler > refinery > hauler > hauler > refinery > hauler > hauler > hauler

**remnant** (collector: borer)
- rush: borer > burrow > rider > rider > rider > rider > rider > rider > rider > rider > rider
- middle: borer > burrow > rider > rider > rider > rider > rider > rider > borer > rider > rider > rider > rider > rider > rider > rider > rider > rider > borer > rider
- late: burrow > borer > yard > ox > ox > ox > ox > rider > borer > ox > ox > ox > borer > borer > ox > borer
- bigtime: burrow > borer > yard > borer > borer > borer > den > borer > hammer > kettle
- eco: borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer

| side | plan | first unit | first combat | 3 combat units | first long | big weapon | first collector | first power | short 0-10 min | short 10-20 min |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| quorum | rush | 1:38 | 1:38 | 3:15 | none | none | 0:24 | none | 0% | 0% |
| quorum | middle | 1:38 | 1:38 | 3:28 | none | none | 0:24 | none | 0% | 0% |
| quorum | late | 11:05 | 11:05 | 12:45 | none | 13:17 | 0:24 | 12:29 | 79% | 70% |
| quorum | bigtime | none | none | none | none | 13:17 | 0:24 | 12:29 | 79% | 92% |
| quorum | eco | none | none | none | none | none | 0:24 | none | 79% | 100% |
| mandate | rush | 1:48 | 1:48 | 3:56 | none | none | 0:27 | none | 63% | 100% |
| mandate | middle | 1:48 | 1:48 | 4:01 | none | none | 0:27 | none | 0% | 0% |
| mandate | late | 2:22 | 2:22 | 12:15 | none | 14:41 | 0:27 | 11:47 | 85% | 59% |
| mandate | bigtime | none | none | none | none | 11:03 | 0:27 | 10:15 | 85% | 92% |
| mandate | eco | none | none | none | none | none | 0:27 | none | 69% | 100% |
| remnant | rush | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | middle | 0:22 | 0:22 | 0:36 | none | none | 0:15 | none | 0% | 0% |
| remnant | late | 2:13 | 2:13 | 5:25 | none | none | 0:15 | none | 0% | 0% |
| remnant | bigtime | none | none | none | none | 15:40 | 0:15 | 14:54 | 0% | 58% |
| remnant | eco | none | none | none | none | none | 0:15 | none | 0% | 0% |

**quorum, eco plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 118 | 0.0 | 0 | 0 | 0 | 4 / 0 / 0 |
| 2 | 296 | 0.0 | 0 | 0 | 0 | 6 / 0 / 0 |
| 3 | 503 | 0.0 | 0 | 0 | 0 | 12 / 0 / 0 |
| 4 | 847 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 6 | 873 | 157.5 | 0 | 0 | 0 | 16 / 0 / 0 |
| 8 | 873 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 10 | 873 | 70.2 | 0 | 0 | 0 | 16 / 0 / 0 |
| 12 | 873 | 0.0 | 0 | 0 | 0 | 16 / 0 / 0 |
| 15 | 873 | 201.1 | 0 | 0 | 0 | 16 / 0 / 0 |
| 20 | 505 | 126.1 | 0 | 0 | 0 | 16 / 0 / 0 |

**quorum, rush plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 67 | 0.0 | 0 | 0 | 0 | 2 / 0 / 0 |
| 2 | 117 | 0.0 | 100 | 1100 | 1 | 3 / 0 / 0 |
| 3 | 164 | 0.0 | 200 | 2200 | 2 | 3 / 0 / 0 |
| 4 | 165 | 0.0 | 400 | 4400 | 4 | 4 / 0 / 0 |
| 6 | 218 | 0.0 | 400 | 4400 | 4 | 4 / 0 / 0 |
| 8 | 218 | 0.0 | 400 | 4400 | 4 | 4 / 0 / 0 |
| 10 | 218 | 0.0 | 400 | 4400 | 4 | 4 / 0 / 0 |
| 12 | 218 | 0.0 | 400 | 4400 | 4 | 4 / 0 / 0 |
| 15 | 218 | 8.4 | 400 | 4400 | 4 | 4 / 0 / 0 |
| 20 | 218 | 13.4 | 400 | 4400 | 4 | 4 / 0 / 0 |

**quorum, middle plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 67 | 0.0 | 0 | 0 | 0 | 2 / 0 / 0 |
| 2 | 109 | 0.0 | 100 | 1100 | 1 | 2 / 0 / 0 |
| 3 | 109 | 0.0 | 200 | 2200 | 2 | 2 / 0 / 0 |
| 4 | 109 | 0.0 | 300 | 3300 | 3 | 2 / 0 / 0 |
| 6 | 109 | 0.0 | 500 | 5500 | 5 | 2 / 0 / 0 |
| 8 | 115 | 0.0 | 760 | 7900 | 8 | 3 / 0 / 0 |
| 10 | 164 | 0.0 | 760 | 7900 | 8 | 3 / 0 / 0 |
| 12 | 164 | 0.0 | 760 | 7900 | 8 | 3 / 0 / 0 |
| 15 | 164 | 0.0 | 760 | 7900 | 8 | 3 / 0 / 0 |
| 20 | 164 | 0.0 | 760 | 7900 | 8 | 3 / 0 / 0 |

**quorum, late plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 76 | 0.0 | 0 | 0 | 0 | 4 / 0 / 0 |
| 2 | 218 | 0.0 | 0 | 0 | 0 | 4 / 0 / 0 |
| 3 | 218 | 0.0 | 0 | 0 | 0 | 4 / 0 / 0 |
| 4 | 287 | 0.0 | 0 | 0 | 0 | 6 / 0 / 0 |
| 6 | 327 | 0.0 | 0 | 0 | 0 | 6 / 0 / 0 |
| 8 | 327 | 0.0 | 0 | 0 | 0 | 6 / 0 / 0 |
| 10 | 327 | 0.0 | 0 | 0 | 0 | 6 / 0 / 0 |
| 12 | 327 | 81.8 | 100 | 1100 | 1 | 6 / 0 / 0 |
| 15 | 600 | 0.0 | 1260 | 13400 | 13 | 11 / 0 / 0 |
| 20 | 600 | 44.1 | 1260 | 13400 | 13 | 11 / 0 / 0 |

**mandate, eco plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 77 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 210 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 3 | 440 | 0.0 | 0 | 0 | 0 | 0 / 4 / 0 |
| 4 | 780 | 0.0 | 0 | 0 | 0 | 0 / 7 / 0 |
| 6 | 1371 | 240.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 8 | 1440 | 40.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 10 | 1440 | 0.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 12 | 1440 | 80.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 15 | 0 | 0.0 | 0 | 0 | 0 | 0 / 11 / 0 |
| 20 | 0 | 0.0 | 0 | 0 | 0 | 0 / 11 / 0 |

**mandate, rush plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 77 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 135 | 0.0 | 160 | 2750 | 1 | 0 / 1 / 0 |
| 3 | 185 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 4 | 271 | 0.0 | 360 | 5800 | 3 | 0 / 2 / 0 |
| 6 | 271 | 0.0 | 360 | 5800 | 3 | 0 / 2 / 0 |
| 8 | 271 | 0.0 | 360 | 5800 | 3 | 0 / 2 / 0 |
| 10 | 271 | 0.0 | 360 | 5800 | 3 | 0 / 2 / 0 |
| 12 | 271 | 0.0 | 360 | 5800 | 3 | 0 / 2 / 0 |
| 15 | 271 | 67.7 | 360 | 5800 | 3 | 0 / 2 / 0 |
| 20 | 271 | 0.0 | 360 | 5800 | 3 | 0 / 2 / 0 |

**mandate, middle plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 77 | 0.0 | 0 | 0 | 0 | 0 / 1 / 0 |
| 2 | 135 | 0.0 | 160 | 2750 | 1 | 0 / 1 / 0 |
| 3 | 185 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 4 | 271 | 0.0 | 320 | 5500 | 2 | 0 / 2 / 0 |
| 6 | 271 | 0.0 | 960 | 16500 | 6 | 0 / 2 / 0 |
| 8 | 406 | 0.0 | 1600 | 27500 | 10 | 0 / 3 / 0 |
| 10 | 406 | 0.0 | 1600 | 27500 | 10 | 0 / 3 / 0 |
| 12 | 406 | 101.6 | 1600 | 27500 | 10 | 0 / 3 / 0 |
| 15 | 406 | 0.0 | 1600 | 27500 | 10 | 0 / 3 / 0 |
| 20 | 406 | 39.0 | 1600 | 27500 | 10 | 0 / 3 / 0 |

**mandate, late plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 154 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 2 | 271 | 0.0 | 0 | 0 | 0 | 0 / 2 / 0 |
| 3 | 271 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 4 | 271 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 6 | 271 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 8 | 271 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 10 | 271 | 0.0 | 160 | 2750 | 1 | 0 / 2 / 0 |
| 12 | 271 | 63.5 | 320 | 5500 | 2 | 0 / 2 / 0 |
| 15 | 406 | 39.8 | 1840 | 29300 | 16 | 0 / 3 / 0 |
| 20 | 406 | 0.0 | 1840 | 29300 | 16 | 0 / 3 / 0 |

**remnant, eco plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 68 | 0.0 | 0 | 0 | 0 | 0 / 0 / 4 |
| 2 | 351 | 0.0 | 0 | 0 | 0 | 0 / 0 / 7 |
| 3 | 552 | 0.0 | 0 | 0 | 0 | 0 / 0 / 12 |
| 4 | 781 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 6 | 800 | 115.9 | 0 | 0 | 0 | 0 / 0 / 16 |
| 8 | 800 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 10 | 960 | 0.9 | 0 | 0 | 0 | 0 / 0 / 16 |
| 12 | 860 | 0.0 | 0 | 0 | 0 | 0 / 0 / 16 |
| 15 | 800 | 95.9 | 0 | 0 | 0 | 0 / 0 / 16 |
| 20 | 940 | 235.0 | 0 | 0 | 0 | 0 / 0 / 16 |

**remnant, rush plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 40 | 0.0 | 200 | 1707 | 4 | 0 / 0 / 1 |
| 2 | 75 | 0.0 | 300 | 2560 | 6 | 0 / 0 / 1 |
| 3 | 75 | 0.0 | 350 | 2987 | 7 | 0 / 0 / 1 |
| 4 | 75 | 0.0 | 450 | 3840 | 9 | 0 / 0 / 1 |
| 6 | 75 | 0.0 | 450 | 3840 | 9 | 0 / 0 / 1 |
| 8 | 75 | 0.0 | 450 | 3840 | 9 | 0 / 0 / 1 |
| 10 | 75 | 0.0 | 450 | 3840 | 9 | 0 / 0 / 1 |
| 12 | 75 | 0.0 | 450 | 3840 | 9 | 0 / 0 / 1 |
| 15 | 75 | 0.0 | 450 | 3840 | 9 | 0 / 0 / 1 |
| 20 | 75 | 0.0 | 450 | 3840 | 9 | 0 / 0 / 1 |

**remnant, middle plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 40 | 0.0 | 200 | 1707 | 4 | 0 / 0 / 1 |
| 2 | 75 | 0.0 | 300 | 2560 | 6 | 0 / 0 / 1 |
| 3 | 75 | 0.0 | 300 | 2560 | 6 | 0 / 0 / 1 |
| 4 | 125 | 0.0 | 400 | 3413 | 8 | 0 / 0 / 2 |
| 6 | 150 | 0.0 | 700 | 5973 | 14 | 0 / 0 / 2 |
| 8 | 198 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 10 | 225 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 12 | 225 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 15 | 225 | 0.0 | 800 | 6827 | 16 | 0 / 0 / 3 |
| 20 | 225 | 56.2 | 800 | 6827 | 16 | 0 / 0 / 3 |

**remnant, late plan**

| min | sand/min | helium/min | army worth | fighting strength | units alive | motes/haulers/borers |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 40 | 0.0 | 0 | 0 | 0 | 0 / 0 / 1 |
| 2 | 75 | 0.0 | 0 | 0 | 0 | 0 / 0 / 1 |
| 3 | 75 | 0.0 | 120 | 3157 | 1 | 0 / 0 / 1 |
| 4 | 75 | 0.0 | 240 | 6314 | 2 | 0 / 0 / 1 |
| 6 | 75 | 0.0 | 360 | 9471 | 3 | 0 / 0 / 1 |
| 8 | 75 | 0.0 | 530 | 13055 | 5 | 0 / 0 / 1 |
| 10 | 145 | 0.0 | 650 | 16212 | 6 | 0 / 0 / 2 |
| 12 | 100 | 0.0 | 890 | 22527 | 8 | 0 / 0 / 2 |
| 15 | 374 | 0.0 | 1010 | 25684 | 9 | 0 / 0 / 5 |
| 20 | 375 | 93.8 | 1010 | 25684 | 9 | 0 / 0 / 5 |

Loss test on a map with ample sand (100 times the fields), so that an empty map does not hide the cost.

| side | plan | lose 1 collector at 3:00: sand lost by 10:00 | by 20:00 | share of income from 5:00 | lose at 6:00: by 20:00 | share from 5:00 |
|---|---|---:|---:|---:|---:|---:|
| quorum | eco | 381 | 926 | 7% | 764 | 6% |
| quorum | rush | 405 | 950 | 29% | 764 | 23% |
| quorum | middle | 496 | 1188 | 52% | 861 | 37% |
| quorum | late | 382 | 927 | 19% | 764 | 16% |
| mandate | eco | 739 | 1591 | 7% | 1192 | 6% |
| mandate | rush | 948 | 2303 | 57% | 1897 | 47% |
| mandate | middle | 1337 | 2692 | 45% | 1897 | 32% |
| mandate | late | 948 | 2303 | 57% | 1897 | 47% |
| remnant | eco | 525 | 1275 | 7% | 1050 | 6% |
| remnant | rush | 525 | 1275 | 113% | 1050 | 93% |
| remnant | middle | 738 | 1552 | 48% | 1102 | 34% |
| remnant | late | 595 | 3681 | 104% | 3456 | 98% |

| side | sand left at 20:00 (middle) | map of 5 fields empty at | sand gathered by then |
|---|---:|---:|---:|
| quorum | 2000 | none | 2800 |
| mandate | 0 | 14:54 | 4800 |
| remnant | 1348 | none | 3452 |

Shadow: base fully in shadow 20% of 20 min, partly 28%, in full sun 52%

Checks, proposal proposal-economy.toml:

| check | result | value |
|---|---|---|
| income spread, economy orders, min 4 (sand/min 847 / 780 / 781) | pass | 9% |
| income spread, economy orders, min 8 (sand/min 873 / 1440 / 800) | FAIL | 80% |
| income spread, economy orders, min 12 (sand/min 873 / 1440 / 860) | FAIL | 67% |
| 3 combat units, rush, quorum, in 2:30 to 3:30 | pass | 3:15 |
| 3 combat units, rush, mandate, in 2:30 to 3:30 | FAIL | 3:56 |
| 3 combat units, rush, remnant, in 2:30 to 3:30 | FAIL | 0:36 |
| fastest big weapon, quorum, not before 11:00 | pass | 13:17 |
| fastest big weapon, mandate, not before 11:00 | pass | 11:03 |
| fastest big weapon, remnant, not before 11:00 | pass | 15:40 |
| lose 1 collector, economy orders, quorum, never > 25% of income from 5:00 | pass | 7% |
| lose 1 collector, economy orders, mandate, never > 25% of income from 5:00 | pass | 7% |
| lose 1 collector, economy orders, remnant, never > 25% of income from 5:00 | pass | 7% |
| first income by 1:00, economy orders, quorum | pass | 0:24 |
| first income by 1:00, economy orders, mandate | pass | 0:27 |
| first income by 1:00, economy orders, remnant | pass | 0:15 |
| start pays first income (hive) and cheapest power, quorum | pass | 208 + 80 = 288 of 400 |
| start pays first income (refinery) and cheapest power, mandate | pass | 200 + 80 = 280 of 400 |
| start pays first income (borer) and cheapest power, remnant | pass | 90 + 100 = 190 of 400 |

Changes, proposal proposal-economy.toml:

| table | name | key | roster | proposal | change |
|---|---|---|---:|---:|---:|
| units | mote | pace | 4 | 5 | +25% |
| units | mote | carries | 8 | 6 | -25% |
| units | hauler | sand | 150 | 120 | -20% |
| units | hauler | carries | 48 | 56 | +17% |
| units | borer | sand | 110 | 90 | -18% |
| buildings | hive | sand | 160 | 208 | +30% |
| buildings | hive | seconds | 18 | 23 | +28% |
| buildings | refinery | sand | 250 | 200 | -20% |
| buildings | bay | sand | 220 | 176 | -20% |
| buildings | driver | helium | 120 | 156 | +30% |

10 changes, largest 30%.

order quorum rush: hive > foundry > stilt > mote > stilt > stilt > stilt > mote
order quorum middle: hive > foundry > stilt > stilt > stilt > stilt > stilt > stilt > stilt > spark > mote
order quorum late: hive > hive > foundry > hive > lattice > stilt > glass > stilt > stilt > stilt > stilt > stilt > stilt > hive > mote > mote > mote > petals > petals > stilt > petals > stilt > stilt > stilt > stilt > spark
order quorum bigtime: hive > hive > foundry > hive > lattice > glass > petals > petals
order quorum eco: hive > mote > mote > hive > hive > hive > mote > mote > mote > mote > mote > mote
order mandate rush: refinery > bay > bulwark > hauler > bulwark > barracks > trooper
order mandate middle: refinery > bay > bulwark > hauler > bulwark > bulwark > bulwark > bulwark > bulwark > hauler > bulwark > bulwark > bulwark > bulwark
order mandate late: refinery > refinery > bay > bulwark > pad > bulwark > bulwark > bulwark > bulwark > bulwark > panels > bulwark > driver > hauler > bulwark > bulwark > panels > bulwark > panels > barracks > trooper > trooper > trooper > trooper > trooper > trooper
order mandate bigtime: refinery > refinery > bay > hauler > pad > driver > panels
order mandate eco: refinery > bay > hauler > hauler > hauler > refinery > hauler > hauler > refinery > hauler > hauler > hauler
order remnant rush: borer > burrow > rider > rider > rider > rider > rider > rider > rider > rider > rider
order remnant middle: borer > burrow > rider > rider > rider > rider > rider > rider > borer > rider > rider > rider > rider > rider > rider > rider > rider > rider > borer > rider
order remnant late: burrow > borer > yard > ox > ox > ox > ox > rider > borer > ox > ox > ox > borer > borer > ox > borer
order remnant bigtime: burrow > borer > yard > borer > borer > borer > den > borer > hammer > kettle
order remnant eco: borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer > borer
```

