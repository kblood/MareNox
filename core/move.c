/* Movement of units: one step at a time, straight at the next point of the
 * area route, the hand on the wall when the way is shut, a swap with a friend
 * that stands in the way for too long. See core/README.md. */
#include "nox_int.h"

/* directions: 0 E, 1 SE, 2 S, 3 SW, 4 W, 5 NW, 6 N, 7 NE (y grows to the south) */
static const int DXT[8] = {1, 1, 0, -1, -1, -1, 0, 1};
static const int DYT[8] = {0, 1, 1, 1, 0, -1, -1, -1};
/* direction toward (sign x + 1) + 3 * (sign y + 1); 0xFF for no way */
static const int PREF[9] = {5, 6, 7, 4, 0xFF, 0, 3, 2, 1};
/* offsets from the way's direction: straight, then 45 and 90 degrees */
static const int REL_DIRECT[5] = {0, 1, -1, 2, -2};
/* wall following, relative to the heading: right hand first, or left hand first */
static const int REL_RIGHT[8] = {2, 1, 0, -1, -2, 3, -3, 4};
static const int REL_LEFT[8] = {-2, -1, 0, 1, 2, -3, 3, 4};

#define WALL_GIVE_UP 80   /* ticks of wall following or waiting before the order ends */
#define SWAP_AFTER 6      /* ticks stuck behind a friend before a swap */

/* A tile a unit of this class may stand on, ignoring units. Buildings block everyone.
 * Boulders block everyone but DIG. Rims block LEGS and WHEELS. */
static nox_u8 terrain_free(nox_u8 mv, nox_u16 t)
{
    nox_u8 g;
    if (m_occ[t] & 0x80) {
        return 0;
    }
    if (mv == NOX_MOVE_DIG) {
        return 1;
    }
    g = ground_at(t);
    if (g == NOX_G_BOULDER) {
        return 0;
    }
    if (g == NOX_G_RIM && (mv == NOX_MOVE_LEGS || mv == NOX_MOVE_WHEELS)) {
        return 0;
    }
    return 1;
}

nox_u8 move_class_ok(nox_u8 mv, nox_u16 t)
{
    return (nox_u8)(m_occ[t] == 0 && terrain_free(mv, t));
}

/* 0 blocked, 1 free, 2 a unit stands there (its number in *who) */
static int probe(nox_u8 mv, int x, int y, int d, int *who)
{
    int nx = x + DXT[d];
    int ny = y + DYT[d];
    nox_u16 t;

    *who = -1;
    if (nx < 0 || ny < 0 || nx >= NOX_W || ny >= NOX_H) {
        return 0;
    }
    if (d & 1) {
        /* a diagonal step must not cut a corner of anything that blocks */
        if (!terrain_free(mv, TILE(nx, y)) || !terrain_free(mv, TILE(x, ny))) {
            return 0;
        }
    }
    t = TILE(nx, ny);
    if (!terrain_free(mv, t)) {
        return 0;
    }
    if (m_occ[t] != 0) {
        *who = m_occ[t] - 1;
        return 2;
    }
    return 1;
}

/* Countdown after a step onto x, y: the pace of the table, minus one. A Quorum unit
 * outside the signal moves at two thirds of its pace (ticks x 3 / 2, rounded up). */
static nox_u8 pace_cool(nox_u8 u, nox_u8 idx, int x, int y)
{
    int p = nox_u_pace[idx];
    if (nox_u_side[u_kind[u]] == NOX_SIDE_QUORUM && !in_signal(u_slot[u], x, y)) {
        p = (p * 3 + 1) / 2;
    }
    return (nox_u8)(p - 1);
}

static void do_move(nox_u8 u, int nx, int ny, int d)
{
    nox_u8 kind = u_kind[u];
    nox_u16 from = TILE(u_x[u], u_y[u]);
    nox_u16 to = TILE(nx, ny);
    nox_u8 idx;

    m_occ[from] = 0;
    m_occ[to] = (nox_u8)(u + 1);
    u_fx[u] = u_x[u];
    u_fy[u] = u_y[u];
    u_x[u] = (nox_u8)nx;
    u_y[u] = (nox_u8)ny;
    u_dir[u] = (nox_u8)d;
    /* pace table: straight, diagonal, rock straight, rock diagonal (wheels only faster) */
    idx = (nox_u8)(kind * 4 + (ground_at(to) == NOX_G_ROCK ? 2 : 0) + (d & 1));
    /* one less: the countdown in nox_tick then steps once every pace ticks */
    u_cool[u] = pace_cool(u, idx, nx, ny);
    dirty_add(from);
    dirty_add(to);
}

