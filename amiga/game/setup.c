/* The war that the Amiga and the PC play for the check (amiga/game/setup.h). Plain C89, the same on both. */
#include "../../core/maps/maps.h"
#include "setup.h"

static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};

const nox_u8 *war_map(int i)
{
    return MAPS[i & 7];
}

void war_start(void)
{
    nox_start(war_map(0), 0, 1, 20, 77);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 26, 27);
    nox_computer(0);
    nox_computer(1);
}

#if defined(WAR_UNITS)
int war_start_many(void)
{
    static const nox_u8 kinds[2][4] = {
        {NOX_U_LANCE, NOX_U_SPARK, NOX_U_STILT, NOX_U_WATCHER},
        {NOX_U_TROOPER, NOX_U_BULWARK, NOX_U_PETREL, NOX_U_MENDER}
    };
    int side, i, dy;

    nox_start(war_map(0), 0, 1, 20, 77);
    for (side = 0; side < 2; side++)
        for (i = 0; i < WAR_UNITS; i++) {
            int col = i % 4, row = 4 + (i / 4) * 2;
            int x = side ? 28 - col : 3 + col;
            nox_u8 unit = NOX_NONE;

            for (dy = 0; dy < 8 && unit == NOX_NONE; dy++)
                unit = nox_put_unit(kinds[side][col], (nox_u8)x, (nox_u8)(row + dy));
            if (unit == NOX_NONE)
                return 0;
            nox_order(unit, NOX_ATTACK, (nox_u8)(side ? 3 : 28), (nox_u8)row);
        }
    return 1;
}
#endif
