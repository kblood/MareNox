/* When the night reaches each corner: the core's own darkness (NOX_DARK) and sun, for every first row of the night (0 to 43)
 * and every map. A war with both main buildings, as game.c places them, is run tick by tick; the sun moves the core's own way.
 * Prints for each row: the first tick at which a row of the north-west base (3, 4) is dark, the same for the south-east base
 * (27, 28), and which comes first. Built with the core's sources (not part of the game):
 *   clang -std=c89 -O2 balance/night.c core/nox.c core/see.c core/way.c core/move.c core/fight.c core/work.c core/ai.c core/tables.c */
#include <stdio.h>
#include "../core/nox_int.h"
#include "../core/maps/maps.h"

static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};

/* the first tick (of at most limit) at which one of the rows is dark; -1: none */
static long first_dark(int ya, int yb, long limit)
{
    long t;
    for (t = 0; t < limit; t++) {
        if (NOX_DARK(ya) || NOX_DARK(yb)) {
            return t;
        }
        nox_tick();
    }
    return -1;
}

int main(void)
{
    int m, f;
    long limit = (long)NOX_SUN_LOOP * NOX_SUN_TILE_TICKS;   /* one full turn of the night */
    for (m = 0; m < 8; m++) {
        for (f = 0; f < NOX_SUN_LOOP; f++) {
            long nw, se;
            nox_start(MAPS[m], 0, 1, (nox_u8)f, 1);
            nox_put_bld(NOX_B_CORE, 3, 3);
            nox_put_bld(NOX_B_LANDING, 26, 27);
            nw = first_dark(3, 4, limit);
            nox_start(MAPS[m], 0, 1, (nox_u8)f, 1);
            nox_put_bld(NOX_B_CORE, 3, 3);
            nox_put_bld(NOX_B_LANDING, 26, 27);
            se = first_dark(27, 28, limit);
            printf("map %d front %2d  north-west dark at tick %5ld  south-east at %5ld  first: %s\n", m, f, nw, se,
                   nw < se ? "north-west" : "south-east");
        }
    }
    return 0;
}
