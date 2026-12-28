/* The told words of the bench on the Amiga. The test (rust-amiga bare/test/look.h) finds the table by its eight marks
   (written by tell_start, so not on the disk) and reads the words after them. Word 8 is 1 when the bench is done; words 9 and 10 are the CIA timer counts spent in
   nox_tick (high word first); word 11 counts the ticks; word 12 counts the numbers printf gave; they follow from word 13. */
#ifndef AMIGA_TELL_H
#define AMIGA_TELL_H

#include "../../core/nox_types.h"

#define TELL_WORDS 256
#define TELL_MARK(i) ((nox_u16)(((i) * 0x1b35) ^ 0x4a7d))
#define TELL_DONE 8
#define TELL_TIME 9
#define TELL_TICKS 11
#define TELL_COUNT 12
#define TELL_FIRST 13

extern nox_u16 told[TELL_WORDS];

void tell_start(void);       /* stops interrupts and DMA, starts CIA-A timer A counting E-clock pulses */
void tell_done(void);
unsigned long tell_spent(void);   /* the CIA counts spent in nox_tick so far */
void tell_hold(void);        /* leaves the time in D0, for the picture order of the test that prints the registers */
void amiga_tick(void);       /* nox_tick, timed */
int tell_printf(const char *fmt, ...);

#endif
