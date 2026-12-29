/* War saves on an ADF, including the worst-case raw record and a torn write
   at every sector boundary of both copies. The drive callbacks mirror its
   decoded sector interface. The independent progress track is a sentinel.
   Run with the ADF name only for every test, or with a test name as the second argument
   (cuts, cut_raw_slot2, cut_packed, unreadable, unreadable_tail, retries, verify, write_errors, damaged_missing) to run one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../war_save.h"
#include "../../../core/nox.h"
#include "../../../core/save.h"
#include "../../../core/mission.h"
#include "../../../core/missions.h"
#include "../../../core/maps/maps.h"

#define ADF_BYTES (160UL * NOX_TRACK_BYTES)
#define TRACK_OF(slot, copy) (WAR_SAVE_FIRST_TRACK + 4 * (slot) + 2 * (copy))

static unsigned char adf[ADF_BYTES], before[ADF_BYTES], snap[ADF_BYTES], track_bytes[NOX_TRACK_BYTES];
static unsigned char bytes[WAR_SAVE_ROOM], reference[WAR_SAVE_ROOM];
static int cut = -1, protected_disk, written;
/* An unreadable track: its sector unreadable_sector does not read for unreadable_reads more reads (-1: always, 0: it reads). */
static int unreadable = -1, unreadable_sector, unreadable_reads = -1;
/* 1: the sectors of a write report OK and nothing is stored; 2: one stored byte is wrong. */
static int damage_writes;
/* write_error: the status every write returns (0: the writes go on). read_back_error: the next write stored is read back
   as a failure (fail_next_read, the read after it). */
static int write_error, read_back_error, fail_next_read;
static unsigned short at, size, core_size;
static unsigned long pattern, counter = 100;
static const char *only;

static void check(int ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "war save: %s (cut at sector %d)\n", what, cut);
        exit(1);
    }
}

static int wanted(const char *name)
{
    return only == 0 || strcmp(only, name) == 0;
}

static int read_track(unsigned long track, unsigned char *out, unsigned char *got)
{
    if (fail_next_read) {
        fail_next_read = 0;
        return SAVE_IO;
    }
    memcpy(out, adf + track * NOX_TRACK_BYTES, NOX_TRACK_BYTES);
    memset(got, 1, NOX_SECTORS);
    if ((int)track == unreadable && unreadable_reads != 0) {
        got[unreadable_sector] = 0;
        if (unreadable_reads > 0) unreadable_reads--;
    }
    return SAVE_OK;
}

static int write_track(unsigned long track, const unsigned char *data)
{
    unsigned char *to = adf + track * NOX_TRACK_BYTES;
    int sector;
    check(track >= WAR_SAVE_FIRST_TRACK && track < SAVE_TRACK, "writes stay in the war area");
    if (protected_disk) return SAVE_PROTECTED;
    if (write_error) return write_error;
    for (sector = 0; sector < NOX_SECTORS; sector++) {
        if (written == cut) return SAVE_NO_DISK;
        if (damage_writes != 1)
            memcpy(to + sector * SAVE_SECTOR, data + sector * SAVE_SECTOR, SAVE_SECTOR);
        if (damage_writes == 2 && sector == 3)
            to[sector * SAVE_SECTOR + 100] ^= 0x40;
        written++;
    }
    if (!damage_writes && (int)track == unreadable) unreadable = -1;   /* the rewritten sectors read again */
    if (read_back_error) {
        read_back_error = 0;
        fail_next_read = 1;
    }
    return SAVE_OK;
}

static const WarSaveDisk disk = {track_bytes, read_track, write_track};

static void put(const void *src, nox_u16 n)
{
    check((unsigned long)at + n <= WAR_SAVE_ROOM, "core fits without compression");
    memcpy(reference + at, src, n);
    at = (unsigned short)(at + n);
}

static nox_u16 get(void *dst, nox_u16 n)
{
    if (n > size - at) n = (nox_u16)(size - at);
    memcpy(dst, bytes + at, n);
    at = (unsigned short)(at + n);
    return n;
}

