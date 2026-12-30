/* The map on the screen: ground with its neighbours, sand half empty, night as one hard edge, fog (never seen black, seen once
 * darker, dithered edges), buildings that grow, units that glide, shots, booms, dust and sparks from the events, the marks of
 * choice, the big weapon's sight, the small map. It reads the core and never changes it.
 * Model: web/view.js and docs/WEB.md. Pictures: runs made by pc/pack_art.py. C89, whole numbers, no allocation: all tables static. */
#include <stdio.h>
#include <string.h>
#include "pc.h"

u32 view_bytes;                            /* bytes written to scr by the view, since the start: for the tests and the budget */

#define TILE 16
#define WIN_X0 MAP_X
#define WIN_Y0 MAP_Y
#define WIN_X1 (MAP_X + MAP_WW)
#define WIN_Y1 (MAP_Y + MAP_HH)
#define MAX_FX 96
#define MAX_RUIN 48
#define SMOKE_EVERY 8                      /* ticks between the puffs of a hurt building */
#define N_SHEET 9
#define S_DUST 0
#define S_SAND 1
#define S_DARK 2
#define S_ROCK 3
#define S_BOULDER 4
#define S_RIM 5
#define S_ICE 6
#define S_SCORCH 7
#define S_WALL 8
#define N_FX 8
#define FX_BOOM 0
#define FX_BIG 1
#define FX_SHOT 2
#define FX_SMOKE 3
#define FX_PUFF 4
#define FX_SPARK 5
#define FX_BEAM 6
#define FX_CURSOR 7

#define CYAN COL(P_CYAN2)
#define RED COL(P_RED1)
#define WHITE COL(P_WHITE)
#define INK COL(P_INK)
#define GREEN COL(P_GREEN1)
#define AMBER COL(P_AMBER2)
#define DUST COL(P_DUST4)

static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};          /* a direction as core u_dir: 0 east, 2 south */
static const int DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const u8 BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static const int SHEET_N[N_SHEET] = {4, 8, 8, 16, 4, 16, 4, 4, 16};
static const char *const SHEET_NAME[N_SHEET] = {"vgr_dust", "vgr_sand", "vgr_dark", "vgr_rock", "vgr_boulder", "vgr_rim",
                                                 "vgr_ice", "vgr_scorch", "vgr_wall"};
static const char *const FX_NAME[N_FX] = {"vfx_boom", "vfx_bigboom", "vfx_shot", "vfx_smoke", "vfx_puff", "vfx_spark", "vfx_beam",
                                           "vfx_cursor"};
/* the small map's colour of each ground sheet (web MINI); the night and the seen tiles are the palette's own darker ones */
static const u8 MINI[N_SHEET] = {COL(P_DUST1), COL(P_DUST4), COL(P_HELIUM0), COL(P_DUST2), COL(P_DUST3), COL(P_DUST0), COL(P_STEEL3),
                                  COL(P_INK), COL(P_STEEL1)};

/* the pictures, found once by view_start */
static const u8 *ucell[NOX_NUNITS][32];     /* row * 8 + direction: move a, move b, shoot, wreck */
static const u8 *bcell[NOX_NBLDS][8];       /* frames 0..7: foundation, frame, walls, nearly done, done, done (turn), hurt, rubble */
static const u8 *gcell[N_SHEET][4][16];     /* [sheet][variant][cell]; variant: night 1, seen 2, seen at night 3 */
static const u8 *fcell[N_FX][8];
static const u8 *grey_tab;
static u8 team[3][256];                     /* a side's colours: team dots 29..32 become C_TEAM + 4 * side + j */
static u8 icon_lut[256];
static u8 cellbuf[48 * 48];

/* what the view keeps from the events, and a snapshot of the core after each tick */
static u8 snap_uk[NOX_UNITS], snap_ux[NOX_UNITS], snap_uy[NOX_UNITS];
static u8 snap_bk[NOX_BLDS], snap_bx[NOX_BLDS], snap_by[NOX_BLDS];
static int u_ox[NOX_UNITS], u_oy[NOX_UNITS], u_t0[NOX_UNITS], u_dur[NOX_UNITS], u_last[NOX_UNITS], u_steps[NOX_UNITS];
static u8 u_hasstep[NOX_UNITS], u_hasaim[NOX_UNITS];
static int u_aimt[NOX_UNITS], u_aimdir[NOX_UNITS];
static int ud_x[NOX_UNITS], ud_y[NOX_UNITS];                /* where a unit was drawn: dots of the screen */
static u8 ud_on[NOX_UNITS];
static int bd_x[NOX_BLDS], bd_y[NOX_BLDS];
static u8 bd_on[NOX_BLDS];
static u8 scorch[NOX_TILES];                 /* 0 none, else 1..4: the burnt ground */
static int ul_list[NOX_UNITS], ul_key[NOX_UNITS], bl_list[NOX_BLDS], bl_key[NOX_BLDS];
static u8 under_last[NOX_UNITS];             /* 1 when a unit was UNDER after the last tick (the tick before the one now) */
static u8 came_up[NOX_UNITS];                /* 1 when this tick's BORN of a unit came from under: it is not "made" */
static u8 dim_tab[3][256];                   /* a side's colours, greyed: our hidden Remnant units */
#define FLY_LIFT (TILE / 3)                  /* a hopper in the air is drawn this many dots higher */

typedef struct {
    u8 used, shot, sheet, frames, size, loop, life, weapon;
    int born, x, y, x2, y2;                 /* dots of the map: a picture's centre, or the two ends of a shot */
} Fx;
typedef struct {
    u8 used, big, kind, side;
    int born, life, x, y;                   /* tiles */
} Ruin;
static Fx fx[MAX_FX];
static Ruin ruin[MAX_RUIN];

/* ---- small things ---- */
static int fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
static int age_of(int T, int born) { return (T - born) & 0xffff; }
static u32 tile_hash(int x, int y)          /* the web's hash: the same kind for the same tile on every run */
{
    u32 h = ((u32)(x + 1) * 0x9e3779b1u) ^ ((u32)(y + 7) * 0x85ebca77u);
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    return h;
}
static int seen(int x, int y)               /* 0 never, 1 seen once, 2 seen now: the fog of our side at a tile */
{
    int v;
    if (x < 0 || y < 0 || x >= NOX_W || y >= NOX_W) return 0;
    v = s_fog[me][NOX_CELL(x, y)];
    return v > 2 ? 2 : v;
}
static int level(int x, int y)              /* 0 seen now, 1 seen once, 2 never */
{
    int v = seen(x, y);
    return v == 2 ? 0 : v == 1 ? 1 : 2;
}
static int is_mine(int u) { return (u >= NOX_UPS ? 1 : 0) == me; }
/* the core keeps no owner of a mine; riders that lay them are the Remnant's, so the Remnant player's mines are its own.
 * A mine on a boulder is not a mine: bits 3..5 there count the blows. */
