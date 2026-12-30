/* The files of the disk for the game, and the memory they are read into (disk.h). Plain C89. */
#include "../disk/floppy_hw.h"
#include "../disk/floppy.h"
#include "../disk/loader.h"
#include "../bench/tell.h"
#include "disk.h"
#ifdef NOX_SAVE
#include "../../core/save.h"
#endif

#ifndef DATA_BASE
#define DATA_BASE 0xC10000UL          /* the A500's slow memory above its Kickstart part; make.py passes each machine's place */
#endif
#ifndef DATA_ROOM
#define DATA_ROOM 0x38000UL           /* the data: the words, the story, the missions, the pictures; make.py passes its size */
#endif

static nox_u8 *data_next;
static unsigned long data_left;
static int hold;                         /* 1 while a group of loads runs (dk_hold): the motor stays on between them */
static int file_error;
int (*dk_retry)(int error);

void dk_clear_error(void) { file_error = 0; }
int dk_error(void) { return file_error; }

void dk_retry_disk(void)
{
    nox_load_use(nox_floppy_track);
    dk_clear_error();
}

static void record_error(int status)
{
    if (status)
        file_error = status == NOX_LOAD_NO_DISK ? SAVE_NO_DISK :
                     status == NOX_LOAD_BAD_DISK ? SAVE_WRONG_DISK : SAVE_IO;
}

void dk_start(void)
{
    nox_load_use(nox_floppy_track);
    nox_floppy_spinning();
    data_next = (nox_u8 *)DATA_BASE;
    data_left = DATA_ROOM;
}

void *dk_alloc(unsigned long n)
{
    nox_u8 *p;
    n = (n + 1) & ~1UL;               /* even, so that words stay on words */
    if (n > data_left)
        return 0;
    p = data_next;
    data_next += n;
    data_left -= n;
    return p;
}

int dk_size(const char *name, unsigned long *size)
{
    int r;
    do {
        told[TELL_BUSY] = 1;
        r = nox_file_size(name, size);
        record_error(r);
        told[TELL_BUSY] = 0;
        if (!hold || (r && dk_retry))
            nox_floppy_idle();
    } while (r && dk_retry && dk_retry(file_error));
    return r;
}

/* A group of loads (1) keeps the motor on between its files; 0 ends it and turns the motor off. */
void dk_hold(int on)
{
    hold = on;
    if (!on)
        nox_floppy_idle();
}

int dk_load(const char *name, void *dest, unsigned long room, unsigned long *size)
{
    unsigned long got = 0;
    int r;
    do {
        told[TELL_BUSY] = 1;
        r = nox_file_load(name, dest, room, &got);
        record_error(r);
        told[TELL_BUSY] = 0;
        if (!hold || (r && dk_retry))
            nox_floppy_idle();
    } while (r && dk_retry && dk_retry(file_error));
    if (size)
        *size = got;
    return r;
}

const nox_u8 *dk_file(const char *name, unsigned long *size)
{
    unsigned long n = 0;
    nox_u8 *mem;
    if (dk_size(name, &n) != NOX_LOAD_OK)
        return 0;
    mem = (nox_u8 *)dk_alloc(n ? n : 1);
    if (!mem) {
        record_error(NOX_LOAD_NO_ROOM);
        return 0;
    }
    if (dk_load(name, mem, n, size) != NOX_LOAD_OK) {
        data_left += (unsigned long)(data_next - mem);
        data_next = mem;
        return 0;
    }
    return mem;
}

#ifdef NOX_SAVE_WRITE
static int matches(const unsigned char *a, const unsigned char *b, unsigned int n)
{
    while (n--)
        if (*a++ != *b++)
            return 0;
    return 1;
}

static int read_marked_track(unsigned long number, unsigned char *track, unsigned char *got,
                             const unsigned char *mark, unsigned int length)
{
    int r, i, any = 0;
    r = nox_floppy_save_read(number, track, got);
    if (r != SAVE_OK)
        return r;
    for (i = 0; i < NOX_SECTORS; i++)
        any |= got[i];
    if (!any)
        return SAVE_IO;
    if ((got[SAVE_MARK_FIRST] && matches(track + SAVE_MARK_FIRST * SAVE_SECTOR, mark, length)) ||
        (got[SAVE_MARK_SECOND] && matches(track + SAVE_MARK_SECOND * SAVE_SECTOR, mark, length)))
        return SAVE_OK;
    return got[SAVE_MARK_FIRST] && got[SAVE_MARK_SECOND] ? SAVE_WRONG_DISK : SAVE_IO;
}