static unsigned short fill_core(unsigned char *out)
{
    unsigned short n;
    at = 0;
    n = nox_save(put);
    check(n && n == at, "core serialization");
    memcpy(out, reference, n);
    return n;
}

static unsigned short fill_raw(unsigned char *out)
{
    unsigned int i;
    unsigned long seed = pattern;
    for (i = 0; i < WAR_SAVE_ROOM; i++) {
        seed = (1664525UL * seed + 1013904223UL) & 0xFFFFFFFFUL;
        out[i] = (unsigned char)(seed >> 24);
    }
    return WAR_SAVE_ROOM;
}

/* Runs of one byte, so the save packs onto one track: about 40 runs of 300 bytes. */
static unsigned short fill_packed(unsigned char *out)
{
    unsigned int i;
    for (i = 0; i < WAR_SAVE_ROOM; i++)
        out[i] = (unsigned char)(pattern + i / 300);
    return WAR_SAVE_ROOM;
}

static unsigned long next_pattern(void)
{
    return ++counter;
}

/* One save to a slot, with fixed metadata. The caller sets cut and the fill's pattern. */
static int save_slot(int slot, unsigned short (*fill)(unsigned char *), int force)
{
    static WarSave info;
    info.made = 1;
    info.lost = 2;
    info.checksum = 0x1234;
    info.mission = 3;
    info.x = 4;
    info.y = 5;
    info.speed = 2;
    info.battle = 0;
    written = 0;
    return war_save_write(&disk, slot, &info, bytes, fill, force);
}

/* The slot reads back the fill's bytes for pattern p. */
static void expect_slot(int slot, unsigned short (*fill)(unsigned char *), unsigned long p, const char *what)
{
    WarSave got;
    pattern = p;
    fill(reference);
    check(war_save_read(&disk, slot, &got, bytes, &size) == SAVE_OK, what);
    check(size == WAR_SAVE_ROOM && memcmp(bytes, reference, size) == 0, what);
}

/* The copy of a slot whose head track differs between snap and the ADF: the one that a write has just changed. */
static int changed_copy(int slot, const unsigned char *old)
{
    int copy, n = 0, which = -1;
    for (copy = 0; copy < 2; copy++) {
        unsigned long t = TRACK_OF(slot, copy);
        if (memcmp(old + t * NOX_TRACK_BYTES, adf + t * NOX_TRACK_BYTES, NOX_TRACK_BYTES) != 0) {
            n++;
            which = copy;
        }
    }
    check(n == 1, "a write changes the head track of one copy only");
    return which;
}

static void unreadable_copy(int track, int reads, int sector)
{
    unreadable = track;
    unreadable_reads = reads;
    unreadable_sector = sector;
}

