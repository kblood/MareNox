/* Mission 3 of the Mandate (missions/mandate-3.toml): the watcher on the rim (M3). See docs/missions/mandate.md, M3.
 * The person brings its four fighters home to the landing, builds a bay in the rock by the landing, makes troopers and bulwarks
 * until eight fighters stand, and sends them all at the rim once the words have said it is four minutes (not before). When half
 * of what went out is lost, the rest go home. Everything else is the generic play: it returns 0 when it has no order for the fighters. */
static int m3_out;                          /* fighters that went out at the rim in the last attack; 0: none */

static int m3_fighters(void)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (fighter(u)) {
            n++;
        }
    }
    return n;
}

static int plan_mandate_3(void)
{
    int n = m3_fighters(), sent;
    if (plan_stage == 0) {
        plan_stage = 1;
        if (send_group(NOX_STOP, NOX_MOVE, 5, 24) > 0) {
            return 1;
        }
    }
    if (plan_stage == 1 && !placed(NOX_B_BAY) && MAY_B(NOX_B_BAY) && afford(nox_b_sand[NOX_B_BAY], 0) &&
        nox_can_build(NOX_B_BAY, 8, 28) && nox_build(NOX_B_BAY, 8, 28) != NOX_NONE) {
        return 1;
    }
    if (m3_out && 2 * n <= m3_out) {
        m3_out = 0;                         /* half of them lost: home, and the next attack waits for eight again */
        if (send_group(-1, NOX_MOVE, 5, 24) > 0) {
            return 1;
        }
    }
    if (!m3_out && (int)nox_ticks() >= 2400 && n >= 8 && role_count(NOX_ROLE_HEAVY) >= 2) {
        sent = send_group(-1, NOX_ATTACK, 16, 4);
        if (sent > 0) {
            m3_out = sent;
            return 1;
        }
    }
    if (n < 14 && role_count(NOX_ROLE_HEAVY) < 2 && do_make(NOX_U_BULWARK)) {
        return 1;
    }
    if (n < 14 && do_make(NOX_U_TROOPER)) {
        return 1;
    }
    return 0;
}
