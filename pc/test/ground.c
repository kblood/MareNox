/* with: quiet */
/* The foundation: colours, letters, pointer and keys of a script. */
#include <stdio.h>
#include "pc.h"

int main(int argc, char **argv)
{
    int i, x, keys = 0;
    if (plat_start(argc, argv)) return 1;
    if (pak_start()) { printf("no MARENOX.DAT: python pc/pack.py\n"); return 1; }
    base_palette();
    while (!in.quit) {
        box(0, 0, SCR_W, SCR_H, 0);
        for (i = 0; i < 240; i++) box(8 + 9 * (i % 32), 40 + 9 * (i / 32), 8, 8, (u8)i);
        x = txt(8, 8, word(W_TITLE), COL(P_CYAN2));
        num(x + 12, 8, keys, COL(P_WHITE));
        for (i = 0, x = 8; i < 18; i++) x = txt(i % 3 ? x + 12 : 8, 112 + 10 * (i / 3), NAME_UNIT(i), (u8)(C_TEAM + 4 * (i / 6) + 2));
        frame(in.x - 3, in.y - 3, 7, 7, in.left ? COL(P_RED1) : COL(P_WHITE));
        plat_frame();
        keys += in.n_hit;
    }
    plat_end();
    return 0;
}