static void core_wars(const char *path)
{
    static const char mark[] = SAVE_MARK, war_mark[] = WAR_SAVE_MARK;
    SaveData progress;
    WarSave saved[WAR_SAVE_SLOTS], got;
    nox_u16 later[WAR_SAVE_SLOTS];
    unsigned short stored_size[WAR_SAVE_SLOTS];
    int i, slot, ticks[WAR_SAVE_SLOTS];
    FILE *f;

    memset(&progress, 0, sizeof progress);
    progress.lang = 1;
    progress.sound = 6;
    progress.won[0][0] = 1;
    memcpy(adf + SAVE_TRACK * NOX_TRACK_BYTES, mark, sizeof mark);
    memcpy(adf + SAVE_TRACK * NOX_TRACK_BYTES + SAVE_MARK_SECOND * SAVE_SECTOR, mark, sizeof mark);
    memcpy(adf + WAR_SAVE_MARK_TRACK * NOX_TRACK_BYTES, war_mark, sizeof war_mark);
    memcpy(adf + WAR_SAVE_MARK_TRACK * NOX_TRACK_BYTES + SAVE_MARK_SECOND * SAVE_SECTOR, war_mark, sizeof war_mark);
    save_pack(&progress, 7, adf + SAVE_TRACK * NOX_TRACK_BYTES + SAVE_FIRST * SAVE_SECTOR);
    for (slot = 0; slot < WAR_SAVE_SLOTS; slot++) {
        WarSave *s = &saved[slot];
        check(war_save_read(&disk, slot, &got, bytes, &size) == SAVE_MISSING, "new slot is empty");
        if (slot == 0) {
            nox_start(map_open, 0, 1, 0, 97);
            nox_put_bld(NOX_B_CORE, 3, 3);
            nox_put_bld(NOX_B_LANDING, 26, 27);
            nox_computer(1);
        } else {
            check(nox_mission(msn_rules_remnant_2, msn_map_remnant_2, 99) == 0, "start mission");
            nox_save_mission(13, msn_rules_remnant_2);
        }
        for (i = 0; i < 167; i++) nox_tick();
        s->mission = (unsigned char)(slot ? 14 : 0);
        s->x = (unsigned char)(slot + 9);
        s->y = 7;
        s->speed = (unsigned char)(slot ? 4 : 2 | WAR_SAVE_PAUSED);
        s->battle = (unsigned char)(79 * slot);
        s->made = 8;
        s->lost = 2;
        s->checksum = nox_checksum();
        ticks[slot] = nox_ticks();
        written = 0;
        check(war_save_write(&disk, slot, s, bytes, fill_core, 0) == SAVE_OK, "save core war");
        stored_size[slot] = at;
        check(written == NOX_SECTORS, "ordinary war compresses onto one track");
        for (i = 0; i < 200; i++) nox_tick();
        later[slot] = nox_checksum();
    }

    f = fopen(path, "wb");
    check(f != NULL && fwrite(adf, 1, ADF_BYTES, f) == ADF_BYTES && fclose(f) == 0, "write the ADF");
    memset(adf, 0, sizeof adf);
    f = fopen(path, "rb");
    check(f != NULL && fread(adf, 1, ADF_BYTES, f) == ADF_BYTES && fclose(f) == 0, "reopen the ADF");
    for (slot = 0; slot < WAR_SAVE_SLOTS; slot++) {
        const WarSave *s = &saved[slot];
        check(war_save_read(&disk, slot, &got, bytes, &size) == SAVE_OK, "read the saved core war");
        check(got.mission == s->mission && got.x == s->x && got.y == s->y && got.speed == s->speed &&
              got.battle == s->battle && got.checksum == s->checksum && got.made == s->made && got.lost == s->lost,
              "war metadata");
        check(size == stored_size[slot], "unpacked core length");
        nox_save_mission(slot ? 13 : NOX_NONE, slot ? msn_rules_remnant_2 : NULL);
        at = 0;
        check(nox_load(get) == NOX_SAVE_OK && nox_ticks() == ticks[slot], "load the core war");
        check(nox_checksum() == s->checksum, "restored checksum");
        check(fill_core(before) == size && memcmp(bytes, before, size) == 0,
              "the re-saved core is byte-identical");
        for (i = 0; i < 200; i++) nox_tick();
        check(nox_checksum() == later[slot], "the same war runs for 200 more ticks");
    }
    core_size = size;
}

static void protect_others(int slot)
{
    size_t start = (WAR_SAVE_FIRST_TRACK + slot * 4UL) * NOX_TRACK_BYTES;
    size_t end = start + 4UL * NOX_TRACK_BYTES;
    check(memcmp(adf, before, start) == 0 && memcmp(adf + end, before + end, ADF_BYTES - end) == 0,
          "the campaign and other slot are untouched");
}

