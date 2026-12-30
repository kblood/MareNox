/* The goal for a view (nox_goal): the place of an "at" win line at once; the thing of a "gone" win line only once it was seen.
 * Prints "ok" or "FAIL" lines; the exit code counts the failures. */
#include <stdio.h>
#include "../nox.h"
#include "../mission.h"
#include "../missions.h"

#define TICKS 4500                         /* the freight of quorum-5 comes at 380 seconds */
#define MANDATE_5 10                       /* the index in nox_msn_rules */
#define QUORUM_2 1
#define QUORUM_5 4                         /* win: gone 1 freight */

static int fails;

static void check(int good, const char *what)
{
    printf("%s %s\n", good ? "ok  " : "FAIL", what);
    if (!good) {
        fails++;
    }
}

static int start(unsigned i)
{
    return nox_mission(nox_msn_rules[i], nox_msn_map[i], (nox_u16)(77 + i)) == 0;
}

/* the tag of the first unit the war names (the freight), or NOX_NONE */
static nox_u8 unit_tag(void)
{
    nox_u8 i;
    for (i = 0; i < 8; i++) {
        if (g_tag[i] < NOX_BLD) {
            return g_tag[i];
        }
    }
    return NOX_NONE;
}

int main(void)
{
    nox_u8 x, y, r, u;
    unsigned t, shown = 0, bad = 0;

    x = 99;
    y = 99;
    r = nox_goal(&x, &y);
    check(r == 0 && x == 99 && y == 99, "no mission: no goal, the place is not touched");

    check(start(MANDATE_5), "mandate-5 starts");
    x = 99;
    y = 99;
    r = nox_goal(&x, &y);
    check(r == 2 && x == 2 && y == 26, "mandate-5: the exit (2, 26) is the goal at once, radius 2");

    check(start(QUORUM_2), "quorum-2 starts");
    x = 99;
    y = 99;
    r = nox_goal(&x, &y);
    check(r == 0 && x == 99 && y == 99, "quorum-2: its win lines name no place, no goal");

    check(g_mission == 1 && g_limit != 0, "quorum-2 has a clock");
    check(nox_start(nox_msn_map[QUORUM_2], 0, 1, 0, 1) == 0 && g_mission == 0 && g_limit == 0,
          "a free war after a mission has no mission and no clock");

    check(start(QUORUM_5), "quorum-5 starts");
    nox_computer(0);
    u = NOX_NONE;
    for (t = 1; t <= TICKS && u == NOX_NONE; t++) {
        nox_tick();
        u = unit_tag();
    }
    check(u != NOX_NONE, "quorum-5: the freight comes into the war");

    /* the rule, on the fog of slot 0: not seen, no goal; seen, the freight's tile */
    if (u != NOX_NONE) {
        s_fog[0][u_cell[u]] = 0;
        x = 99;
        y = 99;
        r = nox_goal(&x, &y);
        check(r == 0 && x == 99 && y == 99, "quorum-5: the freight not seen, no goal");
        s_fog[0][u_cell[u]] = 2;
        x = 99;
        y = 99;
        r = nox_goal(&x, &y);
        check(r == 2 && x == u_x[u] && y == u_y[u], "quorum-5: the freight seen, its tile is the goal");
    }

    /* in the war: a goal is named only where slot 0 has seen the thing */
    for (; t <= TICKS; t++) {
        nox_tick();
        x = 99;
        y = 99;
        r = nox_goal(&x, &y);
        if (r == 0) {
            continue;
        }
        shown++;
        if (s_fog[0][NOX_CELL(x, y)] == 0) {
            if (bad < 5) {
                printf("  tick %u: goal (%u, %u) was never seen\n", t, x, y);
            }
            bad++;
        }
    }
    check(bad == 0, "quorum-5: in the war a gone goal is named only where slot 0 has seen the thing");
    printf("goal named in %u ticks of the war\n", shown);
    return fails != 0;
}
