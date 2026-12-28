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
 * Bytes: see core/README.md (state, program, map). The map does not fit the C64's
 * $C000-$CFFF as built; core/README.md says what we propose.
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

/* ---- parts of nox_tick, for the profiling hook ---- */
#define NOX_PART_POWER 0
#define NOX_PART_BLD 1
#define NOX_PART_FIGHT 2
#define NOX_PART_MOVE 3
#define NOX_PART_SIGHT 4
#define NOX_PART_AI 5
#define NOX_PART_END 6

/* ---- life ---- */
/* start: map blob of NOX_MAP_BLOB bytes (see mapgen.py), two side ids, a seed.
 * Returns 0 when the map is good, 1 for a bad blob. Clears everything; each side
 * gets its start bank (NOX_START_SAND sand, no helium). No main building: place it
 * with nox_spawn_building. */
int nox_start(const nox_u8 *map, nox_u8 side_a, nox_u8 side_b, nox_u16 seed);

/* Puts a unit of this kind on a free tile for its movement class. Returns the
 * unit number, or NOX_NONE when the kind is not one of the started sides, the tile
 * is not free, or no slot is left. A collector gets its home at once. */
nox_u8 nox_spawn(nox_u8 kind, nox_u8 x, nox_u8 y);

/* Puts a finished building of this kind with its top-left tile at x, y, for free
 * (start setup and tests). It comes with its free units (a hive: 2 motes, a
 * refinery: 1 hauler). Returns the number, or NOX_NONE when the footprint is not
 * free (a unit, a building, a boulder or rubble), or the side is not started. */
nox_u8 nox_spawn_building(nox_u8 kind, nox_u8 x, nox_u8 y);

/* An order for one unit: NOX_ORDER_MOVE to tile x, y, or NOX_ORDER_STOP.
 * Ignored when the unit is not of the given side. */
void nox_order(nox_u8 side, nox_u8 kind, nox_u8 who, nox_u8 x, nox_u8 y);

/* ---- economy, buildings, production ---- */
/* A building of a side, paid from the bank and placed under construction (four
 * steps, then done). Returns the number, or NOX_NONE when: the kind is a main
 * building (placed at start only), its needs stand not, the place is not allowed
 * (Quorum: inside its own signal; Mandate: near its own buildings; the footprint
 * must be free of units, buildings, boulders and rubble), or the bank is short. */
nox_u8 nox_build(nox_u8 side, nox_u8 kind, nox_u8 x, nox_u8 y);

/* One pack of a unit kind queued at a finished building of this side (paid now).
 * Returns 1 when queued, 0 when refused: the building does not make the kind, its
 * needs stand not, the queue is full (3), the bank is short, or a hive already
 * keeps 4 motes. */
nox_u8 nox_make(nox_u8 side, nox_u8 bld, nox_u8 kind);

/* The field of a collector building (hive: motes, refinery: haulers): the tile to
 * gather from. Sand is taken from the nearest sand tile within 3 of it. */
void nox_field(nox_u8 side, nox_u8 bld, nox_u8 x, nox_u8 y);

/* Big weapon of a side: the Burning Glass fires on x, y after 4 s (charged, and
 * both glass and target in the sun); the Mass Driver fires at once for 100 sand
 * (charged). Returns 1 when it fired or started. */
nox_u8 nox_fire(nox_u8 side, nox_u8 bld, nox_u8 x, nox_u8 y);

/* The computer player plays this side from now on (orders each tick). */
void nox_ai_on(nox_u8 side);

/* ---- one tick: 10 a second ---- */
void nox_tick(void);

/* 16-bit checksum of the whole state (units, buildings, banks, sight, map). */
nox_u16 nox_checksum(void);

/* Number of ticks since nox_start. */
nox_u16 nox_ticks(void);

/* The end of the game: 1 when one side has no building left. nox_winner() is the
 * side id of the winner, NOX_NONE for a draw or while the game goes on. */
nox_u8 nox_over(void);
nox_u8 nox_winner(void);

/* ---- questions for a view and the tests ---- */
/* Tiles that changed in the last tick (units left or entered, buildings and rubble).
 * When nox_changed_all() is nonzero, the list overflowed: redraw everything. */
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
nox_u8 nox_unit_hp(nox_u8 u);
nox_u8 nox_unit_job(nox_u8 u);
nox_u8 nox_unit_load(nox_u8 u);

/* A building: kind (NOX_NONE when gone), side slot, top-left tile, hp, done (1),
 * stage of building (1..4 under construction, 5 done) and packs queued. */
nox_u8 nox_bld_kind(nox_u8 b);
nox_u8 nox_bld_slot(nox_u8 b);
nox_u8 nox_bld_pos(nox_u8 b, nox_u8 *x, nox_u8 *y);
nox_u8 nox_bld_hp(nox_u8 b);
nox_u8 nox_bld_done(nox_u8 b);
nox_u8 nox_bld_stage(nox_u8 b);
nox_u8 nox_bld_queue(nox_u8 b);
nox_u8 nox_bld_field(nox_u8 b, nox_u8 *x, nox_u8 *y);

/* Bank and power of a side: sand, helium (whole), power made and used, and 1 when
 * the power is short (production and turrets at half pace). */
nox_u16 nox_sand(nox_u8 side);
nox_u16 nox_helium(nox_u8 side);
nox_u8 nox_power(nox_u8 side, nox_u16 *made, nox_u16 *used);

/* 1 when a tile is inside the signal of a side (cores 10, masts 8, relays 6). */
nox_u8 nox_in_signal(nox_u8 side, nox_u8 x, nox_u8 y);

/* Counts of a side: units alive, buildings alive (standing or building). */
nox_u8 nox_count_units(nox_u8 side);
nox_u8 nox_count_blds(nox_u8 side);

/* The shadow band: top row and rows it covers (wraps round the bottom). */
void nox_shadow(nox_u8 *top, nox_u8 *rows);
nox_u8 nox_in_shadow(nox_u8 y);

/* Profiling hook: called at the start of each part of nox_tick (NOX_PART_*) when
 * not null. The tests use it to count cycles; the game leaves it null. */
extern void (*nox_mark)(int part);

#endif
