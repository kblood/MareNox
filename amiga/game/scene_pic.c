/* The pictures of the story on the Amiga (scene_pic.h). A picture is 160 x 152 dots of 16 colours in four planes (pic-NN, as
   amiga/disk/assets.py makes it); on the screen each dot is two points wide, so a picture byte is one word of a screen row.
   Three buffers in memory hold the pictures (the shown one, the one before it, and one read ahead). The base is kept in the
   screen's planes: a cut or a fade's half is drawn at once, a wipe, a dissolve or a scan changes only what its time moved
   since the last frame. Parts, faces and stars are overlays: the ground under them is saved and put back before the base
   changes. The colour effects are the palette's (copper): the colours of the picture and of the overlays, with the blue band
   of a shadow as the night palette. Plain C89. */
#include "disk.h"
#include "screen.h"
#include "scene_pic.h"

#ifndef REG_DMACONR                    /* the PC test (amiga/test-scene) puts a variable here */
#define REG_DMACONR (*(volatile nox_u16 *)0xDFF002UL)
#endif
#define BLIT_BUSY 0x4000
#define ROW_BYTES 40                   /* a line of one plane of the screen */
#define ROW_WORDS 20                   /* the same in words */
#define PLANE_BYTES 3040UL             /* one plane of a picture: 20 bytes a row, 152 rows */
#define PIC_BYTES (4UL + 4UL * PLANE_BYTES)
#define BUFS 3
#define OV_MAX 300                     /* overlays (a star is one) a frame */
#define POOL_BYTES 32768UL             /* the ground saved under them */
#define MODE_NONE 0
#define MODE_STEADY 1
#define MODE_FADE 2
#define MODE_INC 3
#define MODE_MOVE 4
#define WHITE 1

/* one overlay: 12 bytes on the 68000 (300 of them are kept, so the fields are shorts, not ints) */
struct ov {
    short x, y, h, nb;
    unsigned long off;
};

static nox_u16 dbl[256];               /* a picture byte to the word of its eight dots, each two points wide */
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

/* The colour of picture dot (x, y) of a buffer (0 when it is black). */
static int pdot(const nox_u8 *b, int x, int y)
{
    int p, c = 0;
    nox_u8 m;
    if (!b)
        return 0;
    m = (nox_u8)(0x80 >> (x & 7));
    for (p = 0; p < 4; p++)
        if (b[4 + p * PLANE_BYTES + (unsigned long)y * 20 + (x >> 3)] & m)
            c |= 1 << p;
    return c;
}

/* One screen byte of plane p (0 to 3) for the screen byte sb of row y: the picture's dots doubled. */
static nox_u8 tile_byte(const nox_u8 *b, int p, int sb, int y)
{
    nox_u16 w;
    if (!b)
        return 0;
    w = dbl[b[4 + p * PLANE_BYTES + (unsigned long)y * 20 + (sb >> 1)]];
    return (nox_u8)((sb & 1) ? (w & 0xFF) : (w >> 8));
}

static void wait_blitter(void)
{
    while (REG_DMACONR & BLIT_BUSY)
        ;
}

/* The whole row y of the base from a picture (or black), moved by dxw words (its words that come from outside are black). */
static void row_base(const nox_u8 *src, int y, int sy, int shift)
{
    int p, d;
    for (p = 0; p < 4; p++) {
        nox_u16 *dst = scr_bits[p] + y * ROW_WORDS;
        const nox_u8 *row = (src && sy >= 0 && sy < SP_PH) ? src + 4 + p * PLANE_BYTES + (unsigned long)sy * 20 : 0;
        for (d = 0; d < ROW_WORDS; d++) {
            int k = d - shift;
            dst[d] = (row && k >= 0 && k < ROW_WORDS) ? dbl[row[k]] : 0;
        }
    }
    for (d = 0; d < ROW_WORDS; d++)
        scr_bits[4][y * ROW_WORDS + d] = 0;
}

