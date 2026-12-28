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

#define TELL_STATE 60
#define TELL_LANG 61
#define TELL_BUSY 62
#define TELL_MENU_AT 63
#define TELL_SIDE 64
#define TELL_PANEL 65
#define TELL_MOUSE_X 66
#define TELL_MOUSE_Y 67
#define TELL_SPEED 68

enum {
    ST_LOADING = 1, ST_TITLE, ST_SIDES, ST_MISSIONS, ST_STORY, ST_GOAL, ST_WAR,
    ST_WON, ST_LOST, ST_FREE, ST_FREEWAR, ST_HELP, ST_NOMEM, ST_INTRO, ST_TASK
};

/* Load timing (the title's files, centiseconds from tell_start): word 100 when the title's files are all in, 101 .. 106 when
   each one is (font, words, palette, logo-palette, pic-00, logo); 110 the time in the track reader, 111 its motor spin-up,
   112 its seeks, 113 its DMA reads, 114 its decodes, 115 the reads (calls), 116 the tries, 117 the time in the unpacker. */
#define TELL_LOAD_DONE 100
#define TELL_LOAD_FILE 101
#define TELL_READER 110
#define TELL_SPIN 111
#define TELL_SEEK 112
#define TELL_DMA 113
#define TELL_DECODE 114
#define TELL_READS 115
#define TELL_TRIES 116
#define TELL_UNPACK 117

extern nox_u16 told[TELL_WORDS];

void tell_start(void);       /* stops interrupts and DMA, starts CIA-A timer A counting E-clock pulses */
void tell_done(void);
void tell_hold(void);        /* leaves the time in D0, for the picture order of the test that prints the registers */
void amiga_tick(void);       /* nox_tick, timed */
int tell_printf(const char *fmt, ...);

unsigned long tell_clock(void);                     /* the E-clock counts since tell_start (709379 a second) */
void tell_centis(int word, unsigned long clocks);   /* told[word] = clocks in centiseconds (65535 at most) */

#endif
