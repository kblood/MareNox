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

static void copy_bytes(void *d, const void *s, unsigned long n)
{
    nox_u8 *a = (nox_u8 *)d;
    const nox_u8 *b = (const nox_u8 *)s;
    while (n--)
        *a++ = *b++;
}

#define MM_WINDOW_W 15
#define MM_WINDOW_H 14

/* the ground's colour, by NOX_G_* (dust, sand, dark, rock, boulder, rim, ice) */
static const nox_u8 mm_ground[7] = {PC_DUST2, PC_RUST2, PC_DUST1, PC_STEEL1, PC_STEEL3, PC_RUST1, PC_CYAN1};
/* what stands on a tile: 0 nothing, 1 ours (unit), 2 the enemy's unit, 3 ours (building), 4 the enemy's building */
static nox_u8 mm_over[NOX_TILES];
/* the tiles that mm_over has set since it was cleared: a picture clears these only (a clear of the whole map cost more than
   the rest of the overlay); when more than OVER_MAX were set, the whole map is cleared */
#define OVER_MAX 512
static nox_u16 over_list[OVER_MAX];
static int over_n, over_full;
static nox_u8 shadow[MM_DOTS][MM_DOTS];
static int next_row;

void mm_reset(void)
{
    fill_bytes(shadow, 0xFF, sizeof shadow);
    next_row = 0;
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
    g = m_ground[tile] & 7;
    if (g > 6) g = 0;
    return fogv == 1 ? PC_DUST0 : mm_ground[g];
}

void mm_frame(pnl_canvas *cv, int slot, int rows, int cam_x, int cam_y)
{
    int r, x, y, tile, x0, x1, y0, y1, c, fogv, run, ty;
    int sh = MM_SHIFT, base_y = -1;
    nox_u8 base[MM_DOTS], row[MM_DOTS];
    if (!cv) return;
    if (rows < 1) rows = 1;
    if (rows > MM_DOTS) rows = MM_DOTS;
    overlay(slot);
    x0 = cam_x << sh;
    x1 = ((cam_x + MM_WINDOW_W) << sh) - 1;
    y0 = cam_y << sh;
    y1 = ((cam_y + MM_WINDOW_H) << sh) - 1;
    for (r = 0; r < rows; r++) {
        y = next_row;
        next_row = (next_row + 1) % MM_DOTS;
        ty = y >> sh;
        if (ty != base_y) {
            base_y = ty;
            tile = NOX_TILE(0, ty);
            for (x = 0; x < NOX_W; x++, tile++) {
                fogv = s_fog[slot][NOX_CELL(x, ty)];
                c = colour_of(fogv, tile);
                fill_bytes(base + (x << sh), c, 1 << sh);
            }
        }
        copy_bytes(row, base, MM_DOTS);
        if (y == y0 || y == y1)
            fill_bytes(row + x0, PC_WHITE, (unsigned long)(x1 - x0 + 1));
        else if (y > y0 && y < y1)
            row[x0] = row[x1] = PC_WHITE;
        /* write runs of equal colour where the dot differs from the last picture */
        x = 0;
        while (x < MM_DOTS) {
            if (row[x] == shadow[y][x]) { x++; continue; }
            run = x;
            c = row[x];
            while (x < MM_DOTS && row[x] == c && row[x] != shadow[y][x]) x++;
            pnl_fill(cv, PNL_X + run, PNL_Y + y, x - run, 1, c);
        }
        copy_bytes(shadow[y], row, MM_DOTS);
        if (cv->poll) cv->poll();
    }
}