static void cuts(void)
{
    static const WarSave info = {7, 2, 0x1234, 0, 2, 3, 2, 0};
    WarSave got;
    int i, turn, target;
    unsigned long last = 1;
    pattern = last;
    check(war_save_write(&disk, 0, &info, bytes, fill_raw, 0) == SAVE_OK, "write raw fallback");
    for (turn = 0; turn < 2; turn++) {
        memcpy(before, adf, sizeof adf);
        target = WAR_SAVE_FIRST_TRACK + 2 * turn;
        for (i = 0; i < 2 * NOX_SECTORS; i++) {
            memcpy(adf, before, sizeof adf);
            cut = i;
            written = 0;
            pattern = last + 1;
            check(war_save_write(&disk, 0, &info, bytes, fill_raw, 0) == SAVE_NO_DISK, "interrupted raw write");
            check(war_save_read(&disk, 0, &got, bytes, &size) == SAVE_OK, "previous copy after an interrupted write");
            pattern = last;
            fill_raw(reference);
            check(size == WAR_SAVE_ROOM && memcmp(bytes, reference, size) == 0, "the previous bytes survive");
            protect_others(0);
        }
        memcpy(adf, before, sizeof adf);
        cut = -1;
        pattern = ++last;
        check(war_save_write(&disk, 0, &info, bytes, fill_raw, 0) == SAVE_OK, "complete raw replacement");
        check(war_save_read(&disk, 0, &got, bytes, &size) == SAVE_OK, "newer raw copy");
        fill_raw(reference);
        check(size == WAR_SAVE_ROOM && memcmp(bytes, reference, size) == 0, "newer raw bytes");
        unreadable = target;
        check(war_save_read(&disk, 0, &got, bytes, &size) == SAVE_OK, "fallback on unreadable header");
        unreadable = -1;
        pattern = last - 1;
        fill_raw(reference);
        check(memcmp(bytes, reference, size) == 0, "fallback bytes on read error");
        adf[(target + 1) * NOX_TRACK_BYTES + 300] ^= 0x10;
        check(war_save_read(&disk, 0, &got, bytes, &size) == SAVE_OK, "fallback on damaged tail");
        check(memcmp(bytes, reference, size) == 0, "fallback bytes on CRC error");
        adf[(target + 1) * NOX_TRACK_BYTES + 300] ^= 0x10;
        protect_others(0);
    }
    memcpy(before, adf, sizeof adf);
    protected_disk = 1;
    check(war_save_write(&disk, 0, &info, bytes, fill_raw, 0) == SAVE_PROTECTED, "write-protection status");
    check(memcmp(adf, before, sizeof adf) == 0, "write protection leaves the entire ADF untouched");
    protected_disk = 0;
}

/* The newer save of a slot is written whole, then its older copy is cut at every sector: both tracks of a raw save, or the
   one track of a packed save (packed is 1). A raw record is whole only when its last track is written, so every cut leaves
   the newer save. A packed record is one sector, so a cut after that sector keeps the new save, and only a cut before it
   leaves the old one. After each cut the reader gets exactly that save, and nothing else changes. The slot's copy that is
   written second is cut too, in turn. */
static void cut_older(int slot, unsigned short (*fill)(unsigned char *), int packed)
{
    int turn, i, newest, sectors = packed ? NOX_SECTORS : 2 * NOX_SECTORS;
    unsigned long p, q;
    for (turn = 0; turn < 2; turn++) {
        cut = -1;
        memcpy(snap, adf, sizeof adf);
        p = next_pattern();
        pattern = p;
        check(save_slot(slot, fill, 0) == SAVE_OK, "complete write before the cuts");
        newest = changed_copy(slot, snap);
        if (packed) {       /* the packed payload's length is in the header (bytes 14 and 15): it must fit in sector 0 */
            unsigned long t = TRACK_OF(slot, newest) * NOX_TRACK_BYTES;
            check(((unsigned long)adf[t + 14] | ((unsigned long)adf[t + 15] << 8)) + WAR_SAVE_HEADER <= SAVE_SECTOR,
                  "a packed record fits in its first sector");
        }
        memcpy(before, adf, sizeof adf);
        for (i = 0; i < sectors; i++) {
            memcpy(adf, before, sizeof adf);
            cut = i;
            q = next_pattern();
            pattern = q;
            check(save_slot(slot, fill, 0) == SAVE_NO_DISK, "interrupted write");
            expect_slot(slot, fill, packed && i > 0 ? q : p, "the reader gets the save that the cut left whole");
            protect_others(slot);
            check(memcmp(adf + TRACK_OF(slot, newest) * NOX_TRACK_BYTES, before + TRACK_OF(slot, newest) * NOX_TRACK_BYTES,
                         2 * NOX_TRACK_BYTES) == 0, "the newer copy's tracks are not touched");
        }
        cut = -1;
        memcpy(adf, before, sizeof adf);
    }
}

