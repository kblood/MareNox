/* The Amiga's floppy in DF0, without the operating system: the drive by CIA-B, the MFM read by the disk DMA (the buffer must be
   in chip memory: the program is, its bss is). The loader's reader is nox_floppy_track. Plain C89 with volatile registers.
   Nothing here is used by the PC tests. The interrupts and the DMA of the system must be off before the first read
   (the program does INTENA and DMACON = $7FFF). The motor stays on from one read to the next (a spin-up is about a second
   on a 68000, so a load of many tracks paid it for each track); nox_floppy_idle turns it off (dk_load does, after each file).

   The registers: CIA-A PRA ($BFE001) reads DSKRDY (bit 5), DSKTRACK0 (bit 4), all active low. CIA-B PRB ($BFD100) writes
   DSKMOTOR (bit 7, active low), DSKSEL0 (bit 3, active low), DSKSIDE (bit 2, 0 for the upper head), DSKDIR (bit 1, 1 towards
   track 0), DSKSTEP (bit 0, a pulse low then high). CIA-B DDRB ($BFD300) = $FF makes those bits outputs. */
#include <stddef.h>
#include "floppy.h"
#include "floppy_hw.h"
#include "loader.h"
#include "save.h"
#ifdef NOX_NO_CLOCK                 /* the 512 KB test ROM has no timer of its tell.c: the times are 0 there */
#define tell_clock() 0UL
#else
#include "../bench/tell.h"
#endif

#define D_READY 0          /* 1 when the drive was ready */
#define D_SEEK 1           /* 1 when the head found its track */
#define D_TRIES 2          /* how many reads were made */
#define D_DSKBLK 3         /* 1 when the last DMA finished (DSKBLK) */
#define D_SYNCS 4          /* sync pairs in the last raw track */
#define D_GOOD 5           /* sectors good in the last decode */
#define D_FIRST 6          /* word index of the first sync pair, then the raw words from it: 6 .. 6 + 7 */
#define D_PRA 23           /* CIA-A port A when the last read ended */

#define CIAA_PRA (*(volatile unsigned char *)0xBFE001UL)
#define CIAB_PRB (*(volatile unsigned char *)0xBFD100UL)
#define CIAB_DDRB (*(volatile unsigned char *)0xBFD300UL)
#define CIAB_ICR (*(volatile unsigned char *)0xBFDD00UL)
#define CUSTOM(off) (*(volatile unsigned short *)(0xDFF000UL + (off)))

#define REG_VHPOSR 0x006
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
#define PRA_PROTECT 0x08
#define PRA_CHANGE 0x04
#define CIA_INDEX 0x10

#define INT_DSKBLK 0x0002
#define DMA_EN 0x0200
#define DSK_EN 0x0010
#define ADK_SET 0x8000
#define ADK_FAST 0x0100             /* ADKCON bit 8: the fast disk clock (the 2 us bit cell); MFM precomp is bit 12 */
#define ADK_WORDSYNC 0x0400
#define TRACK_WORDS 0x1900          /* 6400 words: one raw track */
#define MAX_CYL 85
#define TRIES 4

static unsigned char prb = 0xFF;    /* what the CIA-B port is set to: all high (motor off, not selected) */
static unsigned long head_cyl = 0xFFFFUL;
/* The raw track is words: the DMA needs an even address, and a byte array has none. */
static unsigned short raw_words[NOX_RAW_BYTES / 2];
static unsigned char *raw = (unsigned char *)raw_words;

/* The reader's time (see floppy_hw.h): the E-clock counts, all reads added up. */
unsigned long nox_time[NOX_T_COUNT];

/* What the last read did, for the tests: the stage of each part (see the D_ names) and the raw words after the first sync. */
unsigned short nox_diag[NOX_DIAG];

/* A delay of at least ms milliseconds, counted in the beam's lines (64 us each), so it is as long on every Amiga. (It was a
   loop of 1200 turns a millisecond, which took 13 ms on a 68000: a spin-up of 4 s, and 0.1 s a step of the head.) */
static void delay_ms(unsigned long ms)
{
    unsigned long n;
    unsigned short line;
    for (n = 16 * ms + 1; n > 0; n--) {
        line = CUSTOM(REG_VHPOSR) & 0xFF00;
        while ((CUSTOM(REG_VHPOSR) & 0xFF00) == line)
            ;
    }
}

static void port(unsigned char v)
{
    prb = v;
    CIAB_PRB = v;
}

static int ready(void)
{
    unsigned long wait;
    for (wait = 0; wait < 1000; wait++) {
        if ((CIAA_PRA & PRA_RDY) == 0)
            return 1;
        delay_ms(1);
    }
    return 0;
}

static void step(void)
{
    port(prb & (unsigned char)~PRB_STEP);
    port(prb | PRB_STEP);
    delay_ms(4);                                              /* 3 ms from step to step is the drive's least */
}

