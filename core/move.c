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
            sig_disc(old, SIG_CELLS(6), 0xFF);
            sig_disc(c, SIG_CELLS(6), 1);
        }
    }
    if (k <= NOX_U_RELAY && !s_sig[c]) {
        p = (u8)(p + (p >> 1));         /* the Quorum out of its signal */
    }
    u_wake[u] = (u8)(g_now + p);
    if (k >= NOX_U_RIDER) {
        u_dark[u] = 0;                  /* no longer still */
    }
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
        f = way_ask(tx, ty, (u8)(shut | way_turn(NOX_USLOT(u))));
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
        u_way[u] = way_ask(tx, ty, (u8)(shut | way_turn(NOX_USLOT(u))));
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

/* ---- under the ground and in the air ---- */
NOX_LATE static void go_under(u8 u, u8 job, u8 home, u8 wait)
{
    m_occ[NOX_TILE(u_x[u], u_y[u])] = 0;
    u_mode[u] = NOX_UNDER;
    u_job[u] = job;
    u_home[u] = home;
    u_tgt[u] = u_prey[u] = NOX_NONE;
    u_stuck[u] = 0;
    u_wake[u] = (u8)(g_now + wait);
    event(NOX_EV_DOWN, u, u_x[u], u_y[u]);
}

/* Up again as near to there as there is room, else a second later. */
NOX_LATE static void come_up(u8 u, u8 x, u8 y)
{
    u16 t = room_near(u_kind[u], x, y);
    u_wake[u] = (u8)(g_now + 10);
    if (t) {
        unit_stand(u, (u8)(t & (NOX_W - 1)), (u8)(t >> NOX_WS));
    }
}

/* The nearest shaft of a side. */
u8 shaft_near(u8 slot, u8 x, u8 y)
{
    u8 b = slot ? NOX_BPS : 0, best = NOX_NONE, d, e, least = 255;
    for (; b < g_btop[slot]; b++) {
        if ((b_kind[b] == NOX_B_SHAFT || b_kind[b] == NOX_B_MINEHEAD) && !b_left[b]) {
            d = far(b_x[b], x);
            e = far(b_y[b], y);
            if (e > d) {
                d = e;
            }
            if (d < least) {
                least = d;
                best = b;
            }
        }
    }
    return best;
}

void unit_send(u8 u, u8 mode, u8 x, u8 y)
{
    u8 k = u_kind[u], b = m_occ[NOX_TILE(x, y)], e;
    u16 t;
    unit_goto(u, mode, x, y);
    if (k == NOX_U_RIDER && x == u_x[u] && y == u_y[u]) {
        t = NOX_TILE(x, y);
        if (u_load[u] < 2 && !(m_ground[t] & NOX_MINE)) {
            u_load[u]++;
            m_ground[t] |= NOX_MINE;
            event(NOX_EV_GROUND, 0, x, y);
        }
    } else if (k >= NOX_U_BORER && k != NOX_U_MOLE && (b & NOX_BLD)) {
        b &= 0x7F;
        if (NOX_BSLOT(b) == NOX_USLOT(u) && (b_kind[b] == NOX_B_SHAFT || b_kind[b] == NOX_B_MINEHEAD) && !b_left[b]) {
            e = shaft_near(NOX_USLOT(u), u_x[u], u_y[u]);
            if (e != b && steps(u, b_x[e], b_y[e]) + 6 + (steps(u, x, y) >> 2) < steps(u, x, y)) {
                u_tx[u] = b_x[e];
                u_ty[u] = b_y[e];
                u_job[u] = JOB_SHAFT;
                u_home[u] = b;
            }
        }
    }
}

/* Up to two who stand beside it with the same order go with it. */
NOX_LATE static void take_along(u8 u, u8 from, u8 to)
{
    u8 j = NOX_USLOT(u) ? NOX_UPS : 0, end = g_utop[NOX_USLOT(u)], n = 2;
    for (; j < end && n; j++) {
        if (u_kind[j] >= from && u_kind[j] <= to && u_mode[j] - 1 < 2 && u_tx[j] == u_tx[u] && u_ty[j] == u_ty[u] &&
            steps(j, u_x[u], u_y[u]) <= 1) {
            go_under(j, JOB_RIDE, u, 8);
            n--;
        }
    }
}