/* A copy that does not read is read again (WAR_SAVE_TRIES reads in all). Only when it stays unreadable is a write refused: it
   returns SAVE_IO and writes nothing, and the older save still reads. The player's retry (force) writes over the copy, which
   reads again afterwards. */
static void unreadable_newer(int slot, unsigned short (*fill)(unsigned char *), const char *what)
{
    unsigned long pa, pb, pc;
    int a_copy, b_copy;
    cut = -1;
    unreadable = -1;
    pa = next_pattern();
    pattern = pa;
    memcpy(snap, adf, sizeof adf);
    check(save_slot(slot, fill, 0) == SAVE_OK, "write A");
    a_copy = changed_copy(slot, snap);
    pb = next_pattern();
    pattern = pb;
    memcpy(snap, adf, sizeof adf);
    check(save_slot(slot, fill, 0) == SAVE_OK, "write B");
    b_copy = changed_copy(slot, snap);
    check(a_copy != b_copy, "the newer write goes to the other copy");
    memcpy(before, adf, sizeof adf);
    unreadable_copy(TRACK_OF(slot, b_copy), -1, 0);
    pattern = next_pattern();
    check(save_slot(slot, fill, 0) == SAVE_IO, what);
    check(written == 0 && memcmp(adf, before, sizeof adf) == 0, "the refused write stores nothing");
    expect_slot(slot, fill, pa, "the older copy reads while the newer one cannot");
    pc = next_pattern();
    pattern = pc;
    check(save_slot(slot, fill, 1) == SAVE_OK, "the player's retry writes over the unreadable copy");
    check(memcmp(adf + TRACK_OF(slot, a_copy) * NOX_TRACK_BYTES, before + TRACK_OF(slot, a_copy) * NOX_TRACK_BYTES,
                 NOX_TRACK_BYTES) == 0, "the retry leaves the older copy alone");
    expect_slot(slot, fill, pc, "the retried save reads back");
    protect_others(slot);
    unreadable = -1;
}

/* A copy that reads on its last try (WAR_SAVE_TRIES - 1 failures first) is read normally. A copy that fails all
   WAR_SAVE_TRIES reads is not written over at that attempt, and it counts as readable after those reads. */
static void retries(int slot)
{
    unsigned long p;
    int newest;
    cut = -1;
    unreadable = -1;
    p = next_pattern();
    pattern = p;
    memcpy(snap, adf, sizeof adf);
    check(save_slot(slot, fill_packed, 0) == SAVE_OK, "write before the retries");
    newest = changed_copy(slot, snap);
    unreadable_copy(TRACK_OF(slot, newest), WAR_SAVE_TRIES - 1, 0);
    pattern = next_pattern();
    memcpy(snap, adf, sizeof adf);
    check(save_slot(slot, fill_packed, 0) == SAVE_OK, "a copy that reads on its last try is read");
    check(memcmp(adf + TRACK_OF(slot, newest) * NOX_TRACK_BYTES, snap + TRACK_OF(slot, newest) * NOX_TRACK_BYTES,
                 NOX_TRACK_BYTES) == 0, "the readable newer copy is not written");
    newest = changed_copy(slot, snap);       /* the copy just written is the newest now */
    memcpy(before, adf, sizeof adf);
    unreadable_copy(TRACK_OF(slot, newest), WAR_SAVE_TRIES, 0);
    pattern = next_pattern();
    check(save_slot(slot, fill_packed, 0) == SAVE_IO, "a copy that fails every try is not written over");
    check(written == 0 && memcmp(adf, before, sizeof adf) == 0, "the failed attempt stores nothing");
    check(unreadable_reads == 0, "a failed copy was read WAR_SAVE_TRIES times");
    check(save_slot(slot, fill_packed, 0) == SAVE_OK, "the copy reads again once its reads are used up");
    unreadable = -1;
    protect_others(slot);
}

