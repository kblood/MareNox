/* War saves on an ADF, including the worst-case raw record and a torn write
   at every sector boundary of both copies. The drive callbacks mirror its
   decoded sector interface. The independent progress track is a sentinel. */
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

static unsigned char adf[ADF_BYTES], before[ADF_BYTES], track_bytes[NOX_TRACK_BYTES];
static unsigned char bytes[WAR_SAVE_ROOM], reference[WAR_SAVE_ROOM];
static int cut = -1, protected_disk, unreadable = -1, written;
static unsigned short at, size, core_size;
static unsigned long pattern;

static void check(int ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "war save: %s (cut at sector %d)\n", what, cut);
        exit(1);
    }
}

static int read_track(unsigned long track, unsigned char *out, unsigned char *got)
{
    memcpy(out, adf + track * NOX_TRACK_BYTES, NOX_TRACK_BYTES);
    memset(got, 1, NOX_SECTORS);
    if ((int)track == unreadable) got[0] = 0;
    return SAVE_OK;
}

static int write_track(unsigned long track, const unsigned char *data)
{
    unsigned char *to = adf + track * NOX_TRACK_BYTES;
    int sector;
    check(track >= WAR_SAVE_FIRST_TRACK && track < SAVE_TRACK, "writes stay in the war area");
    if (protected_disk) return SAVE_PROTECTED;
    for (sector = 0; sector < NOX_SECTORS; sector++) {
        if (written == cut) return SAVE_NO_DISK;
        memcpy(to + sector * SAVE_SECTOR, data + sector * SAVE_SECTOR, SAVE_SECTOR);
        written++;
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
        check(war_save_write(&disk, slot, s, bytes, fill_core) == SAVE_OK, "save core war");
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
    check(war_save_write(&disk, 0, &info, bytes, fill_raw) == SAVE_OK, "write raw fallback");
    for (turn = 0; turn < 2; turn++) {
        memcpy(before, adf, sizeof adf);
        target = WAR_SAVE_FIRST_TRACK + 2 * turn;
        for (i = 0; i < 2 * NOX_SECTORS; i++) {
            memcpy(adf, before, sizeof adf);
            cut = i;
            written = 0;
            pattern = last + 1;
            check(war_save_write(&disk, 0, &info, bytes, fill_raw) == SAVE_NO_DISK, "interrupted raw write");
            check(war_save_read(&disk, 0, &got, bytes, &size) == SAVE_OK, "previous copy after an interrupted write");
            pattern = last;
            fill_raw(reference);
            check(size == WAR_SAVE_ROOM && memcmp(bytes, reference, size) == 0, "the previous bytes survive");
            protect_others(0);
        }
        memcpy(adf, before, sizeof adf);
        cut = -1;
        pattern = ++last;
        check(war_save_write(&disk, 0, &info, bytes, fill_raw) == SAVE_OK, "complete raw replacement");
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
    check(war_save_write(&disk, 0, &info, bytes, fill_raw) == SAVE_PROTECTED, "write-protection status");
    check(memcmp(adf, before, sizeof adf) == 0, "write protection leaves the entire ADF untouched");
}

int main(int argc, char **argv)
{
    check(argc == 2, "usage: war_save_test output.adf");
    core_wars(argv[1]);
    cuts();
    printf("war save: free war and mission, %u core bytes each, checksums and 200 resumed ticks match\n", (unsigned)core_size);
    printf("war save: %d sector cuts across both copy directions, CRC damage, read errors and write protection passed\n",
           4 * NOX_SECTORS);
    return 0;
}