NOX_LATE u8 unit_leaves(u8 u)
{
    u8 k = u_kind[u], b, n;
    if (u_job[u] == JOB_SHAFT) {
        b = m_occ[NOX_TILE(u_tx[u], u_ty[u])];
        if ((b & NOX_BLD) && beside(u, (u8)(b & 0x7F))) {
            b = u_home[u];
            n = steps(u, b_x[b], b_y[b]);
            u_tx[u] = b_x[b];
            u_ty[u] = b_y[b];
            go_under(u, JOB_SHAFT, b, (u8)(40 + n + n));
            return 1;
        }
    } else if (k == NOX_U_MOLE) {
        if (u_x[u] != u_tx[u] || u_y[u] != u_ty[u]) {
            take_along(u, NOX_U_RIDER, NOX_U_THROWER);
            go_under(u, JOB_NONE, NOX_NONE, 10);
            return 1;
        }
    } else if (k == NOX_U_HOPPER && !u_dark[u] && steps(u, u_tx[u], u_ty[u]) > 3) {
        take_along(u, NOX_U_TROOPER, NOX_U_TROOPER);
        go_under(u, JOB_NONE, NOX_NONE, 10);
        u_mode[u] = NOX_FLY;
        return 1;
    }
    return 0;
}

/* Someone rides with a mole or a hopper, goes through a tunnel, digs or flies. */
NOX_LATE void unit_away(u8 u)
{
    u8 h = u_home[u], x = u_tx[u], y = u_ty[u], c;
    u16 t;
    if (u_job[u] == JOB_RIDE) {
        if (u_kind[h] == NOX_NONE) {
            event(NOX_EV_DIE, u_kind[u], u_x[u], u_y[u]);
            unit_gone(u);
        } else if (u_mode[h] < NOX_UNDER) {
            come_up(u, u_x[h], u_y[h]);
        } else {
            u_wake[u] = (u8)(g_now + 8);
        }
        return;
    }
    if (u_job[u] == JOB_SHAFT) {
        if (b_kind[h] != NOX_B_SHAFT && b_kind[h] != NOX_B_MINEHEAD) {
            /* it fell meanwhile: the next one, or where it went in */
            h = shaft_near(NOX_USLOT(u), x, y);
            if (h != NOX_NONE) {
                x = b_x[h];
                y = b_y[h];
            } else {
                x = u_x[u];
                y = u_y[u];
            }
        }
        come_up(u, x, y);
        return;
    }
    u_wake[u] = (u8)(g_now + (u_mode[u] == NOX_FLY ? 3 : 10));
    if (u_x[u] == x && u_y[u] == y) {
        t = room_near(u_kind[u], x, y);
        if (u_mode[u] == NOX_UNDER && !u_stuck[u]) {
            u_stuck[u] = 1;                      /* the ground shakes for two seconds */
            u_wake[u] = (u8)(g_now + 20);
        } else if (!t && NOX_TILE(x, y)) {
            /* no room within 6 tiles: the goal stays, and the next try comes in a moment (room_near gives 0 for none) */
        } else if (t != NOX_TILE(x, y)) {
            u_tx[u] = (u8)(t & (NOX_W - 1));     /* somebody is there: beside it */
            u_ty[u] = (u8)(t >> NOX_WS);
        } else if (u_mode[u] == NOX_UNDER) {
            area_hit((u8)(x - 1), (u8)(y - 1), 3, 3, MOLE_DMG);
            unit_stand(u, x, y);
        } else {
            unit_stand(u, x, y);
            u_dark[u] = REST;
        }
        return;
    }
    c = TOWARD[y < u_y[u] ? 0 : y > u_y[u] ? 2 : 1][x < u_x[u] ? 0 : x > u_x[u] ? 2 : 1];
    t = (u16)(NOX_TILE(u_x[u], u_y[u]) + D8[c]);
    u_dir[u] = c;
    u_x[u] = (u8)(t & (NOX_W - 1));
    u_y[u] = (u8)(t >> NOX_WS);
    c = NOX_CELL(u_x[u], u_y[u]);
    if (u_mode[u] == NOX_FLY) {
        if (c != u_cell[u]) {
            see_mark(NOX_USLOT(u), c, nox_u_sight[u_kind[u]], u_y[u]);
        }
        event(NOX_EV_STEP, u, u_dir[u], 0);
    }
    u_cell[u] = c;
}
