/* Mission 6 of the Remnant (missions/remnant-6.toml): the ring. See docs/missions/remnant.md, R6. */
/* the ring (R6): the army stands in the gap of the ring's south side, off the place the stone hits (17, 12). When the fog shows an
 * enemy within 2 tiles of a ring place, every idle fighter goes there at once, with NOX_ATTACK; when none is in sight the idle fighters
 * come back to the gap. While the fog shows an enemy near home the plan gives way: the generic orders defend the base. A look sends the
 * whole group, not one unit. */
static int plan_remnant_6(void)
{
    static const int px[3] = {12, 16, 20}, py[3] = {7, 9, 7};
    int i, u, go = -1, tx, ty, sent = 0;
    if (plan_stage == 0) {
        plan_stage = 1;
    }
    if (enemy_near(8, hx, hy)) {
        return 0;                        /* the base first: the generic orders send the fighters home */
    }
    for (i = 0; i < 3 && go < 0; i++) {
        if (enemy_near(2, px[i], py[i])) {
            go = i;
        }
    }
    tx = go >= 0 ? px[go] : 17;
    ty = go >= 0 ? py[go] : 12;
    for (u = 0; u < NOX_UPS; u++) {
        if (fighter(u) && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], tx, ty) > (go >= 0 ? 2 : 5)) {
            nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)tx, (nox_u8)ty);
            sent = 1;
        }
    }
    return sent;
}
