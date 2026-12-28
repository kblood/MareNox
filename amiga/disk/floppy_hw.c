/* The Amiga's floppy in DF0, without the operating system: the drive by CIA-B, the MFM read by the disk DMA (the buffer must be
   in chip memory: the program is, its bss is). The loader's reader is nox_floppy_track. Plain C89 with volatile registers.
   Nothing here is used by the PC tests. The interrupts and the DMA of the system must be off before the first read
   (the program does INTENA and DMACON = $7FFF); this file leaves the drive off (motor and select) after each read.

   The registers: CIA-A PRA ($BFE001) reads DSKRDY (bit 5), DSKTRACK0 (bit 4), all active low. CIA-B PRB ($BFD100) writes
   DSKMOTOR (bit 7, active low), DSKSEL0 (bit 3, active low), DSKSIDE (bit 2, 0 for the upper head), DSKDIR (bit 1, 1 towards
   track 0), DSKSTEP (bit 0, a pulse low then high). CIA-B DDRB ($BFD300) = $FF makes those bits outputs. */
#include <stddef.h>
#include "floppy.h"
#include "floppy_hw.h"
#include "loader.h"

#define CIAA_PRA (*(volatile unsigned char *)0xBFE001UL)
#define CIAB_PRB (*(volatile unsigned char *)0xBFD100UL)
#define CIAB_DDRB (*(volatile unsigned char *)0xBFD300UL)
#define CUSTOM(off) (*(volatile unsigned short *)(0xDFF000UL + (off)))

#define REG_DMACON 0x096
#define REG_INTREQ 0x09C
#define REG_INTREQR 0x01E
#define REG_ADKCON 0x09E
#define REG_DSKPTH 0x020
#define REG_DSKPTL 0x022
#define REG_DSKLEN 0x024
#define REG_DSKSYNC 0x07E

#define PRB_MOTOR 0x80
#define PRB_SEL0 0x08
#define PRB_SIDE 0x04
#define PRB_DIR 0x02
#define PRB_STEP 0x01
#define PRA_RDY 0x20
#define PRA_TRACK0 0x10

#define INT_DSKBLK 0x0002
#define DMA_EN 0x0200
#define DSK_EN 0x0010
#define ADK_SET 0x8000
#define ADK_MFMPREC 0x0100
#define ADK_WORDSYNC 0x0400
#define TRACK_WORDS 0x1900          /* 6400 words: one raw track */
#define MAX_CYL 85
#define TRIES 4

static unsigned char prb = 0xFF;    /* what the CIA-B port is set to: all high (motor off, not selected) */
static unsigned long head_cyl = 0xFFFFUL;
static unsigned char raw[NOX_RAW_BYTES];

/* A delay of about ms milliseconds: the loop is slow on every Amiga, so this is at least that long. */
static void delay_ms(unsigned long ms)
{
    volatile unsigned long i;
    unsigned long n;
    for (n = 0; n < ms; n++)
        for (i = 0; i < 1200UL; i++)
            ;
}

static void port(unsigned char v)
{
    prb = v;
    CIAB_PRB = v;
}

static int ready(void)
{
    unsigned long wait;
    for (wait = 0; wait < 2000; wait++) {
        if ((CIAA_PRA & PRA_RDY) == 0)
            return 1;
        delay_ms(1);
    }
    return 0;
}

static void step(void)
{
    port(prb & (unsigned char)~PRB_STEP);
    delay_ms(4);
    port(prb | PRB_STEP);
    delay_ms(4);
}

/* Moves the head to cylinder cyl. The head's place is unknown at first: then it goes back to track 0 (and must find it).
   Returns 0, or -1 when track 0 is not found. */
static int seek(unsigned long cyl)
{
    unsigned long n;
    if (head_cyl == cyl)
        return 0;
    if (head_cyl == 0xFFFFUL) {
        port(prb | PRB_DIR);                                  /* outwards, towards track 0 */
        for (n = 0; n < MAX_CYL + 5; n++) {
            if ((CIAA_PRA & PRA_TRACK0) == 0)
                break;
            step();
        }
        if ((CIAA_PRA & PRA_TRACK0) != 0)
            return -1;
        head_cyl = 0;
    }
    if (head_cyl > cyl) {
        port(prb | PRB_DIR);                                  /* outwards */
        for (n = cyl; n < head_cyl; n++)
            step();
    } else {
        port(prb & (unsigned char)~PRB_DIR);                  /* inwards */
        for (n = head_cyl; n < cyl; n++)
            step();
    }
    head_cyl = cyl;
    delay_ms(15);                                             /* the head settles */
    return 0;
}

/* One read of the raw track by the disk DMA: the DMA starts at the first sync word and reads one track's words. */
static int dma_read(void)
{
    unsigned long n, pointer = (unsigned long)(size_t)raw;
    CUSTOM(REG_DMACON) = DSK_EN;                              /* the disk DMA off (bit 15 clear) */
    CUSTOM(REG_ADKCON) = ADK_SET | ADK_MFMPREC | ADK_WORDSYNC;
    CUSTOM(REG_DSKSYNC) = 0x4489;
    CUSTOM(REG_DSKPTH) = (unsigned short)(pointer >> 16);
    CUSTOM(REG_DSKPTL) = (unsigned short)pointer;
    CUSTOM(REG_INTREQ) = INT_DSKBLK;                          /* clear the request */
    CUSTOM(REG_DMACON) = ADK_SET | DMA_EN | DSK_EN;
    CUSTOM(REG_DSKLEN) = 0x4000;                              /* read, not started */
    CUSTOM(REG_DSKLEN) = 0x8000 | TRACK_WORDS;                /* start: written twice */
    CUSTOM(REG_DSKLEN) = 0x8000 | TRACK_WORDS;
    for (n = 0; n < 1000; n++) {                              /* about 400 ms at most (a track is 200 ms) */
        if (CUSTOM(REG_INTREQR) & INT_DSKBLK)
            break;
        delay_ms(1);
    }
    CUSTOM(REG_DSKLEN) = 0x4000;
    CUSTOM(REG_DMACON) = DSK_EN;
    return (CUSTOM(REG_INTREQR) & INT_DSKBLK) ? 0 : -1;
}

static void motor(int on)
{
    if (on)
        port(prb & (unsigned char)~(PRB_MOTOR | PRB_SEL0));
    else
        port(prb | PRB_MOTOR | PRB_SEL0);
}

/* The reader for the loader: track t (cylinder t / 2, head t % 2) decoded into out. The drive is switched on for the call
   and off after it. Returns 0 when all eleven sectors are good, -1 otherwise. */
int nox_floppy_track(unsigned long track, unsigned char *out)
{
    unsigned long cyl = track / 2;
    int try, good = 0;

    CIAB_DDRB = 0xFF;
    motor(1);
    if (!ready()) {
        motor(0);
        return -1;
    }
    delay_ms(300);                                            /* the motor is at speed */
    for (try = 0; try < TRIES && good != 11; try++) {
        if (seek(cyl) != 0)
            break;
        /* the head: 0 is the lower one, which is DSKSIDE = 1 */
        if (track & 1)
            port(prb & (unsigned char)~PRB_SIDE);
        else
            port(prb | PRB_SIDE);
        delay_ms(2);
        if (dma_read() == 0)
            good = nox_floppy_decode(raw, track, out);
    }
    motor(0);
    return good == 11 ? 0 : -1;
}
