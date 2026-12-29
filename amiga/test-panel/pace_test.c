/* The war's tick clock (amiga/game/pace.h) on the PC, run by amiga/test-panel/run.py. The frame loop calls it once a field,
   50 fields a second (PAL), for a minute at each speed. The ticks must come 10, 20 and 40 a second at speeds 1, 2 and 4,
   the labels 1x, 2x and 4x: 600, 1200 and 2400 ticks. The old whole-field interval gave 2 and 1 fields at speeds 2 and 4,
   so 25 and 50 ticks a second (1500 and 3000 in the minute), and this test fails on it. */
#include <stdio.h>
#include "../game/pace.h"

#define FIELDS_A_SECOND 50UL
#define SECONDS 60UL
#define TICK_FRAMES_Q (5UL * PACE_Q)      /* speed 1: 5 fields between ticks, in quarter fields */
#define CATCH_UP 3UL

int main(void)
{
    static const int speeds[3] = {1, 2, 4};
    static const unsigned long want[3] = {600UL, 1200UL, 2400UL};
    int i, bad = 0;
    for (i = 0; i < 3; i++) {
        unsigned long f, next = 0, ticks = 0;
        for (f = 0; f < FIELDS_A_SECOND * SECONDS; f++)
            if (pace_due(f * PACE_Q, &next, TICK_FRAMES_Q, speeds[i], CATCH_UP))
                ticks++;
        printf("speed %d: %lu ticks in %lu s (want %lu)\n", speeds[i], ticks, SECONDS, want[i]);
        if (ticks != want[i])
            bad++;
    }
    /* A resume (war_resume_clock) or a pause sets the clock with pace_after: the first tick comes one interval (5 fields)
       after the field, and the next 12 pictures give 2 ticks. Set in fields instead of quarter fields, the clock was behind
       and gave 7 in those 12 pictures (a burst of ticks after each resume). */
    {
        static const unsigned long at[2] = {100UL, 600UL};
        int k;
        for (k = 0; k < 2; k++) {
            unsigned long f, next = pace_after(at[k], TICK_FRAMES_Q), ticks = 0, first = 0;
            for (f = 1; f <= 12; f++)
                if (pace_due((at[k] + f) * PACE_Q, &next, TICK_FRAMES_Q, 1, CATCH_UP)) {
                    ticks++;
                    if (!first) first = f;
                }
            printf("resume at field %lu: first tick at picture %lu, %lu ticks in 12 pictures (want 5 and 2)\n",
                   at[k], first, ticks);
            if (first != 5UL || ticks != 2UL)
                bad++;
        }
    }
    if (bad) {
        printf("pace: %d checks wrong\n", bad);
        return 1;
    }
    printf("pace: the ticks match the speed labels\n");
    return 0;
}
