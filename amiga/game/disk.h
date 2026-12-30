/* The files of the game's disk and the memory for their data (disk.c). The program is in chip memory at its base; the data it
   reads from the disk (the words, the story, the missions, the pictures) goes to the data area: slow memory at $C00000 on the
   A500, and a part of the 2 MB chip memory above the program on the A1200 (DATA_BASE is set by make.py). */
#ifndef AMIGA_GAME_DISK_H
#define AMIGA_GAME_DISK_H

#include "../../core/nox_types.h"
#include "../disk/save.h"
#ifdef NOX_SAVE
#include "../disk/war_save.h"
#endif

/* Starts the drive (the loader takes its track reader). 0 when there is no reader to use. */
void dk_start(void);

/* Memory for data, from the data area; 0 when there is no more room. Nothing is given back. */
void *dk_alloc(unsigned long n);

/* The unpacked size of a file. Returns the loader's code (0 is NOX_LOAD_OK). */
int dk_size(const char *name, unsigned long *size);

/* Loads a file into dest, which has room bytes. Returns the loader's code (0 is NOX_LOAD_OK); the size is set when it is 0. */
int dk_load(const char *name, void *dest, unsigned long room, unsigned long *size);

/* A group of loads (1) keeps the motor on between its files; 0 ends it (disk.c). */
void dk_hold(int on);

/* Loads a whole file into memory from the data area: its data, and its size. 0 when it cannot be loaded. */
const nox_u8 *dk_file(const char *name, unsigned long *size);

/* A group of asset reads uses a sticky error until the caller starts the next group. */
void dk_clear_error(void);
int dk_error(void);
/* A retry may follow a disk swap. Read the directory and track again. */
void dk_retry_disk(void);
/* A scene can offer a retry before its reader stores a failed file. */
extern int (*dk_retry)(int error);

/* Load returns the disk status and sets found when a record passed its checksum. */
int dk_progress_read(SaveData *progress, int *found);
/* A write over a record that did not read needs force 1, the player's Try again; else it returns SAVE_IO and writes nothing. */
int dk_progress_write(const SaveData *progress, int force);

#ifdef NOX_SAVE
/* Reading leaves the serialized core in memory until the next war save access. */
int dk_war_read(int slot, WarSave *info);
int dk_war_load(const WarSave *info, const nox_u8 *rules);
/* force as in war_save_write (war_save.h): 1 after the player's Try again. */
int dk_war_write(int slot, const WarSave *info, int force);
/* The number of war saves tried (dk_war_write): it changes with each one, so the title reads the save places again only then. */
unsigned long dk_war_writes(void);
#endif

#endif