/* The base's picture rows, all of them. */
static void base_copy(const nox_u8 *src, int dy, int dxw, const signed char *rowsh)
{
    int y;
    wait_blitter();
    for (y = 0; y < SP_PH; y++)
        row_base(src, y, y - dy, dxw + (rowsh ? rowsh[y] : 0));
}

/* The picture's dots in row y as the base has them, for a scan's row (a row of one picture). */
static void row_copy(const nox_u8 *src, int y)
{
    row_base(src, y, y, 0);
}

static void row_white(int y)
{
    int p, d;
    for (p = 0; p < 5; p++)
        for (d = 0; d < ROW_WORDS; d++)
            scr_bits[p][y * ROW_WORDS + d] = (p == 0) ? 0xFFFF : 0;
}

/* A dissolve's tile (8 x 8 points) from a picture. */
static void tile_copy(const nox_u8 *src, int tx, int ty)
{
    int r, p;
    for (r = 0; r < 8; r++) {
        int y = ty * 8 + r;
        for (p = 0; p < 4; p++)
            ((nox_u8 *)scr_bits[p])[y * ROW_BYTES + tx] = tile_byte(src, p, tx, y);
        ((nox_u8 *)scr_bits[4])[y * ROW_BYTES + tx] = 0;
    }
}

/* Whether a dissolve's tile has changed to the new picture at time t. */
static int tile_new(unsigned long hv, unsigned long dur, unsigned long t)
{
    return hv * dur < (t << 16);
}

static unsigned long tile_hash(int tx, int ty)
{
    unsigned long tile = (unsigned long)ty * 40UL + (unsigned long)tx;
    return ((tile * 0x9E3779B1UL) & 0xFFFFFFFFUL) >> 16;
}

/* The base's change between two times of a wipe, a dissolve or a scan: only the dots that changed are drawn. */
static void incremental(const nox_u8 *cb, const nox_u8 *ob, int trans, unsigned long from, unsigned long to, unsigned long dur)
{
    unsigned long x, y;
    if (trans == SP_TR_WIPE) {
        unsigned long xa = from * 320UL / dur, xb = to >= dur ? 320UL : to * 320UL / dur;
        for (x = xa; x < xb; x++)
            for (y = 0; y < SP_PH; y++)
                sp_dot((int)x, (int)y, pdot(cb, (int)(x >> 1), (int)y));
    } else if (trans == SP_TR_SCAN) {
        unsigned long bp = from * SP_PH / dur, bn = to >= dur ? SP_PH : to * SP_PH / dur;
        unsigned long lo = bp < bn ? bp : bn, hi = bp < bn ? bn : bp;
        for (y = lo; y <= hi && y < SP_PH; y++) {
            if (y < bn)
                row_copy(cb, (int)y);
            else if (y == bn && bn > 0 && bn < SP_PH)
                row_white((int)y);
            else
                row_copy(ob, (int)y);
        }
    } else {
        int tx, ty;
        for (ty = 0; ty < SP_PH / 8; ty++)
            for (tx = 0; tx < 40; tx++) {
                unsigned long hv = tile_hash(tx, ty);
                if (!tile_new(hv, dur, from) && tile_new(hv, dur, to))
                    tile_copy(cb, tx, ty);
            }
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
    }
    for (i = 0; i < BUFS; i++) {
        bufs[i] = (nox_u8 *)dk_alloc(PIC_BYTES);
        buf_id[i] = -1;
        if (!bufs[i])
            return 1;
    }
    pool = (nox_u8 *)dk_alloc(POOL_BYTES);
    if (!pool)
        return 1;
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
    shown_cur = shown_old = -1;
    last_fx_valid = 0;
}

int sp_prefetch(int id)
{
    return get_pic(id, shown_cur, shown_old) >= 0 || id < 0;
}

