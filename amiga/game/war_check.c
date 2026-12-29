/* The war test program (WAR_TEST): the war of setup.c for 600 ticks, timed and checked, as the CI's war order reads it.
   Told words (amiga/bench/tell.h): word 8 is 1 when the 600 ticks are done, 9 and 10 the CIA time of the rules, 11 the ticks,
   12 the count, 13.. the checksums every 100 ticks (13 to 42 for 3000 ticks), 43 the orders the hand gave, 44 the clicks
   that chose (war.h). At the end D0 holds rules time, D1 and D2 hold the orders and clicks in the input test,
   and A3 and A4 hold time from tick 1 to the end and from tick 1 to tick 100. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "disk.h"
#include "input.h"
#include "profile.h"
#include "screen.h"
#include "setup.h"
#include "sfx.h"
#include "text.h"
#include "war.h"

#ifndef WAR_CHECK_TICKS
#define WAR_CHECK_TICKS 600         /* make.py: 600 (war-check.adf), 3000 (war-long.adf) */
#endif

int main(void)
{
    unsigned long started = 0, opening = 0, elapsed;
    tell_start();                    /* no operating system: its interrupts and DMA are off, the CIA counts */
    scr_start();
    in_start();
    dk_start();                      /* the disk: the panel reads its files (war_begin) */
    if (txt_font(dk_file("font", 0)) || txt_words(dk_file("words", 0)))
        return 1;                    /* the font and the words, as main.c loads them for the title and the story */
    sfx_start();
#ifdef WAR_UNITS
    if (!war_start_many())
        return 1;
#else
    war_start();
#endif
#ifdef WAR_PROFILE
    scr_on();
    told[80] = war_check_scroll() ? 1 : 2;
#endif
    war_begin(WAR_CHECK_TICKS);
    scr_on();
#ifdef WAR_UNITS
    cam_move(8, 3);                   /* show where the two sides meet */
#endif
    while (war_ticks() < WAR_CHECK_TICKS) {
        war_frame();
        if (war_ticks() == 1 && !started)
            started = tell_clock();
        if (war_ticks() == 100 && !opening)
            opening = tell_clock() - started;
    }
    elapsed = tell_clock() - started;
    war_frame();                     /* the last tick is drawn too, before the end */
    told[TELL_COUNT] = WAR_CHECK_TICKS / 100;
    tell_done();                     /* sets told word 8 so the test can read the registers */
    tell_hold();
#ifdef WAR_PROFILE
    __asm__ __volatile__("movem.l war_profile,%%d1-%%d7/%%a0-%%a2"
                         : : : "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a0", "a1", "a2");
#else
    __asm__ __volatile__("moveq #0,%%d1\n\tmove.w %0,%%d1\n\tmoveq #0,%%d2\n\tmove.w %1,%%d2"
                         : : "m"(told[TELL_ORDERS]), "m"(told[TELL_CHOICE]) : "d1", "d2");
#endif
    __asm__ __volatile__("move.l %0,%%a3\n\tmove.l %1,%%a4"
                         : : "m"(elapsed), "m"(opening) : "a3", "a4");
    for (;;)
        ;
    return 0;
}
