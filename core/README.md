# The rules core

C89, whole numbers of 8 and 16 bits, no library in the core, no malloc, no recursion, no floats, no
division or multiplication by a variable in the per-tick code. The same state after every tick on
every machine: `nox_checksum()` tells it.

Status (lane "core", first part: maps, movement, sight, shadow). Fighting, mining, production and
the buildings' work are for the next lane; the arrays for them exist (see `nox.h`).

## What is where

| File | What |
|---|---|
| `nox_types.h` | `nox_u8`, `nox_u16` |
| `tables.py` | makes `tables.h` and `tables.c` from `rules/roster.toml`; run it twice, same files |
| `tables.h`, `tables.c` | generated: unit and building fields as arrays, damage times `[versus]`, pace (4 values a unit), circle half-widths, letter to ground |
| `nox.h` | the public face: start, spawn, order, tick, checksum, questions for a view; the sizes and the byte budget |
| `nox_int.h` | the state (arrays by field) for the core's own files |
| `nox.c` | state, start, spawn, orders, tick, checksum, questions |
| `move.c` | one step of a unit: the way, the wall, the swap |
| `see.c` | sight of the sides and the shadow band |
| `mapgen.py` | makes `maps/maps_gen.c` and `.h` from the map texts; the route tables are made here |
| `maps/*.txt` | the maps: 32 lines of 32 letters, a letter is 2 x 2 tiles (`open`, `crater`) |
| `maps/maps_gen.c`, `.h` | generated |
| `test/main.c` | the test driver: 600 ticks on each map, 80 units, orders, stops, checks |
| `test/run.py` | builds both (PC clang, llvm-mos for mos-sim), runs both, compares every tick's checksum, prints cycles |

Run the test: `python core/test/run.py` (about 90 s here: the two builds take 12 and 23 s, the
simulator 18 s). `--strict` also fails when the cycle goal is missed. Build output goes to
`core/built/` (ignored by git).

## The map

Text: 32 lines of 32 letters. Letter to ground (`tables.py`, `LETTER_GROUND`):
`.` dust, `s` sand, `d` dark sand, `r` rock, `b` boulder, `c` crater rim, `i` ice.

`nox_start(map, side_a, side_b, seed)` takes a blob of `NOX_MAP_BLOB` = 9216 bytes:
- `[0..1023]` the letters, 32 to a row;
- `[1024..5119]` the walkers' route table (legs, wheels), 64 x 64 bytes: `[from area * 64 + to area]`;
- `[5120..9215]` the air route table (hover, hop, dig).

Areas are 8 x 8 tiles (8 x 8 areas). A route byte is the next area on a shortest way (over
4-neighbour areas that have at least one open tile for the class), 255 when there is none.
Walkers: a tile is open unless boulder or crater rim; air: unless boulder. The tables are made
on the PC by `mapgen.py`, once per map.

## The state and its bytes (64 x 64 map, 80 units, 48 buildings)

| Part | Bytes |
|---|---|
| units: 14 fields x 80 | 1120 |
| buildings: 6 fields x 48 | 288 |
| sight: 2 sides x (seen now, ever seen) x 64 rows x 8 bytes | 2048 |
| dirty list of changed tiles: 128 x 2 + 2 | 258 |
| counters, sun, rng, slots | about 20 |
| **state without the map** | **about 3.7 KB** (limit 4 KB) |
| map ground: 4 bits a tile | 2048 |
| map amount: sand loads left (60 at most) or boulder hp (80) | 4096 |
| map who stands: 0, unit + 1, or 0x80 + building | 4096 |
| **map, kept apart** | **10 240** |
| route tables (in the map blob, read only) | 8192 |

The C64 window `$C000-$CFFF` (4 KB) cannot hold the map as built (10 KB of map state). Proposals,
not done: keep the letters and the route tables in cartridge ROM (they are read only); pack
`amount` to 6 bits (3 KB) or keep sand in steps of 4 loads (1 KB, which changes the rule); keep the
who-stands bytes in a 4 KB area of their own with the ground nibbles moved out of `$C000`. The C64
lane decides.

## Units

- A unit has one tile, one order (`nox_order`: move to a tile, or stop), a countdown `cool`
  (ticks to its next step), the tile it came from (for drawing between tiles), its heading, the
  wall hand and a "blocked" counter.
- Pace: the roster's ticks for one tile. Straight and diagonal (x 1.414) steps; wheels on rock go
  20 % faster (pace x 5/6). All four values are in `nox_u_pace`, made by `tables.py`.
- A unit steps when its countdown is 0; after a step the countdown is `pace - 1`, so it steps once
  every `pace` ticks.
- Two units never share a tile: `who stands here` is the one truth; buildings are a bit of it.
- Movement classes: hover and hop (boulders and buildings block), legs and wheels (rims block too),
  dig (boulders and rims do not block; buildings do). A hopper is a hover unit for now (its flight is
  not modelled).

### The way (the proposal, as built)

