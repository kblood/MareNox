/* Mare Nox rules core: what a game, a view and a test may call.
 *
 * C89, whole numbers of 8 and 16 bits, no library, no malloc, no recursion, no floats. The same
 * orders give the same state after every tick on every machine: nox_checksum() tells it.
 *
 * Tiles: x, y from 0 (north, west). The outermost ring of tiles is the wall of the map: nothing
 * stands or drives there, so no neighbour of a unit is ever outside the map.
 * Slots: a game has two sides; the core calls them slot 0 and 1. Units 0..NOX_UPS-1 are slot 0's,
 * the rest slot 1's, and buildings the same way: whose a thing is, its number says.
 */
#ifndef NOX_RULES_H
#define NOX_RULES_H

#include "nox_types.h"
#include "tables.h"

/* ---- sizes ---- */
#ifndef NOX_WS
#define NOX_WS 5                          /* log2 of the map's width: 5 = 32 tiles, 6 = 64 */
#endif
#define NOX_W (1 << NOX_WS)
#define NOX_TILES (NOX_W * NOX_W)
#ifndef NOX_UPS
#define NOX_UPS 40                        /* units a side */
#endif
#ifndef NOX_BPS
#define NOX_BPS 24                        /* buildings a side */
#endif
#define NOX_UNITS (2 * NOX_UPS)           /* at most 126 */
#define NOX_BLDS (2 * NOX_BPS)            /* at most 126 */
#define NOX_FS (NOX_WS - 4)               /* a cell of fog is 2^FS tiles wide: always 16 x 16 cells */
#define NOX_SUN_ROWS (NOX_W * NOX_SUN_PCT / 100)
#define NOX_SUN_LOOP (NOX_W + NOX_SUN_ROWS)
#define NOX_LOADS 60                      /* sand in a full tile */
#define NOX_QUEUE 3                       /* packs a building can have waiting */
#define NOX_EVENTS 48                     /* events kept for the view, a tick */

#define NOX_NONE 0xFF                     /* no winner yet; no unit, building or side */
#define NOX_DRAW 0xFE                     /* the winner of a war both sides lost its last building in, the same tick: a draw. In a mission a draw is a loss */
#define NOX_BLD 0x80                      /* a target or an occupant with this bit is a building */

/* ---- orders ---- */
#define NOX_STOP 0
#define NOX_MOVE 1                        /* go there; shoot in passing */
#define NOX_ATTACK 2                      /* go there; stand and shoot at what you meet */

/* modes only the core gives */
#define NOX_UNDER 3                       /* not on the map: in a tunnel, under the ground, in a hopper. Not drawn, not hit, takes no order */
#define NOX_FLY 4                         /* a hopper in the air: drawn, hit, over everything, takes no order. It stands on no tile (m_occ) */

/* ---- events: what the view draws or plays; three bytes each ---- */
#define NOX_EV_STEP 1                     /* a: unit, it left the tile b steps back (its dir) */
#define NOX_EV_SHOT 2                     /* a: who (unit or building code), b: target code */
#define NOX_EV_DIE 3                      /* a: kind, b: x, c: y */
#define NOX_EV_BLD 4                      /* a: building placed, done or gone, b: x, c: y */
#define NOX_EV_BORN 5                     /* a: unit, new or up again: b: x, c: y */
#define NOX_EV_GROUND 6                   /* b: x, c: y: another ground there now, or a mine laid or gone */
#define NOX_EV_BIG 7                      /* a: kind of big weapon, b: x, c: y */
                                          /* 8: NOX_EV_SAY, mission.h */
#define NOX_EV_DOWN 9                     /* a: unit, b: x, c: y: it went under there, or took off */
#define NOX_EV_BLOW 10                    /* a: unit, b: x, c: y: a blow on the boulder there */
#define NOX_EV_MINE 11                    /* a: unit, b: x, c: y: it drove on a mine */

/* ---- life ---- */
/* map: NOX_W/2 rows of NOX_W/2 letters, no line ends; a letter is 2 x 2 tiles. front: rows of the map
 * the night has already entered from the south (0..NOX_SUN_LOOP-1). 0 when all is well. */
nox_u8 nox_start(const nox_u8 *map, nox_u8 side_a, nox_u8 side_b, nox_u8 front, nox_u16 seed);
void nox_tick(void);                      /* a tenth of a second */
nox_u16 nox_ticks(void);
nox_u16 nox_checksum(void);
unsigned long nox_checksum32(void);       /* 32 bits, over the save's list (save.c, -DNOX_LINK -DNOX_SAVE): for playing together */
nox_u8 nox_winner(void);                  /* a side, NOX_DRAW for a draw, or NOX_NONE while the war goes on */
nox_u8 nox_goal(nox_u8 *x, nox_u8 *y);     /* a mission's goal for a view: its tile in *x, *y and the radius 2 (0: none, nothing set) */

/* ---- set up a mission: free and at once ---- */
nox_u8 nox_put_unit(nox_u8 kind, nox_u8 x, nox_u8 y);
nox_u8 nox_put_bld(nox_u8 kind, nox_u8 x, nox_u8 y);

/* ---- what a player does ---- */
/* Refused (nothing happens): an unit that is not there or is under or flying, an order above NOX_ATTACK, a goal off the inner tiles
 * (the wall, the outermost ring, is never a goal; NOX_STOP needs none). */