/* Two units trade tiles: u goes to the friend's tile, the friend to u's. */
static void swap_with(nox_u8 u, nox_u8 f, int d)
{
    nox_u8 ax = u_x[u], ay = u_y[u], bx = u_x[f], by = u_y[f];
    nox_u16 ta = TILE(ax, ay), tb = TILE(bx, by);
    nox_u8 idx;

    u_fx[u] = ax;
    u_fy[u] = ay;
    u_fx[f] = bx;
    u_fy[f] = by;
    u_x[u] = bx;
    u_y[u] = by;
    u_x[f] = ax;
    u_y[f] = ay;
    m_occ[ta] = (nox_u8)(f + 1);
    m_occ[tb] = (nox_u8)(u + 1);
    u_dir[u] = (nox_u8)d;
    idx = (nox_u8)(u_kind[u] * 4 + (d & 1));
    u_cool[u] = pace_cool(u, idx, bx, by);
    idx = (nox_u8)(u_kind[f] * 4);
    u_cool[f] = pace_cool(f, idx, ax, ay);
    u_blk[u] = 0;
    u_blk[f] = 0;
    dirty_add(ta);
    dirty_add(tb);
}

/* One step of unit u toward its target (its order is still on). */
void unit_step(nox_u8 u)
{
    nox_u8 kind = u_kind[u];
    nox_u8 mv = nox_u_move[kind];
    int x = u_x[u];
    int y = u_y[u];
    int tx = u_tx[u];
    int ty = u_ty[u];
    int wx, wy, sx, sy, pref, k, d, who, st, fd, fi, ca, ta, na, ri;

    if (x == tx && y == ty) {
        u_flags[u] = (nox_u8)(u_flags[u] & ~UF_ORDER);
        return;
    }
    ca = AREA(x, y);
    ta = AREA(tx, ty);
    if (ca == ta) {
        wx = tx;
        wy = ty;
    } else {
        /* the route: the next area on the way; a table read, no search */
        ri = (mv == NOX_MOVE_LEGS || mv == NOX_MOVE_WHEELS) ? 0 : 1;
        na = m_route[ri][ca * NOX_AREAS + ta];
        if (na == NOX_NONE) {
            u_flags[u] = (nox_u8)(u_flags[u] & ~UF_ORDER);
            return;
        }
        wx = (na & (NOX_AW - 1)) * 8 + 4;
        wy = (na >> NOX_AWS) * 8 + 4;
    }
    sx = (wx > x) - (wx < x);
    sy = (wy > y) - (wy < y);
    pref = PREF[(sy + 1) * 3 + (sx + 1)];
    if (pref == 0xFF) {
        u_flags[u] = (nox_u8)(u_flags[u] & ~UF_ORDER);
        return;
    }

    /* 1. straight at the point, or 45 / 90 degrees off it */
    fi = -1;
    fd = 0;
    for (k = 0; k < 5; k++) {
        d = (pref + REL_DIRECT[k]) & 7;
        st = probe(mv, x, y, d, &who);
        if (st == 1) {
            do_move(u, x + DXT[d], y + DYT[d], d);
            u_hand[u] = 0;
            u_blk[u] = 0;
            return;
        }
        if (st == 2 && fi < 0) {
            fi = who;
            fd = d;
        }
    }

    /* 2. a friend in the way, too long: trade places (so groups never lock) */
    if (fi >= 0 && u_blk[u] >= SWAP_AFTER && u_slot[fi] == u_slot[u] &&
        terrain_free(nox_u_move[u_kind[fi]], TILE(x, y)) &&
        (!(u_flags[fi] & UF_ORDER) || u_blk[fi] >= SWAP_AFTER)) {
        swap_with(u, (nox_u8)fi, fd);
        return;
    }

    /* 3. the hand on the wall: keep the wall on one side, from the heading */
    if (u_hand[u] == 0) {
        u_hand[u] = 1;
    }
    for (k = 0; k < 8; k++) {
        d = (u_dir[u] + (u_hand[u] == 1 ? REL_RIGHT[k] : REL_LEFT[k])) & 7;
        if (probe(mv, x, y, d, &who) == 1) {
            do_move(u, x + DXT[d], y + DYT[d], d);
            if (u_blk[u] < 255) {
                u_blk[u]++;
            }
            if (u_blk[u] > WALL_GIVE_UP) {
                u_flags[u] = (nox_u8)(u_flags[u] & ~UF_ORDER);
            }
            return;
        }
    }

    /* 4. nothing free: wait a little, then try again */
    if (u_blk[u] < 255) {
        u_blk[u]++;
    }
    u_cool[u] = 2;
}