static int mine_here(int t)
{
    return (m_ground[t] & NOX_MINE) && (m_ground[t] & 7) != NOX_G_BOULDER && g_side[me] == NOX_SIDE_REMNANT;
}
static int new_fx(void)
{
    int i;
    for (i = 0; i < MAX_FX; i++) {
        if (!fx[i].used) {
            memset(&fx[i], 0, sizeof fx[i]);
            fx[i].used = 1;
            return i;
        }
    }
    return -1;
}
static void anim(int sheet, int frames, int size, int loop, int life, int T, int x, int y)
{
    int i = new_fx();
    if (i < 0) return;
    fx[i].sheet = (u8)sheet, fx[i].frames = (u8)frames, fx[i].size = (u8)size, fx[i].loop = (u8)loop;
    fx[i].life = (u8)life, fx[i].born = T, fx[i].x = x, fx[i].y = y;
}
static void add_ruin(int big, int kind, int side, int tx, int ty, int T, int life)
{
    int i;
    for (i = 0; i < MAX_RUIN; i++) {
        if (!ruin[i].used) {
            ruin[i].used = 1, ruin[i].big = (u8)big, ruin[i].kind = (u8)kind, ruin[i].side = (u8)side;
            ruin[i].born = T, ruin[i].life = life, ruin[i].x = tx, ruin[i].y = ty;
            return;
        }
    }
}

/* ---- drawing into the map window: clipped to it; the dots written are counted ---- */
static void dot(int x, int y, int c)
{
    if (x >= WIN_X0 && x < WIN_X1 && y >= WIN_Y0 && y < WIN_Y1) {
        scr[y * SCR_W + x] = (u8)c;
        view_bytes++;
    }
}
static void wbox(int x, int y, int w, int h, int c)
{
    int i, j;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) dot(x + i, y + j, c);
}
static void outline(int x, int y, int w, int h, int c)
{
    if (w < 1 || h < 1) return;
    wbox(x, y, w, 1, c), wbox(x, y + h - 1, w, 1, c), wbox(x, y, 1, h, c), wbox(x + w - 1, y, 1, h, c);
}
/* a cell: width, height, then per row runs of (skip, count, count dots), ended by 0 0. lut maps the dots; NULL: as they are */
static void put_clip(const u8 *c, int x, int y, const u8 *lut, int x0, int y0, int x1, int y1)
{
    int h, r, sx, skip, cnt, a, b, lo, hi, i, yy;
    const u8 *p;
    if (!c) return;
    h = c[1];
    p = c + 2;
    for (r = 0; r < h; r++) {
        yy = y + r;
        sx = x;
        for (;;) {
            skip = p[0], cnt = p[1];
            p += 2;
            if (!cnt) break;
            sx += skip;
            a = sx, b = sx + cnt;
            if (yy >= y0 && yy < y1 && a < x1 && b > x0) {
                lo = a < x0 ? x0 : a;
                hi = b > x1 ? x1 : b;
                if (lo < hi) {
                    u8 *d = scr + yy * SCR_W + lo;
                    const u8 *s = p + (lo - a);
                    if (lut) {
                        for (i = lo; i < hi; i++) *d++ = lut[*s++];
                    } else {
                        memcpy(d, s, (size_t)(hi - lo));
                    }
                    view_bytes += (u32)(hi - lo);
                }
            }
            p += cnt;
            sx += cnt;
        }
    }
}
static void put(const u8 *c, int x, int y, const u8 *lut)
{
    put_clip(c, x, y, lut, WIN_X0, WIN_Y0, WIN_X1, WIN_Y1);
}
static void decode(const u8 *c, u8 *buf)
{
    int w = c[0], h = c[1], r, sx, skip, cnt, i;
    const u8 *p = c + 2;
    memset(buf, 0, (size_t)(w * h));
    for (r = 0; r < h; r++) {
        sx = 0;
        for (;;) {
            skip = p[0], cnt = p[1];
            p += 2;
            if (!cnt) break;
            sx += skip;
            for (i = 0; i < cnt; i++) buf[r * w + sx + i] = p[i];
            p += cnt;
            sx += cnt;
        }
    }
}
/* the cell fitted into dw x dh dots, nearest: bigger for a big effect, smaller for an icon; clipped to x0..x1, y0..y1 */
static void put_scaled(const u8 *c, int x, int y, int dw, int dh, const u8 *lut, int x0, int y0, int x1, int y1)
{
    int sw, sh, i, j, v, xx, yy;
    if (!c || dw < 1 || dh < 1 || c[0] * c[1] > 48 * 48) return;
    sw = c[0], sh = c[1];
    decode(c, cellbuf);
    for (j = 0; j < dh; j++) {
        yy = y + j;
        if (yy < y0 || yy >= y1) continue;
        for (i = 0; i < dw; i++) {
            xx = x + i;
            if (xx < x0 || xx >= x1) continue;
            v = cellbuf[(j * sh / dh) * sw + i * sw / dw];
            if (v) {
                scr[yy * SCR_W + xx] = lut ? lut[v] : (u8)v;
                view_bytes++;
            }
        }
    }
}
/* black dots over a tile in the Bayer pattern: thr 8 is half of them, 4 a quarter */
static void dither(int x, int y, int thr)
{
    int i, j;
    for (j = 0; j < TILE; j++) for (i = 0; i < TILE; i++) if (BAYER[(j & 3) * 4 + (i & 3)] < thr) dot(x + i, y + j, 0);
}
static void bar(int x, int y, int w, int hp, int max)
{
    int f;
    if (max < 1 || w < 2) return;
    if (hp < 0) hp = 0;
    if (hp > max) hp = max;
    f = w * hp / max;
    wbox(x, y, w, 2, INK);
    wbox(x, y, f, 2, f * 2 > w ? GREEN : f * 4 > w ? AMBER : RED);
}