static int read_progress_track(unsigned char *track, unsigned char *got)
{
    static const unsigned char mark[] = SAVE_MARK;
    return read_marked_track(SAVE_TRACK, track, got, mark, sizeof mark);
}

#define PROGRESS_TRIES 3             /* reads of the track while a record sector does not read (a sector can fail once) */

static int read_progress_tries(unsigned char *track, unsigned char *got)
{
    int r, n;
    for (n = 1;; n++) {
        r = read_progress_track(track, got);
        if (n == PROGRESS_TRIES) return r;
        if (r == SAVE_OK && got[SAVE_FIRST] && got[SAVE_SECOND]) return r;
        if (r != SAVE_OK && r != SAVE_IO) return r;
    }
}

static void clean_sector(unsigned char *to)
{
    int i;
    for (i = 0; i < SAVE_SECTOR; i++)
        to[i] = 0;
}

static void clean_invalid(unsigned char *track, const unsigned char *got)
{
    if (!got[SAVE_FIRST]) clean_sector(track + SAVE_FIRST * SAVE_SECTOR);
    if (!got[SAVE_SECOND]) clean_sector(track + SAVE_SECOND * SAVE_SECTOR);
}

static void progress_done(void)
{
    nox_floppy_idle();
    told[TELL_BUSY] = 0;
}

int dk_progress_read(SaveData *progress, int *found)
{
    unsigned char *track = nox_load_scratch();
    unsigned char got[NOX_SECTORS];
    unsigned long count;
    int r, slot;
    *found = 0;
    told[TELL_BUSY] = 1;
    r = read_progress_tries(track, got);
    if (r == SAVE_OK) {
        clean_invalid(track, got);
        *found = save_pick(track + SAVE_FIRST * SAVE_SECTOR, track + SAVE_SECOND * SAVE_SECTOR,
                           progress, &count, &slot);
    }
    progress_done();
    return r;
}

/* force is 1 after the player's Try again: only then may a record sector that did not read be written over. */
int dk_progress_write(const SaveData *progress, int force)
{
    static const unsigned char mark[] = SAVE_MARK;
    unsigned char *track = nox_load_scratch();
    unsigned char *a = track + SAVE_FIRST * SAVE_SECTOR, *b = track + SAVE_SECOND * SAVE_SECTOR;
    unsigned char got[NOX_SECTORS], old[SAVE_SECTOR], next[SAVE_SECTOR];
    unsigned long count = 0;
    SaveData previous;
    int slot, target, i, j, r;

    told[TELL_BUSY] = 1;
    r = read_progress_tries(track, got);
    if (r != SAVE_OK) goto done;
    target = save_plan(a, b, got[SAVE_FIRST], got[SAVE_SECOND], force);
    if (target < 0) {
        r = SAVE_IO;                 /* a record did not read: it may be the newest, so nothing is written over it yet */
        goto done;
    }
    clean_invalid(track, got);
    (void)save_pick(a, b, &previous, &count, &slot);
    count = (count + 1) & 0xFFFFFFFFUL;
    if (!count) count = 1;
    save_pack(progress, count, next);
    for (i = 0; i < SAVE_SECTOR; i++) {
        old[i] = target ? a[i] : b[i];
        (target ? b : a)[i] = next[i];
    }
    for (i = 0; i < NOX_SECTORS; i++) {
        unsigned char *sector = track + i * SAVE_SECTOR;
        if (i == SAVE_FIRST || i == SAVE_SECOND) continue;
        clean_sector(sector);
        if (i == SAVE_MARK_FIRST || i == SAVE_MARK_SECOND)
            for (j = 0; j < (int)sizeof mark; j++) sector[j] = mark[j];
    }
    r = nox_floppy_save_write(track, target);
    if (r == SAVE_IO) r = nox_floppy_save_write(track, target);     /* the drive gave no index pulse or did not finish: once more */
    if (r == SAVE_IO) r = SAVE_WRITE;     /* refused: not SAVE_IO, which says an old copy did not read (save.h) */
    if (r != SAVE_OK) goto done;
    r = read_progress_track(track, got);
    if (r != SAVE_OK) {
        if (r != SAVE_NO_DISK) r = SAVE_VERIFY;
        goto done;
    }
    for (i = 0; i < NOX_SECTORS; i++) {
        const unsigned char *sector = track + i * SAVE_SECTOR;
        const unsigned char *expect = 0;
        int n = 0;
        if (i == SAVE_FIRST) { expect = target ? old : next; n = SAVE_SECTOR; }
        if (i == SAVE_SECOND) { expect = target ? next : old; n = SAVE_SECTOR; }
        if (i == SAVE_MARK_FIRST || i == SAVE_MARK_SECOND) { expect = mark; n = sizeof mark; }
        if (!got[i] || (n && !matches(sector, expect, (unsigned int)n))) {
            r = SAVE_VERIFY;
            goto done;
        }
        for (j = n; j < SAVE_SECTOR; j++)
            if (sector[j]) {
                r = SAVE_VERIFY;
                goto done;
            }
    }
done:
    progress_done();
    return r;
}
#endif

