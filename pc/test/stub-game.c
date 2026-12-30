/* The head program and the window (pc/head.c, pc/sdl.c) ask the game whether a war is played (expect war). A test without
 * pc/game.c gets this: no war is ever played. The orders of hand.c go to game_order: without the engine they are carried out
 * at once, as the old program did, and answered at once. */
#include "pc.h"

int game_in_war(void)
{
    return 0;
}

void game_me(int slot)
{
    (void)slot;                            /* without the game there is no free war to give a slot to */
}

void game_lead(int n)
{
    (void)n;                               /* without the engine there is no lead */
}

void game_counts(long *orders, long *shots, long *deaths)
{
    *orders = *shots = *deaths = 0;        /* no war, so nothing was ordered, shot or lost (the head's ORDERS line) */
}

nox_u8 game_order(const struct link_order *o)
{
    nox_u8 answer = link_do(0, o);
    hand_order_done(0, o, answer);
    return 1;
}
