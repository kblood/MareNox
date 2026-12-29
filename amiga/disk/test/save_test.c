/* The PC's test of the saved progress (amiga/disk/save.c). Every check prints nothing when it passes; the last line says how
   many checks ran and how many failed. Run: clang -std=c89 -Wall -Wextra -pedantic -Werror -fsanitize=address,undefined
   -o save_test ../save.c ../floppy.c save_test.c, then ./save_test. Plain C89. */
#include <stdio.h>
#include <string.h>
#include "../save.h"
#include "../floppy.h"

static int checks, failed;

static void check(int ok, const char *what, int line)
{
    checks++;
    if (!ok) {
        failed++;
        printf("fail at line %d: %s\n", line, what);
    }
}

#define CHECK(ok, what) check((ok), (what), __LINE__)

static unsigned long seed = 12345;

static unsigned int next_random(void)
{
    seed = seed * 1103515245UL + 12345UL;
    return (unsigned int)((seed >> 8) & 0xFFFF);
}

static void random_record(SaveData *d)
{
    int i, j;
    for (i = 0; i < SAVE_SIDES; i++)
        for (j = 0; j < SAVE_MISSIONS; j++)
            d->won[i][j] = (unsigned char)(next_random() & 1);
    d->lang = (unsigned char)(next_random() & 1);
    d->sound = (unsigned char)(next_random() % 9);
}

static int same_record(const SaveData *a, const SaveData *b)
{
    return memcmp(a, b, sizeof *a) == 0;
}

static void zero_sector(unsigned char *s)
{
    memset(s, 0, SAVE_SECTOR);
}

static void test_round_trip(void)
{
    unsigned long counters[4];
    int i, k;
    counters[0] = 1UL;
    counters[1] = 0x12345678UL;
    counters[2] = 0x7FFFFFFFUL;
    counters[3] = 0xFFFFFFFFUL;
    for (k = 0; k < 4; k++)
        for (i = 0; i < 50; i++) {
            SaveData d, back;
            unsigned long n = 0;
            unsigned char s[SAVE_SECTOR];
            random_record(&d);
            save_pack(&d, counters[k], s);
            CHECK(save_unpack(s, &back, &n), "a packed copy reads back");
            CHECK(same_record(&d, &back), "the record reads back as it was packed");
            CHECK(n == counters[k], "the counter reads back");
        }
}

static void test_sound_clamp(void)
{
    SaveData d, back;
    unsigned long n;
    unsigned char s[SAVE_SECTOR];
    memset(&d, 0, sizeof d);
    d.sound = 200;
    save_pack(&d, 3UL, s);
    CHECK(save_unpack(s, &back, &n), "a sound level above 8 is packed as 8");
    CHECK(back.sound == 8, "sound level 200 reads back as 8");
}

static void test_blank(void)
{
    unsigned char a[SAVE_SECTOR], b[SAVE_SECTOR];
    SaveData d;
    unsigned long n = 7;
    int slot = 9;
    zero_sector(a);
    zero_sector(b);
    CHECK(save_pick(a, b, &d, &n, &slot) == 0, "a blank disk has no record");
    CHECK(slot == -1, "a blank disk gives slot -1");
    CHECK(save_target(a, b) == 0, "a blank disk writes copy 0 first");
}

static void test_newer_wins(void)
{
    SaveData old, new_, got;
    unsigned char a[SAVE_SECTOR], b[SAVE_SECTOR];
    unsigned long n = 0;
    int slot = -1;
    random_record(&old);
    random_record(&new_);
    save_pack(&old, 4UL, a);
    save_pack(&new_, 5UL, b);
    CHECK(save_pick(a, b, &got, &n, &slot) == 1, "two copies: one is picked");
    CHECK(slot == 1 && n == 5UL, "the newer copy (counter 5, slot 1) is picked");
    CHECK(same_record(&got, &new_), "the newer copy's record is read");
    CHECK(save_target(a, b) == 0, "the older copy (slot 0) is the next target");
    save_pack(&old, 9UL, a);
    CHECK(save_pick(a, b, &got, &n, &slot) == 1 && slot == 0 && n == 9UL, "a newer copy in slot 0 wins over slot 1");
    CHECK(save_target(a, b) == 1, "then slot 1 is the target");
}

static void test_one_copy(void)
{
    SaveData d, got;
    unsigned char a[SAVE_SECTOR], b[SAVE_SECTOR];
    unsigned long n = 0;
    int slot = -1;
    random_record(&d);
    save_pack(&d, 1UL, a);
    zero_sector(b);
    CHECK(save_pick(a, b, &got, &n, &slot) == 1 && slot == 0, "one copy is read from slot 0");
    CHECK(save_target(a, b) == 1, "an empty slot 1 is the target");
    CHECK(save_target(b, a) == 0, "an empty slot 0 is the target when slot 1 holds it");
}

/* A write cut at byte k: the new record's first k bytes, then the old copy's bytes. The result must be the old record or the
   new one, never garbage. */
