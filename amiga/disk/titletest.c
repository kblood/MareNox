/* The title's load on the Amiga (make.py title, titletest.adf): the six files the title needs, loaded in the order the game loads
   them (game/main.c load_all) through the track reader, timed by the E-clock. Two passes: first with the motor off after each
   read (the policy before the motor was kept on, nox_motor_each_read), then with it kept on (the game's). The numbers go into
   the registers (D0 to D7, A0 to A6), and the order "picture end 99" prints them, as loadtest.c's do. Times are centiseconds,
   two to a register (high word first). The registers:
     0        the files that loaded in pass 1 (low word) and in pass 2 (high word); 6 each when all did
     1 + 5p   for pass p (0 or 1): the whole pass, then the reader (total) in one register; the motor's spin-ups and the seeks
              in the next; the DMA reads and the decodes in the next; the reads and the tries (counts) in the next;
              the unpacker's time in the last
   A7, the stack, is printed too. Then word 8 is 1 and the program stops. */
#include "../bench/tell.h"
#include "floppy_hw.h"
#include "loader.h"

#define FILES 6
#define PASSES 2
#define DEST_BYTES 16384UL           /* the largest of the six is 12270 bytes (words) */
#define CS 7094UL                    /* E-clock counts in a centisecond */

static nox_u8 dest[DEST_BYTES];
static unsigned long regs[15];
static const char *const names[FILES] = { "font", "words", "palette", "logo-palette", "pic-00", "logo" };

static unsigned long pack2(unsigned long hi, unsigned long lo)
{
    return ((hi & 0xFFFFUL) << 16) | (lo & 0xFFFFUL);
}

int main(void)
{
    unsigned long p, k, size, t0, t1, unpack_clocks, loaded, before[NOX_T_COUNT], base;
    int status;

    tell_start();
    for (p = 0; p < PASSES; p++) {
        nox_load_use(nox_floppy_track);          /* each pass starts cold (no track kept from the last), as at power on */
        nox_motor_each_read = (p == 0);
        for (k = 0; k < NOX_T_COUNT; k++)
            before[k] = nox_time[k];
        unpack_clocks = 0;
        loaded = 0;
        t0 = tell_clock();
        for (k = 0; k < FILES; k++) {
            unsigned long f0 = tell_clock(), reader0 = nox_time[NOX_T_READER];
            status = nox_file_size(names[k], &size);
            if (status == NOX_LOAD_OK)
                status = nox_file_load(names[k], dest, DEST_BYTES, &size);
            t1 = tell_clock();
            unpack_clocks += (t1 - f0) - (nox_time[NOX_T_READER] - reader0);
            if (status == NOX_LOAD_OK)
                loaded++;
        }
        t1 = tell_clock();
        base = 1 + 5 * p;
        regs[0] = p == 0 ? loaded : regs[0] | (loaded << 16);
        regs[base] = pack2((t1 - t0) / CS, (nox_time[NOX_T_READER] - before[NOX_T_READER]) / CS);
        regs[base + 1] = pack2((nox_time[NOX_T_SPIN] - before[NOX_T_SPIN]) / CS,
                               (nox_time[NOX_T_SEEK] - before[NOX_T_SEEK]) / CS);
        regs[base + 2] = pack2((nox_time[NOX_T_DMA] - before[NOX_T_DMA]) / CS,
                               (nox_time[NOX_T_DECODE] - before[NOX_T_DECODE]) / CS);
        regs[base + 3] = pack2(nox_time[NOX_T_READS] - before[NOX_T_READS], nox_time[NOX_T_TRIES] - before[NOX_T_TRIES]);
        regs[base + 4] = unpack_clocks / CS;
    }
    nox_motor_each_read = 0;
    nox_floppy_idle();
    told[TELL_DONE] = 1;
    {
        register unsigned long *q __asm__("a0") = regs;
        __asm__ volatile("movem.l (%0),%%d0-%%d7/%%a0-%%a6" : : "a"(q) : "memory",
                         "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a1", "a2", "a3", "a4", "a5", "a6");
    }
    for (;;)
        ;
    return 0;
}
