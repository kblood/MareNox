/* The small map (minimap.h). C89, whole numbers. The dots of a row are worked out from the core's state (the map, the fog of
   the slot, the units and the buildings) and written only where they differ from the last picture: a shadow of 64 x 64 dots
   is kept for that. */
#include "minimap.h"

/* the memory helpers: no C library on the Amiga (the program is freestanding) */
static void fill_bytes(void *p, int v, unsigned long n)
{
    nox_u8 *b = (nox_u8 *)p;
    while (n--)
        *b++ = (nox_u8)v;
}

#define MM_WINDOW_W 15
#define MM_WINDOW_H 14
#define ROW_LONGS (MM_DOTS / sizeof(unsigned long))

/* the ground's colour, by NOX_G_* (dust, sand, dark, rock, boulder, rim, ice) */
static const nox_u8 mm_ground[7] = {PC_DUST2, PC_RUST2, PC_DUST1, PC_STEEL1, PC_STEEL3, PC_RUST1, PC_CYAN1};
/* what stands on a tile: 0 nothing, 1 ours (unit), 2 the enemy's unit, 3 ours (building), 4 the enemy's building */
static nox_u8 mm_over[NOX_TILES];
/* the tiles that mm_over has set since it was cleared: a picture clears these only (a clear of the whole map cost more than
   the rest of the overlay); when more than OVER_MAX were set, the whole map is cleared */
#define OVER_MAX 512
static nox_u16 over_list[OVER_MAX];
static int over_n, over_full;
/* the goal's places (mm_places): a dot in green, one for a place to keep in red; drawn while show is on (the blink) */
#define MM_PLACES 16
static int pl_n, pl_show;
static int pl_x[MM_PLACES], pl_y[MM_PLACES], pl_lose[MM_PLACES];
static unsigned long shadow[MM_DOTS][ROW_LONGS];
static int next_row;

void mm_reset(void)
{
    fill_bytes(shadow, 0xFF, sizeof shadow);
    next_row = 0;
}

void mm_places(int n, const int *x, const int *y, const int *lose, int show)
{
    int i;
    pl_n = n > MM_PLACES ? MM_PLACES : n;
    for (i = 0; i < pl_n; i++)
        pl_x[i] = x[i], pl_y[i] = y[i], pl_lose[i] = lose[i];
    pl_show = show;
}

void mm_tile_at(int px, int py, int *tx, int *ty)
{
    int x = px >> MM_SHIFT, y = py >> MM_SHIFT;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > NOX_W - 1) x = NOX_W - 1;
    if (y > NOX_W - 1) y = NOX_W - 1;
    *tx = x;
    *ty = y;
}

static void over_put(int t, int v)
{
    if (mm_over[t] == 0) {
        if (over_n < OVER_MAX)
            over_list[over_n++] = (nox_u16)t;
        else
            over_full = 1;
    }
    mm_over[t] = (nox_u8)v;
}

static void overlay(int slot)
{
    int u, b, i, j, bk;
    if (over_full) {
        fill_bytes(mm_over, 0, sizeof mm_over);
    } else {
        for (i = 0; i < over_n; i++)
            mm_over[over_list[i]] = 0;
    }
    over_n = 0;
    over_full = 0;
    for (u = 0; u < NOX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || u_mode[u] == NOX_UNDER || u_mode[u] == NOX_FLY) continue;
        if (NOX_USLOT(u) == slot) {
            over_put(NOX_TILE(u_x[u], u_y[u]), 1);
        } else if (s_fog[slot][NOX_CELL(u_x[u], u_y[u])] == 2 && !NOX_HIDDEN(u)) {
            over_put(NOX_TILE(u_x[u], u_y[u]), 2);
        }
    }
    for (b = 0; b < NOX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        bk = b_kind[b];
        if ((NOX_BSLOT(b) ? 1 : 0) == slot) {
            for (j = 0; j < nox_b_h[bk]; j++) {
                for (i = 0; i < nox_b_w[bk]; i++) {
                    int x = b_x[b] + i, y = b_y[b] + j;
                    if (x < NOX_W && y < NOX_W) over_put(NOX_TILE(x, y), 3);
                }
            }
        } else if (s_fog[slot][NOX_CELL(b_x[b], b_y[b])] == 2) {
            for (j = 0; j < nox_b_h[bk]; j++) {
                for (i = 0; i < nox_b_w[bk]; i++) {
                    int x = b_x[b] + i, y = b_y[b] + j;
                    if (x < NOX_W && y < NOX_W) over_put(NOX_TILE(x, y), 4);
                }
            }
        }
    }
    if (pl_show) {
        for (i = 0; i < pl_n; i++)
            if (pl_x[i] >= 0 && pl_x[i] < NOX_W && pl_y[i] >= 0 && pl_y[i] < NOX_W)
                over_put(NOX_TILE(pl_x[i], pl_y[i]), pl_lose[i] ? 6 : 5);
    }
}

