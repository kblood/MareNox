/* Saved games on the PC: three places by hand and one the game writes by itself (SAVE_AUTO). A file is a head of the PC's own,
 * then the core's bytes (core/save.h). The head holds what game.c, hand.c and view.c know: the mission or free war, the side,
 * the map, the level, the speed, the camera, the counts, the words still on the map, the game time and the date.
 *
 * The head, in order; a number wider than a byte is low byte first:
 *   "MNSV"; the version (2); kind (bit 0: 1 a mission, else a free war; bit 4: our slot, 1 in a free war that the player had as 1;
 *   0.2 saves have 0 there); the mission's index (0 in a free war); side; map; level; speed;
 *   camera x and y (2 bytes each); made and lost (2 each); the game time in ticks (4: the war's own 32-bit clock, see game.c;
 *   the core's counter wraps every 109 minutes); the time saved in seconds since 1970 (4);
 *   the length of the words on the map (2), then the words; the check, 2 bytes, low one first: over all bytes before it, Fletcher
 *   style as in core/save.c (the first sum starts at 1 and adds every byte, the second adds the first after every byte).
 * Then the core's bytes to the end of the file, and nothing after them.
 *
 * Nothing is read into the war before the whole file is checked (the head, the core's head and check, the length): a damaged,
 * cut or foreign file is refused and the war stays as it was. A save is written under a new name (NOXn.NEW). Then the old save
 * (NOXn.SAV) is renamed to NOXn.OLD, the new one to NOXn.SAV, and the old one is removed. So the old save is never removed before
 * the new one stands, on every system (DOS cannot rename over a file). The names are given by plat_save_file (sdl.c: the
 * preferences folder; dos.c and head.c: beside the program or the data). C89, no allocation. Written with core/save.c (the war's
 * bytes). save_recover, at the start, finishes a change that stopped half way: a whole NOXn.NEW with no NOXn.SAV is taken as the
 * save, a NOXn.OLD with no NOXn.SAV is taken back, and a NOXn.OLD beside a NOXn.SAV is removed. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "pc.h"
#include "../core/save.h"

#define PC_MAGIC "MNSV"
#define PC_VERSION 2                      /* 2: the game time is 4 bytes (version 1 saves are refused) */
#define PC_FIXED 29                       /* the head before the words on the map */
#define CORE_VERSION 1                    /* core/save.c */
#define CORE_HEAD 9
#define CORE_PIECE 256

static const char *const PLACE_FILE[SAVE_PLACES] = {"NOX1.SAV", "NOX2.SAV", "NOX3.SAV", "NOXAUTO.SAV"};
static const char *const PLACE_NEW[SAVE_PLACES] = {"NOX1.NEW", "NOX2.NEW", "NOX3.NEW", "NOXAUTO.NEW"};
static const char *const PLACE_OLD[SAVE_PLACES] = {"NOX1.OLD", "NOX2.OLD", "NOX3.OLD", "NOXAUTO.OLD"};

static u8 ck1, ck2;                       /* the check of the bytes so far */
static FILE *io;                          /* the file of the core's bytes, while nox_save or nox_load runs */
static int io_bad;

static void ck_reset(void) { ck1 = 1; ck2 = 0; }

static void ck_add(const u8 *b, unsigned n)
{
    while (n--) {
        ck1 = (u8)(ck1 + *b);
        ck2 = (u8)(ck2 + ck1);
        b++;
    }
}

static void put_le16(u8 *p, unsigned v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void put_le32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }
static unsigned get_le16(const u8 *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }
static u32 get_le32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

static void put_core(const void *bytes, nox_u16 n)
{
    if (io && !io_bad && fwrite(bytes, 1, n, io) != n) io_bad = 1;
}

static nox_u16 get_core(void *bytes, nox_u16 n)
{
    return (nox_u16)fread(bytes, 1, n, io);
}

/* The head of a save as the file has it: the fixed part, the words and the check; buf must hold PC_FIXED + SAVE_SAY + 2. */
static int head_bytes(const SaveInfo *in, u8 *buf)
{
    int n = 0;
    memcpy(buf, PC_MAGIC, 4);
    buf[4] = PC_VERSION;
    buf[5] = (u8)(in->kind | in->me << 4);      /* bit 0: a mission; bit 4: our slot is 1 (0.2 saves: 0) */
    buf[6] = (u8)in->idx;
    buf[7] = (u8)in->side;
    buf[8] = (u8)in->map;
    buf[9] = (u8)in->level;
    buf[10] = (u8)in->speed;
    put_le16(buf + 11, (unsigned)in->cam_x);
    put_le16(buf + 13, (unsigned)in->cam_y);
    put_le16(buf + 15, (unsigned)in->made);
    put_le16(buf + 17, (unsigned)in->lost);
    put_le32(buf + 19, in->ticks);
    put_le32(buf + 23, in->when);
    put_le16(buf + 27, (unsigned)in->say_n);
    n = PC_FIXED;
    memcpy(buf + n, in->say, (size_t)in->say_n);
    n += in->say_n;
    ck_reset();
    ck_add(buf, (unsigned)n);
    buf[n] = ck1;
    buf[n + 1] = ck2;
    return n + 2;
}

