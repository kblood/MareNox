/* A war with a task of its own: what stands at the start, what comes when, how it is won and lost.
 * Compile the core with -DNOX_MISSIONS and mission.c to have it.
 *
 * A mission is a row of bytes made by core/missions.py from missions/<side>-<nr>.toml:
 *   head, 24 bytes:
 *     0 our side, 1 the enemy's, 2 flags (NOX_MF_*), 3 rows of the night at the start
 *     4 our sand / 10, 5 our helium / 4, 6 the enemy's sand / 10, 7 the enemy's helium / 4
 *     8 the clock the view shows, in 8 seconds; 0: none
 *     9 for how many looks (one each 0.8 s) the goal must hold before the war is won
 *     10-12 houses we may build, one bit a kind, 13-15 units we may make
 *     16 offset of the ways to win, 17 of the ways to lose, 18-19 of the timetable,
 *     20 the enemy's houses that the timetable still brings (made by missions.py), 21-23 0
 *   conditions, 6 bytes each: NOX_MC_*, a, b, c, d, 0; the list ends with 0. To win all must be true, to lose one.
 *   timetable, 6 bytes each: seconds since the line before, NOX_MO_*, a, b, c, d; ends with NOX_MO_END.
 * Offsets below 256 lie in the first 256 bytes: head and conditions together at most 128 bytes.
 */
#ifndef NOX_MISSION_H
#define NOX_MISSION_H
#include "nox.h"

#define NOX_MF_COMPUTER 1                 /* the enemy builds and attacks by itself */
#define NOX_MF_THIRD 2                    /* the enemy's slot may have things of the third side too */

/* conditions; tags is a mask of 8 bits: the things with a name */
#define NOX_MC_TIME 1                     /* a + 256 b seconds have passed */
#define NOX_MC_HELIUM 2                   /* we have a + 256 b helium */
#define NOX_MC_SAND 3                     /* we have a + 256 b sand */
#define NOX_MC_GONE 4                     /* of the things in tags a at least b are gone */
#define NOX_MC_AT 5                       /* of the things in tags a at least b are within 2 tiles of c, d */
#define NOX_MC_NO_HOUSES 6                /* slot a has no house, and none comes in the timetable */
#define NOX_MC_NO_FIGHTERS 7              /* slot a has no unit that can shoot */
#define NOX_MC_FREE 8                     /* no unit of slot a within b tiles of c, d */
#define NOX_MC_STAND 9                    /* a unit of ours that shoots is within b tiles of c, d */
#define NOX_MC_HOUSES 10                  /* we have at least b finished houses of kind a */
#define NOX_MC_UNITS 11                   /* we have at least b units of kind a */

/* the timetable */
#define NOX_MO_END 0
#define NOX_MO_UNIT 1                     /* a kind, b its tag 0..7 or NOX_NONE, near c, d */
#define NOX_MO_HOUSE 2                    /* a kind, b tag; it stands, north-west corner c, d */
#define NOX_MO_RAISE 3                    /* the same, but it must be built first */
#define NOX_MO_GO 4                       /* all units put since the last of these: order a to c, d */
#define NOX_MO_HUNT 5                     /* the same, after the thing with tag a */
#define NOX_MO_SAY 6                      /* words number a: event NOX_EV_SAY for the view */
#define NOX_MO_COMPUTER 7                 /* slot a is played by the computer from now on (b 1) or no more (b 0) */
#define NOX_MO_STONE 8                    /* 3 x 3 tiles round c, d take a damage */
#define NOX_MO_WAIT 9                     /* nothing: for gaps of more than 255 seconds */
#define NOX_MO_DUST 10                    /* the 2 x 2 tiles at c, d become dust: a wall opens */
#define NOX_MO_RICH 11                    /* slot a gets b x 10 sand and c helium */
#define NOX_MO_MARCH 12                   /* order a to c, d for every unit that can shoot of the enemy */

#define NOX_EV_SAY 8                      /* a: number of the words */

/* 0 when all is well. On the C64 the bytes lie in the cartridge: with -DNOX_MISSION_FAR the port
 * has void nox_far(nox_u8 *to, nox_u16 at, nox_u8 n), and m is not used. */
nox_u8 nox_mission(const nox_u8 *m, const nox_u8 *map, nox_u16 seed);
extern nox_u8 g_mission;                  /* 1: a mission is on. nox_start alone makes it 0 */
extern nox_u16 g_limit;                   /* seconds of the clock, 0: none */
extern nox_u8 g_tag[8];                   /* unit, NOX_BLD | house, NOX_NONE: not come yet, NOX_GONE: lost */
#define NOX_GONE 0xFE
nox_u8 nox_may_build(nox_u8 kind);        /* does the mission allow it? */
nox_u8 nox_may_make(nox_u8 kind);

#endif
