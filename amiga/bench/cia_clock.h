/* The time from CIA-A's two timers: timer A counts the E clock down and wraps every 65536 counts (92 ms), timer B counts those
   wraps, so the two together count 32 bits. CIA_TA_LO, CIA_TA_HI, CIA_TB_LO and CIA_TB_HI are the four registers, defined by
   whoever includes this file (tell.c: the machine; clock_test.c: a model of it). Plain C89.

   The counters run while they are read, a byte at a time. So a reading counts only when
     - timer A's high byte is the same before and after its low byte: else the low byte wrapped between the two, and the time
       was 256 counts ahead (one reading in some hundreds). The next reading was then EARLIER, the difference of the two about
       four thousand million, and a wait for the disk gave up at once: "the game could not be saved" on an A1200;
     - timer B is the same before and after timer A, and timer A did not wrap just now: timer B may follow some counts late. */
#ifndef AMIGA_CIA_CLOCK_H
#define AMIGA_CIA_CLOCK_H

#define CIA_SETTLE 0xFFF0u            /* timer A at or above this has just wrapped: 16 counts, 23 us */

static unsigned long cia_clock(void)
{
    unsigned int a_high, a_low, a_again, b_high, b_low, b_high2, b_low2, a;
    do {
        b_high = CIA_TB_HI;
        b_low = CIA_TB_LO;
        a_high = CIA_TA_HI;
        a_low = CIA_TA_LO;
        a_again = CIA_TA_HI;
        b_high2 = CIA_TB_HI;
        b_low2 = CIA_TB_LO;
        a = (a_high << 8) | a_low;
    } while (a_high != a_again || b_high != b_high2 || b_low != b_low2 || a >= CIA_SETTLE);
    return ((unsigned long)(0xFFFFu - ((b_high << 8) | b_low)) << 16) | (0xFFFFu - a);
}

#endif
