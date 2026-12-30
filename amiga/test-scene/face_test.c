/* The face's frame change on the screen (scene_pic.c's sp_face_swap), checked on the PC after every word written. A row
   that is neither the old frame nor the new one, on the five planes, is counted after each write: the copy in place must
   have at most one such row at a time (the row it is writing), and the rows must change in order. The old way (the
   background put back, then the face drawn) is run as well, and must show many such rows: that proves the check sees the
   fault.

   usage: face_test   (the screen, the face frames and the picture are made here; no files) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/nox_types.h"

static nox_u16 host_dmacon = 0;       /* the blitter is never busy here */
#define REG_DMACONR host_dmacon
static int on_test;                   /* the hook counts only the writes of the copy under test */
static void face_written(const nox_u16 *p);
#define SP_WRITTEN(p) face_written((const nox_u16 *)(p))
#include "../game/scene_pic.c"

#define FX 16                         /* the face's place: a word multiple, as the story's faces are (16 or 240) */
#define FY 88
#define FW 8                          /* bytes a row: 64 dots */
#define FH 64
#define FRAME_BYTES 2048UL            /* four planes of 8 x 64 bytes */
#define WORDS (SCR_ROW_WORDS * SCR_H)  /* a plane of the screen, in words */
#define FACE_WORD0 (FX >> 4)          /* the face's first word of a row, and the words after it */
#define FACE_WORDS (FW / 2)

nox_u16 scr_bits[SCR_PLANES][SCR_ROW_WORDS * SCR_H];
static nox_u16 ground[SCR_PLANES * WORDS], snap_a[SCR_PLANES * WORDS], snap_b[SCR_PLANES * WORDS];
static nox_u8 frame_a[FRAME_BYTES], frame_b[FRAME_BYTES];
static int kinds[FH];                 /* per row of the face: 1 the old frame, 2 the new, 3 both, 0 neither */
static int max_neither, out_of_order, writes;

void scr_palette(const nox_u16 *day, const nox_u16 *night)
{
    (void)day;
    (void)night;
}

void scr_night(int top, int bottom)
{
    (void)top;
    (void)bottom;
}

void *dk_alloc(unsigned long n)
{
    return malloc(n ? (size_t)n : 1);
}

int dk_load(const char *name, void *dest, unsigned long room, unsigned long *size)
{
    (void)name;
    (void)dest;
    (void)room;
    (void)size;
    return 1;                         /* no disk here: the pictures are not read */
}

static unsigned long seed = 12345UL;

static unsigned long next_rand(void)
{
    seed = (1664525UL * seed + 1013904223UL) & 0xFFFFFFFFUL;
    return seed >> 8;
}

/* 1 when the face's row y is the old frame, 2 when it is the new one, 3 when it is both, 0 when it is neither: on all
   five planes and the face's words only. */
static int row_kind(int y)
{
    int p, c, is_a = 1, is_b = 1;
    nox_u16 *now = (nox_u16 *)scr_bits;
    for (p = 0; p < SCR_PLANES; p++)
        for (c = FACE_WORD0; c < FACE_WORD0 + FACE_WORDS; c++) {
            unsigned long w = (unsigned long)p * WORDS + (unsigned long)y * SCR_ROW_WORDS + (unsigned long)c;
            if (now[w] != snap_a[w])
                is_a = 0;
            if (now[w] != snap_b[w])
                is_b = 0;
        }
    return (is_a ? 1 : 0) | (is_b ? 2 : 0);
}

/* Called after each word written by the screen code: the rows of the face are classified, and counted. */
static void face_written(const nox_u16 *p)
{
    int r, neither = 0;
    (void)p;                          /* the rows are looked at, not the word: a row is old, new or neither */
    if (!on_test)
        return;
    writes++;
    for (r = 0; r < FH; r++) {
        kinds[r] = row_kind(FY + r);
        if (kinds[r] == 0)
            neither++;
    }
    if (neither > max_neither)
        max_neither = neither;
    for (r = 1; r < FH; r++)
        if (kinds[r] == 2 && kinds[r - 1] == 1)   /* a new row below an old one: the rows were not copied in order */
            out_of_order++;
}

static int same_screen(const nox_u16 *want)
{
    return memcmp(scr_bits, want, sizeof scr_bits) == 0;
}

static void fill_random(void)
{
    int p, w;
    for (p = 0; p < SCR_PLANES; p++)
        for (w = 0; w < SCR_ROW_WORDS * SCR_H; w++)
            scr_bits[p][w] = (nox_u16)next_rand();
    memcpy(ground, scr_bits, sizeof ground);
}

/* The face A on the ground, drawn with the overlay code as the game does (so the ground is saved). */
static void start_with_face_a(void)
{
    memcpy(scr_bits, ground, sizeof ground);
    sp_begin();
    sp_image(FX, FY, FW, FH, 0, frame_a);
    memcpy(snap_a, scr_bits, sizeof snap_a);
}

static void report_kinds(const char *name)
{
    printf("%s: most rows neither old nor new at one moment %d of %d; rows out of order %d; writes %d\n",
           name, max_neither, FH, out_of_order, writes);
}

int main(void)
{
    int fails = 0, ok;
    unsigned long k;
    if (sp_start() != 0) {
        printf("no memory for the picture code\n");
        return 1;
    }
    for (k = 0; k < FRAME_BYTES; k++) {
        frame_a[k] = (nox_u8)next_rand();
        frame_b[k] = (nox_u8)next_rand();
    }
    fill_random();

    /* the reference: the new face on the ground, drawn the old way with nothing counted */
    memcpy(scr_bits, ground, sizeof ground);
    sp_begin();
    sp_image(FX, FY, FW, FH, 0, frame_b);
    memcpy(snap_b, scr_bits, sizeof snap_b);

    /* the old way: put the background back, then draw the new face. Must fail the check. */
    start_with_face_a();
    max_neither = out_of_order = writes = 0;
    on_test = 1;
    sp_ov_restore();
    sp_image(FX, FY, FW, FH, 0, frame_b);
    on_test = 0;
    report_kinds("old way (background back, then the face)");
    if (max_neither <= 1) {
        printf("FAIL: the check does not see the old way's fault\n");
        fails++;
    }
    if (!same_screen(snap_b)) {
        printf("FAIL: the old way does not end on the new face\n");
        fails++;
    }

    /* the copy in place: the new face over the old one, row by row, all planes of a row together */
    start_with_face_a();
    max_neither = out_of_order = writes = 0;
    on_test = 1;
    ok = sp_face_swap(FX, FY, FW, FH, frame_b);
    on_test = 0;
    report_kinds("copy in place");
    if (!ok) {
        printf("FAIL: sp_face_swap did not copy\n");
        fails++;
    }
    if (max_neither > 1 || out_of_order != 0) {
        printf("FAIL: rows changed out of order, or more than one row was neither frame at a time\n");
        fails++;
    }
    if (!same_screen(snap_b)) {
        printf("FAIL: the copy does not end on the new face on the ground\n");
        fails++;
    }

    /* no face drawn: the copy must refuse and leave the screen as it is */
    memcpy(scr_bits, ground, sizeof ground);
    sp_begin();
    memcpy(snap_a, scr_bits, sizeof snap_a);
    ok = sp_face_swap(FX, FY, FW, FH, frame_b);
    if (ok || !same_screen(snap_a)) {
        printf("FAIL: sp_face_swap copied with no face on the screen\n");
        fails++;
    }

    printf(fails ? "face test: %d failure(s)\n" : "face test: ok\n", fails);
    return fails ? 1 : 0;
}
