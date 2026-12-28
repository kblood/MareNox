/* Bootable PAL sound timing disk. CIA-A runs at one tenth of the A500 CPU. */
#include "music.h"
#include "sound_frames.h"

#define CUSTOM(reg) (*(volatile unsigned short *)(0xdff000UL + (reg)))
#define CIA_TA_LO (*(volatile unsigned char *)0xbfe401UL)
#define CIA_TA_HI (*(volatile unsigned char *)0xbfe501UL)
#define CIA_CRA (*(volatile unsigned char *)0xbfee01UL)
#define REPORT_WORDS 5

volatile unsigned short told[10 + REPORT_WORDS * SND_TUNE_COUNT];

static unsigned short now(void)
{
    unsigned int hi, lo, again;
    do {
        hi = CIA_TA_HI;
        lo = CIA_TA_LO;
        again = CIA_TA_HI;
    } while (hi != again);
    return (unsigned short)((hi << 8) | lo);
}

static unsigned int line(void)
{
    unsigned int high, low, again;
    do {
        high = CUSTOM(0x004) & 1;
        low = CUSTOM(0x006) >> 8;
        again = CUSTOM(0x004) & 1;
    } while (again != high);
    return (high << 8) | low;
}

static void vblank(void)
{
    while (line() == 1) {}
    while (line() != 1) {}
}

int main(void)
{
    unsigned int i, t, frame, fx = 0;
    CUSTOM(0x09a) = 0x7fff;
    CUSTOM(0x096) = 0x7fff;
    CIA_CRA = 0;
    CIA_TA_LO = 0xff;
    CIA_TA_HI = 0xff;
    CIA_CRA = 0x11;
    for (i = 0; i < 8; ++i) told[i] = (unsigned short)((i * 0x1b35) ^ 0x4a7d);
    {
        unsigned short start = now();
        /* DBRA takes 10 cycles when taken, plus the 14-cycle exit. */
        __asm__ __volatile__("move.w #999,%%d0\n1: dbra %%d0,1b" : : : "d0", "cc", "memory");
        told[9 + REPORT_WORDS * SND_TUNE_COUNT] = (unsigned short)(start - now());
    }
    for (t = 0; t < SND_TUNE_COUNT; ++t) {
        unsigned long total = 0;
        unsigned int next_fx = 0;
        unsigned short worst = 0;
        snd_start();
        snd_tune((unsigned char)t);
        for (frame = 0; frame < sound_frames[t]; ++frame) {
            unsigned short start, count;
            vblank();
            if (frame == next_fx) {
                next_fx += 37;
                snd_effect((unsigned char)fx);
                if (++fx == SND_FX_COUNT) fx = 0;
            }
            start = now();
            snd_vblank();
            count = (unsigned short)(start - now());
            total += count;
            if (count > worst) worst = count;
        }
        snd_stop();
        i = 9 + REPORT_WORDS * t;
        told[i] = (unsigned short)t;
        told[i + 1] = (unsigned short)frame;
        told[i + 2] = (unsigned short)(total >> 16);
        told[i + 3] = (unsigned short)total;
        told[i + 4] = worst;
    }
    told[8] = 1;
    for (;;) {}
}