static const char *place_path(int place)
{
    return plat_save_file(PLACE_FILE[place]);
}

/* 0 when the file at path is a whole save and in is filled in; SAVE_NONE when there is no file; SAVE_BAD when it is refused. */
static int check_path(const char *path, SaveInfo *in)
{
    FILE *f;
    u8 h[PC_FIXED + SAVE_SAY + 2], cb[CORE_HEAD], piece[CORE_PIECE];
    long size, left;
    unsigned want;
    int k, ok = 1;
    f = fopen(path, "rb");
    if (!f) return SAVE_NONE;
    memset(in, 0, sizeof *in);
    if (fread(h, 1, PC_FIXED, f) != PC_FIXED) ok = 0;
    if (ok && (memcmp(h, PC_MAGIC, 4) || h[4] != PC_VERSION)) ok = 0;
    if (ok) {
        in->kind = h[5] & 1;
        in->me = h[5] >> 4 & 1;
        if (h[5] & ~0x11) ok = 0;
        if (in->kind && in->me) ok = 0;   /* a mission is always our slot 0 */
        in->idx = h[6];
        in->side = h[7];
        in->map = h[8];
        in->level = h[9];
        in->speed = h[10];
        in->cam_x = (int)get_le16(h + 11);
        in->cam_y = (int)get_le16(h + 13);
        in->made = (int)get_le16(h + 15);
        in->lost = (int)get_le16(h + 17);
        in->ticks = get_le32(h + 19);
        in->when = get_le32(h + 23);
        in->say_n = (int)get_le16(h + 27);
        if (in->kind > 1 || in->side > 2 || in->map > 7 || in->level > 2) ok = 0;
        if (in->kind == 1 && in->idx >= SAVE_MISSIONS) ok = 0;
        if (in->speed != 0 && in->speed != 1 && in->speed != 2 && in->speed != 4) ok = 0;
        if (in->say_n >= SAVE_SAY) ok = 0;
    }
    if (ok) {
        if (fread(in->say, 1, (size_t)in->say_n, f) != (size_t)in->say_n || fread(h + PC_FIXED + in->say_n, 1, 2, f) != 2) ok = 0;
        else {
            memcpy(h + PC_FIXED, in->say, (size_t)in->say_n);
            ck_reset();
            ck_add(h, PC_FIXED + (unsigned)in->say_n);
            if (h[PC_FIXED + in->say_n] != ck1 || h[PC_FIXED + in->say_n + 1] != ck2) ok = 0;
        }
    }
    if (ok) {
        in->core_at = ftell(f);
        if (fseek(f, 0, SEEK_END) != 0) ok = 0;
        size = ftell(f);
        left = size - in->core_at;
        if (size < 0 || left < CORE_HEAD + 2) ok = 0;
        if (ok && fseek(f, in->core_at, SEEK_SET) != 0) ok = 0;
    }
    if (ok && fread(cb, 1, CORE_HEAD, f) != CORE_HEAD) ok = 0;
    if (ok && (memcmp(cb, "MNOX", 4) || cb[4] != CORE_VERSION || cb[5] != NOX_WS || cb[6] != NOX_UPS || cb[7] != NOX_BPS)) ok = 0;
    if (ok && cb[8] != (in->kind ? in->idx + 1 : 0)) ok = 0;
    if (ok) {
        /* the core's check: over all its bytes but the last two */
        ck_reset();
        ck_add(cb, CORE_HEAD);
        left -= CORE_HEAD + 2;
        while (ok && left > 0) {
            want = left > CORE_PIECE ? CORE_PIECE : (unsigned)left;
            if (fread(piece, 1, want, f) != want) ok = 0;
            else {
                ck_add(piece, want);
                left -= (long)want;
            }
        }
        if (ok && fread(h, 1, 2, f) != 2) ok = 0;
        if (ok && (h[0] != ck1 || h[1] != ck2)) ok = 0;
    }
    k = fclose(f);
    if (k != 0) return SAVE_BAD;
    return ok ? 0 : SAVE_BAD;
}