void nox_order(nox_u8 unit, nox_u8 order, nox_u8 x, nox_u8 y);
void nox_hit(nox_u8 unit, nox_u8 target);                          /* attack this one, wherever it goes; refused for a target that does not exist */
/* Orders with more in them. Remnant units sent to a shaft of their own go in at the nearest one and come up there, when that is
 * quicker. A mole digs straight there under everything; a hopper sent more than 3 tiles flies when it is rested; both take
 * along up to 2 who stand beside them with the same order (a mole riders, oxen, throwers, a hopper troopers). A rider sent to
 * the tile it stands on lays a mine, 2 in its life. Troopers and oxen sent with NOX_ATTACK to a boulder break it. */
nox_u8 nox_can_build(nox_u8 kind, nox_u8 x, nox_u8 y);             /* ground, reach and what it needs; not the price; 0 for a kind that does not exist */
nox_u8 nox_build(nox_u8 kind, nox_u8 x, nox_u8 y);                 /* the building's number or NOX_NONE */
nox_u8 nox_make(nox_u8 bld, nox_u8 kind);                          /* 1 when queued and paid */
void nox_field(nox_u8 bld, nox_u8 x, nox_u8 y);                    /* where a hive or refinery gathers */
nox_u8 nox_fire(nox_u8 bld, nox_u8 x, nox_u8 y);                   /* the big weapon; 1 when it is on its way */
#ifdef NOX_LINK
/* a slot gives up: the other side wins; NOX_NONE (0xFF): a draw. Nothing when the war is over. Only for the net (docs/MULTIPLAYER.md) */
void nox_end(nox_u8 slot);
#endif
void nox_computer(nox_u8 slot);                                    /* the computer plays this slot */
void nox_level(nox_u8 slot, nox_u8 level);                         /* how well: 0 easy, 1 normal (after every start), 2 hard; ai.c has the numbers; another level is refused */
#ifdef NOX_TUNE
void nox_tune(nox_u8 i, nox_u16 v);                            /* test build: one number of the levels' table, see ai.c */
#endif

/* ---- the state a view reads; only the core writes ---- */
extern nox_u8 u_kind[NOX_UNITS];          /* NOX_NONE: no unit */
extern nox_u8 u_x[NOX_UNITS], u_y[NOX_UNITS];
extern nox_u8 u_dir[NOX_UNITS];           /* 0 east, 1 south-east, 2 south .. 7 north-east */
extern nox_u8 u_hp[NOX_UNITS];
extern nox_u8 u_mode[NOX_UNITS];          /* NOX_STOP, NOX_MOVE, NOX_ATTACK */
extern nox_u8 u_wake[NOX_UNITS];          /* low byte of the tick of its next deed */
extern nox_u8 u_tgt[NOX_UNITS];           /* what it shoots at */
extern nox_u8 u_kills[NOX_UNITS];
extern nox_u8 u_load[NOX_UNITS];
extern nox_u8 u_cell[NOX_UNITS];          /* its cell of fog */
extern nox_u8 u_dark[NOX_UNITS];          /* a collector: dark sand in its load; a Remnant fighter: looks it stood still; a hopper: rest */

extern nox_u8 b_kind[NOX_BLDS];
extern nox_u8 b_x[NOX_BLDS], b_y[NOX_BLDS];
extern nox_u8 b_hp[NOX_BLDS];
extern nox_u8 b_left[NOX_BLDS];           /* building time left, 4 ticks each; 0: done */
extern nox_u8 b_qn[NOX_BLDS];             /* packs waiting */
extern nox_u8 b_qk[NOX_BLDS];             /* the kind being made (a queue holds one kind) */
extern nox_u8 b_ql[NOX_BLDS];             /* time left on it, 4 ticks each */
extern nox_u8 b_qo[NOX_BLDS];             /* units of the front pack still to come (0: all of it) */
extern nox_u8 b_chg[NOX_BLDS];            /* big weapons: 8 ticks each */

extern nox_u8 m_ground[NOX_TILES];        /* NOX_G_* in bits 0..2; bit 3: a mine (on a boulder bits 3..5: blows it had); bits 6, 7: closed to flyers, walkers */
extern nox_u8 m_occ[NOX_TILES];           /* 0, unit + 1, or NOX_BLD | building */
extern nox_u8 m_amt[NOX_TILES];           /* sand left */

extern nox_u8 s_fog[2][256];              /* slot, cell: 0 never seen, 1 seen once, 2 and more: seen now */
extern nox_u8 s_sig[256];                 /* cell: signals of the Quorum that reach it */

extern nox_u16 g_sand[2];
extern nox_u16 g_he4[2];                  /* helium in quarters */
extern nox_u8 g_made[2], g_used[2];       /* power */
extern nox_u8 g_side[2];                  /* slot -> side */
extern nox_u8 g_front;                    /* rows the night has entered from the south */

extern nox_u8 g_nev;                      /* events of the last tick */
extern nox_u8 g_ev[NOX_EVENTS][4];        /* what, a, b, c */

#define NOX_TILE(x, y) ((nox_u16)(((nox_u16)(y) << NOX_WS) | (x)))
#define NOX_CELL(x, y) ((nox_u8)((((y) >> NOX_FS) << 4) | ((x) >> NOX_FS)))
#define NOX_DARK(y) ((nox_u8)(g_front + (y) - NOX_W) < NOX_SUN_ROWS)
/* a Remnant unit that has stood still for 3 seconds: the enemy does not see it (a view does not draw an enemy's) */
#define NOX_HIDDEN(u) (u_kind[u] >= NOX_U_RIDER && u_kind[u] <= NOX_U_WHISPER && u_dark[u] >= 4)
#define NOX_MINE 8
#define NOX_USLOT(u) ((u) >= NOX_UPS)
#define NOX_BSLOT(b) ((b) >= NOX_BPS)

#endif
