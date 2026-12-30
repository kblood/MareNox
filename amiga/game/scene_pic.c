/* The pictures of the story on the Amiga (scene_pic.h). A picture is 160 x 152 dots of 16 colours in four planes (pic-NN, as
   amiga/disk/assets.py makes it); on the screen each dot is two points wide, so a picture byte is one word of a screen row.
   Three buffers in memory hold the pictures (the shown one, the one before it, and one read ahead). The base is kept in the
   screen's planes: a cut or a fade's half is drawn at once, a wipe, a dissolve or a scan changes only what its time moved
   since the last frame, and a shaken or glitched picture only the rows that moved. Parts, faces and stars are overlays: the
   ground under them is saved and put back before the base changes. All of it goes by bytes and words of the planes, never dot by
   dot: a 68000 needs a third of a second for the dots of one face. The base is in planes 0 to 3; plane 4 is the stars' only. The colour effects are the palette's (copper): the colours of the picture and of the overlays, with the blue band
   of a shadow as the night palette. Plain C89. */
#include "disk.h"
#include "screen.h"
#include "scene_pic.h"

#ifndef REG_DMACONR                    /* the PC test (amiga/test-scene) puts a variable here */
#define REG_DMACONR (*(volatile nox_u16 *)0xDFF002UL)
#endif
#ifndef SP_WORD                        /* a word as the screen has it, the left dot first; the PC test turns its bytes round */
#define SP_WORD(v) (v)
#endif
#ifndef SP_WRITTEN                     /* the PC test looks at the screen after each word written; nothing here */
#define SP_WRITTEN(p) ((void)0)
#endif
#define BLIT_BUSY 0x4000
/* What runs for every word of a picture is made for speed; the rest of the program is made for size (make.py). */
#ifdef __GNUC__
#ifndef __clang__
#define HOT __attribute__((optimize("O2", "no-tree-loop-distribute-patterns")))   /* no call of memset: there is no C library */
#endif
#endif
#ifndef HOT
#define HOT
#endif
#define ROW_BYTES 40                   /* a line of one plane of the screen */
#define ROW_WORDS 20                   /* the same in words */
#define PLANE_BYTES 3040UL             /* one plane of a picture: 20 bytes a row, 152 rows */
#define PIC_BYTES (4UL + 4UL * PLANE_BYTES)
#define BUFS 3
#define OV_MAX 18                      /* images a frame: 16 parts and a face */
#define POOL_BYTES 8192UL              /* the ground saved under them (the scenes need 4 240 bytes at most) */
#define STARS 210                      /* 120, 60 and 30 in the three layers */
#define TILES 760                      /* a dissolve's tiles: 40 a row, 19 rows */
#define ROWS_UNKNOWN (-2)              /* rows_pic: the screen's rows are of no one picture */
#define MODE_NONE 0
#define MODE_STEADY 1
#define MODE_FADE 2
#define MODE_INC 3
#define MODE_MOVE 4
#define WHITE 1

/* one image over the base: the words it saved */
struct ov {
    short x, y, h, nw;                 /* x in words; nw words a row */
    unsigned long off;
};

struct star {
    short x, y;
};

struct star_under {                    /* the ground under a star: its byte in the five planes */
    nox_u16 off;
    nox_u8 b[SCR_PLANES];
};

static nox_u16 dbl[256];               /* a picture byte to the word of its eight dots, each two points wide */
static nox_u8 half[512];               /* the same by bytes: the left four dots of byte v at 2 v, the right four after it */
static nox_u8 *bufs[BUFS];
static int buf_id[BUFS];
static int shown_cur = -1, shown_old = -1;
static nox_u8 c64[16][3];
static nox_u8 *pool;
static unsigned long pool_used;
static struct ov ovs[OV_MAX];
static int n_ovs;
static int base_valid, base_mode, base_sw, base_trans;
static int base_cur, base_old;
static unsigned long base_pt, base_dt, base_dur;
static struct sp_fx last_fx;
static int last_fx_valid;
static nox_u16 *row_key;               /* what each row of the screen shows: 0 black, else the picture's row + 1 and its shift */
static int rows_pic;                   /* the picture they are of (-1 black) */
static int plane4_clear;               /* 1 when the plane of the stars is empty but for the stars */
static nox_u16 *tile_hv;               /* the dissolve's number of each tile */
static struct star *stars;
static struct star_under *star_under;
static int n_star_under, stars_layers;
static unsigned long stars_seed;
static int waited_disk;

static int find_buf(int id)
{
    int i;
    if (id < 0)
        return -1;
    for (i = 0; i < BUFS; i++)
        if (buf_id[i] == id)
            return i;
    return -1;
}