static void test_cut_write(void)
{
    SaveData old, new_, got;
    unsigned char a[SAVE_SECTOR], newcopy[SAVE_SECTOR], other[SAVE_SECTOR];
    unsigned long n = 0;
    int k, slot = -1, bad = 0;
    random_record(&old);
    random_record(&new_);
    save_pack(&old, 6UL, a);            /* the copy in slot 0 holds the old record */
    save_pack(&new_, 7UL, newcopy);     /* the new record, counter 7, is written over slot 1 */
    save_pack(&old, 6UL, other);
    for (k = 0; k <= SAVE_SECTOR; k++) {
        unsigned char b[SAVE_SECTOR];
        int i;
        memcpy(b, other, SAVE_SECTOR);
        for (i = 0; i < k; i++)
            b[i] = newcopy[i];
        if (save_pick(a, b, &got, &n, &slot) != 1)
            bad++;
        else if (k == SAVE_SECTOR) {
            if (!same_record(&got, &new_) || n != 7UL || slot != 1)
                bad++;
        } else if (k < SAVE_SECTOR) {
            if (!(same_record(&got, &old) && n == 6UL && slot == 0)) {
                /* a cut between identical bytes can leave the copy whole: it must then read as the new record */
                if (!(same_record(&got, &new_) && n == 7UL))
                    bad++;
            }
        }
    }
    CHECK(bad == 0, "a write cut at any byte leaves the old or the new record");
    CHECK(save_target(a, other) == 1, "the target of the next write is the slot that a cut could damage");
}

static void test_bit_flips(void)
{
    SaveData d, got;
    unsigned char s[SAVE_SECTOR], z[SAVE_SECTOR];
    unsigned long n = 0;
    int i, bit, accepted = 0;
    random_record(&d);
    save_pack(&d, 11UL, s);
    zero_sector(z);
    for (i = 0; i < SAVE_SECTOR; i++)
        for (bit = 0; bit < 8; bit++) {
            unsigned char t[SAVE_SECTOR];
            memcpy(t, s, SAVE_SECTOR);
            t[i] ^= (unsigned char)(1 << bit);
            if (save_unpack(t, &got, &n))
                accepted++;
        }
    CHECK(accepted == 0, "every single-bit change to a copy is rejected");
}

static void test_range_checks(void)
{
    SaveData d, got;
    unsigned char s[SAVE_SECTOR];
    unsigned long n = 0;
    memset(&d, 0, sizeof d);
    save_pack(&d, 2UL, s);
    s[8] = 2;                           /* a won byte that is not 0 or 1 */
    {
        /* recompute the checksum so only the range is wrong */
        unsigned long c = 0;
        int i;
        for (i = 0; i < 508; i++)
            c = ((((c << 1) | (c >> 31)) & 0xFFFFFFFFUL) ^ s[i]);
        s[508] = (unsigned char)(c >> 24);
        s[509] = (unsigned char)(c >> 16);
        s[510] = (unsigned char)(c >> 8);
        s[511] = (unsigned char)c;
    }
    CHECK(save_unpack(s, &got, &n) == 0, "a copy with a won byte of 2 is rejected even with its checksum right");
}

static void test_wrap(void)
{
    SaveData a, b, d;
    unsigned long count;
    int slot;
    unsigned char first[SAVE_SECTOR], second[SAVE_SECTOR];
    random_record(&a);
    random_record(&b);
    save_pack(&a, 0xFFFFFFFFUL, first);
    save_pack(&b, 1, second);
    CHECK(save_pick(first, second, &d, &count, &slot) && count == 1 && slot == 1 && same_record(&d, &b),
          "counter 1 is newer after wrap");
    CHECK(save_target(first, second) == 0, "write over the pre-wrap copy next");
}

/* Apply each possible prefix of the new physical write to a track with a good old copy. The emulator's DD track is
   6334 words long. Real drives can also have a slightly different circumference and splice position. */
