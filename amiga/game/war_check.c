/* The war test program (WAR_TEST): the war of setup.c for 600 ticks, timed and checked, as the CI's war order reads it.
   Told words (amiga/bench/tell.h): word 8 is 1 when the 600 ticks are done, 9 and 10 the CIA time of the rules, 11 the ticks,
   12 the count, 13.. the checksums every 100 ticks (13 to 42 for 3000 ticks), 43 the orders the hand gave, 44 the clicks
   that chose (war.h). After the ticks the program holds (as the bench does) so that the test can read the time from
   D0, D1 and D2. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "disk.h"
#include "input.h"
#include "screen.h"
#include "setup.h"
#include "war.h"

#ifndef WAR_CHECK_TICKS
#define WAR_CHECK_TICKS 600         /* make.py: 600 (war-check.adf), 3000 (war-long.adf) */
#endif

/* The end: the time is final, and the processor holds at once, so the test reads the registers in the hold. */
static void war_hold(void)
{
    __asm__ __volatile__("moveq #0,%%d1\n\tmove.w %0,%%d1\n\tmoveq #0,%%d2\n\tmove.w %1,%%d2"
                         : : "g"(told[TELL_ORDERS]), "g"(told[TELL_CHOICE]) : "d1", "d2");
    tell_hold();
}

int main(void)
{
    tell_start();                    /* no operating system: its interrupts and DMA are off, the CIA counts */
    scr_start();
    in_start();
    dk_start();                      /* the disk: the panel reads its files (war_begin) */
    war_start();
    war_begin(WAR_CHECK_TICKS);
    scr_on();
    while (war_ticks() < WAR_CHECK_TICKS)
        war_frame();
    war_frame();                     /* the last tick is drawn too, before the end */
    told[TELL_COUNT] = WAR_CHECK_TICKS / 100;
    tell_done();                     /* sets told word 8: the test then reads the registers in war_hold */
    war_hold();
    for (;;)
        ;
    return 0;
}