/* ---- the ground ---- */
static int same_cell(int n, int mode, u8 occ)
{
    if (mode == 0) return (m_ground[n] & 7) == NOX_G_ROCK;
    if (mode == 1) return (m_ground[n] & 7) == NOX_G_RIM;
    return m_occ[n] == occ;
}
/* 16 pictures by the neighbours that are the same: +1 north, +2 east, +4 south, +8 west */
static int nb_mask(int x, int y, int mode, u8 occ)
{
    int m = 0, t = y * NOX_W + x;
    if (y > 0 && same_cell(t - NOX_W, mode, occ)) m |= 1;
    if (x < NOX_W - 1 && same_cell(t + 1, mode, occ)) m |= 2;
    if (y < NOX_W - 1 && same_cell(t + NOX_W, mode, occ)) m |= 4;
    if (x > 0 && same_cell(t - 1, mode, occ)) m |= 8;
    return m;
}
/* 1 when a neighbour is more in sight than this tile: the edge of the fog gets its dither */
static int fog_edge(int tx, int ty, int lv)
{
    if (lv == 0) return 0;
    if (tx > 0 && level(tx - 1, ty) < lv) return 1;
    if (tx < NOX_W - 1 && level(tx + 1, ty) < lv) return 1;
    if (ty > 0 && level(tx, ty - 1) < lv) return 1;
    if (ty < NOX_W - 1 && level(tx, ty + 1) < lv) return 1;
    return 0;
}
static void stamp_scorch(int x, int y, int w, int h)
{
    int i, j, tx, ty;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            tx = x + i, ty = y + j;
            if (tx < NOX_W && ty < NOX_W) scorch[ty * NOX_W + tx] = (u8)(1 + ((tile_hash(tx, ty) >> 5) & 3));
        }
    }
}
/* the base sheet, its frame, and the picture laid over it (boulder, a building's pad) */
static void tile_pictures(int tx, int ty, int *base, int *frame, int *over, int *of)
{
    int t = ty * NOX_W + tx, g = m_ground[t] & 7, amt = m_amt[t];
    int h = (int)(tile_hash(tx, ty) & 0x7fffffff);
    *base = S_DUST, *frame = h & 3, *over = -1, *of = 0;
    if (g == NOX_G_ROCK) *base = S_ROCK, *frame = nb_mask(tx, ty, 0, 0);
    else if (g == NOX_G_RIM) *base = S_RIM, *frame = nb_mask(tx, ty, 1, 0);
    else if (g == NOX_G_SAND) *base = S_SAND, *frame = (amt < 30 ? 4 : 0) + (h & 3);
    else if (g == NOX_G_DARK) *base = S_DARK, *frame = (amt < 30 ? 4 : 0) + (h & 3);
    else if (g == NOX_G_ICE) *base = S_ICE;
    else if (g == NOX_G_BOULDER) *over = S_BOULDER, *of = h & 1;
    if (m_occ[t] & NOX_BLD) *over = S_WALL, *of = nb_mask(tx, ty, 2, m_occ[t]);
}
static void draw_tile(int tx, int ty)
{
    int t = ty * NOX_W + tx, lv, edge, night, v, sx, sy, base, frame, over, of, sc;
    lv = level(tx, ty);
    edge = fog_edge(tx, ty, lv);
    night = NOX_DARK(ty) ? 1 : 0;
    sx = WIN_X0 + tx * TILE - cam_x, sy = WIN_Y0 + ty * TILE - cam_y;
    if (lv == 2 && !edge) {
        wbox(sx, sy, TILE, TILE, 0);
        return;
    }
    tile_pictures(tx, ty, &base, &frame, &over, &of);
    sc = scorch[t];
    v = night + (lv == 1 && !edge ? 2 : 0);
    put(gcell[base][v][frame], sx, sy, NULL);
    if (over >= 0) put(gcell[over][v][of], sx, sy, NULL);
    if (sc) put(gcell[S_SCORCH][v][sc - 1], sx, sy, NULL);
    if (lv < 2 && mine_here(t)) wbox(sx + 7, sy + 7, 2, 2, COL(P_AMBER2));       /* our own mine: a small mark, never an enemy's */
    if (edge && lv) dither(sx, sy, lv == 2 ? 8 : 4);
}
static void draw_ground(void)
{
    int tx, ty, tx0, ty0, tx1, ty1;
    tx0 = fdiv(cam_x, TILE), ty0 = fdiv(cam_y, TILE);
    tx1 = fdiv(cam_x + MAP_WW - 1, TILE), ty1 = fdiv(cam_y + MAP_HH - 1, TILE);
    if (tx0 < 0) tx0 = 0;
    if (ty0 < 0) ty0 = 0;
    if (tx1 > NOX_W - 1) tx1 = NOX_W - 1;
    if (ty1 > NOX_W - 1) ty1 = NOX_W - 1;
    for (ty = ty0; ty <= ty1; ty++) {
        for (tx = tx0; tx <= tx1; tx++) draw_tile(tx, ty);
    }
}

/* ---- where a unit stands now, in 1/256 of a tile: it glides from its old tile to its new one in the time of its step ---- */
static void unit_screen(int u, int alpha, int T, int *sx, int *sy)
{
    int x = (int)u_x[u] * 256, y = (int)u_y[u] * 256;
    int a = age_of(T, u_t0[u]) * 256 + alpha;
    if (u_dur[u] && a < u_dur[u] * 256) {
        x = u_ox[u] * 256 + ((int)u_x[u] - u_ox[u]) * a / u_dur[u];
        y = u_oy[u] * 256 + ((int)u_y[u] - u_oy[u]) * a / u_dur[u];
    }
    *sx = WIN_X0 + fdiv(x, 16) - cam_x;
    *sy = WIN_Y0 + fdiv(y, 16) - cam_y;
}

/* ---- the events: what the last tick did, kept for the picture ---- */
static void snapshot(void)
{
    int u, b;
    for (u = 0; u < NOX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE) snap_uk[u] = u_kind[u], snap_ux[u] = u_x[u], snap_uy[u] = u_y[u];
    }
    for (b = 0; b < NOX_BLDS; b++) {
        if (b_kind[b] != NOX_NONE) snap_bk[b] = b_kind[b], snap_bx[b] = b_x[b], snap_by[b] = b_y[b];
    }
}
/* the centre of a unit, or of a building (c has NOX_BLD), in dots of the map */
static int centre_of(int c, int *x, int *y)
{
    int k, b = c & 0x7f;
    if (c & NOX_BLD) {
        if (b >= NOX_BLDS || snap_bk[b] == NOX_NONE) return 0;
        k = snap_bk[b];
        *x = snap_bx[b] * TILE + nox_b_w[k] * (TILE / 2);
        *y = snap_by[b] * TILE + nox_b_h[k] * (TILE / 2);
        return 1;
    }
    if (c >= NOX_UNITS || snap_uk[c] == NOX_NONE) return 0;
    *x = snap_ux[c] * TILE + TILE / 2, *y = snap_uy[c] * TILE + TILE / 2;
    return 1;
}
/* the direction 0..7 from one point to another, in the eight sectors (a sector is 45 degrees, its edges count as the next) */
static int dir_to(int dx, int dy)
{
    static const int TAB[3][3] = {{5, 4, 3}, {6, 0, 2}, {7, 0, 1}};
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, h, v;
    if (!ax && !ay) return 0;
    h = dx > 0 ? 1 : dx < 0 ? -1 : 0;
    v = dy > 0 ? 1 : dy < 0 ? -1 : 0;
    if (ay * 5 < ax * 2) v = 0;
    else if (ax * 5 < ay * 2) h = 0;
    return TAB[h + 1][v + 1];
}
static int visible_at(int tx, int ty, int mine) { return mine || seen(tx, ty) == 2; }

