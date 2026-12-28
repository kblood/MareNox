/* core/test/bench.c as a DOS program: the same three parts, the same checksums, and the time of the ticks.
 *
 * Built once per part with -DPART=0, 1 or 2 and -DTICKS=n (see dos/build.py). The text it prints
 * is the text of core/test/bench.c, line for line; the time goes to the last line only, as
 * "dos ms <total> ticks <n> mean <tenth ms>". The clock is the DOS timer (about 18 ticks a second),
 * so a single run is only good to about 55 ms; the mean over 300 or 1500 ticks is what counts.
 */
#include <stdio.h>
#include <time.h>
#include "../core/nox_int.h"

void bench_tick(void);
static clock_t spent;

/* bench.c calls nox_tick(); here it calls bench_tick(), which times the real tick */
#define nox_tick bench_tick
#define main bench_main
#include "../core/test/bench.c"
#undef main
#undef nox_tick

void bench_tick(void)
{
    clock_t a = clock();
    nox_tick();
    spent += clock() - a;
}

int main(void)
{
    int r = bench_main();
    unsigned long ms = (unsigned long)spent * 1000UL / CLOCKS_PER_SEC;
    unsigned long ticks = TICKS;
    unsigned long tenths = ms * 10UL / ticks;   /* mean ms a tick, in tenths */
    printf("dos ms %lu ticks %lu mean %lu.%lu\n", ms, ticks, tenths / 10UL, tenths % 10UL);
    return r;
}
