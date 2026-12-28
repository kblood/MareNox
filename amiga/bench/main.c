/* The bench of the rules core on the Amiga: core/test/bench.c as it is, with its printf keeping the numbers in the
   told words and its nox_tick timed by the CIA. PART and TICKS are set by make.py, as for the PC. */
#include "../../core/nox_int.h"
#include "tell.h"

#define nox_tick amiga_tick
#define printf tell_printf
#define main bench_main
#include "../../core/test/bench.c"
#undef main
#undef printf
#undef nox_tick

int main(void)
{
    tell_start();
    bench_main();
    tell_done();
    for (;;)
        tell_hold();
    return 0;
}
