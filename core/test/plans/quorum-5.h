/* Mission 5 of the Quorum (missions/quorum-5.toml): the invoice (Q5). The watcher keeps the freight in sight; the glass fires at
 * it in the sun. See docs/missions/quorum.md. */
/* the invoice (Q5): the watcher goes to the landing edge and keeps the freight in sight; the glass fires at the freight when it is
 * charged and both the glass and the freight stand in the sun (a glass cannot fire into shadow). The fighters hit what the fog shows
 * (goal_order). */
static int plan_quorum_5(void)
{
    static int watch_made = -1000;          /* the tick the last watcher was made: the raids kill it, so a new one comes */
    static int watch_moved = -1000;         /* the tick the watcher was last sent to its post */
    int wa = first_of(NOX_U_WATCHER), fr, g = NOX_NONE, b;
    if (wa == NOX_NONE && (int)nox_ticks() - watch_made >= 150) {
        watch_made = (int)nox_ticks();
        if (do_make(NOX_U_WATCHER)) {
            return 1;
        }
    }
    if (plan_stage == 0) {
        plan_stage = 1;
    }
    if (wa != NOX_NONE && dist(u_x[wa], u_y[wa], 12, 22) > 2 && (int)nox_ticks() - watch_moved >= 100) {
        watch_moved = (int)nox_ticks();
        nox_order((nox_u8)wa, NOX_MOVE, 12, 22);
        return 1;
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
    if (g != NOX_NONE && enemy_near(6, b_x[g], b_y[g]) && gather(b_x[g], b_y[g])) {
        return 1;                        /* the raid at the glass: the idle fighters go and hold it */
    }
    return 0;
}