/* The buffer holding picture id, loaded into a buffer other than keep1 and keep2 when it is not in memory (-1: black). */
static int get_pic(int id, int keep1, int keep2)
{
    int i;
    unsigned long size = 0;
    char name[8];
    if (id < 0 || id >= 100)
        return -1;
    i = find_buf(id);
    if (i >= 0)
        return i;
    for (i = 0; i < BUFS; i++)
        if (i != keep1 && i != keep2)
            break;
    if (i >= BUFS)
        return -1;
    name[0] = 'p';
    name[1] = 'i';
    name[2] = 'c';
    name[3] = '-';
    name[4] = (char)('0' + (id / 10) % 10);
    name[5] = (char)('0' + id % 10);
    name[6] = 0;
    if (dk_load(name, bufs[i], PIC_BYTES, &size) != 0) {
        unsigned long k;
        for (k = 0; k < PIC_BYTES; k++)
            bufs[i][k] = 0;
    }
    buf_id[i] = id;
    return i;
}

static void wait_blitter(void)
{
    while (REG_DMACONR & BLIT_BUSY)
        ;
}

/* What row y of the screen shows when the picture is moved: dy rows down, shift words to the right. */
static nox_u16 key_of(int y, int dy, int shift)
{
    int sy = y - dy;
    if (sy < 0 || sy >= SP_PH || shift <= -ROW_WORDS || shift >= ROW_WORDS)
        return 0;
    return (nox_u16)((sy + 1) | ((shift + 32) << 8));
}

/* The row y of the base from a picture (or black, 0), as its key says: the words that come from outside are black. */
HOT static void row_base(const nox_u8 *src, int y, nox_u16 key)
{
    int p, k;
    int shift = (key >> 8) - 32;
    nox_u16 *dst = (nox_u16 *)&scr_bits + y * ROW_WORDS;
    const nox_u8 *row = src + 4 + ((key & 255) - 1) * 20;
    if (!src || !key) {
        for (p = 0; p < 4; p++, dst += ROW_WORDS * (SCR_H - 1))
            for (k = 0; k < ROW_WORDS; k++)
                *dst++ = 0;
        return;
    }
    if (shift == 0) {
        const nox_u16 *two = dbl;
        for (p = 0; p < 4; p++, dst += ROW_WORDS * (SCR_H - 1), row += PLANE_BYTES - ROW_WORDS)
            for (k = 0; k < ROW_WORDS / 4; k++) {
                *dst++ = SP_WORD(two[*row++]);
                *dst++ = SP_WORD(two[*row++]);
                *dst++ = SP_WORD(two[*row++]);
                *dst++ = SP_WORD(two[*row++]);
            }
        return;
    }
    for (p = 0; p < 4; p++, dst += ROW_WORDS * SCR_H, row += PLANE_BYTES)
        for (k = 0; k < ROW_WORDS; k++) {
            int from = k - shift;
            dst[k] = from >= 0 && from < ROW_WORDS ? SP_WORD(dbl[row[from]]) : 0;
        }
}

static void clear_plane4(void)
{
    int k;
    if (plane4_clear)
        return;
    for (k = 0; k < SP_PH * ROW_WORDS; k++)
        scr_bits[4][k] = 0;
    plane4_clear = 1;
}

/* The base's picture rows: those that do not show the right row of the picture yet. */
static void base_copy(int id, const nox_u8 *src, int dy, int dxw, const signed char *rowsh)
{
    int y;
    clear_plane4();
    if (!src)
        id = -1;
    for (y = 0; y < SP_PH; y++) {
        nox_u16 key = src ? key_of(y, dy, dxw + (rowsh ? rowsh[y] : 0)) : 0;
        if (rows_pic != ROWS_UNKNOWN && row_key[y] == key && (rows_pic == id || !key))
            continue;
        row_base(src, y, key);
        row_key[y] = key;
    }
    rows_pic = id;
}

/* The rows are those of a picture, after a transition has drawn all of it. */
static void rows_are(int id, const nox_u8 *src)
{
    int y;
    for (y = 0; y < SP_PH; y++)
        row_key[y] = src ? key_of(y, 0, 0) : 0;
    rows_pic = src ? id : -1;
}

static void row_white(int y)
{
    int p, d;
    for (p = 0; p < 4; p++)
        for (d = 0; d < ROW_WORDS; d++)
            scr_bits[p][y * ROW_WORDS + d] = (p == 0) ? 0xFFFF : 0;
}