static void on_step(int u, int d, int T)
{
    int dur;
    if (u >= NOX_UNITS || d < 0 || d > 7 || u_kind[u] == NOX_NONE) return;
    u_ox[u] = u_x[u] - DX[d], u_oy[u] = u_y[u] - DY[d];
    u_t0[u] = T;
    dur = (u_wake[u] - T + 1) & 255;
    u_dur[u] = dur < 1 ? 1 : dur > 40 ? 40 : dur;
    u_steps[u]++;
    u_last[u] = T;
    u_hasstep[u] = 1;
    if (nox_u_move[u_kind[u]] == NOX_MOVE_WHEELS && visible_at(u_ox[u], u_oy[u], is_mine(u))) {
        anim(FX_PUFF, 6, 1, 0, 12, T, u_ox[u] * TILE + 8, u_oy[u] * TILE + 8);
    }
}
static void on_shot(int a, int b, int T)
{
    int ax, ay, bx, by, s1, s2, k, weapon, i;
    if (!centre_of(a, &ax, &ay) || !centre_of(b, &bx, &by)) return;
    if (a < NOX_UNITS) u_aimt[a] = T, u_hasaim[a] = 1, u_aimdir[a] = dir_to(bx - ax, by - ay);
    s1 = seen(ax / TILE, ay / TILE), s2 = seen(bx / TILE, by / TILE);
    if (s1 != 2 && s2 != 2) return;
    if (a & NOX_BLD) {
        weapon = 1;
    } else {
        k = snap_uk[a];
        weapon = k == NOX_U_THROWER ? 2 : nox_u_side[k] == NOX_SIDE_QUORUM ? 3 : nox_u_side[k] == NOX_SIDE_MANDATE ? 0 : 1;
    }
    i = new_fx();
    if (i >= 0) {
        fx[i].shot = 1, fx[i].sheet = FX_SHOT, fx[i].frames = 2, fx[i].life = 3, fx[i].weapon = (u8)weapon;
        fx[i].born = T, fx[i].x = ax, fx[i].y = ay, fx[i].x2 = bx, fx[i].y2 = by;
    }
    if (b < NOX_UNITS && s2 == 2) anim(FX_SPARK, 4, 1, 0, 3, T, bx, by);
}
static void on_die(int a, int x, int y, int T)
{
    int k, w, h;
    if (a & NOX_BLD) {
        k = a & 0x7f, w = nox_b_w[k], h = nox_b_h[k];
        stamp_scorch(x, y, w, h);
        if (seen(x, y) == 2) anim(FX_BIG, 8, 2, 0, 8, T, x * TILE + w * 8, y * TILE + h * 8);
        if (seen(x, y) >= 1) add_ruin(1, k, nox_b_side[k], x, y, T, 600);
    } else {
        stamp_scorch(x, y, 1, 1);
        if (seen(x, y) == 2) anim(FX_BOOM, 6, 1, 0, 6, T, x * TILE + 8, y * TILE + 8);
        if (seen(x, y) >= 1) add_ruin(0, a, nox_u_side[a], x, y, T, 300);
    }
}
static void on_big(int k, int x, int y, int T)
{
    stamp_scorch(x, y, 2, 2);
    if (seen(x, y) != 2) return;
    if (k == NOX_B_GLASS) anim(FX_BEAM, 4, 3, 1, 40, T, x * TILE + 24, y * TILE + 24);
    else anim(FX_BIG, 8, 2, 0, 8, T, x * TILE + 16, y * TILE + 16);
}

void view_events(void)
{
    int T = nox_ticks(), i, b, k, what, a, bb, c, u;
    snapshot();
    for (i = 0; i < g_nev; i++) {
        what = g_ev[i][0], a = g_ev[i][1], bb = g_ev[i][2], c = g_ev[i][3];
        switch (what) {
        case NOX_EV_STEP: on_step(a, bb, T); break;
        case NOX_EV_SHOT: on_shot(a, bb, T); break;
        case NOX_EV_DIE: on_die(a, bb, c, T); break;
        case NOX_EV_BORN:
            if (a < NOX_UNITS) came_up[a] = under_last[a];       /* up again from under: not a new unit */
            if (a < NOX_UNITS && u_kind[a] != NOX_NONE && visible_at(u_x[a], u_y[a], is_mine(a))) {
                anim(FX_SPARK, 4, 1, 0, 4, T, u_x[a] * TILE + 8, u_y[a] * TILE + 8);
            }
            break;
        case NOX_EV_BIG: on_big(a, bb, c, T); break;
        case NOX_EV_DOWN:                                        /* it went under, or took off: dust */
            if (seen(bb, c) == 2) anim(FX_PUFF, 6, 1, 0, 12, T, bb * TILE + 8, c * TILE + 8);
            break;
        case NOX_EV_BLOW:                                        /* a blow on a boulder: chips */
            if (seen(bb, c) == 2) anim(FX_SPARK, 4, 1, 0, 4, T, bb * TILE + 8, c * TILE + 8);
            break;
        case NOX_EV_MINE:                                        /* a mine went off */
            if (seen(bb, c) == 2) anim(FX_BIG, 8, 2, 0, 8, T, bb * TILE + 16, c * TILE + 16);
            break;
        default: break;
        }
    }
    for (u = 0; u < NOX_UNITS; u++) under_last[u] = u_kind[u] != NOX_NONE && u_mode[u] == NOX_UNDER ? 1 : 0;
    /* a hurt building lets out smoke now and then */
    for (b = 0; b < NOX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        k = b_kind[b];
        if (!visible_at(b_x[b], b_y[b], (b >= NOX_BPS ? 1 : 0) == me)) continue;
        if (b_hp[b] * 2 < nox_b_hp[k] && (T + b) % SMOKE_EVERY == 0) {
            anim(FX_SMOKE, 6, 1, 0, 25, T, b_x[b] * TILE + nox_b_w[k] * 8, b_y[b] * TILE + 2);
        }
    }
}