#ifdef NOX_SAVE
/* The serialized war (11 KB). It stays in chip memory: in the A500's slow memory it would leave less than make.py's 12 KB
   floor there (memory_report), so the build would fail. */
static unsigned char war_bytes[WAR_SAVE_ROOM] __attribute__((section(".chip.bss")));
static unsigned short war_size, war_at;

static void put_war(const void *src, nox_u16 n)
{
    const unsigned char *p = (const unsigned char *)src;
    while (n && war_at < WAR_SAVE_ROOM) {
        war_bytes[war_at++] = *p++;
        n--;
    }
}

static unsigned short fill_war(unsigned char *bytes)
{
    (void)bytes;
    war_at = 0;
    return nox_save(put_war);
}

static nox_u16 get_war(void *dst, nox_u16 n)
{
    unsigned char *p = (unsigned char *)dst;
    nox_u16 count = 0;
    while (count < n && war_at < war_size) {
        *p++ = war_bytes[war_at++];
        count++;
    }
    return count;
}

static int open_war_disk(WarSaveDisk *disk)
{
    static const unsigned char mark[] = WAR_SAVE_MARK;
    unsigned char got[NOX_SECTORS];
    told[TELL_BUSY] = 1;
    disk->track = nox_load_scratch();
    disk->read = nox_floppy_war_read;
    disk->write = nox_floppy_war_write;
    return read_marked_track(WAR_SAVE_MARK_TRACK, disk->track, got, mark, sizeof mark);
}

int dk_war_read(int slot, WarSave *info)
{
    WarSaveDisk disk;
    int r = open_war_disk(&disk);
    war_size = 0;
    if (r == SAVE_OK)
        r = war_save_read(&disk, slot, info, war_bytes, &war_size);
    if (!hold) nox_floppy_idle();
    told[TELL_BUSY] = 0;
    return r;
}

int dk_war_load(const WarSave *info, const nox_u8 *rules)
{
    if (war_size < NOX_SAVE_OVERHEAD || war_bytes[8] != info->mission)
        return SAVE_DAMAGED;
    nox_save_mission(info->mission ? (nox_u8)(info->mission - 1) : NOX_NONE, rules);
    war_at = 0;
    if (nox_load(get_war) != NOX_SAVE_OK || nox_checksum() != info->checksum)
        return SAVE_DAMAGED;
    told[TELL_WAR_LOADED] = info->checksum;
    return SAVE_OK;
}

static unsigned long war_writes;     /* the war saves tried so far (dk_war_writes) */

unsigned long dk_war_writes(void)
{
    return war_writes;
}

int dk_war_write(int slot, const WarSave *info, int force)
{
    WarSaveDisk disk;
    int r;
    war_writes++;                    /* counted before the write: a save that fails may still have changed the disk */
    r = open_war_disk(&disk);
    if (r == SAVE_OK)
        r = war_save_write(&disk, slot, info, war_bytes, fill_war, force);
    progress_done();
    if (r == SAVE_OK)
        told[TELL_WAR_SAVED] = info->checksum;
    return r;
}
#endif
