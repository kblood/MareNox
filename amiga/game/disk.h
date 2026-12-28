/* The files of the game's disk and the memory for their data (disk.c). The program is in chip memory at its base; the data it
   reads from the disk (the words, the story, the missions, the pictures) goes to the data area: slow memory at $C00000 on the
   A500, and a part of the 2 MB chip memory above the program on the A1200 (DATA_BASE is set by make.py). */
#ifndef AMIGA_GAME_DISK_H
#define AMIGA_GAME_DISK_H

#include "../../core/nox_types.h"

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

/* Tells a time mark (centiseconds since tell_start) in told word word (tell.h). */
void dk_mark(int word);

/* Tells the reader's parts and the unpacker's time (tell.h, words 110 to 117). */
void dk_tell(void);

/* Loads a whole file into memory from the data area: its data, and its size. 0 when it cannot be loaded. */
const nox_u8 *dk_file(const char *name, unsigned long *size);

#endif