/* ---- the picture of the map ---- */
static void draw_ruins(int T)
{
    int i, sx, sy;
    for (i = 0; i < MAX_RUIN; i++) {
        Ruin *r = &ruin[i];
        if (!r->used) continue;
        if (age_of(T, r->born) >= r->life) {
            r->used = 0;
            continue;
        }
        sx = WIN_X0 + r->x * TILE - cam_x, sy = WIN_Y0 + r->y * TILE - cam_y;
        if (r->big) put(bcell[r->kind][7], sx, sy, team[r->side]);
        else put(ucell[r->kind][3 * 8], sx, sy, team[r->side]);
    }
}
static void draw_buildings(int T)
{
    int b, n = 0, i, j, k, w, h, sx, sy, frame, left, total, mine, tmp;
    for (b = 0; b < NOX_BLDS; b++) bd_on[b] = 0;
    for (b = 0; b < NOX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        k = b_kind[b], w = nox_b_w[k], h = nox_b_h[k];
        mine = (b >= NOX_BPS ? 1 : 0) == me;
        if (!mine && seen(b_x[b], b_y[b]) != 2) continue;
        sx = WIN_X0 + b_x[b] * TILE - cam_x, sy = WIN_Y0 + b_y[b] * TILE - cam_y;
        if (sx + w * TILE <= WIN_X0 || sx >= WIN_X1 || sy + h * TILE <= WIN_Y0 || sy >= WIN_Y1) continue;
        bl_list[n] = b, bl_key[n] = b_y[b], n++;
    }
    for (i = 1; i < n; i++) {                       /* from the top of the map down */
        for (j = i; j > 0 && bl_key[j - 1] > bl_key[j]; j--) {
            tmp = bl_key[j], bl_key[j] = bl_key[j - 1], bl_key[j - 1] = tmp;
            tmp = bl_list[j], bl_list[j] = bl_list[j - 1], bl_list[j - 1] = tmp;
        }
    }
    for (i = 0; i < n; i++) {
        b = bl_list[i], k = b_kind[b], w = nox_b_w[k], h = nox_b_h[k];
        mine = (b >= NOX_BPS ? 1 : 0) == me;
        sx = WIN_X0 + b_x[b] * TILE - cam_x, sy = WIN_Y0 + b_y[b] * TILE - cam_y;
        left = b_left[b];
        total = nox_b_seconds[k] * 5 / 2;
        if (total < 1) total = 1;
        if (left) {
            frame = (total - left) * 4 / total;
            frame = frame < 0 ? 0 : frame > 3 ? 3 : frame;
        } else if (b_hp[b] * 2 < nox_b_hp[k]) {
            frame = 6;
        } else {
            frame = 4 + (T / 10) % 2;
        }
        put(bcell[k][frame], sx, sy, team[nox_b_side[k]]);
        wbox(sx, sy + h * TILE - 1, w * TILE, 1, mine ? CYAN : RED);
        bd_x[b] = sx, bd_y[b] = sy, bd_on[b] = 1;
    }
}
/* a house that waits for its answer (hand.c): the finished picture, greyed, with every other dot dropped in the Bayer pattern,
 * so it reads as half-seen. Clipped to the map window like the rest. */
void view_pale(int kind, int x, int y)
{
    int i, j, sx, sy, w, h;
    if (kind < 0 || kind >= NOX_NBLDS || !bcell[kind][4]) return;
    w = nox_b_w[kind], h = nox_b_h[kind];
    sx = WIN_X0 + x * TILE - cam_x, sy = WIN_Y0 + y * TILE - cam_y;
    put(bcell[kind][4], sx, sy, dim_tab[nox_b_side[kind]]);
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) dither(sx + i * TILE, sy + j * TILE, 4);
}

