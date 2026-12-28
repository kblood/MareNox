/* The Amiga side of the bench: the told words, the timer and printf. Plain C89 apart from the inline assembly of tell_hold. */
#include <stdarg.h>
#include "../../core/nox.h"
#include "tell.h"

nox_u16 told[TELL_WORDS] = { TELL_MARK(0), TELL_MARK(1), TELL_MARK(2), TELL_MARK(3),
                             TELL_MARK(4), TELL_MARK(5), TELL_MARK(6), TELL_MARK(7) };

/* CIA-A: the registers of the 8520 at 0xBFE001 come in steps of 0x100; timer A is register 4 and 5, its control A is E. */
#define CIA_TA_LO (*(volatile unsigned char *)0xBFE401)
#define CIA_TA_HI (*(volatile unsigned char *)0xBFE501)
#define CIA_CRA (*(volatile unsigned char *)0xBFEE01)
#define CUSTOM_INTENA (*(volatile unsigned short *)0xDFF09A)
#define CUSTOM_DMACON (*(volatile unsigned short *)0xDFF096)

static unsigned long spent;   /* timer counts in nox_tick */

static unsigned int count(void)
{
    unsigned int lo = CIA_TA_LO;   /* reading the low byte holds the high byte still */
    unsigned int hi = CIA_TA_HI;
    return (hi << 8) | lo;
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
    spent = 0;
}

void amiga_tick(void)
{
    unsigned int before = count();
    nox_tick();
    spent += (before - count()) & 0xFFFF;   /* the counter counts down */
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
