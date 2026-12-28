/* Saved games (core/save.c): a war is played, saved, played on, loaded and played on again; the checksums must be the same, and the
 * save made after the load must be the same bytes. Every pair of sides on several maps, and every mission. Then damaged files:
 * every byte of the head, random bytes, every cut length: all refused, and no crash (with -fsanitize on the PC).
 *
 *   save                          the whole test (run.py builds it with -DNOX_SAVE -DNOX_MISSIONS)
 *   save write FILE NR            (PC, -DSAVE_FILES) play a war, save it to FILE, print the checksums after; NR -1: a war, else a mission
 *   save read FILE NR             (PC) play another war, load FILE, print the checksums after: they must be those of write
 * Built with -DSMALL for the simulated 6502: fewer ticks, pairs, maps and missions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../nox.h"
#include "../save.h"
#include "../mission.h"
#include "../missions.h"
#include "../maps/maps.h"

#ifdef SMALL
#define BUF 9728                          /* the 6502 build: 20 units and 12 buildings a side, a save is about 9.2 KB */
#else
#define BUF 11264                         /* a save is about 10.4 KB (32 x 32 tiles); the test keeps one file at a time */
#endif
#ifdef SMALL
#define BEFORE 100
#define AFTER 300
#define PAIRS 6
#define MAPS_USED 1
#define MISS_STEP 1
#define CUTS 200
#define DAMAGE 200
#else
#define BEFORE 300
#define AFTER 1500
#define PAIRS 6
#define MAPS_USED 4
#define MISS_STEP 1
#define CUTS 0                            /* 0: every cut length */
#define DAMAGE 200
#endif

#ifdef SMALL                              /* the 6502 has 64 KB: only what is used is linked */
static const nox_u8 *const MAPS[1] = {map_open};
#define NMISS 2
static const nox_u8 *const RULE[NMISS] = {msn_rules_quorum_1, msn_rules_remnant_2};
static const nox_u8 *const ROW[NMISS] = {msn_map_quorum_1, msn_map_remnant_2};
#else
static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
#define NMISS 18
#define RULE nox_msn_rules
#define ROW nox_msn_map
#endif
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
static const nox_u8 PAIR[6][2] = {{0, 1}, {1, 0}, {0, 2}, {2, 0}, {1, 2}, {2, 1}};

static nox_u8 file[BUF];                  /* the save being made */
static nox_u16 flen;
static const nox_u8 *gsrc;                /* what get reads */
static nox_u16 glen, gpos;
static nox_u16 hash_a, hash_b, hash_n;    /* of the bytes given to put_hash */
static int live;                          /* wars still going at the end of a round trip */
static nox_u16 sums1[AFTER / 100], sums2[AFTER / 100];

static void put_mem(const void *b, nox_u16 n)
{
    const nox_u8 *s = b;
    while (n--) {
        if (flen < BUF) {
            file[flen++] = *s;
        }
        s++;
    }
}

static nox_u16 get_mem(void *b, nox_u16 n)
{
    nox_u8 *d = b;
    nox_u16 k = 0;
    while (k < n && gpos < glen) {
        d[k++] = gsrc[gpos++];
    }
    return k;
}

static void put_hash(const void *b, nox_u16 n)
{
    const nox_u8 *s = b;
    while (n--) {
        hash_a = (nox_u16)(hash_a + *s);
        hash_b = (nox_u16)(hash_b + hash_a);
        hash_n++;
        s++;
    }
}

static void war(nox_u8 a, nox_u8 b, nox_u8 map, nox_u16 seed)
{
    nox_start(MAPS[map], a, b, (nox_u8)(seed * 7 % NOX_SUN_LOOP), (nox_u16)(seed * 7919 + 1));
    nox_put_bld(MAIN[a], 3, 3);
    nox_put_bld(MAIN[b], 26, 27);
    nox_computer(0);
    nox_computer(1);
    /* the levels change with the seed (easy, normal, hard in turn), so the saves of an easy and a hard war are tried too */
    nox_level(0, (nox_u8)(seed % 3));
    nox_level(1, (nox_u8)((seed / 3) % 3));
}

