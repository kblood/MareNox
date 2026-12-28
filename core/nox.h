/* Mare Nox rules core: the public face and the state.
 *
 * C89, whole numbers of 8 and 16 bits, no library, no malloc, no recursion,
 * no floats. nox_tick() reaches the same state on every machine.
 *
 * Coordinates: tile x, y in 0..NOX_W-1, 0..NOX_H-1 (north is y = 0).
 * Tile number: t = (y << NOX_WS) | x.  Area (8 x 8 tiles): a = (y >> 3) << NOX_AWS | (x >> 3).
 * Sides: the game's side ids (quorum 0, mandate 1, remnant 2). nox_start() takes
 * two of them; the core keeps them in slots 0 and 1 for the sight tables.
 *
 * Bytes (C64 build: 80 units, 48 buildings, 64 x 64 map):
 *   state without the map                       about 3.7 KB
 *     units:     80 x 14                        1120
 *     buildings: 48 x 6                          288
 *     sight:     2 sides x (seen now + explored) 64 rows x 8 bytes = 2048
 *     dirty list: 128 x 2 + 2                    258
 *     counters, rng, slots                       about 20
 *   map (kept apart, see nox_int.h)            10240
 *     ground: 4 bits a tile                      2048
 *     amount: sand loads left, or boulder hp     4096
 *     who stands here: 0, unit + 1, or 0x80 | building  4096
 *   route tables, read only, in the map blob     8192 (two 64 x 64 tables: walkers, air)
 * The map does not fit $C000-$CFFF at one byte a tile for amount and who stands:
 * 10 KB. core/README.md says what we propose for the C64.
 */
#ifndef NOX_RULES_H
#define NOX_RULES_H

#include "nox_types.h"
#include "tables.h"

/* ---- sizes: change here for big machines ---- */
#define NOX_WS 6                 /* log2 of the map width: 6 = 64 tiles */
#define NOX_W (1 << NOX_WS)
#define NOX_H (1 << NOX_WS)      /* square maps only */
#define NOX_TILES (NOX_W * NOX_H)
#define NOX_AWS (NOX_WS - 3)     /* areas per row: 8 tiles each */
#define NOX_AW (1 << NOX_AWS)
#define NOX_AREAS (NOX_AW * NOX_AW)
#define NOX_MAX_UNITS 80         /* up to 127: the who-stands byte keeps 7 bits */
#define NOX_MAX_BLDS 48          /* up to 127 */
#define NOX_DIRTY_MAX 128
#define NOX_VIS_EVERY 4          /* ticks between two refreshes of one side's sight */
#define NOX_SUN_ROWS (NOX_H * NOX_SUN_PCT / 100)   /* rows in the shadow band: 25 */
#define NOX_BOULDER_HP 80        /* GAME.md: 80 hp; the roster has no terrain section yet */
#define NOX_SAND_LOADS 60        /* GAME.md: each sand tile holds 60 loads */
#define NOX_MAP_LETTERS ((NOX_W / 2) * (NOX_H / 2))          /* 1024: 32 x 32 letters */
#define NOX_MAP_BLOB (NOX_MAP_LETTERS + 2 * NOX_AREAS * NOX_AREAS)

#define NOX_NONE 0xFF

/* ---- orders ---- */
#define NOX_ORDER_MOVE 1
#define NOX_ORDER_STOP 2

/* ---- movement classes of a unit (its roster "moves") ----
 * HOVER: over rims and in the air; blocked by boulders and buildings.
 * LEGS, WHEELS: also blocked by crater rims.
 * DIG: under everything; blocked only by other units. */

/* ---- life ---- */
/* start: map blob of NOX_MAP_BLOB bytes (see mapgen.py), two side ids, a seed.
 * Returns 0 when the map is good, 1 for a bad blob. Clears all units and buildings. */
int nox_start(const nox_u8 *map, nox_u8 side_a, nox_u8 side_b, nox_u16 seed);

/* Puts a unit of this kind on a free tile for its movement class. Returns the
 * unit number, or NOX_NONE when the kind is not one of the started sides, the tile
 * is not free, or no slot is left. */
nox_u8 nox_spawn(nox_u8 kind, nox_u8 x, nox_u8 y);

/* Puts a building of this kind with its top-left tile at x, y. Returns the number,
 * or NOX_NONE when a tile of the footprint has a unit or a building, or a boulder. */
nox_u8 nox_spawn_building(nox_u8 kind, nox_u8 x, nox_u8 y);

/* An order for one unit: NOX_ORDER_MOVE to tile x, y, or NOX_ORDER_STOP.
 * Ignored when the unit is not of the given side. */
void nox_order(nox_u8 side, nox_u8 kind, nox_u8 who, nox_u8 x, nox_u8 y);

/* One tick: 10 a second. */
void nox_tick(void);

/* 16-bit checksum of the whole state (units, buildings, sight, map). */
nox_u16 nox_checksum(void);

/* Number of ticks since nox_start. */
nox_u16 nox_ticks(void);

/* ---- questions for a view ---- */
/* Tiles that changed in the last tick (units left or entered). When
 * nox_changed_all() is nonzero, the list overflowed: redraw everything. */
nox_u8 nox_changed_count(void);
nox_u16 nox_changed_tile(nox_u8 i);
nox_u8 nox_changed_all(void);

/* Sight of a side (by side id): 1 when the tile is seen now / ever. */
nox_u8 nox_visible(nox_u8 side, nox_u8 x, nox_u8 y);
nox_u8 nox_explored(nox_u8 side, nox_u8 x, nox_u8 y);

/* Ground number of a tile (NOX_G_*), its amount (sand loads or boulder hp) and
 * who stands there: 0 none, 1..80 unit number + 1, 0x80 | building number. */
nox_u8 nox_ground(nox_u8 x, nox_u8 y);
nox_u8 nox_amount(nox_u8 x, nox_u8 y);
nox_u8 nox_occupant(nox_u8 x, nox_u8 y);

/* A unit: its tile, the tile it came from, and ticks until its next step.
 * Returns 0 when the number is not a unit. */
nox_u8 nox_unit_pos(nox_u8 u, nox_u8 *x, nox_u8 *y, nox_u8 *fx, nox_u8 *fy, nox_u8 *left);
nox_u8 nox_unit_kind(nox_u8 u);
nox_u8 nox_unit_slot(nox_u8 u);

/* The shadow band: top row and rows it covers (wraps round the bottom). */
void nox_shadow(nox_u8 *top, nox_u8 *rows);
nox_u8 nox_in_shadow(nox_u8 y);

#endif
