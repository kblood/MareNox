/* The PC's numbers for the Amiga's war check: the same war (setup.c) run for 600 ticks, the checksum every 100 ticks.
   Built and run by amiga/make.py game; its lines "sum <tick> <hex>" are the numbers the disk must tell. */
#include <stdio.h>
#include "../../core/nox.h"
#include "setup.h"

int main(void)
{
    int t;

    war_start();
    for (t = 1; t <= 600; t++) {
        nox_tick();
        if (t % 100 == 0)
            printf("sum %d %04x\n", t, (unsigned)nox_checksum());
    }
    return 0;
}
