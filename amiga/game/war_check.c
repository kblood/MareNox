/* The war test program (WAR_TEST): the war of setup.c for 600 ticks, timed and checked, as the CI's war order reads it.
   Told words (amiga/bench/tell.h): word 8 is 1 when the 600 ticks are done, 9 and 10 the CIA time of the rules, 11 the ticks,
   12 the count, 13.. the checksums every 100 ticks, 19 the orders the hand gave, 20 the clicks that chose. After the ticks
   the program holds (as the bench does) so that the test can read the time from D0, D1 and D2. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "input.h"
#include "screen.h"
#include "setup.h"
#include "war.h"

#ifndef WAR_CHECK_TICKS
#define WAR_CHECK_TICKS 600         /* make.py: 600 (war-check.adf), 3000 (war-long.adf) */
#endif

/* The end: the time is final, and the processor holds at once, so the test reads the registers in the hold.
   The parts of the picture, taken once at the end (the hold below must not call anything: the test reads the registers at any
   moment of the hold, and a call in it would change D0 to D7 on the way). */
static unsigned long p_scan, p_ground, p_units, p_wait, p_hand;

static void war_hold(void)
{
    /* D1, D2: the orders and the clicks (the input test); D3 to D7: the parts of the picture (war.c), E-clock units; D0: the rules
       (tell_hold) */
    __asm__ __volatile__("moveq #0,%%d1\n\tmove.w %0,%%d1\n\tmoveq #0,%%d2\n\tmove.w %1,%%d2\n\t"
                         "move.l %2,%%d3\n\tmove.l %3,%%d4\n\tmove.l %4,%%d5\n\tmove.l %5,%%d6\n\tmove.l %6,%%d7"
                         : : "g"(told[TELL_ORDERS]), "g"(told[TELL_CHOICE]), "m"(p_scan), "m"(p_ground), "m"(p_units),
                             "m"(p_wait), "m"(p_hand)
                         : "d1", "d2", "d3", "d4", "d5", "d6", "d7");
    tell_hold();
}

int main(void)
{
    tell_start();                    /* no operating system: its interrupts and DMA are off, the CIA counts */
    scr_start();
    in_start();
#ifdef WAR_MANY
    war_start_many();
#else
    war_start();
#endif
    war_begin(WAR_CHECK_TICKS);
    scr_on();
    while (war_ticks() < WAR_CHECK_TICKS)
        war_frame();
    war_frame();                     /* the last tick is drawn too, before the end */
    told[TELL_COUNT] = WAR_CHECK_TICKS / 100;
    p_scan = war_part(PART_SCAN);
    p_ground = war_part(PART_GROUND);
    p_units = war_part(PART_UNITS);
    p_wait = war_part(PART_WAIT);
    p_hand = war_part(PART_HAND);
    tell_done();                     /* sets told word 8: the test then reads the registers in war_hold */
    for (;;)
        war_hold();
    return 0;
}
