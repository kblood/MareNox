/* Mission 5 of the Quorum (missions/quorum-5.toml): the invoice (Q5). The watcher keeps the freight in sight; the glass fires at
 * it in the sun. See docs/missions/quorum.md. */
/* the invoice (Q5): the watcher goes to the landing edge and keeps the freight in sight; the glass fires at the freight when it is
 * charged and both the glass and the freight stand in the sun (a glass cannot fire into shadow). The fighters hit what the fog shows
 * (goal_order). */
static int plan_quorum_5(void)
{
    int wa = first_of(NOX_U_WATCHER), fr, g = NOX_NONE, b;
    if (plan_stage == 0) {
        plan_stage = 1;
        if (wa != NOX_NONE) {
            nox_order((nox_u8)wa, NOX_MOVE, 12, 22);
            return 1;
        }
    }
    fr = named_unit();
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == NOX_B_GLASS && !b_left[b]) {
            g = b;
            break;
        }
    }
    if (fr != NOX_NONE && g != NOX_NONE && seen(u_x[fr], u_y[fr]) && b_chg[g] >= GLASS_READY && !NOX_DARK(u_y[fr]) && !NOX_DARK(b_y[g])) {
        if (nox_fire((nox_u8)g, u_x[fr], u_y[fr])) {
            return 1;
        }
    }
    return 0;
}