/* a unit that the core hides from us is not drawn at all; ours that stood still are drawn greyed (dim_tab) */
static int drawable(int u)
{
    if (u_kind[u] == NOX_NONE || u_mode[u] == NOX_UNDER) return 0;
    if (is_mine(u)) return 1;
    return !NOX_HIDDEN(u) && seen(u_x[u], u_y[u]) == 2;
}
/* one unit's picture at a dot: its row (walk, shoot) and facing, its colours; the bar under it */
static void draw_one(int u, int T, int sx, int sy)
{
    int k = u_kind[u], shoot, moving, row, dir, mine = is_mine(u);
    const u8 *lut = team[nox_u_side[k]];
    shoot = u_hasaim[u] && age_of(T, u_aimt[u]) <= 3;
    moving = u_hasstep[u] && age_of(T, u_last[u]) <= 2;
    dir = shoot ? u_aimdir[u] : u_dir[u];
    row = shoot ? 2 : moving ? (u_steps[u] & 1) : 0;
    if (mine && NOX_HIDDEN(u)) lut = dim_tab[nox_u_side[k]];      /* ours, and still hidden: greyed */
    wbox(sx + 3, sy + TILE - 1, TILE - 6, 1, mine ? CYAN : RED);
    put(ucell[k][row * 8 + dir], sx, sy, lut);
    ud_x[u] = sx, ud_y[u] = sy, ud_on[u] = 1;
}
static void draw_units(int T, int alpha)
{
    int u, n = 0, i, j, sx, sy, tmp;
    for (u = 0; u < NOX_UNITS; u++) {
        ud_on[u] = 0;
        if (!drawable(u) || u_mode[u] == NOX_FLY) continue;
        unit_screen(u, alpha, T, &sx, &sy);
        if (sx + TILE <= WIN_X0 || sx >= WIN_X1 || sy + TILE <= WIN_Y0 || sy >= WIN_Y1) continue;
        ul_list[n] = u, ul_key[n] = sy, ud_x[u] = sx, ud_y[u] = sy, n++;
    }
    for (i = 1; i < n; i++) {
        for (j = i; j > 0 && ul_key[j - 1] > ul_key[j]; j--) {
            tmp = ul_key[j], ul_key[j] = ul_key[j - 1], ul_key[j - 1] = tmp;
            tmp = ul_list[j], ul_list[j] = ul_list[j - 1], ul_list[j - 1] = tmp;
        }
    }
    for (i = 0; i < n; i++) {
        u = ul_list[i];
        draw_one(u, T, ud_x[u], ud_y[u]);
    }
}
/* a hopper in the air: a shadow on its tile, under the walkers (drawn first) */
static void draw_shadows(int T, int alpha)
{
    int u, sx, sy;
    for (u = 0; u < NOX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || u_mode[u] != NOX_FLY || !drawable(u)) continue;
        unit_screen(u, alpha, T, &sx, &sy);
        wbox(sx + 3, sy + TILE - 4, TILE - 6, 3, COL(P_INK));
    }
}
/* the hoppers in the air: drawn over the walkers and the fire, lifted by FLY_LIFT, so they are above everything but the marks */
static void draw_flyers(int T, int alpha)
{
    int u, sx, sy;
    for (u = 0; u < NOX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || u_mode[u] != NOX_FLY || !drawable(u)) continue;
        unit_screen(u, alpha, T, &sx, &sy);
        sy -= FLY_LIFT;
        if (sx + TILE <= WIN_X0 || sx >= WIN_X1 || sy + TILE <= WIN_Y0 || sy >= WIN_Y1) continue;
        draw_one(u, T, sx, sy);
    }
}
static void draw_fx(int T, int alpha)
{
    int i, a, life, f, sx, sy, p, px, py;
    for (i = 0; i < MAX_FX; i++) {
        Fx *e = &fx[i];
        if (!e->used) continue;
        a = age_of(T, e->born) * 256 + alpha;
        life = e->life * 256;
        if (a >= life) {
            e->used = 0;
            continue;
        }
        if (e->shot) {
            p = a / e->life;
            if (p > 256) p = 256;
            px = e->x + (e->x2 - e->x) * p / 256, py = e->y + (e->y2 - e->y) * p / 256;
            f = e->weapon * 2 + (a / 256) % 2;
            put(fcell[FX_SHOT][f], WIN_X0 + px - TILE / 2 - cam_x, WIN_Y0 + py - TILE / 2 - cam_y, NULL);
        } else {
            if (e->loop) {
                f = (a / 512) % e->frames;
            } else {
                f = a * e->frames / life;
                if (f >= e->frames) f = e->frames - 1;
            }
            sx = WIN_X0 + e->x - (TILE / 2) * e->size - cam_x, sy = WIN_Y0 + e->y - (TILE / 2) * e->size - cam_y;
            if (e->size == 1) put(fcell[e->sheet][f], sx, sy, NULL);
            else put_scaled(fcell[e->sheet][f], sx, sy, TILE * e->size, TILE * e->size, NULL, WIN_X0, WIN_Y0, WIN_X1, WIN_Y1);
        }
    }
}
/* ---- the way out or the goal: a frame round each place of the win line, blinking in our side's colour ---- */
#define GOAL_N 8
static int goal_n;
static u8 goal_x[GOAL_N], goal_y[GOAL_N], goal_r[GOAL_N];
void view_goals(int n, const u8 *x, const u8 *y, const u8 *r)
{
    int g;
    goal_n = n > GOAL_N ? GOAL_N : n;
    for (g = 0; g < goal_n; g++) goal_x[g] = x[g], goal_y[g] = y[g], goal_r[g] = r[g] ? r[g] : 1;
}
/* the way lost: the same frames, in red, for the lose line of the mission */
static int lose_n;
static u8 lose_x[GOAL_N], lose_y[GOAL_N], lose_r[GOAL_N];
void view_loses(int n, const u8 *x, const u8 *y, const u8 *r)
{
    int g;
    lose_n = n > GOAL_N ? GOAL_N : n;
    for (g = 0; g < lose_n; g++) lose_x[g] = x[g], lose_y[g] = y[g], lose_r[g] = r[g] ? r[g] : 1;
}
static int goal_shown(void) { return ((nox_ticks() / 8) & 1) == 0; }     /* 0.8 s on, 0.8 s off */
static u8 goal_colour(void) { return (u8)(C_TEAM + 4 * (int)g_side[me] + 2); }
static void frames_draw(int n, const u8 *x, const u8 *y, const u8 *r, u8 colour)
{
    int g, rr, w;
    for (g = 0; g < n; g++) {
        rr = r[g], w = (2 * rr + 1) * TILE;
        outline(WIN_X0 + (x[g] - rr) * TILE - cam_x, WIN_Y0 + (y[g] - rr) * TILE - cam_y, w, w, colour);
    }
}
static void draw_goals(void)
{
    if (!goal_shown()) return;
    frames_draw(goal_n, goal_x, goal_y, goal_r, goal_colour());
    frames_draw(lose_n, lose_x, lose_y, lose_r, RED);
}

/* the marks of choice and the health bars: over what is hurt or chosen */
static void draw_marks(void)
{
    int u, b, k, w, h, sx, sy;
    for (u = 0; u < NOX_UNITS; u++) {
        if (!ud_on[u]) continue;
        k = u_kind[u], sx = ud_x[u], sy = ud_y[u];
        if (sel[u]) put(fcell[FX_CURSOR][0], sx, sy, NULL);
        if (u_hp[u] < nox_u_hp[k] || sel[u]) bar(sx + 2, sy - 3, TILE - 4, u_hp[u], nox_u_hp[k]);
    }
    for (b = 0; b < NOX_BLDS; b++) {
        if (!bd_on[b]) continue;
        k = b_kind[b], w = nox_b_w[k] * TILE, h = nox_b_h[k] * TILE, sx = bd_x[b], sy = bd_y[b];
        if (b == sel_bld) outline(sx, sy, w, h, WHITE);
        if (b == aiming) outline(sx, sy, w, h, RED);
        if (b_hp[b] < nox_b_hp[k] || b == sel_bld) bar(sx + 2, sy - 3, w - 4, b_hp[b], nox_b_hp[k]);
    }
}
/* the box being pulled and the big weapon's sight (the placement frame is hand.c's: it draws it where the building goes) */
static void draw_pointer_marks(void)
{
    int tx, ty, x0, y0, x1, y1, k;
    int inside = in.x >= WIN_X0 && in.x < WIN_X1 && in.y >= WIN_Y0 && in.y < WIN_Y1;
    if (drag_on) {
        x0 = drag_x0 < drag_x1 ? drag_x0 : drag_x1, x1 = drag_x0 < drag_x1 ? drag_x1 : drag_x0;
        y0 = drag_y0 < drag_y1 ? drag_y0 : drag_y1, y1 = drag_y0 < drag_y1 ? drag_y1 : drag_y0;
        outline(x0, y0, x1 - x0 + 1, y1 - y0 + 1, WHITE);
    }
    if (aiming >= 0 && aiming < NOX_BLDS && b_kind[aiming] != NOX_NONE && inside) {
        k = b_kind[aiming];
        if (k == NOX_B_GLASS) {                    /* the burning glass: 3 x 3 tiles */
            tx = fdiv(in.x - WIN_X0 + cam_x, TILE), ty = fdiv(in.y - WIN_Y0 + cam_y, TILE);
            outline(WIN_X0 + (tx - 1) * TILE - cam_x, WIN_Y0 + (ty - 1) * TILE - cam_y, 3 * TILE, 3 * TILE, RED);
        }
        wbox(in.x - 6, in.y, 4, 1, RED), wbox(in.x + 3, in.y, 4, 1, RED);
        wbox(in.x, in.y - 6, 1, 4, RED), wbox(in.x, in.y + 3, 1, 4, RED);
    }
}

