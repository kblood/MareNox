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

/* The war of many units (war-many.adf, WAR_MANY): 40 a side, no buildings and no computer. Each side's units stand in four
   columns at the edges of the map, and every one is ordered to attack the other side's edge at once. Plain C89, the same on the PC. */
void war_start_many(void)
{
    static const nox_u8 KIND0[4] = {NOX_U_LANCE, NOX_U_SPARK, NOX_U_STILT, NOX_U_WATCHER};
    static const nox_u8 KIND1[4] = {NOX_U_TROOPER, NOX_U_BULWARK, NOX_U_PETREL, NOX_U_MENDER};
    int i, dy;
    nox_u8 u;

    nox_start(war_map(0), 0, 1, 20, 77);
    for (i = 0; i < NOX_UPS; i++) {
        int row = i / 4, col = i % 4;
        for (dy = 0; dy < 8; dy++) {
            u = nox_put_unit(KIND0[col], (nox_u8)(3 + col), (nox_u8)(4 + row * 2 + dy));
            if (u != NOX_NONE)
                break;
        }
        if (u != NOX_NONE)
            nox_order(u, NOX_ATTACK, 28, (nox_u8)(4 + row * 2));
        for (dy = 0; dy < 8; dy++) {
            u = nox_put_unit(KIND1[col], (nox_u8)(28 - col), (nox_u8)(4 + row * 2 + dy));
            if (u != NOX_NONE)
                break;
        }
        if (u != NOX_NONE)
            nox_order(u, NOX_ATTACK, 3, (nox_u8)(4 + row * 2));
    }
}