/* The way the next steps go: PRB_DIR for outwards, towards track 0, else 0. A head that turns needs 18 ms. */
static void direction(unsigned char dir)
{
    if ((prb & PRB_DIR) != dir) {
        port((unsigned char)((prb & ~PRB_DIR) | dir));
        delay_ms(20);
    }
}

/* Moves the head to cylinder cyl. The head's place is unknown at first: then it goes back to track 0 (and must find it).
   Returns 0, or -1 when track 0 is not found. */
static int seek(unsigned long cyl, int guard)
{
    unsigned long n;
    if (guard && !(CIAA_PRA & PRA_CHANGE))
        return -1;
    if (head_cyl == cyl)
        return 0;
    if (head_cyl == 0xFFFFUL) {
        direction(PRB_DIR);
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
        direction(PRB_DIR);
        for (n = cyl; n < head_cyl; n++) {
            if (guard && !(CIAA_PRA & PRA_CHANGE)) goto changed;
            step();
        }
    } else {
        direction(0);
        for (n = head_cyl; n < cyl; n++) {
            if (guard && !(CIAA_PRA & PRA_CHANGE)) goto changed;
            step();
        }
    }
    head_cyl = cyl;
    delay_ms(15);                                             /* the head settles */
    if (!guard || (CIAA_PRA & PRA_CHANGE))
        return 0;
changed:
    head_cyl = 0xFFFFUL;
    return -1;
}

void (*nox_floppy_poll)(void);        /* called about each millisecond while the DMA reads a track (0: nothing) */

/* One read of the raw track by the disk DMA: the DMA starts at the first sync word and reads one track's words. */
static int dma_read(void)
{
    unsigned long n, pointer = (unsigned long)(size_t)raw;
    CUSTOM(REG_DMACON) = DSK_EN;                              /* the disk DMA off (bit 15 clear) */
    CUSTOM(REG_ADKCON) = ADK_SET | ADK_FAST | ADK_WORDSYNC;
    CUSTOM(REG_DSKSYNC) = 0x4489;
    CUSTOM(REG_DSKPTH) = (unsigned short)(pointer >> 16);
    CUSTOM(REG_DSKPTL) = (unsigned short)pointer;
    CUSTOM(REG_INTREQ) = INT_DSKBLK;                          /* clear the request */
    CUSTOM(REG_DMACON) = ADK_SET | DMA_EN | DSK_EN;
    CUSTOM(REG_DSKLEN) = 0x4000;                              /* read, not started */
    CUSTOM(REG_DSKLEN) = 0x8000 | TRACK_WORDS;                /* start: written twice */
    CUSTOM(REG_DSKLEN) = 0x8000 | TRACK_WORDS;
    for (n = 0; n < 500; n++) {                               /* a turn of the disk is 200 ms, a read a little more */
        if (CUSTOM(REG_INTREQR) & INT_DSKBLK)
            break;
        if (nox_floppy_poll)
            nox_floppy_poll();                                /* the game looks at the mouse and the keys meanwhile */
        delay_ms(1);
    }
    CUSTOM(REG_DSKLEN) = 0x4000;
    CUSTOM(REG_DMACON) = DSK_EN;
    return (CUSTOM(REG_INTREQR) & INT_DSKBLK) ? 0 : -1;
}

/* Counts the sync pairs in the raw track and keeps the first one's place. */
static void look_at_syncs(void)
{
    unsigned long w, count = 0, first = 0xFFFF, k;
    for (w = 0; w + 1 < NOX_RAW_BYTES / 2; w++) {
        if (raw_words[w] == 0x4489 && raw_words[w + 1] == 0x4489) {
            if (count == 0)
                first = w;
            count++;
        }
    }
    nox_diag[D_SYNCS] = (unsigned short)count;
    nox_diag[D_FIRST] = (unsigned short)first;
    for (k = 0; k < 8; k++)
        nox_diag[D_FIRST + 1 + k] = first + k < NOX_RAW_BYTES / 2 ? raw_words[first + k] : 0;
}

/* The first sector's parts, for the test (the registers of loadtest.c): what the sector holds at its first sync, as longs.
   out[0] the info (decoded), 1 and 2 the header checksum (raw odd and even), 3 and 4 the data checksum (raw), 5 and 6 the data's
   first two raw longs (odd, even), 7 and 8 the first two data longs (decoded), 9 the XOR of the 128 data longs (decoded),
   10 the data checksum (decoded), 11 the header checksum (decoded), 12 the label's XOR (decoded), 13 the first sync's word
   index, 14 the sync pairs found. */
#define NOX_LOOK 15
static unsigned long get_long(const unsigned char *q)
{
    return ((unsigned long)q[0] << 24) | ((unsigned long)q[1] << 16) | ((unsigned long)q[2] << 8) | q[3];
}

