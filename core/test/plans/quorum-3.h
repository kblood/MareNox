/* Mission 3 of the Quorum (missions/quorum-3.toml): the escort (Q3). The stilt goes round to the exit first and attacks
 * there; the sparks wait in the gap until it is near. See docs/missions/quorum.md. */
/* the escort (Q3): the stilt goes round to the exit first and attacks there; the sparks wait in the gap until it is near, then they
 * come too; the watcher waits behind the exit until no enemy stands within 4 tiles of it. From then on each escort stands on its own
 * tile beside the exit and is put back there when it drifts (a hold must not break: 200 s); the other fighters attack the exit. */
static int plan_quorum_3(void)
{
    int ex = gl_at_x, ey = gl_at_y, st = first_of(NOX_U_STILT), wa = first_of(NOX_U_WATCHER), u, sp = 0, tx, ty;
    if (plan_stage == 0) {
        plan_stage = 1;
        if (st != NOX_NONE) {
            nox_order((nox_u8)st, NOX_ATTACK, (nox_u8)ex, (nox_u8)ey);
            return 1;
        }
    }
    if (plan_stage == 1) {
        if (st == NOX_NONE || dist(u_x[st], u_y[st], ex, ey) <= 8) {
            for (u = 0; u < NOX_UPS; u++) {
                if (u_kind[u] == NOX_U_SPARK && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], ex, ey) > 2) {
                    nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)ex, (nox_u8)ey);
                    return 1;
                }
            }
            plan_stage = 2;
        } else {
            for (u = 0; u < NOX_UPS; u++) {
                if (u_kind[u] == NOX_U_SPARK && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], 17, 9) > 1) {
                    nox_order((nox_u8)u, NOX_MOVE, 17, 9);
                    return 1;
                }
            }
        }
    }
    if (plan_stage == 2) {
        if (wa == NOX_NONE || !enemy_near(4, ex, ey)) {
            plan_stage = 3;
        }
    }
    if (plan_stage == 3) {
        for (u = 0; u < NOX_UPS; u++) {
            tx = ty = -1;
            if (u == wa) {
                tx = ex + 2, ty = ey;
            } else if (u == st) {
                tx = ex - 1, ty = ey;
            } else if (u_kind[u] == NOX_U_SPARK && sp < 2) {
                tx = ex, ty = ey + (sp == 0 ? -1 : 1);
                sp++;
            }
            if (tx >= 0 && u_kind[u] != NOX_NONE && u_tgt[u] == NOX_NONE && dist(u_x[u], u_y[u], tx, ty) > 1) {
                nox_order((nox_u8)u, NOX_MOVE, (nox_u8)tx, (nox_u8)ty);
                return 1;
            }
        }
        for (u = 0; u < NOX_UPS; u++) {
            if (fighter(u) && u != st && u_kind[u] != NOX_U_SPARK && dist(u_x[u], u_y[u], ex, ey) > 2 && u_tgt[u] == NOX_NONE) {
                nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)ex, (nox_u8)ey);
                return 1;
            }
        }
    }
    return plan_stage == 3;  /* the hold: the escort stays on its tiles and the generic orders stay out */
}
