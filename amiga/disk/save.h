/* The saved progress on the game's disk (save.c): the won missions, the language and the sound. Plain C89, the same code on the
   PC and the 68000. The record is written twice, in two sectors of one track of its own: a cut write damages one sector, the
   other keeps the last good record. */
#ifndef AMIGA_PROGRESS_SAVE_H
#define AMIGA_PROGRESS_SAVE_H

#define SAVE_SECTOR 512             /* one copy is one sector of the track */
#define SAVE_SIDES 3                /* the three sides of the campaign */
#define SAVE_MISSIONS 6             /* the missions of a side */
#define SAVE_TRACK 159
#define SAVE_FIRST 1                /* record sectors, in different halves of the track */
#define SAVE_SECOND 7
#define SAVE_MARK_FIRST 0
#define SAVE_MARK_SECOND 5
#define SAVE_MARK "MARE NOX SAVE 1"

/* SAVE_WRITE: the drive refused a write (nothing of the save is known to be stored). It is not SAVE_IO, which is a read that
   failed: the player is only told of an unreadable old copy for SAVE_IO. */
enum { SAVE_OK, SAVE_NO_DISK, SAVE_WRONG_DISK, SAVE_PROTECTED, SAVE_IO, SAVE_VERIFY, SAVE_MISSING, SAVE_DAMAGED, SAVE_WRITE };

typedef struct {
    unsigned char won[SAVE_SIDES][SAVE_MISSIONS];   /* 1 when the mission is won */
    unsigned char lang;                              /* 0 English, 1 Danish */
    unsigned char sound;                             /* the sound level, 0 to 8 (0 is off) */
} SaveData;

/* Writes the record with its counter and checksum into sector (SAVE_SECTOR bytes). */
void save_pack(const SaveData *d, unsigned long counter, unsigned char *sector);

/* Reads a copy. Returns 1 when its magic and checksum are right; the record and its counter are set then, else nothing. */
int save_unpack(const unsigned char *sector, SaveData *d, unsigned long *counter);

/* Reads the two copies: the valid copy with the newer counter wins. Returns 1 when one is valid (d and counter are set), else 0.
   slot is set to the copy that holds it (0 or 1), or -1 when none is valid. */
int save_pick(const unsigned char *a, const unsigned char *b, SaveData *d, unsigned long *counter, int *slot);

/* The copy the next write goes to: an invalid one first, else the older one, so the newest good copy is never the target. */
int save_target(const unsigned char *a, const unsigned char *b);

/* save_target with the reads known: read_a and read_b are 0 when that sector did not read (its bytes are then not used).
   A copy that did not read may hold the newest record, so the answer is -1 (nothing may be written) unless force is 1,
   the player's Try again. Otherwise the answer is save_target's, with the unread copy taken as invalid. */
int save_plan(const unsigned char *a, const unsigned char *b, int read_a, int read_b, int force);

#endif
