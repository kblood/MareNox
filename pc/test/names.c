/* with: quiet */
/* The names in the war panel's cells, checked without a window: every unit and every building of the three sides, in Danish and
 * in English, shows a name (cell_name in pc/base.c) that is not empty and is no wider than a cell (CELL_NAME_DOTS dots). The full
 * name is taken when it fits, else the short name of pc/words.toml, and that short name must fit too. Prints one line a cell
 * and a sum; exit 1 when a cell has no name, or a name is too wide. Needs pc/built/MARENOX.DAT (the font) and no device. */
#include <stdio.h>
#include <string.h>
#include "pc.h"

static int bad;

static void check(int bld, int k, int side)
{
    const char *full = bld ? NAME_BLD(k) : NAME_UNIT(k);
    const char *short_name = bld ? SHORT_BLD(k) : SHORT_UNIT(k);
    const char *shown = cell_name(bld, k);
    int wf = txt_w(full), ws = txt_w(short_name), w = txt_w(shown);
    if (!shown[0] || !strcmp(shown, "?") || !short_name[0] || !strcmp(short_name, "?")) {
        printf("names: side %d %s %d has no name (%s)\n", side, bld ? "building" : "unit", k, lang ? "da" : "en");
        bad++;
        return;
    }
    if (w > CELL_NAME_DOTS || ws > CELL_NAME_DOTS) {
        printf("names: %s %d (%s, side %d): %d dots, short %d dots, a cell is %d\n", bld ? "building" : "unit", k,
               lang ? "da" : "en", side, wf, ws, CELL_NAME_DOTS);
        bad++;
        return;
    }
    printf("names: side %d %s %-10s %-2s %2d dots  %s\n", side, bld ? "building" : "unit", shown, lang ? "da" : "en", w,
           shown == full ? "full" : "short");
}

int main(void)
{
    int lg, s, k, n = 0;
    for (lg = 0; lg < 2; lg++) {
        lang = (u8)lg;
        for (s = 0; s < 3; s++) {
            for (k = 0; k < NOX_NUNITS; k++)
                if (nox_u_side[k] == s) check(0, k, s), n++;
            for (k = 0; k < NOX_NBLDS; k++)
                if (nox_b_side[k] == s) check(1, k, s), n++;
        }
    }
    printf("names: %d cells checked (3 sides, Danish and English), %d without a fitting name\n", n, bad);
    return bad ? 1 : 0;
}