/* A raw save's tail (the second track of its copy) that does not read: the copy is unreadable, the older save reads, and
   the first attempt writes nothing. */
static void unreadable_tail(int slot)
{
    unsigned long pa, pb, pc;
    int a_copy, b_copy;
    cut = -1;
    unreadable = -1;
    pa = next_pattern();
    pattern = pa;
    memcpy(snap, adf, sizeof adf);
    check(save_slot(slot, fill_raw, 0) == SAVE_OK, "write raw A");
    a_copy = changed_copy(slot, snap);
    pb = next_pattern();
    pattern = pb;
    memcpy(snap, adf, sizeof adf);
    check(save_slot(slot, fill_raw, 0) == SAVE_OK, "write raw B");
    b_copy = changed_copy(slot, snap);
    check(a_copy != b_copy, "the raw write goes to the other copy");
    memcpy(before, adf, sizeof adf);
    unreadable_copy(TRACK_OF(slot, b_copy) + 1, -1, 5);
    pattern = next_pattern();
    check(save_slot(slot, fill_raw, 0) == SAVE_IO, "an unreadable raw tail waits for the player");
    check(written == 0 && memcmp(adf, before, sizeof adf) == 0, "the refused raw write stores nothing");
    expect_slot(slot, fill_raw, pa, "the older raw copy reads while the newer tail cannot");
    pc = next_pattern();
    pattern = pc;
    check(save_slot(slot, fill_raw, 1) == SAVE_OK, "the retry writes over the unreadable raw tail");
    expect_slot(slot, fill_raw, pc, "the retried raw save reads back");
    protect_others(slot);
    unreadable = -1;
}

/* Writes that do not store what they report: a write that stores nothing, and one with a wrong byte, give SAVE_VERIFY. The
   other save stays readable. */
static void verify_failures(int slot)
{
    unsigned long pa;
    cut = -1;
    pa = next_pattern();
    pattern = pa;
    check(save_slot(slot, fill_packed, 0) == SAVE_OK, "write before the verify tests");
    memcpy(before, adf, sizeof adf);
    damage_writes = 1;
    pattern = next_pattern();
    check(save_slot(slot, fill_packed, 0) == SAVE_VERIFY, "a write that stores nothing is reported as SAVE_VERIFY");
    check(memcmp(adf, before, sizeof adf) == 0, "the stored image is unchanged");
    expect_slot(slot, fill_packed, pa, "the save before a write that stored nothing reads");
    damage_writes = 2;
    pattern = next_pattern();
    check(save_slot(slot, fill_raw, 0) == SAVE_VERIFY, "a raw write with a wrong byte is reported as SAVE_VERIFY");
    damage_writes = 0;
    expect_slot(slot, fill_packed, pa, "the save before a write with a wrong byte reads");
    protect_others(slot);
}

/* Blank copies, and copies that are damaged (their header is not MNW1): a blank slot reads as SAVE_MISSING, one damaged
   copy with a blank other reads as SAVE_DAMAGED. A write over a damaged copy and a blank one needs no retry. */
/* The drive's refusal of a write (SAVE_IO from the drive) is SAVE_WRITE, not SAVE_IO: SAVE_IO says an old copy did not read,
   and the player is then offered a write over it. Nothing is stored, the older save still reads, and Try again (force 1)
   does not write over a readable copy either. A read back that fails after a write is SAVE_VERIFY. */
