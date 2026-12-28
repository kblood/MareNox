/* The loader's test on the Amiga: loads the four test files of testfiles.py from the disk in DF0 and writes, for each, four
   told words from word 13: the status (0 when it loaded), the size, and the sum of its bytes (high and low word). make.py
   loader checks the words against the PC's sums. Then word 8 is 1 and the program stops. */
#include "../bench/tell.h"
#include "floppy_hw.h"
#include "loader.h"

#define FILES 4
#define DEST_BYTES 40000UL

static nox_u8 dest[DEST_BYTES];
static unsigned long regs[16];

static const char *const names[FILES] = { "text", "noise", "empty", "pattern" };

static void tell_file(int k, int status, unsigned long size, unsigned long sum)
{
    told[TELL_FIRST + 4 * k] = (nox_u16)status;
    told[TELL_FIRST + 4 * k + 1] = (nox_u16)size;
    told[TELL_FIRST + 4 * k + 2] = (nox_u16)(sum >> 16);
    told[TELL_FIRST + 4 * k + 3] = (nox_u16)sum;
}

int main(void)
{
    int k, r;
    unsigned long size, i, sum;

    tell_start();
    nox_load_use(nox_floppy_track);
    for (k = 0; k < FILES; k++) {
        r = nox_file_load(names[k], dest, DEST_BYTES, &size);
        sum = 0;
        for (i = 0; r == NOX_LOAD_OK && i < size; i++)
            sum += dest[i];
        tell_file(k, r, size, sum);
    }
    for (k = 0; k < NOX_DIAG; k++)                             /* the reader's stages, told from word 30 */
        told[30 + k] = nox_diag[k];
    told[TELL_DONE] = 1;
    /* the first fifteen stages in D0 to D7 and A0 to A6 (A7 is the stack): the order "picture" prints the registers */
    for (k = 0; k < 15; k++)
        regs[k] = nox_diag[k];
    {
        register unsigned long *p __asm__("a0") = regs;
        __asm__ volatile("movem.l (%0),%%d0-%%d7/%%a0-%%a6" : : "a"(p) : "memory",
                         "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a1", "a2", "a3", "a4", "a5", "a6");
    }
    for (;;)
        ;
    return 0;
}