/* A dissolve's tile (8 x 8 points) from a picture: four dots of it, the left or the right half of a byte. */
HOT static void tile_copy(const nox_u8 *src, int tx, int ty)
{
    int r, p;
    nox_u8 *dst = (nox_u8 *)&scr_bits + ty * 8 * ROW_BYTES + tx;
    const nox_u8 *from = src + 4 + ty * 160 + (tx >> 1), *two = half + (tx & 1);
    if (!src) {
        for (p = 0; p < 4; p++, dst += ROW_BYTES * (SCR_H - 8))
            for (r = 0; r < 8; r++, dst += ROW_BYTES)
                *dst = 0;
        return;
    }
    for (p = 0; p < 4; p++, dst += ROW_BYTES * (SCR_H - 8), from += PLANE_BYTES - 160)
        for (r = 0; r < 8; r++, dst += ROW_BYTES, from += 20)
            *dst = two[(short)(*from << 1)];
}

/* The points of the screen's byte column sb that are set in m, from a picture: a wipe's edge. */
HOT static void column_copy(const nox_u8 *src, int sb, nox_u8 m)
{
    int p, y;
    nox_u8 *dst = (nox_u8 *)&scr_bits + sb;
    const nox_u8 *from = src ? src + 4 + (sb >> 1) : 0, *two = half + (sb & 1);
    for (p = 0; p < 4; p++) {
        if (from && m == 0xFF) {
            for (y = 0; y < SP_PH; y++, dst += ROW_BYTES, from += 20)
                *dst = two[(short)(*from << 1)];
            dst += ROW_BYTES * (SCR_H - SP_PH);
            continue;
        }
        for (y = 0; y < SP_PH; y++, dst += ROW_BYTES) {
            nox_u8 v = 0;
            if (from) {
                v = two[(short)(*from << 1)];
                from += 20;
            }
            *dst = (nox_u8)((*dst & (nox_u8)~m) | (v & m));
        }
        dst += ROW_BYTES * (SCR_H - SP_PH);
    }
}

/* A dissolve's tile changes at the time t when its number is below this: hv * dur < t * 65536. */
static unsigned long tile_limit(unsigned long t, unsigned long dur)
{
    return t >= dur ? 65536UL : ((t << 16) + dur - 1) / dur;
}

HOT static void dissolve(const nox_u8 *cb, unsigned long lo, unsigned long hi)
{
    int tx, ty;
    const nox_u16 *hv = tile_hv;
    nox_u16 low = (nox_u16)lo, span = (nox_u16)(hi - 1 - lo);
    if (hi <= lo)
        return;
    for (ty = 0; ty < SP_PH / 8; ty++)
        for (tx = 0; tx < 40; tx++)
            if ((nox_u16)(*hv++ - low) <= span)
                tile_copy(cb, tx, ty);
}

/* The base's change between two times of a wipe, a dissolve or a scan: only the dots that changed are drawn. */
static void incremental(const nox_u8 *cb, const nox_u8 *ob, int trans, unsigned long from, unsigned long to, unsigned long dur)
{
    rows_pic = ROWS_UNKNOWN;
    if (trans == SP_TR_WIPE) {
        int xa = (int)(from * 320UL / dur), xb = to >= dur ? 320 : (int)(to * 320UL / dur), sb;
        if (xa >= xb)
            return;
        for (sb = xa >> 3; sb <= (xb - 1) >> 3; sb++) {
            int m = 0xFF;
            if (sb == xa >> 3)
                m &= 0xFF >> (xa & 7);
            if (sb == (xb - 1) >> 3)
                m &= 0xFF << (7 - ((xb - 1) & 7));
            column_copy(cb, sb, (nox_u8)m);
        }
    } else if (trans == SP_TR_SCAN) {
        int bp = (int)(from * SP_PH / dur), bn = to >= dur ? SP_PH : (int)(to * SP_PH / dur), y;
        for (y = bp; y <= bn && y < SP_PH; y++) {
            if (y < bn)
                row_base(cb, y, key_of(y, 0, 0));
            else if (bn > 0)
                row_white(y);
            else
                row_base(ob, y, key_of(y, 0, 0));
        }
    } else {
        dissolve(cb, tile_limit(from, dur), tile_limit(to, dur));
    }
}