void sp_show(const struct sp_view *v)
{
    unsigned long dt = v->dt, dur = v->dur;
    int in_tr = v->trans != SP_TR_CUT && dur > 0 && dt < dur;
    int ic, io, key;
    const nox_u8 *cb, *ob;

    ic = get_pic(v->cur, find_buf(v->old), -1);
    io = get_pic(v->old, ic, -1);
    shown_cur = ic;
    shown_old = io;
    cb = ic >= 0 ? bufs[ic] : 0;
    ob = io >= 0 ? bufs[io] : 0;

    if (v->move) {
        base_copy(cb, v->dy, v->dxw, v->rowsh);
        base_mode = MODE_MOVE;
        base_valid = 0;
        return;
    }
    key = base_valid && v->cur == base_cur && v->old == base_old && v->pt == base_pt && base_mode != MODE_MOVE;
    if (!key) {
        base_valid = 1;
        base_cur = v->cur;
        base_old = v->old;
        base_pt = v->pt;
        if (in_tr && v->trans == SP_TR_FADE) {
            base_sw = 2 * dt >= dur;
            base_copy(base_sw ? cb : ob, 0, 0, 0);
            base_mode = MODE_FADE;
        } else if (in_tr) {
            base_copy(ob, 0, 0, 0);
            base_mode = MODE_INC;
            base_trans = v->trans;
            base_dur = dur;
            base_dt = 0;
        } else {
            base_copy(cb, 0, 0, 0);
            base_mode = MODE_STEADY;
            return;
        }
    }
    if (base_mode == MODE_FADE) {
        if (in_tr) {
            int sw = 2 * dt >= dur;
            if (sw != base_sw) {
                base_copy(sw ? cb : ob, 0, 0, 0);
                base_sw = sw;
            }
        } else {
            base_copy(cb, 0, 0, 0);
            base_mode = MODE_STEADY;
        }
    } else if (base_mode == MODE_INC) {
        if (in_tr) {
            incremental(cb, ob, base_trans, base_dt, dt, base_dur);
            base_dt = dt;
        } else {
            base_copy(cb, 0, 0, 0);
            base_mode = MODE_STEADY;
        }
    }
}

void sp_dot(int x, int y, int colour)
{
    unsigned long off;
    nox_u8 m;
    int p;
    if (x < 0 || x > 319 || y < 0 || y > 255)
        return;
    off = (unsigned long)y * ROW_BYTES + (unsigned long)(x >> 3);
    m = (nox_u8)(0x80 >> (x & 7));
    for (p = 0; p < SCR_PLANES; p++) {
        nox_u8 *b = (nox_u8 *)scr_bits[p] + off;
        if ((colour >> p) & 1)
            *b |= m;
        else
            *b &= (nox_u8)~m;
    }
}

int sp_pic_dot(int id, int x, int y)
{
    int i = find_buf(id);
    if (i < 0 || x < 0 || x >= SP_PW || y < 0 || y >= SP_PH)
        return 0;
    return pdot(bufs[i], x, y);
}

void sp_ov_restore(void)
{
    int i, p, r;
    wait_blitter();
    for (i = n_ovs - 1; i >= 0; i--) {
        struct ov *o = &ovs[i];
        int x0 = o->x >> 3;
        for (p = 0; p < SCR_PLANES; p++)
            for (r = 0; r < o->h; r++) {
                nox_u8 *dst = (nox_u8 *)scr_bits[p] + (unsigned long)(o->y + r) * ROW_BYTES + x0;
                const nox_u8 *src = pool + o->off + ((unsigned long)p * o->h + r) * o->nb;
                int k;
                for (k = 0; k < o->nb; k++)
                    dst[k] = src[k];
            }
    }
    n_ovs = 0;
    pool_used = 0;
}

