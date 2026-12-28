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