int sp_start(void)
{
    int i, v;
    for (i = 0; i < 256; i++) {
        int b, bit;
        v = 0;
        for (b = 0; b < 8; b++) {
            bit = (i >> (7 - b)) & 1;
            v |= bit << (15 - 2 * b) | bit << (14 - 2 * b);
        }
        dbl[i] = (nox_u16)v;
        half[2 * i] = (nox_u8)(v >> 8);
        half[2 * i + 1] = (nox_u8)v;
    }
    for (i = 0; i < BUFS; i++) {
        bufs[i] = (nox_u8 *)dk_alloc(PIC_BYTES);
        buf_id[i] = -1;
        if (!bufs[i])
            return 1;
    }
    pool = (nox_u8 *)dk_alloc(POOL_BYTES);
    row_key = (nox_u16 *)dk_alloc(SP_PH * sizeof *row_key);
    tile_hv = (nox_u16 *)dk_alloc(TILES * sizeof *tile_hv);
    stars = (struct star *)dk_alloc(STARS * sizeof *stars);
    star_under = (struct star_under *)dk_alloc(STARS * sizeof *star_under);
    if (!pool || !row_key || !tile_hv || !stars || !star_under)
        return 1;
    for (i = 0; i < TILES; i++)
        tile_hv[i] = (nox_u16)((((unsigned long)i * 0x9E3779B1UL) & 0xFFFFFFFFUL) >> 16);
    return 0;
}

void sp_colours(const nox_u8 *rgb)
{
    int c, q;
    for (c = 0; c < 16; c++)
        for (q = 0; q < 3; q++)
            c64[c][q] = rgb[3 * c + q];
}

void sp_begin(void)
{
    base_valid = 0;
    base_mode = MODE_NONE;
    n_ovs = 0;
    pool_used = 0;
    n_star_under = 0;
    stars_layers = 0;
    rows_pic = ROWS_UNKNOWN;
    plane4_clear = 0;
    shown_cur = shown_old = -1;
    last_fx_valid = 0;
}

void sp_prefetch(int id)
{
    get_pic(id, shown_cur, shown_old);
}

int sp_have(int id)
{
    return id < 0 || find_buf(id) >= 0;
}

int sp_waited(void)
{
    int w = waited_disk;
    waited_disk = 0;
    return w;
}

static int in_transition(const struct sp_view *v)
{
    return v->trans != SP_TR_CUT && v->dur > 0 && v->dt < v->dur;
}

static int base_is(const struct sp_view *v)
{
    return base_valid && v->cur == base_cur && v->old == base_old && v->pt == base_pt;
}

int sp_same(const struct sp_view *v)
{
    int y;
    if (v->move) {
        if (base_mode != MODE_MOVE || rows_pic != v->cur)
            return 0;
        for (y = 0; y < SP_PH; y++)
            if (row_key[y] != key_of(y, v->dy, v->dxw + (v->rowsh ? v->rowsh[y] : 0)))
                return 0;
        return 1;
    }
    if (!base_is(v))
        return 0;
    if (base_mode == MODE_FADE)
        return in_transition(v) && (2 * v->dt >= v->dur) == base_sw;
    return base_mode == MODE_STEADY;
}

void sp_show(const struct sp_view *v)
{
    unsigned long dt = v->dt, dur = v->dur;
    int in_tr = in_transition(v);
    int ic, io;
    const nox_u8 *cb, *ob;

    wait_blitter();
    waited_disk |= !sp_have(v->cur) || !sp_have(v->old);
    ic = get_pic(v->cur, find_buf(v->old), -1);
    io = get_pic(v->old, ic, -1);
    shown_cur = ic;
    shown_old = io;
    cb = ic >= 0 ? bufs[ic] : 0;
    ob = io >= 0 ? bufs[io] : 0;

    if (v->move) {
        base_copy(v->cur, cb, v->dy, v->dxw, v->rowsh);
        base_mode = MODE_MOVE;
        base_valid = 0;
        return;
    }
    if (!base_is(v)) {
        base_valid = 1;
        base_cur = v->cur;
        base_old = v->old;
        base_pt = v->pt;
        if (in_tr && v->trans == SP_TR_FADE) {
            base_sw = 2 * dt >= dur;
            base_copy(base_sw ? v->cur : v->old, base_sw ? cb : ob, 0, 0, 0);
            base_mode = MODE_FADE;
        } else if (in_tr) {
            base_copy(v->old, ob, 0, 0, 0);
            base_mode = MODE_INC;
            base_trans = v->trans;
            base_dur = dur;
            base_dt = 0;
        } else {
            base_copy(v->cur, cb, 0, 0, 0);
            base_mode = MODE_STEADY;
            return;
        }
    }
    if (base_mode == MODE_FADE) {
        if (in_tr) {
            int sw = 2 * dt >= dur;
            if (sw != base_sw) {
                base_copy(sw ? v->cur : v->old, sw ? cb : ob, 0, 0, 0);
                base_sw = sw;
            }
        } else {
            base_copy(v->cur, cb, 0, 0, 0);
            base_mode = MODE_STEADY;
        }
    } else if (base_mode == MODE_INC) {
        if (in_tr) {
            incremental(cb, ob, base_trans, base_dt, dt, base_dur);
            base_dt = dt;
        } else {
            if (3 * (base_dur - base_dt) > base_dur) {   /* much is left: all rows by words are faster than the rest by tiles */
                rows_pic = ROWS_UNKNOWN;
                base_copy(v->cur, cb, 0, 0, 0);
            } else {
                incremental(cb, ob, base_trans, base_dt, base_dur, base_dur);
                rows_are(v->cur, cb);
            }
            base_mode = MODE_STEADY;
        }
    }
}

