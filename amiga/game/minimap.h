/* The small map of the panel (minimap.c): 64 x 64 dots at the panel's corner, one dot a tile (two when the map has 32 tiles a
   side). The ground in its colour where it has been seen, black where it has not; our units and buildings, and the enemy's
   that are seen now; the window of the map as a white frame. A picture renews a few rows, not all, so a picture is cheap. */
#ifndef AMIGA_GAME_MINIMAP_H
#define AMIGA_GAME_MINIMAP_H

#include "../../core/nox.h"
#include "panel.h"

#define MM_DOTS 64
#define MM_SHIFT (6 - NOX_WS)        /* a dot is 2^MM_SHIFT tiles' worth: a tile is 1 << MM_SHIFT dots */

/* Forgets what was drawn: the next picture draws every row. */
void mm_reset(void);

/* Renews `rows` rows (1 to 64) of the minimap at the panel's corner, from where the last call stopped, for the slot's view.
   cam_x, cam_y: the map window's corner in tiles (its frame is drawn). Only the dots that changed are written. */
void mm_frame(pnl_canvas *cv, int slot, int rows, int cam_x, int cam_y);

/* The goal's places (n of them, at most 16: x, y, and 1 for a place to keep, 0 for a goal) drawn as dots while show is 1 (the
   blink of the war). The caller says the minimap must be renewed when show changes. */
void mm_places(int n, const int *x, const int *y, const int *lose, int show);
/* A dot of the minimap (px, py from the minimap's corner) as a tile: a click on the minimap. */
void mm_tile_at(int px, int py, int *tx, int *ty);

#endif