static unsigned long dec(const unsigned char *odd, const unsigned char *even)
{
    return ((get_long(odd) & 0x55555555UL) << 1) | (get_long(even) & 0x55555555UL);
}

void nox_floppy_look(unsigned long *out)
{
    unsigned long first, i, sum = 0, label = 0, value;
    const unsigned char *p;
    int k;

    look_at_syncs();
    first = nox_diag[D_FIRST];
    p = raw + 2 * first + 4;
    for (k = 0; k < NOX_LOOK; k++)
        out[k] = 0;
    if (first + 300 >= NOX_RAW_BYTES / 2)
        return;
    out[0] = dec(p, p + 4);
    out[1] = get_long(p + 40);
    out[2] = get_long(p + 44);
    out[3] = get_long(p + 48);
    out[4] = get_long(p + 52);
    out[5] = get_long(p + 56);
    out[6] = get_long(p + 568);
    out[7] = dec(p + 56, p + 568);
    out[8] = dec(p + 60, p + 572);
    for (i = 0; i < 128; i++) {
        value = dec(p + 56 + 4 * i, p + 568 + 4 * i);
        sum ^= value;
    }
    out[9] = sum;
    out[10] = dec(p + 48, p + 52);
    out[11] = dec(p + 40, p + 44);
    for (k = 0; k < 4; k++)
        label ^= dec(p + 8 + 4 * k, p + 24 + 4 * k);
    out[12] = label;
    out[13] = first;
    out[14] = nox_diag[D_SYNCS];
}

static int motor_running;            /* 1 from a read's spin-up until nox_floppy_idle */
int nox_motor_each_read;             /* for the title test: 1 turns the motor off after each read (the first version's policy) */

static void motor(int on)
{
    if (on)
        port(prb & (unsigned char)~(PRB_MOTOR | PRB_SEL0));
    else
        port(prb | PRB_MOTOR | PRB_SEL0);
}

void nox_floppy_idle(void)
{
    motor(0);
    motor_running = 0;
}

void nox_floppy_spinning(void)
{
    motor_running = 1;
}

/* The reader for the loader: track t (cylinder t / 2, head t % 2) decoded into out. The drive is switched on for the call
   and off after it. Returns 0 when all eleven sectors are good, -1 otherwise. */
static int read_track(unsigned long track, unsigned char *out, unsigned char *got, int guard)
{
    unsigned long cyl = track / 2;
    int try, s, good = 0;
    unsigned long t0, start = tell_clock();

    for (s = 0; s < NOX_SECTORS; s++)
        got[s] = 0;
    nox_time[NOX_T_READS]++;

    CIAB_DDRB = 0xFF;
    motor(1);
    nox_diag[D_READY] = (unsigned short)ready();
    nox_diag[D_TRIES] = 0;
    if (!nox_diag[D_READY]) {
        nox_floppy_idle();
        nox_diag[D_PRA] = CIAA_PRA;
        nox_time[NOX_T_READER] += tell_clock() - start;
        return -1;
    }
    if (!motor_running) {
        t0 = tell_clock();
        delay_ms(500);                                        /* at speed, also in a drive that always says it is ready */
        nox_time[NOX_T_SPIN] += tell_clock() - t0;
        motor_running = 1;
    }
    for (try = 0; try < TRIES && good != NOX_SECTORS; try++) {
        t0 = tell_clock();
        nox_diag[D_SEEK] = (unsigned short)(seek(cyl, guard) == 0);
        nox_time[NOX_T_SEEK] += tell_clock() - t0;
        if (!nox_diag[D_SEEK])
            break;
        /* the head: 0 is the lower one, which is DSKSIDE = 1 */
        if (track & 1)
            port(prb & (unsigned char)~PRB_SIDE);
        else
            port(prb | PRB_SIDE);
        delay_ms(2);
        nox_diag[D_TRIES]++;
        nox_time[NOX_T_TRIES]++;
        t0 = tell_clock();
        nox_diag[D_DSKBLK] = (unsigned short)(dma_read() == 0);
        nox_time[NOX_T_DMA] += tell_clock() - t0;
        if (nox_diag[D_DSKBLK]) {
            t0 = tell_clock();
            good = nox_floppy_decode(raw, track, out, got);
            nox_time[NOX_T_DECODE] += tell_clock() - t0;
            nox_diag[D_GOOD] = (unsigned short)good;
        }
    }
    nox_diag[D_PRA] = CIAA_PRA;
    nox_time[NOX_T_READER] += tell_clock() - start;
    if (nox_motor_each_read)
        nox_floppy_idle();
    return good == NOX_SECTORS ? 0 : -1;
}