/* A block of words between the screen and the pool: nw words a row, h rows, skip words between the rows on each side. */
HOT static void words_copy(nox_u16 *dst, const nox_u16 *src, int nw, int h, int dst_skip, int src_skip)
{
    int r, k;
    for (r = 0; r < h; r++) {
        for (k = nw >> 1; k > 0; k--) {
            *dst++ = *src++;
            SP_WRITTEN(dst - 1);
            *dst++ = *src++;
            SP_WRITTEN(dst - 1);
        }
        if (nw & 1) {
            *dst++ = *src++;
            SP_WRITTEN(dst - 1);
        }
        dst += dst_skip;
        src += src_skip;
    }
}

HOT void sp_ov_restore(void)
{
    int i, p;
    wait_blitter();
    for (i = n_ovs - 1; i >= 0; i--) {
        struct ov *o = &ovs[i];
        int size = o->nw * o->h;
        for (p = 0; p < SCR_PLANES; p++)
            words_copy(scr_bits[p] + o->y * ROW_WORDS + o->x, (const nox_u16 *)(pool + o->off) + p * size, o->nw, o->h,
                       ROW_WORDS - o->nw, 0);
    }
    for (i = n_star_under - 1; i >= 0; i--) {
        nox_u8 *at = (nox_u8 *)&scr_bits + star_under[i].off;
        const nox_u8 *b = star_under[i].b;
        for (p = 0; p < SCR_PLANES; p++, at += ROW_BYTES * SCR_H)
            *at = *b++;
    }
    n_ovs = 0;
    pool_used = 0;
    n_star_under = 0;
}

/* Saves the words under a rectangle that is on the picture. 0 when there is no room. */
static int save_under(int x, int y, int w, int h)
{
    int p, x0 = x >> 4, nw = ((x + w - 1) >> 4) - x0 + 1, size = nw * h;
    unsigned long total = 2UL * SCR_PLANES * size;
    struct ov *o;
    if (n_ovs >= OV_MAX || pool_used + total > POOL_BYTES)
        return 0;
    o = &ovs[n_ovs++];
    o->x = (short)x0;
    o->y = (short)y;
    o->h = (short)h;
    o->nw = (short)nw;
    o->off = pool_used;
    for (p = 0; p < SCR_PLANES; p++)
        words_copy((nox_u16 *)(pool + pool_used) + p * size, scr_bits[p] + y * ROW_WORDS + x0, nw, h, 0, ROW_WORDS - nw);
    pool_used += total;
    return 1;
}

/* One plane of an image: the points of the mask (0: all) get the plane's bits (0: none are set). The image's byte k0 is the
   first that is drawn, k1 the one after the last (they may be the byte after the image's end: the rest of its last one). */
HOT static void image_plane(nox_u8 *dst, const nox_u8 *mask, const nox_u8 *bits, int wb, int h, int s, int k0, int k1)
{
    int r, k;
    for (r = 0; r < h; r++) {
        for (k = k0; k < k1; k++) {
            nox_u16 m = 0, b = 0;
            nox_u8 mm;
            if (k > 0) {
                m = (nox_u16)((mask ? mask[k - 1] : 0xFF) << 8);
                b = bits ? (nox_u16)(bits[k - 1] << 8) : 0;
            }
            if (k < wb) {
                m |= mask ? mask[k] : 0xFF;
                b |= bits ? bits[k] : 0;
            }
            mm = (nox_u8)(m >> s);
            if (mm)
                dst[k] = (nox_u8)((dst[k] & (nox_u8)~mm) | ((nox_u8)(b >> s) & mm));
        }
        dst += ROW_BYTES;
        if (mask)
            mask += wb;
        if (bits)
            bits += wb;
    }
}

