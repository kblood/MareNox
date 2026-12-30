/* cia_clock.h on the PC, against a model of the two timers: every read of a register takes some counts, timer B follows timer A's
   wrap late. The time read must never go backwards and must be right to the counts the reading took. Built and run by
   amiga/test-panel/run.py. */
#include <stdio.h>

static unsigned long model_time;      /* E-clock counts since the start */
static unsigned int model_step;       /* the counts that one read of a register takes */
static unsigned int model_late;       /* the counts timer B is behind timer A's wrap */

static unsigned int model_read(int which)
{
    unsigned int a, b;
    model_time += model_step;
    a = 0xFFFFu - (unsigned int)(model_time & 0xFFFFu);
    b = 0xFFFFu - (unsigned int)(((model_time - (model_time >= model_late ? model_late : 0)) >> 16) & 0xFFFFu);
    switch (which) {
    case 0: return a & 0xFF;
    case 1: return a >> 8;
    case 2: return b & 0xFF;
    default: return b >> 8;
    }
}

#define CIA_TA_LO model_read(0)
#define CIA_TA_HI model_read(1)
#define CIA_TB_LO model_read(2)
#define CIA_TB_HI model_read(3)
#include "cia_clock.h"

/* The reading before this file: it must fail here, else the model proves nothing. */
static unsigned long old_clock(void)
{
    unsigned int lo, hi, a, b1, b2;
    do {
        lo = CIA_TB_LO; hi = CIA_TB_HI; b1 = (hi << 8) | lo;
        lo = CIA_TA_LO; hi = CIA_TA_HI; a = (hi << 8) | lo;
        lo = CIA_TB_LO; hi = CIA_TB_HI; b2 = (hi << 8) | lo;
    } while (b1 != b2);
    return ((unsigned long)(0xFFFFu - b1) << 16) | (0xFFFFu - a);
}

static unsigned long wrong(unsigned long (*clock_read)(void), unsigned long from, unsigned long reads)
{
    unsigned long n, before, value, last = 0, bad = 0;
    model_time = from;
    for (n = 0; n < reads; n++) {
        before = model_time;
        value = clock_read();
        if (value < last || value < before || value > model_time)
            bad++;
        last = value;
        model_time += n % 7;          /* the caller's own work between two readings */
    }
    return bad;
}

int main(void)
{
    static const unsigned long from[] = { 0UL, 0xFF00UL, 0xFFFF00UL, 0x1FFFF00UL };   /* also over timer B's own low byte */
    unsigned int f, failed = 0, checks = 0;
    unsigned long old = 0;
    for (model_step = 1; model_step <= 3; model_step++)
        for (model_late = 0; model_late <= 3; model_late++)
            for (f = 0; f < sizeof from / sizeof from[0]; f++) {
                unsigned long bad = wrong(cia_clock, from[f], 40000UL);
                checks++;
                old += wrong(old_clock, from[f], 40000UL);
                if (bad) {
                    failed++;
                    printf("FAIL %lu readings wrong: %u counts a read, timer B %u late, from %lu\n", bad, model_step, model_late,
                           from[f]);
                }
            }
    if (!old) {
        failed++;
        printf("FAIL the model does not show the fault of the old reading\n");
    }
    printf("clock test: %u checks, %u failed (the old reading: %lu of %lu wrong)\n", checks, failed, old, checks * 40000UL);
    return failed != 0;
}