static void play(nox_u16 n, nox_u16 *sums)
{
    nox_u16 i;
    for (i = 1; i <= n; i++) {
        nox_tick();
        if (sums && i % 100 == 0) {
            sums[i / 100 - 1] = nox_checksum();
        }
    }
}

static int same_sums(const nox_u16 *a, const nox_u16 *b)
{
    nox_u16 i;
    for (i = 0; i < AFTER / 100; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

/* One round trip: the war is saved after BEFORE ticks, played on, loaded (a mission: given its number again) and played on:
 * the checksums are the same, and the save made after the load is the same bytes. */
static int round_trip(nox_u8 nr, nox_u8 a, nox_u8 b, nox_u8 map, nox_u16 seed, nox_u16 *bytes)
{
    nox_u16 n1, n2, ha, hb, na;
    nox_u8 r;
    if (nr != NOX_NONE) {
        if (nox_mission(RULE[nr], ROW[nr], (nox_u16)(77 + nr))) {
            return 0;
        }
        nox_save_mission(nr, RULE[nr]);
    } else {
        war(a, b, map, seed);
    }
    play(BEFORE, 0);
    flen = 0;
    n1 = nox_save(put_mem);
    ha = 0;
    hb = 0;
    na = 0;
    while (na < flen) {
        ha = (nox_u16)(ha + file[na]);
        hb = (nox_u16)(hb + ha);
        na++;
    }
    play(AFTER, sums1);
    if (nr != NOX_NONE) {
        nox_save_mission(nr, RULE[nr]);
    }
    gsrc = file;
    glen = flen;
    gpos = 0;
    r = nox_load(get_mem);
    *bytes = n1;
    if (r != NOX_SAVE_OK || n1 != flen || n1 == 0) {
        return 0;
    }
    hash_a = hash_b = hash_n = 0;
    n2 = nox_save(put_hash);
    if (n2 != n1 || hash_n != n1 || hash_a != ha || hash_b != hb) {
        return 0;
    }
    play(AFTER, sums2);
    if (nox_winner() == NOX_NONE) {
        live++;
    }
    return same_sums(sums1, sums2);
}

/* A load of a damaged copy is refused, and the war it leaves runs. */
static int refused(const nox_u8 *b, nox_u16 n, nox_u8 nr)
{
    nox_u8 r;
    if (nr != NOX_NONE) {
        nox_save_mission(nr, RULE[nr]);
    }
    gsrc = b;
    glen = n;
    gpos = 0;
    r = nox_load(get_mem);
    play(3, 0);
    return r != NOX_SAVE_OK;
}

static unsigned long rng = 12345UL;
static nox_u16 rnd(nox_u16 n)
{
    rng = rng * 1103515245UL + 12345UL;
    return (nox_u16)(((rng >> 16) & 0x7fff) % n);
}

static int file_write(const char *path, int nr)
{
#ifdef SAVE_FILES
    FILE *f;
    nox_u16 s[AFTER / 100], i;
    if (nr >= 0) {
        if (nox_mission(RULE[nr], ROW[nr], (nox_u16)(77 + nr))) {
            return 1;
        }
        nox_save_mission((nox_u8)nr, RULE[nr]);
    } else {
        war(0, 1, 1, 9);
    }
    play(BEFORE, 0);
    flen = 0;
    if (!nox_save(put_mem)) {
        return 2;
    }
    f = fopen(path, "wb");
    if (!f || fwrite(file, 1, flen, f) != flen) {
        return 3;
    }
    fclose(f);
    play(AFTER, s);
    for (i = 0; i < AFTER / 100; i++) {
        printf("C %u %04x\n", (unsigned)(i + 1), s[i]);
    }
    printf("written %u bytes\n", (unsigned)flen);
    return 0;
#else
    (void)path;
    (void)nr;
    return 4;
#endif
}

static int file_read(const char *path, int nr)
{
#ifdef SAVE_FILES
    FILE *f;
    nox_u16 s[AFTER / 100], i;
    nox_u8 r;
    f = fopen(path, "rb");
    if (!f) {
        return 1;
    }
    glen = (nox_u16)fread(file, 1, BUF, f);
    fclose(f);
    war(2, 0, 5, 3);                      /* another war in between */
    play(700, 0);
    gsrc = file;
    gpos = 0;
    if (nr >= 0) {
        nox_save_mission((nox_u8)nr, RULE[nr]);
    }
    r = nox_load(get_mem);
    printf("L %u\n", (unsigned)r);
    if (r) {
        return 2;
    }
    play(AFTER, s);
    for (i = 0; i < AFTER / 100; i++) {
        printf("C %u %04x\n", (unsigned)(i + 1), s[i]);
    }
    return 0;
#else
    (void)path;
    (void)nr;
    return 4;
#endif
}

int main(int argc, char **argv)
{
    int wrong = 0, cases = 0, p, m, i, k;
    nox_u16 bytes = 0, tried = 0, gone = 0, n;
    nox_u8 nr;

    if (argc == 4 && !strcmp(argv[1], "write")) {
        return file_write(argv[2], atoi(argv[3]));
    }
    if (argc == 4 && !strcmp(argv[1], "read")) {
        return file_read(argv[2], atoi(argv[3]));
    }

    for (p = 0; p < PAIRS; p++) {
        for (m = 0; m < MAPS_USED; m++) {
            cases++;
            if (!round_trip(NOX_NONE, PAIR[p][0], PAIR[p][1], (nox_u8)m, (nox_u16)(1 + 3 * p + 7 * m), &n)) {
                wrong++;
                printf("WRONG side %u %u map %d\n", PAIR[p][0], PAIR[p][1], m);
            }
            if (!bytes) {
                bytes = n;
            }
        }
    }
    for (i = 0; i < NMISS; i += MISS_STEP) {
        if (!RULE[i]) {
            continue;
        }
        cases++;
        nr = (nox_u8)i;
        if (!round_trip(nr, 0, 0, 0, 0, &n)) {
            wrong++;
            printf("WRONG mission %d\n", i);
        }
    }
    printf("saves: %d cases, %d wrong, %d still going, %u bytes a save\n", cases, wrong, live, (unsigned)bytes);

    /* damaged files: a plain war and a mission, made after BEFORE ticks */
    for (k = 0; k < 2; k++) {
        nr = k ? 0 : NOX_NONE;
        if (nr != NOX_NONE) {
            nox_mission(RULE[0], ROW[0], 77);
            nox_save_mission(0, RULE[0]);
        } else {
            war(0, 2, 2, 4);
        }
        play(BEFORE, 0);
        flen = 0;
        n = nox_save(put_mem);
        for (i = 0; i < 9; i++) {           /* every byte of the head, three ways */
            nox_u8 x, keep = file[i];
            for (x = 0; x < 3; x++) {
                file[i] = (nox_u8)(keep ^ (x == 0 ? 1 : x == 1 ? 0x80 : 0xFF));
                tried++;
                if (refused(file, n, nr)) {
                    gone++;
                }
            }
            file[i] = keep;
        }
        for (i = 0; i < DAMAGE; i++) {      /* random bytes, anywhere */
            nox_u16 at = rnd(n);
            nox_u8 keep = file[at];
            file[at] = (nox_u8)(keep ^ (1 + rnd(255)));
            tried++;
            if (refused(file, n, nr)) {
                gone++;
            }
            file[at] = keep;
        }
        if (CUTS) {
            for (i = 0; i < CUTS; i++) {
                tried++;
                if (refused(file, rnd(n), nr)) {
                    gone++;
                }
            }
        } else {
            for (i = 0; i < n; i++) {        /* every cut length */
                tried++;
                if (refused(file, i, nr)) {
                    gone++;
                }
            }
        }
        file[n] = 0;                        /* one byte too many */
        tried++;
        if (refused(file, (nox_u16)(n + 1), nr)) {
            gone++;
        }
    }
    printf("damaged: %u files, %u refused\n", (unsigned)tried, (unsigned)gone);
    return wrong || gone != tried;
}