HOT void sp_image(int x, int y, int wb, int h, const nox_u8 *mask, const nox_u8 *planes)
{
    int x0 = x < 0 ? 0 : x, x1 = x + 8 * wb > SCR_W ? SCR_W : x + 8 * wb;
    int y0 = y < 0 ? 0 : y, y1 = y + h > SP_PH ? SP_PH : y + h;
    int p, k0, k1, cut, xb = x >> 3, s = x & 7;            /* xb rounds down, also left of the screen */
    if (x0 >= x1 || y0 >= y1 || !save_under(x0, y0, x1 - x0, y1 - y0))
        return;
    cut = (y0 - y) * wb;
    k0 = (x0 >> 3) - xb;
    k1 = ((x1 - 1) >> 3) - xb + 1;
    for (p = 0; p < SCR_PLANES; p++) {
        nox_u8 *dst = (nox_u8 *)scr_bits[p] + y0 * ROW_BYTES + xb;
        const nox_u8 *bits = p < 4 ? planes + p * wb * h + cut : 0;
        if (!mask && !(x & 15) && !(wb & 1) && k0 == 0 && k1 == wb) {
            if (bits)
                words_copy((nox_u16 *)dst, (const nox_u16 *)bits, wb >> 1, y1 - y0, ROW_WORDS - (wb >> 1), 0);
            else
                image_plane(dst, 0, 0, wb, y1 - y0, 0, 0, wb);
        } else {
            image_plane(dst, mask ? mask + cut : 0, bits, wb, y1 - y0, s, k0, k1);
        }
    }
}

/* The face's new frame over the old one, with no background put back first: the old way drew the face plane by plane on the
   screen in sight after the background, so a face was half gone for a while (on the A500). Only for an opaque image (no mask)
   that is the last overlay drawn, at the same place and size: the ground under it is still the one saved. Row by row, all
   four planes of a row together (and plane 4 cleared, as sp_image does), so a row is old or new for a moment only. The copy
   starts at the top of the frame, but on the 68000 a row takes about three lines, so near the bottom of a face the beam can
   overtake the copy: those rows then show the old frame for one frame. The face is never missing from the screen. Takes no
   memory: the frame is read where it lies.
   0 and nothing drawn when that does not hold (the caller then draws the full way). */
HOT int sp_face_swap(int x, int y, int wb, int h, const nox_u8 *planes)
{
    struct ov *o;
    int r, k, nw = wb >> 1, x0 = x >> 4;
    /* the screen's planes are one array: plane p starts PLANE_WORDS after plane 0; the frame's planes are wb * h bytes apart */
    const unsigned long plane_words = (unsigned long)SCR_ROW_WORDS * SCR_H;
    const unsigned long frame_words = (unsigned long)wb * h / 2;
    nox_u16 *d;
    const nox_u16 *s0, *s1, *s2, *s3;
    if (!planes || n_ovs < 1 || (x & 15) || (wb & 1) || x < 0 || y < 0 || y + h > SP_PH || x + 8 * wb > SCR_W || n_star_under)
        return 0;
    o = &ovs[n_ovs - 1];
    if (o->x != x0 || o->y != y || o->h != h || o->nw != nw)
        return 0;
    /* the loop is written out with the pointers in registers: a generic loop over the planes costs about four times as much
       on the 68000, and the copy must stay ahead of the beam */
    for (r = 0; r < h; r++) {
        d = (nox_u16 *)scr_bits + (y + r) * ROW_WORDS + x0;
        s0 = (const nox_u16 *)(planes + r * wb);
        s1 = s0 + frame_words;
        s2 = s1 + frame_words;
        s3 = s2 + frame_words;
        for (k = 0; k < nw; k++) {
            d[k] = s0[k];
            SP_WRITTEN(d + k);
            d[k + plane_words] = s1[k];
            SP_WRITTEN(d + k + plane_words);
            d[k + 2 * plane_words] = s2[k];
            SP_WRITTEN(d + k + 2 * plane_words);
            d[k + 3 * plane_words] = s3[k];
            SP_WRITTEN(d + k + 3 * plane_words);
            d[k + 4 * plane_words] = 0;
            SP_WRITTEN(d + k + 4 * plane_words);
        }
    }
    return 1;
}

/* ---- the stars ---- */

static unsigned long star_next(unsigned long s)
{
    return (1664525UL * s + 1013904223UL) & 0xFFFFFFFFUL;       /* pc/story.c's lcg */
}

void sp_stars_make(unsigned long seed, int layers)
{
    int layer, k, n = 0;
    if (layers == stars_layers && seed == stars_seed)
        return;
    stars_seed = seed;
    stars_layers = layers;
    for (layer = 1; layer <= 3; layer++) {
        int count = layer == 1 ? 120 : layer == 2 ? 60 : 30;
        unsigned long sd = seed + (unsigned long)layer * 7919UL;
        for (k = 0; k < count; k++, n++) {
            sd = star_next(sd);
            stars[n].x = (short)((sd >> 8) % 320UL);
            sd = star_next(sd);
            stars[n].y = (short)((sd >> 8) % (unsigned long)SP_PH);
        }
    }
}