/* the looks of the war together: a frame of 3 x 3 tiles round each tile in the list, in one colour (game.c keeps the list for 4 s) */
void view_looks(int n, const u8 *x, const u8 *y, u8 colour)
{
    u8 r[GOAL_N];
    int g;
    if (n > GOAL_N) n = GOAL_N;
    for (g = 0; g < n; g++) r[g] = 1;
    frames_draw(n, x, y, r, colour);
}
/* a unit the partner on our side has chosen: a thin frame of one tile round it, where it was drawn (our own choice has the white corners) */
void view_partner(int u, u8 colour)
{
    if (ud_on[u]) outline(ud_x[u], ud_y[u], TILE, TILE, colour);
}
/* the tile under a dot of the screen, when it is in the map window and inside the wall ring (1 to 30): 1, and its tile in tx, ty */
int view_tile(int sx, int sy, int *tx, int *ty)
{
    int x, y;
    if (sx < WIN_X0 || sy < WIN_Y0 || sx >= WIN_X0 + MAP_WW || sy >= WIN_Y0 + MAP_HH) return 0;
    x = (sx - WIN_X0 + cam_x) / TILE;
    y = (sy - WIN_Y0 + cam_y) / TILE;
    if (x < 1 || y < 1 || x > 30 || y > 30) return 0;
    *tx = x, *ty = y;
    return 1;
}
void view_draw(int alpha)
{
    int T = nox_ticks();
    draw_ground();
    draw_ruins(T);
    draw_buildings(T);
    draw_shadows(T, alpha);
    draw_units(T, alpha);
    draw_fx(T, alpha);
    draw_flyers(T, alpha);
    draw_marks();
    draw_goals();
    draw_pointer_marks();
}

/* ---- the small map: fog, night, the sides, the groups that move in the fog, the window's frame ---- */
static void mini_dot(int x, int y, int c)
{
    if (x >= SMALL_X && x < SMALL_X + 64 && y >= SMALL_Y && y < SMALL_Y + 64) {
        scr[y * SCR_W + x] = (u8)c;
        view_bytes++;
    }
}
static void mini_box(int x, int y, int w, int h, int c)
{
    int i, j;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) mini_dot(x + i, y + j, c);
}
static int sheet_of(int t)
{
    int g = m_ground[t] & 7;
    return g == NOX_G_ROCK ? S_ROCK : g == NOX_G_RIM ? S_RIM : g == NOX_G_SAND ? S_SAND : g == NOX_G_DARK ? S_DARK :
           g == NOX_G_ICE ? S_ICE : S_DUST;
}
void view_small(void)
{
    int dpt = 64 / NOX_W, tx, ty, lv, c, night, u, b, k, i, j, bl, n, block, x0, y0, dw, dh, now = nox_ticks();
    int grp[64];
    if (dpt < 1) dpt = 1;
    block = NOX_W / 8 > 0 ? NOX_W / 8 : 1;
    n = NOX_W / block;
    for (i = 0; i < n * n; i++) grp[i] = 0;
    for (ty = 0; ty < NOX_W; ty++) {
        for (tx = 0; tx < NOX_W; tx++) {
            lv = level(tx, ty);
            night = NOX_DARK(ty) ? 1 : 0;
            c = lv == 2 ? INK : MINI[sheet_of(ty * NOX_W + tx)] + (lv == 1 ? 64 : 0) + (night ? 32 : 0);
            mini_box(SMALL_X + tx * dpt, SMALL_Y + ty * dpt, dpt, dpt, c);
        }
    }
    for (b = 0; b < NOX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        k = b_kind[b];
        if (!visible_at(b_x[b], b_y[b], (b >= NOX_BPS ? 1 : 0) == me)) continue;
        mini_box(SMALL_X + b_x[b] * dpt, SMALL_Y + b_y[b] * dpt, nox_b_w[k] * dpt, nox_b_h[k] * dpt,
                 (b >= NOX_BPS ? 1 : 0) == me ? CYAN : RED);
    }
    for (u = 0; u < NOX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || u_mode[u] == NOX_UNDER) continue;
        if (is_mine(u)) {
            c = sel[u] ? WHITE : CYAN;
        } else {
            if (NOX_HIDDEN(u)) continue;                  /* the enemy's hidden units are not on the small map */
            if (seen(u_x[u], u_y[u]) != 2) {
                if (u_hasstep[u] && age_of(now, u_last[u]) <= 2) {
                    bl = (u_y[u] / block) * n + u_x[u] / block;
                    grp[bl]++;
                }
                continue;
            }
            c = RED;
        }
        mini_box(SMALL_X + u_x[u] * dpt, SMALL_Y + u_y[u] * dpt, dpt > 1 ? 2 : 1, dpt > 1 ? 2 : 1, c);
    }
    for (i = 0; i < n * n; i++) {                     /* six or more on one block, in the fog: dust */
        if (grp[i] < 6) continue;
        x0 = (i % n) * block * dpt, y0 = (i / n) * block * dpt;
        mini_box(SMALL_X + x0, SMALL_Y + y0, block * dpt, block * dpt, DUST);
    }
    x0 = cam_x * dpt / TILE, y0 = cam_y * dpt / TILE;
    dw = MAP_WW * dpt / TILE, dh = MAP_HH * dpt / TILE;
    for (i = 0; i <= dw; i++) mini_dot(SMALL_X + x0 + i, SMALL_Y + y0, WHITE), mini_dot(SMALL_X + x0 + i, SMALL_Y + y0 + dh, WHITE);
    for (j = 0; j <= dh; j++) mini_dot(SMALL_X + x0, SMALL_Y + y0 + j, WHITE), mini_dot(SMALL_X + x0 + dw, SMALL_Y + y0 + j, WHITE);
    if (goal_shown()) {
        for (k = 0; k < goal_n + lose_n; k++) {
            int lose = k >= goal_n, q = lose ? k - goal_n : k;
            const u8 *px = lose ? lose_x : goal_x, *py = lose ? lose_y : goal_y, *pr = lose ? lose_r : goal_r;
            u8 colour = lose ? RED : goal_colour();
            int r = pr[q], gx = SMALL_X + (px[q] - r) * dpt, gy = SMALL_Y + (py[q] - r) * dpt, gw = (2 * r + 1) * dpt;
            for (i = 0; i <= gw; i++) mini_dot(gx + i, gy, colour), mini_dot(gx + i, gy + gw, colour);
            for (j = 0; j <= gw; j++) mini_dot(gx, gy + j, colour), mini_dot(gx + gw, gy + j, colour);
        }
    }
    for (i = -1; i <= NOX_W * dpt; i++) {
        mini_dot(SMALL_X + i, SMALL_Y - 1, COL(P_STEEL2));
        mini_dot(SMALL_X + i, SMALL_Y + NOX_W * dpt, COL(P_STEEL2));
    }
    for (j = -1; j <= NOX_W * dpt; j++) {
        mini_dot(SMALL_X - 1, SMALL_Y + j, COL(P_STEEL2));
        mini_dot(SMALL_X + NOX_W * dpt, SMALL_Y + j, COL(P_STEEL2));
    }
}

