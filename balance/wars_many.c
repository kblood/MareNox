/* Many computer wars in one program: balance/wars.py runs it. Same set-up as core/test/game.c, so the same seed gives the same war:
 *   wars_many a b map first last limit
 * side a begins north-west (slot 0), side b south-east (slot 1); both computers. Prints a line per seed, as game.c does:
 *   "Q-M map0 seed5: second at 13431 sum c08f" (first: a won, second: b won, none, draw). A war is run from a fresh nox_start, so
 * the sum of a line here is also checked against game.c's (balance/wars.py --check). */
#include <stdio.h>
#include <stdlib.h>
#include "../core/nox.h"
#include "../core/maps/maps.h"

static const char *SN = "QMR";
static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

int main(int argc, char **argv)
{
    int a = atoi(argv[1]), b = atoi(argv[2]), m = atoi(argv[3]), s, first = atoi(argv[4]), last = atoi(argv[5]), lim = atoi(argv[6]), i;
    if (argc != 7) {
        return 1;
    }
    for (s = first; s <= last; s++) {
        nox_u8 w;
        nox_start(MAPS[m & 7], (nox_u8)a, (nox_u8)b, (nox_u8)(s * 7 % NOX_SUN_LOOP), (nox_u16)(s * 7919 + 1));
        nox_put_bld(MAIN[a], 3, 3);
        nox_put_bld(MAIN[b], 26, 27);
        nox_computer(0);
        nox_computer(1);
        for (i = 0; i < lim && nox_winner() == NOX_NONE; i++) {
            nox_tick();
        }
        w = nox_winner();
        printf("%c-%c map%d seed%d: %s at %d sum %04x\n", SN[a], SN[b], m, s,
               w == NOX_NONE ? "none" : w == NOX_DRAW ? "draw" : w == (nox_u8)a ? "first" : "second", i, nox_checksum());
    }
    return 0;
}
