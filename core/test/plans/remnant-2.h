/* Mission 2 of the Remnant (missions/remnant-2.toml): the yard first, as the words say (its oxen break gatekeepers). Then oxen while the
 * sand lasts; when four stand idle, all of them go at the nearest Mandate house the fog shows. The riders and the rest are the generic
 * orders. See docs/missions/remnant.md, R2. */
static int plan_remnant_2(void)
{
    int n = 0, idle = 0, x = 0, y = 0, u;
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] == NOX_U_OX) {
            n++;
            if (u_mode[u] == NOX_STOP) {
                idle++;
            }
        }
    }
    if (!placed(NOX_B_YARD)) {
        return needs_ok(nox_b_needs[NOX_B_YARD]) && afford(nox_b_sand[NOX_B_YARD], nox_b_helium[NOX_B_YARD]) && put(NOX_B_YARD);
    }
    if (n < 8 && do_make(NOX_U_OX)) {
        return 1;
    }
    if (idle < 4 || nearest(&x, &y) < 0) {
        return 0;
    }
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] == NOX_U_OX && u_mode[u] == NOX_STOP) {
            nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)x, (nox_u8)y);
        }
    }
    return 1;
}