HOT void sp_stars(int id, unsigned long t, int dx, int dy)
{
    int layer, k, buf = find_buf(id);
    const nox_u8 *pic = buf >= 0 ? bufs[buf] + 4 : 0;
    const struct star *st = stars;
    struct star_under *u = star_under + n_star_under;
    short phase = (short)(t % 1600UL), left = (short)((t / 1600UL) % 320UL);
    for (layer = 1; layer <= stars_layers && layer <= 3; layer++) {
        int count = layer == 1 ? 120 : layer == 2 ? 60 : 30;
        for (k = 0; k < count; k++, st++) {
            short x = st->x, y = st->y;
            nox_u8 m, *at;
            if (layer == 2) {                          /* it twinkles: dark every other 0.8 s, each star at its own time */
                short ph = phase;
                phase = (short)(phase + 130);
                if (phase >= 1600)
                    phase = (short)(phase - 1600);
                if (ph >= 800)
                    continue;
            } else if (layer == 3) {
                x = (short)(x - left);
                if (x < 0)
                    x = (short)(x + 320);
            }
            if (pic) {
                const nox_u8 *q = pic + (short)(y * 20) + (x >> 4);
                if ((q[0] | q[PLANE_BYTES] | q[2 * PLANE_BYTES] | q[3 * PLANE_BYTES]) & (0x80 >> ((x >> 1) & 7)))
                    continue;
            }
            x = (short)(x + dx);
            y = (short)(y + dy);
            if (x < 0 || x >= SCR_W || y < 0 || y >= SP_PH)
                continue;
            m = (nox_u8)(0x80 >> (x & 7));
            u->off = (nox_u16)((short)(y * ROW_BYTES) + (x >> 3));
            at = (nox_u8 *)&scr_bits + u->off;       /* the entries SP_STAR_BASE + 0 to 2: planes 2 and 4, and 0 or 1 */
            u->b[0] = *at;
            *at = (nox_u8)(layer == 2 ? *at | m : *at & ~m);
            at += ROW_BYTES * SCR_H;
            u->b[1] = *at;
            *at = (nox_u8)(layer == 3 ? *at | m : *at & ~m);
            at += ROW_BYTES * SCR_H;
            u->b[2] = *at;
            *at |= m;
            at += ROW_BYTES * SCR_H;
            u->b[3] = *at;
            *at &= (nox_u8)~m;
            at += ROW_BYTES * SCR_H;
            u->b[4] = *at;
            *at |= m;
            u++;
        }
    }
    n_star_under = (int)(u - star_under);
}

void sp_glyph(int x, int y, const nox_u8 *rows, int colour)
{
    int p, r, s = x & 7;
    if (x < 0 || x > SCR_W - 8 || y < 0 || y > SCR_H - 8)
        return;
    for (p = 0; p < SCR_PLANES; p++) {
        nox_u8 *at = (nox_u8 *)scr_bits[p] + y * ROW_BYTES + (x >> 3);
        int on = (colour >> p) & 1;
        if (on == ((SP_TXT_BG >> p) & 1))
            continue;                                  /* the ground has the bit as the colour wants it */
        for (r = 0; r < 8; r++, at += ROW_BYTES) {
            nox_u8 hi = (nox_u8)(rows[r] >> s), lo = (nox_u8)(rows[r] << (8 - s));
            if (on)
                at[0] |= hi;
            else
                at[0] &= (nox_u8)~hi;
            if (!lo)
                continue;
            if (on)
                at[1] |= lo;
            else
                at[1] &= (nox_u8)~lo;
        }
    }
}

/* r = (a * r + b * w) / d, for the three colours (as pc/story.c's mix; a + b is d, at most 100: it all fits 16 bits) */
static void mix(short *r, const nox_u8 *w, short a, short b, short d)
{
    int k;
    for (k = 0; k < 3; k++)
        r[k] = (short)((short)(a * r[k] + b * (short)w[k]) / d);
}

/* the story's colour nearest to r (the first of the least distance, as pc/story.c's nearest) */
HOT static int nearest(const short *r)
{
    int c, best = 0;
    long best_d = 0x7FFFFFFFL;
    const nox_u8 *w = c64[0];
    for (c = 0; c < 16; c++, w += 3) {
        short e = (short)(r[0] - w[0]);
        long d = (long)e * e;
        if (d >= best_d)
            continue;
        e = (short)(r[1] - w[1]);
        d += (long)e * e;
        e = (short)(r[2] - w[2]);
        d += (long)e * e;
        if (d < best_d) {
            best_d = d;
            best = c;
        }
    }
    return best;
}

