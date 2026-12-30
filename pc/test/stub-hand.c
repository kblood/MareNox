/* The head program (pc/head.c) asks the hand whether a story box is up. A test without the hand (no "hand.c" in its with-line)
 * gets this: no box is ever up. */
#include "pc.h"

int hand_saying(void)
{
    return 0;
}

/* the waits (hand.c) that head.c's checks read: without hand.c nothing waits and no money is held */
int hand_sand_shown(void)
{
    return 0;
}

long hand_he4_shown(void)
{
    return 0;
}

int hand_waiting(void)
{
    return 0;
}

int hand_sel_n(void)
{
    return 0;
}

int hand_pale(void)
{
    return 0;
}

int hand_says(const char *word_part)
{
    (void)word_part;
    return 0;
}

/* the engine's answer to an order (hand.c): without hand.c nothing is waiting for it */
void hand_order_done(nox_u8 seat, const struct link_order *o, nox_u8 answer)
{
    (void)seat;
    (void)o;
    (void)answer;
}