/* 0 when the place holds a whole save and in is filled in; SAVE_NONE when there is no file; SAVE_BAD when it is refused. */
int save_info(int place, SaveInfo *in)
{
    if (place < 0 || place >= SAVE_PLACES) return SAVE_NONE;
    return check_path(place_path(place), in);
}

static int there(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != 0;
}

/* The new save goes in place of the old one. The old one is kept under its own name until the new one stands; 0 when all is
 * well. If the new one cannot be put in, the old one is put back and 1 is returned. */
static int put_in_place(const char *tmp, const char *fin, const char *old)
{
    int had = there(fin);
    remove(old);
    if (had && rename(fin, old) != 0) return 1;
    if (rename(tmp, fin) != 0) {
        if (had) rename(old, fin);
        return 1;
    }
    if (had) remove(old);
    return 0;
}

/* At the start, a change that stopped half way is finished. No NOXn.SAV: a whole NOXn.NEW is the save (it was written and not put
 * in yet); else a NOXn.OLD is taken back. A NOXn.OLD beside a NOXn.SAV is left over and is removed. A NEW that is not whole is left
 * alone. */
void save_recover(void)
{
    char nw[520], old[520], sav[520];
    SaveInfo si;
    int p;
    for (p = 0; p < SAVE_PLACES; p++) {
        strcpy(nw, plat_save_file(PLACE_NEW[p]));
        strcpy(old, plat_save_file(PLACE_OLD[p]));
        strcpy(sav, plat_save_file(PLACE_FILE[p]));
        if (there(sav)) {
            remove(old);
            continue;
        }
        if (check_path(nw, &si) == 0) {
            if (rename(nw, sav) == 0) remove(old);
        } else if (there(old)) {
            rename(old, sav);
        }
    }
}

/* The core's bytes of a whole save (save_info checked it): the war is replaced by it. 0 when all is well. The row of a mission
 * is the table row of in->idx (missions.h), or 0 in a free war. */
int save_load(int place, const SaveInfo *in, const u8 *row)
{
    FILE *f;
    nox_u8 r;
    if (place < 0 || place >= SAVE_PLACES) return 1;
    f = fopen(place_path(place), "rb");
    if (!f) return 1;
    if (fseek(f, in->core_at, SEEK_SET) != 0) {
        fclose(f);
        return 1;
    }
    if (in->kind) nox_save_mission((nox_u8)in->idx, row);
    io = f;
    r = nox_load(get_core);
    io = 0;
    fclose(f);
    return r == NOX_SAVE_OK ? 0 : 1;
}

/* The war as it stands, into this place. in is the head's part, its ticks are the war's clock (game.c). row: the mission's row when a mission is on.
 * 0 when all is well, SAVE_FAIL when the file could not be written (the old save is then still there). */
int save_write(int place, SaveInfo *in, const u8 *row)
{
    FILE *f;
    u8 hb[PC_FIXED + SAVE_SAY + 2];
    char tmp[520], old[520], fin[520];
    int hl;
    nox_u16 n;
    if (place < 0 || place >= SAVE_PLACES) return SAVE_FAIL;
    in->when = (u32)time(0);
    hl = head_bytes(in, hb);
    strcpy(tmp, plat_save_file(PLACE_NEW[place]));     /* plat_save_file gives back one buffer: copy each name before the next call */
    strcpy(old, plat_save_file(PLACE_OLD[place]));
    strcpy(fin, plat_save_file(PLACE_FILE[place]));
    if (in->kind) nox_save_mission((nox_u8)in->idx, row);
    f = fopen(tmp, "wb");
    if (!f) return SAVE_FAIL;
    if (fwrite(hb, 1, (size_t)hl, f) != (size_t)hl) {
        fclose(f);
        remove(tmp);
        return SAVE_FAIL;
    }
    io = f;
    io_bad = 0;
    n = nox_save(put_core);
    io = 0;
    if (!n || io_bad) {
        fclose(f);                              /* closed first: a file still open cannot be removed (Windows) */
        remove(tmp);
        return SAVE_FAIL;
    }
    if (fclose(f) != 0) {
        remove(tmp);
        return SAVE_FAIL;
    }
    if (put_in_place(tmp, fin, old) != 0) {     /* the old save is back in its place when this fails */
        remove(tmp);
        return SAVE_FAIL;
    }
    return 0;
}

void save_clear(int place)
{
    if (place >= 0 && place < SAVE_PLACES) remove(place_path(place));
}