/* the colour of a dot: the window's frame in white; what stands there; else the ground, dim where it was seen once and
   black where it was never seen (the caller). */
static int colour_of(int fogv, int tile)
{
    int g, over;
    if (fogv == 0) return PC_BLACK;
    over = mm_over[tile];
    if (over == 1) return PC_CYAN2;
    if (over == 2) return PC_RED1;
    if (over == 3) return PC_WHITE;
    if (over == 4) return PC_RED0;
    if (over == 5) return PC_GREEN1;
    if (over == 6) return PC_RED1;
    if (fogv == 1) return PC_DUST0;
    g = m_ground[tile] & 7;
    if (g > 6) g = 0;
    return mm_ground[g];
}

void mm_frame(pnl_canvas *cv, int slot, int rows, int cam_x, int cam_y)
{
    int r, x, y, tile, x0, x1, y0, y1, c, fogv, run, ty;
    int sh = MM_SHIFT, base_y = -1;
    unsigned long base_words[ROW_LONGS], row_words[ROW_LONGS];
    nox_u8 *base = (nox_u8 *)base_words, *row = (nox_u8 *)row_words;
    unsigned int i;
    if (!cv) return;
    if (rows < 1) rows = 1;
    if (rows > MM_DOTS) rows = MM_DOTS;
    overlay(slot);
    x0 = cam_x << sh;
    x1 = ((cam_x + MM_WINDOW_W) << sh) - 1;
    y0 = cam_y << sh;
    y1 = ((cam_y + MM_WINDOW_H) << sh) - 1;
    for (r = 0; r < rows; r++) {
        const nox_u8 *last;
        y = next_row;
        next_row = (next_row + 1) % MM_DOTS;
        last = (const nox_u8 *)shadow[y];
        ty = y >> sh;
        if (ty != base_y) {
            const nox_u8 *fog_row = &s_fog[slot][NOX_CELL(0, ty)];
            base_y = ty;
            tile = NOX_TILE(0, ty);
            for (x = 0; x < NOX_W; x++, tile++) {
                fogv = fog_row[x >> NOX_FS];
                c = colour_of(fogv, tile);
                base[x << sh] = (nox_u8)c;
                if (MM_SHIFT)
                    base[(x << sh) + 1] = (nox_u8)c;
            }
        }
        for (i = 0; i < ROW_LONGS; i++)
            row_words[i] = base_words[i];
        if (y == y0 || y == y1)
            fill_bytes(row + x0, PC_WHITE, (unsigned long)(x1 - x0 + 1));
        else if (y > y0 && y < y1)
            row[x0] = row[x1] = PC_WHITE;
        /* write runs of equal colour where the dot differs from the last picture */
        x = 0;
        while (x < MM_DOTS) {
            if (x % sizeof(unsigned long) == 0 && row_words[x / sizeof(unsigned long)] == shadow[y][x / sizeof(unsigned long)]) {
                x += sizeof(unsigned long);
                continue;
            }
            if (row[x] == last[x]) { x++; continue; }
            run = x;
            c = row[x];
            while (x < MM_DOTS && row[x] == c && row[x] != last[x]) x++;
            pnl_fill(cv, PNL_X + run, PNL_Y + y, x - run, 1, c);
        }
        for (i = 0; i < ROW_LONGS; i++)
            shadow[y][i] = row_words[i];
        if (cv->poll) cv->poll();
    }
}
