/* The computer's levels against each other: levels UPPER LOWER SEED prints games, wins of the upper level by its side, games
 * without a winner. Every side against every other, on eight maps, both ways, so that a side's or a corner's strength does not count. */
#include <stdio.h>
#include <stdlib.h>
#include "../nox_int.h"
#include "../maps/maps.h"
static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
int main(int c, char **v)
{
    int won[3] = {0, 0, 0}, x, y, m, o, i, n = 0, open_ = 0, up, low, s;
    if (c < 4) return 2;
    up = atoi(v[1]);
    low = atoi(v[2]);
    s = atoi(v[3]);
    for (x = 0; x < 3; x++) for (y = 0; y < 3; y++) if (x != y) for (m = 0; m < 8; m++) for (o = 0; o < 2; o++) {
        nox_start(MAPS[m], (u8)(o ? y : x), (u8)(o ? x : y), (u8)(s * 7 % NOX_SUN_LOOP), (u16)(s * 7919 + 1));
        nox_put_bld(MAIN[o ? y : x], 3, 3);
        nox_put_bld(MAIN[o ? x : y], 26, 27);
        nox_computer(0);
        nox_computer(1);
        nox_level((u8)o, (u8)up);
        nox_level((u8)!o, (u8)low);
        for (i = 0; i < 20000 && nox_winner() == NOX_NONE; i++) nox_tick();
        n++;
        if (nox_winner() == NOX_NONE) open_++;
        else if (nox_winner() == x) won[x]++;
    }
    printf("%d %d %d %d %d\n", n, won[0], won[1], won[2], open_);
    return 0;
}
