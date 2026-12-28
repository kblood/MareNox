/* The Amiga side of the bench: the told words, the timer and printf. Plain C89 apart from the inline assembly of tell_hold. */
#include <stdarg.h>
#include "../../core/nox.h"
#include "tell.h"

/* The marks are written at run time, not in the image: the operating system's disk buffers hold the bytes of the disk, and a
   test that looks for the marks in memory would find a copy there first (the first run did: the copy never changed). */
nox_u16 told[TELL_WORDS];

/* CIA-A: the registers of the 8520 at 0xBFE001 come in steps of 0x100; timer A is register 4 and 5, its control A is E. */
#define CIA_TA_LO (*(volatile unsigned char *)0xBFE401)
#define CIA_TA_HI (*(volatile unsigned char *)0xBFE501)
#define CIA_TB_LO (*(volatile unsigned char *)0xBFE601)
#define CIA_TB_HI (*(volatile unsigned char *)0xBFE701)
#define CIA_CRA (*(volatile unsigned char *)0xBFEE01)
#define CIA_CRB (*(volatile unsigned char *)0xBFEF01)
#define CUSTOM_INTENA (*(volatile unsigned short *)0xDFF09A)
#define CUSTOM_DMACON (*(volatile unsigned short *)0xDFF096)

static unsigned long spent;   /* E-clock counts in nox_tick, all of them (a tick may be longer than one wrap of timer A) */

/* Timer A counts the E clock and wraps every 65536 counts (92 ms); timer B counts those wraps (CRB: count timer A's
   underflows), so timer B and timer A together count 32 bits. The two are read again if timer B moved between the reads. */
static unsigned long now(void)
{
    unsigned int lo, hi, a, b1, b2;
    do {
        lo = CIA_TB_LO;
        hi = CIA_TB_HI;
        b1 = (hi << 8) | lo;
        lo = CIA_TA_LO;
        hi = CIA_TA_HI;
        a = (hi << 8) | lo;
        lo = CIA_TB_LO;
        hi = CIA_TB_HI;
        b2 = (hi << 8) | lo;
    } while (b1 != b2);
    return ((unsigned long)(0xFFFFu - b1) << 16) | (0xFFFFu - a);
}

/* Timer A alone, for short parts of a picture: the count since the start of the timer, 16 bits (it wraps every 92 ms, so a
   part shorter than that is right when the wrap is taken off the difference: (later - earlier) & 0xFFFF). */
unsigned int tell_clock16(void)
{
    /* The two bytes are read as hi, lo, hi again: when the low byte wraps between the reads, the high byte is read again
       (a read that mixes the old high byte with the new low one is 256 counts back, and a short part would count a wrap). */
    unsigned int hi, lo, again;
    do {
        hi = CIA_TA_HI;
        lo = CIA_TA_LO;
        again = CIA_TA_HI;
    } while (hi != again);
    return 0xFFFFu - ((hi << 8) | lo);
}

void tell_start(void)
{
    CUSTOM_INTENA = 0x7FFF;        /* no interrupts: the operating system must not take a share */
    CUSTOM_DMACON = 0x7FFF;        /* no DMA: no stolen cycles */
    CIA_CRA = 0x00;                /* stopped */
    CIA_TA_LO = 0xFF;
    CIA_TA_HI = 0xFF;
    CIA_CRA = 0x10;                /* load the counter from the latch */
    CIA_CRA = 0x01;                /* start: continuous, counting the E clock */
    CIA_CRB = 0x00;                /* stopped */
    CIA_TB_LO = 0xFF;
    CIA_TB_HI = 0xFF;
    CIA_CRB = 0x50;                /* load; the input is timer A's underflows (bits 6..5 = 10) */
    CIA_CRB = 0x41;                /* start */
    spent = 0;
    {
        int i;
        for (i = 0; i < 8; i++)
            told[i] = TELL_MARK(i);
    }
}

void amiga_tick(void)
{
    unsigned long before = now();
    nox_tick();
    spent += now() - before;       /* unsigned: correct across any wrap of the 32 bits too */
    told[TELL_TICKS]++;
}

void tell_done(void)
{
    told[TELL_TIME] = (nox_u16)(spent >> 16);
    told[TELL_TIME + 1] = (nox_u16)(spent & 0xFFFF);
    told[TELL_DONE] = 1;
}

void tell_hold(void)
{
    __asm__ __volatile__("move.l %0,%%d0" : : "g"(spent) : "d0");
}

/* printf for the bench: only %d, %u and %x with ints, which the bench uses. Each number goes into the told words. */
int tell_printf(const char *fmt, ...)
{
    va_list ap;
    const char *p;

    va_start(ap, fmt);
    for (p = fmt; *p; p++) {
        if (*p != '%')
            continue;
        p++;
        while (*p == '0' || *p == 'l' || (*p >= '1' && *p <= '9'))
            p++;
        if (*p == 'd' || *p == 'u' || *p == 'x') {
            int v = va_arg(ap, int);
            if (TELL_FIRST + told[TELL_COUNT] < TELL_WORDS)
                told[TELL_FIRST + told[TELL_COUNT]++] = (nox_u16)v;
        }
    }
    va_end(ap);
    return 0;
}