static void write_errors(int slot)
{
    unsigned long pa;
    cut = -1;
    damage_writes = 0;
    pa = next_pattern();
    pattern = pa;
    check(save_slot(slot, fill_packed, 0) == SAVE_OK, "write before the write-error tests");
    memcpy(before, adf, sizeof adf);
    write_error = SAVE_IO;
    pattern = next_pattern();
    check(save_slot(slot, fill_packed, 0) == SAVE_WRITE, "a write the drive refuses is SAVE_WRITE");
    check(memcmp(adf, before, sizeof adf) == 0, "a refused write stores nothing");
    check(save_slot(slot, fill_raw, 1) == SAVE_WRITE, "a refused raw write is SAVE_WRITE with force 1 too");
    check(memcmp(adf, before, sizeof adf) == 0, "a refused raw write stores nothing");
    write_error = 0;
    expect_slot(slot, fill_packed, pa, "the save before the refused writes reads");
    read_back_error = 1;
    pattern = next_pattern();
    check(save_slot(slot, fill_packed, 0) == SAVE_VERIFY, "a read back that fails after a write is SAVE_VERIFY");
    protect_others(slot);
}

static void damaged_missing(int slot)
{
    WarSave got;
    unsigned long pd;
    cut = -1;
    unreadable = -1;
    memset(adf + TRACK_OF(slot, 0) * NOX_TRACK_BYTES, 0, 4 * NOX_TRACK_BYTES);
    memcpy(before, adf, sizeof adf);
    check(war_save_read(&disk, slot, &got, bytes, &size) == SAVE_MISSING, "blank copies read as SAVE_MISSING");
    adf[TRACK_OF(slot, 0) * NOX_TRACK_BYTES] = 'X';
    check(war_save_read(&disk, slot, &got, bytes, &size) == SAVE_DAMAGED, "a damaged copy beside a blank one reads as SAVE_DAMAGED");
    memcpy(snap, adf, sizeof adf);
    pd = next_pattern();
    pattern = pd;
    check(save_slot(slot, fill_packed, 0) == SAVE_OK, "a write over a damaged copy and a blank one goes ahead");
    check(changed_copy(slot, snap) == 0, "the damaged copy is the target");
    expect_slot(slot, fill_packed, pd, "the save over a damaged copy reads back");
    memset(adf + TRACK_OF(slot, 0) * NOX_TRACK_BYTES, 0, 2 * NOX_TRACK_BYTES);
    adf[TRACK_OF(slot, 1) * NOX_TRACK_BYTES] = 'X';
    check(war_save_read(&disk, slot, &got, bytes, &size) == SAVE_DAMAGED, "a damaged copy beside a blank one reads as SAVE_DAMAGED (copy 1)");
    memcpy(snap, adf, sizeof adf);
    pd = next_pattern();
    pattern = pd;
    check(save_slot(slot, fill_packed, 0) == SAVE_OK, "the write over the blank copy 0 goes ahead");
    check(changed_copy(slot, snap) == 0, "the blank copy is written where no copy is valid");
    expect_slot(slot, fill_packed, pd, "the save over the blank copy reads back");
    protect_others(slot);
}

int main(int argc, char **argv)
{
    check(argc == 2 || argc == 3, "usage: war_save_test output.adf [test]");
    only = argc == 3 ? argv[2] : 0;
    core_wars(argv[1]);
    if (wanted("cuts")) cuts();
    if (wanted("cut_raw_slot2")) cut_older(1, fill_raw, 0);
    if (wanted("cut_packed")) {
        cut_older(0, fill_packed, 1);
        cut_older(1, fill_packed, 1);
    }
    if (wanted("unreadable")) {
        unreadable_newer(1, fill_packed, "a write over an unreadable newer copy waits for the player");
        unreadable_newer(0, fill_raw, "a raw write over an unreadable newer copy waits for the player");
    }
    if (wanted("unreadable_tail")) unreadable_tail(0);
    if (wanted("retries")) retries(1);
    if (wanted("verify")) verify_failures(0);
    if (wanted("write_errors")) write_errors(0);
    if (wanted("damaged_missing")) damaged_missing(1);
    if (only) {
        printf("war save: %s passed\n", only);
        return 0;
    }
    printf("war save: free war and mission, %u core bytes each, checksums and 200 resumed ticks match\n", (unsigned)core_size);
    printf("war save: cuts at every sector of both copies, unreadable copies and tails, retries, SAVE_VERIFY, damaged and "
           "missing copies, write protection: passed\n");
    return 0;
}
