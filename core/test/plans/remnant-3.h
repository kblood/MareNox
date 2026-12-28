/* Mission 3 of the Remnant (missions/remnant-3.toml): the Last Pad. The mole and the two riders dig to the hide in the south-west and
 * wait there. When the friends are up at the shaft, the throwers and the ox go to the pad. When a wave has come to the pad and no
 * enemy has stood within 8 tiles of it for 10 seconds, the mole digs there last, with the riders beside it. Then the idle fighters
 * go back to the pad when they drift off, for the second wave. See docs/missions/remnant.md. */
static int plan_remnant_3(void)
{
    int px = gl_at_x, py = gl_at_y, u;
    if (plan_stage == 0) {                       /* the mole and the riders dig to the hide (4, 24) */
        for (u = 0; u < NOX_UPS; u++) {
            if ((u_kind[u] == NOX_U_MOLE || u_kind[u] == NOX_U_RIDER) && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], 4, 24) > 1) {
                nox_order((nox_u8)u, NOX_MOVE, 4, 24);
                return 1;
            }
        }
        plan_stage = 1;
    }
    if (plan_stage == 1) {                       /* the friends come up in the south-west: the throwers and the ox go to the pad */
        if (first_of(NOX_U_THROWER) == NOX_NONE && first_of(NOX_U_OX) == NOX_NONE) {
            return 1;                            /* they are not up yet: wait, and no other order goes out */
        }
        for (u = 0; u < NOX_UPS; u++) {
            if ((u_kind[u] == NOX_U_THROWER || u_kind[u] == NOX_U_OX) && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], px, py) > 4) {
                nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)px, (nox_u8)py);
                return 1;
            }
        }
        plan_stage = 2;
    }
    if (plan_stage == 2) {                       /* the mole last: a wave has come, and the pad has been calm for 10 seconds */
        static int calm = -1, wave = 0;          /* the tick the calm began (-1: not calm); a wave has come to the pad */
        if (enemy_near(8, px, py)) {
            calm = -1;
            wave = 1;
            return 1;
        }
        if (!wave) {
            return 1;                            /* the first wave has not come yet: the mole stays under the hide */
        }
        if (calm < 0) {
            calm = (int)nox_ticks();
        }
        if ((int)nox_ticks() - calm < 100) {
            return 1;
        }
        u = first_of(NOX_U_MOLE);
        if (u != NOX_NONE && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], px, py) > 2) {
            nox_order((nox_u8)u, NOX_MOVE, (nox_u8)px, (nox_u8)py);
            for (u = 0; u < NOX_UPS; u++) {
                if (u_kind[u] == NOX_U_RIDER && u_mode[u] == NOX_STOP) {
                    nox_order((nox_u8)u, NOX_MOVE, (nox_u8)px, (nox_u8)py);
                }
            }
        }
        plan_stage = 3;                          /* the mole is on its way, under the ground, or dead */
        return 1;
    }
    if (plan_stage == 3) {                       /* the hold: fighters that stand idle away from the pad go back to it */
        for (u = 0; u < NOX_UPS; u++) {
            if (fighter(u) && u_kind[u] != NOX_U_RIDER && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], px, py) > 2) {
                nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)px, (nox_u8)py);
                return 1;
            }
        }
        return 1;                                /* the generic orders stay out of the hold */
    }
    return 0;
}