int nox_floppy_track(unsigned long track, unsigned char *out)
{
    unsigned char got[NOX_SECTORS];
    return read_track(track, out, got, 0);
}

#ifdef NOX_SAVE_WRITE
int nox_floppy_save_read(unsigned long track, unsigned char *out, unsigned char *got)
{
    /* A step clears the drive's change latch only if a disk is in it. */
    CIAB_DDRB = 0xFF;
    motor(1);
    if (head_cyl == track / 2 && !(CIAA_PRA & PRA_CHANGE))
        head_cyl = 0xFFFFUL;
    (void)read_track(track, out, got, 0);
    if (!nox_diag[D_READY] || !(nox_diag[D_PRA] & PRA_CHANGE))
        return SAVE_NO_DISK;
    return SAVE_OK;
}

static int write_track(unsigned long track, const unsigned char *data, int second)
{
    unsigned long start, pointer = (unsigned long)(size_t)raw;
    int result = SAVE_IO;

    if (!(CIAA_PRA & PRA_CHANGE))
        return SAVE_NO_DISK;
    if (!(CIAA_PRA & PRA_PROTECT))
        return SAVE_PROTECTED;
    if (!motor_running || head_cyl != track / 2 ||
        (prb & PRB_SEL0) || !!(prb & PRB_SIDE) == (int)(track & 1))
        return SAVE_IO;

    nox_floppy_encode(raw_words, track, data, second);
    CUSTOM(REG_DSKLEN) = 0x4000;
    CUSTOM(REG_DMACON) = DSK_EN;
    CUSTOM(REG_ADKCON) = 0x7600;       /* clear precompensation and sync modes, leave audio alone */
    CUSTOM(REG_ADKCON) = 0xB100;       /* 140 ns MFM precomp on the inner cylinders, fast disk clock */
    CUSTOM(REG_DSKPTH) = (unsigned short)(pointer >> 16);
    CUSTOM(REG_DSKPTL) = (unsigned short)pointer;
    CUSTOM(REG_INTREQ) = INT_DSKBLK;
    CUSTOM(REG_DMACON) = ADK_SET | DMA_EN | DSK_EN;

    /* CIA-B FLAG is the index pulse. Start in one of the two gaps, with the replacement ahead of the old copy. */
    (void)CIAB_ICR;
    start = tell_clock();
    while (!(CIAB_ICR & CIA_INDEX))
        if (tell_clock() - start > 330000UL)       /* two turns of the disk and a little: one pulse may be missed */
            goto done;
    if (second) {
        start = tell_clock();
        while (tell_clock() - start < NOX_WRITE_SPLIT * 227UL / 10)
            ;
    }
    if (!(CIAA_PRA & PRA_CHANGE)) {
        result = SAVE_NO_DISK;
        goto done;
    }
    if (!(CIAA_PRA & PRA_PROTECT)) {
        result = SAVE_PROTECTED;
        goto done;
    }
    CUSTOM(REG_DSKLEN) = 0xC000 | NOX_WRITE_WORDS;
    CUSTOM(REG_DSKLEN) = 0xC000 | NOX_WRITE_WORDS;
    start = tell_clock();
    while (!(CUSTOM(REG_INTREQR) & INT_DSKBLK)) {
        if (!(CIAA_PRA & PRA_CHANGE)) {
            result = SAVE_NO_DISK;
            goto done;
        }
        if (tell_clock() - start > 350000UL)
            goto done;
        if (nox_floppy_poll)
            nox_floppy_poll();
        delay_ms(1);
    }
    result = SAVE_OK;
done:
    CUSTOM(REG_DSKLEN) = 0x4000;
    CUSTOM(REG_DMACON) = DSK_EN;
    CUSTOM(REG_ADKCON) = 0x7000;
    return result;
}

int nox_floppy_save_write(const unsigned char *data, int second)
{
    return write_track(SAVE_TRACK, data, second);
}

int nox_floppy_war_read(unsigned long track, unsigned char *out, unsigned char *got)
{
    if (!(CIAA_PRA & PRA_CHANGE)) return SAVE_NO_DISK;
    (void)read_track(track, out, got, 1);
    return nox_diag[D_READY] && (nox_diag[D_PRA] & PRA_CHANGE) ? SAVE_OK : SAVE_NO_DISK;
}

int nox_floppy_war_write(unsigned long track, const unsigned char *data)
{
    if (!(CIAA_PRA & PRA_CHANGE)) return SAVE_NO_DISK;
    if (!(CIAA_PRA & PRA_PROTECT)) return SAVE_PROTECTED;
    if (seek(track / 2, 1)) return SAVE_NO_DISK;
    if (track & 1)
        port(prb & (unsigned char)~PRB_SIDE);
    else
        port(prb | PRB_SIDE);
    delay_ms(2);
    return write_track(track, data, 0);
}
#endif
