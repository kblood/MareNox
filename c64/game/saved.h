#ifndef SAVED_H
#define SAVED_H
#include "game.h"

#define SAVE_NONE 0
#define SAVE_OK 1
#define SAVE_BAD 2
#define SAVE_VERSION 3
#define SAVE_NO_CHIP 4

#define SAVE_LOOK 0
#define SAVE_PROGRESS 1
#define SAVE_WAR 2
#define SAVE_LOAD 3

/* Cartridge payloads. The clock is a little-endian 6502 word. */
typedef struct {
    u8 version, lang, level, won[3];
} Progress;
typedef struct {
    u8 version, side, war, x, y, sec, radio_nr, radio_time, mood, wait;
    u16 clock;
} SavedWar;

extern Progress progress;
extern SavedWar saved;
extern u8 save_status;
u8 save_io(u8 command);
void save_progress(void);
u8 war_save(void);
u8 war_continue(void);
void save_message(u8 status);
extern u8 radio_nr;
#endif