static nox_u16 ocs_of(const nox_u8 *rgb)
{
    return (nox_u16)(((rgb[0] >> 4) << 8) | ((rgb[1] >> 4) << 4) | (rgb[2] >> 4));
}

/* whether the colours of effects a are those of b (the night's are worked out only while there is a shadow) */
static int same_fx(const struct sp_fx *a, const struct sp_fx *b)
{
    int i;
    if (a->fade != b->fade || a->fade_num != b->fade_num || a->fade_dur != b->fade_dur || a->flash != b->flash
        || a->ntint != b->ntint || (a->shadow_b > a->shadow_a && b->shadow_b <= b->shadow_a))
        return 0;
    for (i = 0; i < a->ntint; i++)
        if (a->tint[i] != b->tint[i])
            return 0;
    return 1;
}

/* the day and the night colour of one entry: r0 is its colour (faded already, for a picture colour; full, for a star) with the
   tints, the flash and (at night) the blue of a shadow, as pc/story.c mixes them. The night's only while there is a shadow. */
static void palette_entry(const short *r0, const struct sp_fx *fx, nox_u16 *day, nox_u16 *night)
{
    short a[3];
    int k, q, n, at_night;
    *night = 0;
    for (at_night = 0; at_night <= (fx->shadow_b > fx->shadow_a); at_night++) {
        for (q = 0; q < 3; q++)
            a[q] = r0[q];
        if (at_night)
            mix(a, c64[6], 45, 55, 100);
        for (k = 0; k < fx->ntint; k++)
            mix(a, c64[fx->tint[k]], 6, 4, 10);
        if (fx->flash)
            for (q = 0; q < 3; q++)
                a[q] = c64[WHITE][q];
        n = nearest(a);
        *(at_night ? night : day) = ocs_of(c64[n]);
    }
}

void sp_palette(const struct sp_fx *fx)
{
    static const int black = 0, lgrey = 15, cyan = 3;
    static const int star[3] = {11, 15, 1};          /* dark grey, light grey, white: the stars of pc/story.c */
    nox_u16 day[32], night[32];
    int c, q, k;
    if (last_fx_valid && same_fx(fx, &last_fx)) {
        if (fx->shadow_a != last_fx.shadow_a || fx->shadow_b != last_fx.shadow_b) {
            last_fx.shadow_a = fx->shadow_a;           /* the band moves over the same colours */
            last_fx.shadow_b = fx->shadow_b;
            if (fx->shadow_b > fx->shadow_a)
                scr_night(fx->shadow_a, fx->shadow_b);
            else
                scr_night(0, 0);
        }
        return;
    }
    last_fx.fade = fx->fade;
    last_fx.fade_num = fx->fade_num;
    last_fx.fade_dur = fx->fade_dur;
    last_fx.flash = fx->flash;
    last_fx.ntint = fx->ntint;
    last_fx.shadow_a = fx->shadow_a;
    last_fx.shadow_b = fx->shadow_b;
    for (c = 0; c < fx->ntint; c++)
        last_fx.tint[c] = fx->tint[c];
    last_fx_valid = 1;
    for (c = 0; c < 16; c++) {
        short r[3];
        for (q = 0; q < 3; q++) {
            r[q] = c64[c][q];
            if (fx->fade)
                r[q] = (short)((unsigned long)c64[c][q] * fx->fade_num / fx->fade_dur);
        }
        palette_entry(r, fx, &day[c], &night[c]);
    }
    for (k = 0; k < 3; k++) {          /* the stars are drawn after the fade in pc/story.c: their colours are not faded */
        short r[3];
        for (q = 0; q < 3; q++)
            r[q] = c64[star[k]][q];
        palette_entry(r, fx, &day[SP_STAR_BASE + k], &night[SP_STAR_BASE + k]);
    }
    day[SP_TXT_WHITE] = night[SP_TXT_WHITE] = ocs_of(c64[WHITE]);
    day[SP_TXT_CYAN] = night[SP_TXT_CYAN] = ocs_of(c64[cyan]);
    day[SP_TXT_LGREY] = night[SP_TXT_LGREY] = ocs_of(c64[lgrey]);
    day[SP_TXT_BG] = night[SP_TXT_BG] = ocs_of(c64[black]);
    for (k = SP_STAR_BASE + 3; k < 32; k++)
        day[k] = night[k] = 0;
    scr_palette(day, night);
    if (fx->shadow_b > fx->shadow_a)
        scr_night(fx->shadow_a, fx->shadow_b);
    else
        scr_night(0, 0);
}
