/* Turret against turret, one shot at a time: the order in which the sides' turrets fire in a tick is the only thing that can
 * decide these fights when both are in range. Plain ground (map 5). For each ordered pair of sides (the turret of the first is
 * slot 0, and so fires first in the core), and each place of the second turret in range of the first, both turrets are put
 * and the war runs until one is gone (or 2000 ticks). Prints one line per pair: how many fights slot 0 won, slot 1 won, and
 * neither (the first and second turret both alive at the end), and the mean tick. Build it with the core's sources, as in
 * balance/wars.py's docstring; it is run once on the core and once on a copy with the turn-taking order (docs/BALANCE.md, round 10). */
#include <stdio.h>
#include <stdlib.h>
#include "../core/nox.h"
#include "../core/tables.h"
#include "../core/maps/maps.h"

/* the turret kind of each side (rules/roster.toml: thorn, gatekeeper, nailer); side 0 Quorum, 1 Mandate, 2 Remnant */
static const nox_u8 TURRET[3] = {NOX_B_THORN, NOX_B_GATEKEEPER, NOX_B_NAILER};

int main(void)
{
    int sa, sb, dx, dy, n, won[2], none, tick_sum, lim = 2000;
    int ax = 12, ay = 12;
    for (sa = 0; sa < 3; sa++) {
        for (sb = 0; sb < 3; sb++) {
            if (sa == sb) {
                continue;
            }
            won[0] = won[1] = 0;
            none = 0;
            tick_sum = 0;
            n = 0;
            for (dy = -5; dy <= 5; dy++) {
                for (dx = -5; dx <= 5; dx++) {
                    int d2 = dx * dx + dy * dy;
                    int r = nox_b_range[TURRET[sa]];
                    int i, w;
                    /* the second turret sits within range of the first, and the first within its range of the second */
                    if (d2 == 0 || d2 > r * r + r || (dx > -4 && dx < 4 && dy > -3 && dy < 3)) {
                        continue;
                    }
                    if (nox_start(map_plain, (nox_u8)sa, (nox_u8)sb, 0, 1)) {
                        return 2;
                    }
                    if (nox_put_bld(TURRET[sa], (nox_u8)ax, (nox_u8)ay) == NOX_NONE ||
                        nox_put_bld(TURRET[sb], (nox_u8)(ax + dx), (nox_u8)(ay + dy)) == NOX_NONE) {
                        return 3;
                    }
                    for (i = 0; i < lim && nox_winner() == NOX_NONE; i++) {
                        nox_tick();
                    }
                    w = nox_winner();
                    if (w == NOX_NONE) {
                        none++;
                    } else {
                        won[w == (nox_u8)sa ? 0 : 1]++;
                    }
                    tick_sum += i;
                    n++;
                }
            }
            printf("%d vs %d: %d fights, first %d, second %d, neither %d, mean tick %d\n", sa, sb, n, won[0], won[1], none,
                   n ? tick_sum / n : 0);
        }
    }
    return 0;
}
