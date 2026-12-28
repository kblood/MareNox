/* The PC's numbers for the Amiga's war check: the same war (setup.c) run for WAR_CHECK_TICKS ticks (600, or 3000 for the long war), the checksum every 100 ticks.
   Built and run by amiga/make.py game; its lines "sum <tick> <hex>" are the numbers the disk must tell. */
#include <stdio.h>
#include "../../core/nox.h"
#include "setup.h"

#ifndef WAR_CHECK_TICKS
#define WAR_CHECK_TICKS 600
#endif

int main(void)
{
    int t;

#ifdef WAR_UNITS
    if (!war_start_many())
        return 1;
#else
    war_start();
#endif
    for (t = 1; t <= WAR_CHECK_TICKS; t++) {
        nox_tick();
        if (t % 100 == 0)
            printf("sum %d %04x\n", t, (unsigned)nox_checksum());
    }
    return 0;
}
