/* Mission 5 of the Quorum (missions/quorum-5.toml): the invoice (Q5). A watcher keeps the freight in sight from a post north of the
 * landing; the glass fires at the freight in the sun; the idle fighters hold the glass when the raids come at it. See
 * docs/missions/quorum.md, Q5. */
/* the invoice (Q5): a watcher is made when none is left (at least 150 ticks after the last one) and goes to the post (12, 22), four
 * tiles north of the landing (12, 26). The glass fires at the freight when the fog shows it, the glass is charged (GLASS_READY) and
 * both stand in the sun: a glass cannot fire into shadow. When an enemy is within 6 tiles of the glass, the idle fighters go and hold
 * it. Otherwise the plan returns 0 and goal_order (core/test/person.c) has the fighters hit what the fog shows. */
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
