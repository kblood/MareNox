/* The Amiga view: sizes and the pictures that amiga/built/art.c makes from the fine set (amiga/view/convert.py). */
#ifndef AMIGA_VIEW_H
#define AMIGA_VIEW_H

#include "../../core/nox_types.h"

#define PLANES 5                 /* 32 colours */
#define TILE 16                  /* a tile is 16 x 16 dots: the fine set halved */
#define TILES_X 20               /* 320 dots */
#define TILES_Y 16               /* 256 lines */
#define ROW_WORDS 20             /* a line of one plane: 40 bytes */
#define MAP 64                   /* the demo map, in tiles */
#define GROUNDS 6                /* dust, sand, dark, rock, rim, ice: opaque grounds of the fine set */
#define UNITS 18                 /* the units of the three sides, sheet by sheet */
#define COUNT_UNITS 80
#define NIGHT_LINES 102          /* 40 % of the screen: the band of night */
#define FRAMES_TO_HOLD 600       /* then the program keeps its counts in the registers */

extern const nox_u16 ground_planes[GROUNDS][PLANES][16];
extern const nox_u16 unit_planes[UNITS][2][PLANES][16];
extern const nox_u16 unit_masks[UNITS][2][16];
extern const nox_u16 palette_day[32];
extern const nox_u16 palette_night[32];
extern const nox_u8 world_map[MAP][MAP];

#endif