int sp_ov_save(int x, int y, int w, int h)
{
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > 320 ? 320 : x + w, y1 = y + h > SP_PH ? SP_PH : y + h;
    int p, r, nb, hh;
    unsigned long total;
    struct ov *o;
    if (x0 >= x1 || y0 >= y1 || n_ovs >= OV_MAX)
        return 0;
    nb = ((x1 - 1) >> 3) - (x0 >> 3) + 1;
    hh = y1 - y0;
    total = (unsigned long)SCR_PLANES * hh * nb;
    if (pool_used + total > POOL_BYTES)
        return 0;
    o = &ovs[n_ovs++];
    o->x = x0;
    o->y = y0;
    o->h = hh;
    o->nb = nb;
    o->off = pool_used;
    for (p = 0; p < SCR_PLANES; p++)
        for (r = 0; r < hh; r++) {
            const nox_u8 *src = (const nox_u8 *)scr_bits[p] + (unsigned long)(y0 + r) * ROW_BYTES + (x0 >> 3);
            nox_u8 *dst = pool + pool_used + ((unsigned long)p * hh + r) * nb;
            int k;
            for (k = 0; k < nb; k++)
                dst[k] = src[k];
        }
    pool_used += total;
    return 1;
}

/* r = (a * r + b * w) / d, for the three colours (as pc/story.c's mix) */
static void mix(int *r, const nox_u8 *w, int a, int b, int d)
{
    int k;
    for (k = 0; k < 3; k++)
        r[k] = (a * r[k] + b * (int)w[k]) / d;
}

/* the story's colour nearest to r (the first of the least distance, as pc/story.c's nearest) */
static int nearest(const int *r)
{
    int c, best = 0, best_d = -1, d, dr, dg, db;
    for (c = 0; c < 16; c++) {
        dr = r[0] - c64[c][0];
        dg = r[1] - c64[c][1];
        db = r[2] - c64[c][2];
        d = dr * dr + dg * dg + db * db;
        if (best_d < 0 || d < best_d) {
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

static int same_fx(const struct sp_fx *a, const struct sp_fx *b)
{
    int i;
    if (a->fade != b->fade || a->fade_num != b->fade_num || a->fade_dur != b->fade_dur || a->flash != b->flash
        || a->ntint != b->ntint || a->shadow_a != b->shadow_a || a->shadow_b != b->shadow_b)
        return 0;
    for (i = 0; i < a->ntint; i++)
        if (a->tint[i] != b->tint[i])
            return 0;
    return 1;
}

/* the day and the night colour of one entry: r0 is its colour (faded already, for a picture colour; full, for a star) with the
   tints, the flash and (at night) the blue of a shadow, as pc/story.c mixes them */
static void palette_entry(const int *r0, const struct sp_fx *fx, nox_u16 *day, nox_u16 *night)
{
    int a[3], b[3], k, q, n;
    for (q = 0; q < 3; q++)
        a[q] = r0[q];
    for (k = 0; k < fx->ntint; k++)
        mix(a, c64[fx->tint[k]], 6, 4, 10);
    if (fx->flash)
        for (q = 0; q < 3; q++)
            a[q] = c64[WHITE][q];
    n = nearest(a);
    *day = ocs_of(c64[n]);
    for (q = 0; q < 3; q++)
        b[q] = r0[q];
    mix(b, c64[6], 45, 55, 100);
    for (k = 0; k < fx->ntint; k++)
        mix(b, c64[fx->tint[k]], 6, 4, 10);
    if (fx->flash)
        for (q = 0; q < 3; q++)
            b[q] = c64[WHITE][q];
    n = nearest(b);
    *night = ocs_of(c64[n]);
}

void sp_palette(const struct sp_fx *fx)
{
    static const int black = 0, lgrey = 15, cyan = 3;
    static const int star[3] = {11, 15, 1};          /* dark grey, light grey, white: the stars of pc/story.c */
    nox_u16 day[32], night[32];
    int c, q, k;
    if (last_fx_valid && same_fx(fx, &last_fx))
        return;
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
        int r[3];
        for (q = 0; q < 3; q++) {
            r[q] = c64[c][q];
            if (fx->fade)
                r[q] = (int)((unsigned long)c64[c][q] * fx->fade_num / fx->fade_dur);
        }
        palette_entry(r, fx, &day[c], &night[c]);
    }
    for (k = 0; k < 3; k++) {          /* the stars are drawn after the fade in pc/story.c: their colours are not faded */
        int r[3];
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
