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
#define TELL_SCENE_GAP 70             /* the longest time of a scene's frame with no disk read in it, in fields */
#define TELL_SOUND_FIELDS 83
#define TELL_SOUND_LEVEL 84
#define TELL_SOUND_TUNE 85
#define TELL_SOUND_EFFECT 86
#define TELL_SOUND_DMA 87
#define TELL_LEAVE 88               /* the leave box: 1 shown, then 2 Leave, 3 Go on, 4 Esc (the test waits for these) */
/* the play test (PLAY_TEST, amiga/game/panel.c play_tell): written at each tick of the rules */
#define TELL_PLAY_TICK 90           /* the rules' tick count: the orders wait for the tick of each step */
#define TELL_PLAY_POWER 91          /* own power buildings standing (built) */
#define TELL_PLAY_PRODUCER 92       /* own producer buildings standing (built) */
#define TELL_PLAY_MADE 93           /* own troopers alive: two once two were made */
#define TELL_PLAY_ATTACK 94         /* own troopers with the attack order */
#define TELL_PLAY_SHOT 95           /* 1 once an own unit has fired at a target (kept) */
#define TELL_SAVE_COUNT 89
#define TELL_SAVE_RESTORED 96
#define TELL_DISK_ERROR 97
#define TELL_WAR_SAVED 99            /* core checksum of the last verified war save */
#define TELL_WAR_LOADED 100          /* core checksum immediately after restoring a war */
#define TELL_MISSION 98              /* mission index plus one */

enum {
    ST_LOADING = 1, ST_TITLE, ST_SIDES, ST_MISSIONS, ST_STORY, ST_GOAL, ST_WAR,
    ST_WON, ST_LOST, ST_FREE, ST_FREEWAR, ST_HELP, ST_NOMEM, ST_INTRO, ST_TASK, ST_END, ST_DISK_ERROR
};

extern nox_u16 told[TELL_WORDS];

void tell_start(void);       /* stops interrupts and DMA, starts CIA-A timer A counting E-clock pulses */
void tell_done(void);
void tell_hold(void);        /* leaves the time in D0, for the picture order of the test that prints the registers */
void amiga_tick(void);       /* nox_tick, timed */
int tell_printf(const char *fmt, ...);

unsigned long tell_clock(void);                     /* the E-clock counts since tell_start (709379 a second) */

#endif
