/* The war's tick clock on the Amiga (war.c). A tick is due every TICK_FRAMES fields at speed 1; speed 2 halves that
   interval and speed 4 quarters it, so the player's labels (1x, 2x, 4x) hold. Times are in quarter fields: a field is
   PACE_Q units, and the intervals stay whole numbers (20, 10 and 5 quarter fields for 5, 2.5 and 1.25 fields).
   The caller keeps next (the time of the next tick) and passes the period of speed 1 in the same units. */
#ifndef AMIGA_GAME_PACE_H
#define AMIGA_GAME_PACE_H

#define PACE_Q 4UL                  /* quarter fields in a field */

/* The time of the next tick when the clock is set at field fields (a pause, or a resume): period later, in quarter fields.
   next is kept in quarter fields, so the field count must be multiplied by PACE_Q (a bare field count is a quarter of the time). */
static unsigned long pace_after(unsigned long fields, unsigned long period)
{
    return fields * PACE_Q + period;
}

/* 1 when a tick is due at now. When it is, next moves on by the interval (period / spd), or is brought back to catch_up
   intervals behind now when the game has fallen further behind. One tick per call, as before. */
static int pace_due(unsigned long now, unsigned long *next, unsigned long period, int spd, unsigned long catch_up)
{
    unsigned long interval;
    if (spd < 1 || now < *next)
        return 0;
    interval = period / (unsigned long)spd;
    *next += interval;
    if (now > *next + catch_up * interval)
        *next = now - catch_up * interval;
    return 1;
}

#endif