static void test_track_cut(int target, unsigned int circumference, int drift)
{
    static unsigned short encoded[NOX_WRITE_WORDS], disk[NOX_RAW_BYTES / 2];
    static unsigned char raw[NOX_RAW_BYTES], data[NOX_TRACK_BYTES], back[NOX_TRACK_BYTES];
    unsigned char got[NOX_SECTORS];
    SaveData before, after, d;
    unsigned long count;
    unsigned int cut, i;
    int slot, bad = 0;
    int origin = (target ? NOX_WRITE_SPLIT : 0) + drift;
    unsigned char *a = data + SAVE_FIRST * SAVE_SECTOR, *b = data + SAVE_SECOND * SAVE_SECTOR;
    unsigned char *old = target ? a : b, *next = target ? b : a;
    random_record(&before);
    random_record(&after);
    memset(data, 0, sizeof data);
    memcpy(data + SAVE_MARK_FIRST * SAVE_SECTOR, SAVE_MARK, sizeof SAVE_MARK);
    memcpy(data + SAVE_MARK_SECOND * SAVE_SECTOR, SAVE_MARK, sizeof SAVE_MARK);
    save_pack(&before, 10, old);
    nox_floppy_encode(encoded, SAVE_TRACK, data, !target);
    for (i = 0; i < circumference; i++)
        disk[i] = 0xAAAA;
    for (i = 0; i < NOX_WRITE_WORDS; i++)
        disk[(i + (target ? 0 : NOX_WRITE_SPLIT)) % circumference] = encoded[i];
    save_pack(&after, 11, next);
    nox_floppy_encode(encoded, SAVE_TRACK, data, target);
    for (cut = 0; cut <= NOX_WRITE_WORDS; cut++) {
        for (i = 0; i < NOX_RAW_BYTES / 2; i++) {
            unsigned short w = disk[i % circumference];
            raw[2 * i] = (unsigned char)(w >> 8);
            raw[2 * i + 1] = (unsigned char)w;
        }
        memset(got, 0, sizeof got);
        memset(back + SAVE_FIRST * SAVE_SECTOR, 0, SAVE_SECTOR);
        memset(back + SAVE_SECOND * SAVE_SECTOR, 0, SAVE_SECTOR);
        nox_floppy_decode(raw, SAVE_TRACK, back, got);
        if (!save_pick(back + SAVE_FIRST * SAVE_SECTOR, back + SAVE_SECOND * SAVE_SECTOR, &d, &count, &slot) ||
            !((count == 10 && same_record(&d, &before)) || (count == 11 && same_record(&d, &after))))
            bad++;
        if (cut < NOX_WRITE_WORDS)
            disk[(cut + origin + circumference) % circumference] = encoded[cut];
    }
    CHECK(bad == 0, "cut at any MFM word preserves the old or the complete new record");
    CHECK(count == 11 && slot == target, "whole write makes the new copy current");
    CHECK(memcmp(data, back, sizeof data) == 0, "whole track reads back byte for byte");
}

/* A record sector that did not read is not written over at the first attempt (-1): it may hold the newest record. Its
   bytes are taken as empty only after the player's retry (force 1). */
static void test_unread_copy(void)
{
    SaveData old, new_;
    unsigned char a[SAVE_SECTOR], b[SAVE_SECTOR], blank[SAVE_SECTOR];
    random_record(&old);
    random_record(&new_);
    save_pack(&old, 6UL, a);
    save_pack(&new_, 7UL, b);
    zero_sector(blank);
    CHECK(save_plan(a, b, 1, 1, 0) == 0, "two read copies: the older (slot 0) is the target, as before");
    CHECK(save_plan(b, a, 1, 1, 0) == 1, "two read copies: the older (slot 1) is the target, as before");
    CHECK(save_plan(a, b, 1, 0, 0) == -1, "copy 1 did not read: nothing is written at the first attempt");
    CHECK(save_plan(a, b, 0, 1, 0) == -1, "copy 0 did not read: nothing is written at the first attempt");
    CHECK(save_plan(a, b, 0, 0, 0) == -1, "neither copy read: nothing is written at the first attempt");
    CHECK(save_plan(a, blank, 1, 0, 1) == 1, "copy 1 did not read, forced: copy 1 is the target");
    CHECK(save_plan(blank, b, 0, 1, 1) == 0, "copy 0 did not read, forced: copy 0 is the target");
    CHECK(save_plan(a, b, 0, 0, 1) == 0, "neither read, forced: copy 0 is the target");
    CHECK(save_plan(a, b, 1, 1, 1) == save_target(a, b), "a forced plan with both read is save_target");
}

/* The newest record sits in a sector that did not read (copy 1 holds counter 7, copy 0 counter 6). The plan must not
   overwrite copy 1 at the first attempt, though copy 0 looks like the only valid one. */
static void test_newest_unread(void)
{
    SaveData old, new_;
    unsigned char a[SAVE_SECTOR], b[SAVE_SECTOR], zero[SAVE_SECTOR];
    random_record(&old);
    random_record(&new_);
    save_pack(&old, 6UL, a);
    save_pack(&new_, 7UL, b);
    zero_sector(zero);
    CHECK(save_plan(a, zero, 1, 0, 0) == -1, "the newest copy did not read: it is not written over at the first attempt");
    CHECK(save_plan(a, zero, 1, 0, 1) == 1, "the newest copy did not read, forced: it is the target");
}

int main(void)
{
    test_round_trip();
    test_sound_clamp();
    test_blank();
    test_newer_wins();
    test_one_copy();
    test_cut_write();
    test_bit_flips();
    test_range_checks();
    test_wrap();
    test_track_cut(0, 6250, 0);
    test_track_cut(1, 6250, 0);
    test_track_cut(0, 6334, -30);
    test_track_cut(1, 6334, 30);
    test_unread_copy();
    test_newest_unread();
    printf("save test: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
