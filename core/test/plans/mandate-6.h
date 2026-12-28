/* Mission 6 of the Mandate (missions/mandate-6.toml): the switch. See docs/missions/mandate.md, M6. */
/* The words: "Bulwarks to the gallery first. Stand twelve seconds on the switch. Before the clock is at 0." The switch wakes at 280 s
 * (the words say so at 240 s and 280 s). A sensible person sends the idle fighters to the switch at once, and puts one of them on it.
 * While an enemy is near the landing (the base), the plan gives way: the generic orders defend the base. */
#define M6_SWITCH_X 15                    /* the switch: the tile at 15,7 */
#define M6_SWITCH_Y 7

static int plan_mandate_6(void)
{
    int u, sent = 0;
    if (enemy_near(7, hx, hy)) {
        return 0;                         /* the base first: the generic orders defend the landing */
    }
    for (u = 0; u < NOX_UPS; u++) {
        if (fighter(u) && u_mode[u] == NOX_STOP && dist(u_x[u], u_y[u], M6_SWITCH_X, M6_SWITCH_Y) > 1) {
            nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)M6_SWITCH_X, (nox_u8)M6_SWITCH_Y);
            sent = 1;
        }
    }
    return sent;
}