1. **Route**: the area table gives the next area toward the target's area. That is one read. No search
   runs in the game at all: the search is made on the PC. Steps per tick in the test: about 9
   (80 units, 5 652 steps in 600 ticks on `open`). The "at most 2 seeks a tick" rule is kept by
   having no seek: each step is one table read.
2. **Straight**: the unit aims at the centre of the next area (or at the target, inside the target's
   area) and takes the one of 8 directions nearest to that, else 45 or 90 degrees off it.
   Diagonal steps must not cut a corner that blocks.
3. **Wall**: when all five such directions are shut, the hand on the wall decides (right hand
   first, from its heading: right, forward, left, back). The hand is chosen as right; it is reset
   after a straight step. After 80 ticks without a straight step the order ends.
4. **Friends**: a unit blocked by a friend for 6 ticks trades places with that friend when the
   friend is idle or blocked as long. Two units never lock for ever. Nothing else waits: a blocked
   unit waits 2 ticks and tries again.
5. **Targets**: a target on a blocked tile moves to the nearest open tile within 2 tiles (chosen at
   the order, not per tick).

Known weak points: a unit whose target lies in an area without a route ends at once; a unit may
walk round a long wall for more than 80 ticks and give up; the area table does not know where
buildings stand (only the wall rule does).

## Sight and shadow

- Each side's sight is rebuilt from scratch every `NOX_VIS_EVERY` = 4 ticks: side 0 on ticks that
  are 0 mod 4, side 1 on ticks that are 2 mod 4, so one side is rebuilt every 2 ticks.
- A unit sees a disc of its sight radius; `nox_circ[r][dy]` gives the half width of the disc in
  each row. Rows are bit rows (8 bytes = 64 tiles), a disc row is one span of bits.
- Boulders end the sight in their own row (both sides; the boulder itself is seen). Vertical and
  diagonal blocking is not modelled.
- Shadow: the band is 25 of 64 rows (40 % rounded down), it starts at a seed row and moves north one
  row every 80 ticks, and comes back at the bottom. A unit in the band sees 1 tile less (Mandate
  units 2 less); buildings 1 less. `nox_in_shadow(y)` and `nox_shadow(&top, &rows)` give it to a view.
- `nox_visible(side, x, y)` is the sight now; `nox_explored(side, x, y)` the sight ever.

## Questions for a view

- `nox_changed_count()`, `nox_changed_tile(i)`: the tiles where a unit left or entered in the last
  tick. `nox_changed_all()` is set when more than 128 changed (the view then redraws everything).
  Sight changes are not in the list: a view asks `nox_visible` for the tiles it draws.
- `nox_ground`, `nox_amount`, `nox_occupant`, `nox_unit_pos` (tile, from-tile, ticks left),
  `nox_unit_kind`, `nox_unit_slot`.

## Measured (test, 2 maps x 600 ticks, 80 units)

Run `python core/test/run.py`. Last run: checksums equal on both builds for all 1 200 ticks;
no invariant errors (occupancy, no unit on a boulder, no walker on a rim).

- **cycles a tick, nox_tick only, mos-sim: mean 184 195, median 193 454, worst 497 869** (crater, tick 428).
- Goal: mean below 20 000 and worst below 30 000: **MISSED**.

What eats the time (profiles of the 6502 build, `-O2`/`-Os`, cycles):
- **Sight** is nearly all of it: about 155 000 a tick on average and 430 000 to 500 000 on the
  ticks that rebuild a side. One unit's disc costs about 7 000 to 10 000 cycles (19 rows at most,
  each row a few hundred cycles of 16-bit C on llvm-mos, plus boulder scans in boulder rows). A
  side is 40 discs, rebuilt every 4 ticks.
- **Movement**: about 28 000 a tick on average (median 26 000) with sight off. The worst is the first
  tick of each map (171 000): 80 units take their first step together through the spawn crowd, and
  each step tries up to 13 directions, each with two or three terrain reads (about 300 cycles a probe).
- The loop over the 80 units (about 4 600 a tick even when nothing moves) is small but fixed.

What would bring it down (not done, not measured): sight cost is per row, so it scales with rows
times units; a cell fog (2 x 2 tiles) halves the rows; refreshing a side every 16 ticks in
slices with a second buffer (+512 bytes a side) brings the mean near 40 000, not yet 20 000; the
real fix is incremental sight (only the leading edge of a disc changes when a unit steps), which
needs per-tile counts (4 KB a side on the PC; too much for the C64). Movement: a per-tile flags byte
(terrain bits) instead of the nibble read would cut each probe by about half.

## Limits and wishes

- Not in this lane: fighting, mining (sand, helium), buildings' work, boulders breaking, the
  shadow's effect on solar power and on shooting, hoppers' flight, the Remnant's tunnels.
- Wish for `rules/roster.toml`: a `[terrain]` section with boulder hp (80), sand loads (60) and the
  letters; the core keeps them in `NOX_BOULDER_HP` and `NOX_SAND_LOADS` for now.
- Wish for `docs/C64.md`: the map does not fit `$C000-$CFFF` at this layout (10 KB); see above.
