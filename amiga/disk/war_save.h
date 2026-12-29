/* War saves use two independent copies per slot. Each copy owns two tracks, with
   a checksummed record on the first and space for an uncompressed tail on the second. */
#ifndef AMIGA_WAR_SAVE_H
#define AMIGA_WAR_SAVE_H

#include "floppy.h"
#include "save.h"

#define WAR_SAVE_SLOTS 2
#define WAR_SAVE_MARK_TRACK 150
#define WAR_SAVE_MARK "MARE NOX WAR 1"
#define WAR_SAVE_FIRST_TRACK 151
#define WAR_SAVE_HEADER 32
#define WAR_SAVE_ROOM (2 * NOX_TRACK_BYTES - WAR_SAVE_HEADER)
#define WAR_SAVE_PAUSED 8
#define WAR_SAVE_TRIES 3            /* reads of a copy that does not read, before it counts as unreadable */

typedef struct {
    unsigned short made, lost, checksum;
    unsigned char mission, x, y, speed, battle; /* 0 is a free war, otherwise mission index plus one */
} WarSave;

typedef struct {
    unsigned char *track;
    int (*read)(unsigned long track, unsigned char *out, unsigned char *got);
    int (*write)(unsigned long track, const unsigned char *data);
} WarSaveDisk;

/* An empty copy is distinct from an unreadable or damaged copy. A valid older copy
   remains usable when the newer one cannot be read. The caller supplies WAR_SAVE_ROOM bytes. */
int war_save_read(const WarSaveDisk *disk, int slot, WarSave *info, unsigned char *bytes, unsigned short *size);

/* Fill serializes the live war after the existing copies have been checked. A copy that stays unreadable after
   WAR_SAVE_TRIES reads may hold the newest save, so nothing is written over it unless force is 1 (the player chose
   Try again). Then the write goes ahead, with the unreadable copy as its target. Returns SAVE_IO and writes nothing
   otherwise. A write the drive refuses returns SAVE_WRITE, and a read back after it that fails returns SAVE_VERIFY. */
int war_save_write(const WarSaveDisk *disk, int slot, const WarSave *info, unsigned char *bytes,
                   unsigned short (*fill)(unsigned char *), int force);

#endif
