/* One step of a unit. */
#include "nox_int.h"

/* way of the signs of (dx, dy): [sign y + 1][sign x + 1] */
static const u8 TOWARD[3][3] = {{5, 6, 7}, {4, 8, 0}, {3, 2, 1}};

/* An order. A unit in the middle of a step ends it first. */
void unit_goto(u8 u, u8 mode, u8 x, u8 y)
{
    if (u_mode[u] == NOX_STOP || (u_tgt[u] != NOX_NONE && u_mode[u] == NOX_ATTACK)) {
        u_wake[u] = (u8)(g_now + 1 + (u & 3));
    }
    u_mode[u] = mode;
    u_tx[u] = x;
    u_ty[u] = y;
    u_way[u] = NOX_NONE;
    u_stuck[u] = 0;
}

static void go(u8 u, u16 from, u16 to, u8 d)
{
    u8 k = u_kind[u], i, x, y, c, p, old;
    m_occ[from] = 0;
    m_occ[to] = (u8)(u + 1);
    x = (u8)(to & (NOX_W - 1));
    y = (u8)(to >> NOX_WS);
    u_x[u] = x;
    u_y[u] = y;
    u_dir[u] = d;
    i = (u8)((k << 2) | (d & 1));
    if (GROUND(to) == NOX_G_ROCK) {
        i |= 2;
    }
    p = nox_u_pace[i];
    c = NOX_CELL(x, y);
    old = u_cell[u];
    if (c != old) {
        u_cell[u] = c;
        see_mark(NOX_USLOT(u), c, nox_u_sight[k], y);
        if (k == NOX_U_RELAY) {
            sig_disc(old, 3, 0xFF);
            sig_disc(c, 3, 1);
        }
    }
    if (k <= NOX_U_RELAY && !s_sig[c]) {
        p = (u8)(p + (p >> 1));         /* the Quorum out of its signal */
    }
    u_wake[u] = (u8)(g_now + p);
    event(NOX_EV_STEP, u, d, 0);
}

static u8 may(u16 t, u8 d, u8 shut)
{
    if (m_ground[t + D8[d]] & shut) {
        return 0;
    }
    /* not across a corner */
    if ((d & 1) && ((m_ground[t + D8[(u8)(d + 1) & 7]] | m_ground[t + D8[d - 1]]) & shut)) {
        return 0;
    }
    return 1;
}

static u8 far(u8 a, u8 b) { return a > b ? (u8)(a - b) : (u8)(b - a); }

/* The unit takes one step nearer to u_tx, u_ty, or waits. Sets u_wake. */
void unit_step(u8 u)
{
    u8 x = u_x[u], y = u_y[u], tx = u_tx[u], ty = u_ty[u], shut, d, e, f, i, o, stuck, way = 0;
    u16 t = NOX_TILE(x, y), n;

    if (x == tx && y == ty) {
        u_mode[u] = NOX_STOP;
        u_wake[u] = (u8)(g_now + 1);
        return;
    }
    shut = nox_u_move[u_kind[u]] == NOX_MOVE_HOVER ? SHUT_AIR : SHUT_WALK;
    d = TOWARD[ty < y ? 0 : ty > y ? 2 : 1][tx < x ? 0 : tx > x ? 2 : 1];
    f = u_way[u];
    if (f != NOX_NONE) {
        /* the field may have been given to somebody else */
        f = way_ask(tx, ty, shut);
        u_way[u] = f;
        if (f != NOX_NONE) {
            e = way_dir(f, t);
            if (e == 0xFF) {
                /* there is no way */
                u_mode[u] = NOX_STOP;
                u_way[u] = NOX_NONE;
                u_wake[u] = (u8)(g_now + IDLE);
                return;
            }
            if (e < 8) {
                way = 1;
                d = e;
                e = way_dir(f, (u16)(t + D8[d]));
                if (e < 8 && ((e ^ d) & 2)) {
                    /* round the corner: take both steps at once */
                    i = (u8)(((u8)(d + 2) & 7) == e ? (d + 1) & 7 : (d + 7) & 7);
                    if (may(t, i, shut) && !m_occ[t + D8[i]]) {
                        go(u, t, (u16)(t + D8[i]), i);
                        u_stuck[u] = 0;
                        return;
                    }
                }
            }
        }
    }
    stuck = u_stuck[u];
    if (may(t, d, shut)) {
        n = (u16)(t + D8[d]);
        o = m_occ[n];
        if (!o) {
            go(u, t, n, d);
            u_stuck[u] = 0;
            return;
        }
        o--;
        /* near the goal, and one who was sent to the same place already rests, or somebody works on the very spot: this is it */
        if (NOX_USLOT(o) == NOX_USLOT(u) && u_mode[o] == NOX_STOP && u_job[u] == JOB_NONE &&
            ((u_tx[o] == tx && u_ty[o] == ty && far(x, tx) <= 5 && far(y, ty) <= 5) || (u_x[o] == tx && u_y[o] == ty))) {
            u_mode[u] = NOX_STOP;
            u_wake[u] = (u8)(g_now + IDLE);
            return;
        }
        /* trade places with a friend who stands in the way */
        if (stuck >= 2 && NOX_USLOT(o) == NOX_USLOT(u) &&
            (stuck >= 6 || (u_tgt[o] == NOX_NONE && u_job[o] != JOB_LOAD)) &&
            !(m_ground[t] & (nox_u_move[u_kind[o]] == NOX_MOVE_HOVER ? SHUT_AIR : SHUT_WALK))) {
            go(o, n, t, (u8)(d ^ 4));
            go(u, t, n, d);
            m_occ[t] = (u8)(o + 1);
            u_stuck[u] = 0;
            return;
        }
    } else if (f == NOX_NONE) {
        u_way[u] = way_ask(tx, ty, shut);
    }
    /* sent to a house of ours: beside it is there */
    o = m_occ[NOX_TILE(tx, ty)];
    if ((o & NOX_BLD) && u_job[u] == JOB_NONE && NOX_BSLOT(o & 0x7F) == NOX_USLOT(u) && far(x, tx) <= 1 && far(y, ty) <= 1) {
        u_mode[u] = NOX_STOP;
        u_wake[u] = (u8)(g_now + 1);
        return;
    }
    /* a little to the side, then more */
    e = (stuck & 1) ? 7 : 1;
    for (i = 0; i < 2; i++) {
        o = (u8)(d + e) & 7;
        if (may(t, o, shut) && !m_occ[t + D8[o]]) {
            go(u, t, (u16)(t + D8[o]), o);
            if (!way) {
                u_stuck[u] = (u8)(stuck + 1);
            }
            return;
        }
        e = (u8)(8 - e);
    }
    if (stuck > 3) {
        e = (random8() & 1) ? 2 : 6;
        for (i = 0; i < 2; i++) {
            o = (u8)(d + e) & 7;
            if (may(t, o, shut) && !m_occ[t + D8[o]]) {
                go(u, t, (u16)(t + D8[o]), o);
                u_stuck[u] = 0;
                return;
            }
            e = (u8)(8 - e);
        }
    }
    if (stuck < 250) {
        u_stuck[u] = (u8)(stuck + 1);
    }
    u_wake[u] = (u8)(g_now + 3);
}