/* 1 when this tick's BORN of unit u is one that came up from under (the tick before it was UNDER): not a new unit */
int view_came_up(int u)
{
    return u >= 0 && u < NOX_UNITS && came_up[u];
}

/* ---- the camera, picking, icons, the nearness of a thing ---- */
void view_look(int tx, int ty)
{
    int mx = NOX_W * TILE - MAP_WW, my = NOX_W * TILE - MAP_HH;
    cam_x = tx * TILE + TILE / 2 - MAP_WW / 2;
    cam_y = ty * TILE + TILE / 2 - MAP_HH / 2;
    cam_x = cam_x < 0 ? 0 : cam_x > mx ? mx : cam_x;
    cam_y = cam_y < 0 ? 0 : cam_y > my ? my : cam_y;
}
int view_unit(int sx, int sy, int slot)
{
    int u, lo = slot ? NOX_UPS : 0, hi = lo + NOX_UPS;
    for (u = lo; u < hi && u < NOX_UNITS; u++) {
        if (ud_on[u] && sx >= ud_x[u] && sx < ud_x[u] + TILE && sy >= ud_y[u] && sy < ud_y[u] + TILE) return u;
    }
    return -1;
}
int view_bld(int sx, int sy)
{
    int b, k;
    for (b = 0; b < NOX_BLDS; b++) {
        if (!bd_on[b]) continue;
        k = b_kind[b];
        if (sx >= bd_x[b] && sx < bd_x[b] + nox_b_w[k] * TILE && sy >= bd_y[b] && sy < bd_y[b] + nox_b_h[k] * TILE) return b;
    }
    return -1;
}
/* the done picture (a building's fourth frame, a unit facing east) scaled into the box; grey when asked */
void view_icon(int is_bld, int kind, int x, int y, int w, int h, int grey)
{
    const u8 *c;
    int side, sw, sh, dw, dh, i;
    if (w < 1 || h < 1) return;
    if (is_bld) {
        if (kind < 0 || kind >= NOX_NBLDS) return;
        c = bcell[kind][4], side = nox_b_side[kind];
    } else {
        if (kind < 0 || kind >= NOX_NUNITS) return;
        c = ucell[kind][0], side = nox_u_side[kind];
    }
    if (!c) return;
    sw = c[0], sh = c[1];
    if (sw <= w && sh <= h) {
        dw = sw, dh = sh;
    } else if (sw * h > sh * w) {
        dw = w, dh = sh * w / sw;
    } else {
        dh = h, dw = sw * h / sh;
    }
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    for (i = 0; i < 256; i++) icon_lut[i] = grey && grey_tab ? grey_tab[team[side][i]] : team[side][i];
    put_scaled(c, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh, icon_lut, x, y, x + w, y + h);
}
/* 0..255: how near the middle of the window a tile is (for how loud a thing is) */
int view_near(int tx, int ty)
{
    int cx = (cam_x + MAP_WW / 2) / TILE, cy = (cam_y + MAP_HH / 2) / TILE, dx = tx - cx, dy = ty - cy, d, r = 20, v;
    d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    v = (r - d) * 255 / r;
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

static int blob_cells(const char *name, const u8 **out, int max);
/* the title's wordmark (two cells of the packed logo, 256 x 40 dots) at x, y: over the whole screen, not the map */
void view_logo(int x, int y)
{
    const u8 *cells[2];
    int i, n = blob_cells("vlogo", cells, 2);
    for (i = 0; i < n; i++) put_clip(cells[i], x + 128 * i, y, NULL, 0, 0, SCR_W, SCR_H);
}

/* ---- start: the pictures found by name, the team colours, the state cleared ---- */
static int blob_cells(const char *name, const u8 **out, int max)
{
    u32 size = 0;
    const u8 *p = pak(name, &size), *q;
    int i, n;
    if (!p || size < 1) return 0;
    n = p[0];
    q = p + 1;
    for (i = 0; i < n; i++) {
        int len = q[0] | (q[1] << 8);
        if (i < max) out[i] = q + 2;
        q += 2 + len;
    }
    return n;
}
void view_start(void)
{
    char name[16];
    const u8 *cells[64];
    int k, s, v, c, n, side, j, i;
    goal_n = 0, lose_n = 0;
    grey_tab = pak("vgrey", 0);
    for (k = 0; k < NOX_NUNITS; k++) {
        sprintf(name, "vu%02d", k);
        n = blob_cells(name, cells, 32);
        for (c = 0; c < 32; c++) ucell[k][c] = c < n ? cells[c] : NULL;
    }
    for (k = 0; k < NOX_NBLDS; k++) {
        sprintf(name, "vb%02d", k);
        n = blob_cells(name, cells, 8);
        for (c = 0; c < 8; c++) bcell[k][c] = c < n ? cells[c] : NULL;
    }
    for (s = 0; s < N_SHEET; s++) {
        n = blob_cells(SHEET_NAME[s], cells, 64);
        for (v = 0; v < 4; v++) {
            for (c = 0; c < 16; c++) {
                gcell[s][v][c] = (c < SHEET_N[s] && v * SHEET_N[s] + c < n) ? cells[v * SHEET_N[s] + c] : NULL;
            }
        }
    }
    for (s = 0; s < N_FX; s++) {
        n = blob_cells(FX_NAME[s], cells, 8);
        for (c = 0; c < 8; c++) fcell[s][c] = c < n ? cells[c] : NULL;
    }
    for (side = 0; side < 3; side++) {
        for (i = 0; i < 256; i++) team[side][i] = (u8)i;
        for (j = 0; j < 4; j++) team[side][COL(P_TEAM0) + j] = (u8)(C_TEAM + 4 * side + j);
    }
    for (side = 0; side < 3; side++) {
        for (i = 0; i < 256; i++) dim_tab[side][i] = grey_tab ? grey_tab[team[side][i]] : team[side][i];
    }
    for (i = 0; i < 256; i++) icon_lut[i] = (u8)i;
    for (k = 0; k < NOX_UNITS; k++) snap_uk[k] = NOX_NONE, u_hasstep[k] = 0, u_hasaim[k] = 0, u_dur[k] = 0, ud_on[k] = 0;
    for (k = 0; k < NOX_UNITS; k++) under_last[k] = came_up[k] = 0;
    for (k = 0; k < NOX_BLDS; k++) snap_bk[k] = NOX_NONE, bd_on[k] = 0;
    memset(fx, 0, sizeof fx);
    memset(ruin, 0, sizeof ruin);
    memset(scorch, 0, sizeof scorch);
    snapshot();
}
