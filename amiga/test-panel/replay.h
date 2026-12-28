/* One input script shared by the host panel test and the Amiga controls. */
#ifndef AMIGA_PANEL_REPLAY_H
#define AMIGA_PANEL_REPLAY_H

#include "../../core/nox.h"

#define REPLAY_POWER 70
#define REPLAY_PRODUCER 71
#define REPLAY_UNITS 72
#define REPLAY_ATTACKING 73

static void replay_start(void)
{
    nox_start(map_open, 1, 0, 20, 77);
    nox_put_bld(NOX_B_LANDING, 3, 3);
    nox_put_bld(NOX_B_CORE, 26, 27);
}

static int replay_count(int what)
{
    int i, n = 0;
    if (what == REPLAY_POWER || what == REPLAY_PRODUCER) {
        int kind = what == REPLAY_POWER ? NOX_B_PANELS : NOX_B_BARRACKS;
        for (i = 0; i < NOX_BPS; i++)
            if (b_kind[i] == kind && !b_left[i])
                n++;
    } else {
        for (i = 0; i < NOX_UPS; i++)
            if (u_kind[i] == NOX_U_TROOPER && (what == REPLAY_UNITS || u_mode[i] == NOX_ATTACK))
                n++;
    }
    return n;
}

#endif
