/* Mission 4 of the Remnant (missions/remnant-4.toml): the field holds (R4). The person keeps the shafts standing: oxen first and riders
 * while the sand lasts, all of them stand on the field between the shafts, and whatever comes within 6 tiles of a shaft or the field is
 * attacked by all who stand. Nobody leaves the field to hunt a mast. The plan always gives the orders, so the generic goal does not
 * send the army away. See docs/missions/remnant.md, R4. */
static int plan_remnant_4(void)
{
    int n_ox = 0, n_ri = 0, u, b, near, ex = 0, ey = 0, found = 0;
    const int fx = 16, fy = 9;                          /* the field: the place south of the middle shaft */
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] == NOX_U_OX) {
            n_ox++;
        } else if (u_kind[u] == NOX_U_RIDER) {
            n_ri++;
        }
    }
    if (n_ox < 8 && do_make(NOX_U_OX)) {
        return 1;
    }
    if (n_ri < 6 && do_make(NOX_U_RIDER)) {
        return 1;
    }
    /* a thing of the enemy's that comes near the field or a shaft of ours: the first one the fog shows */
    for (u = NOX_UPS; u < NOX_UNITS && !found; u++) {
        if (u_kind[u] == NOX_NONE || !seen(u_x[u], u_y[u])) {
            continue;
        }
        near = dist(u_x[u], u_y[u], fx, fy) <= 6;
        for (b = 0; b < NOX_BPS && !near; b++) {
            if (b_kind[b] == NOX_B_SHAFT && !b_left[b] && dist(u_x[u], u_y[u], b_x[b], b_y[b]) <= 6) {
                near = 1;
            }
        }
        if (near) {
            found = 1;
            ex = u_x[u];
            ey = u_y[u];
        }
    }
    for (u = 0; u < NOX_UPS; u++) {
        if (!fighter(u)) {
            continue;
        }
        if (found && u_mode[u] != NOX_ATTACK) {
            nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)ex, (nox_u8)ey);
            return 1;
        }
        if (u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], fx, fy) > 3) {
            nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)fx, (nox_u8)fy);
            return 1;
        }
    }
    return 1;                           /* the hold: the generic orders stay out */
}
