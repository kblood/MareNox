/* The computer player: for either side it builds, makes, sets the fields of its
 * collectors and sends its army. It works on the same state as a player and gives
 * the same orders (through the calls of nox.h, plus direct reads of the state).
 * The work is spread over ticks: a sweep of 32 map tiles a tick, one wish a 4 ticks,
 * the orders to 8 units a tick, the attack point every 16 ticks. */
#include "nox_int.h"

#define WISH_BUILD 1
#define WISH_MAKE 2
#define WISH_FIELD 3
#define SWEEP_TILES 32           /* map tiles looked at each tick */
#define ORDER_UNITS 8            /* units given an order each tick */
#define ATTACK_AT 10             /* armed units that start the attack */
#define ATTACK_TICK 3000         /* or the attack starts at this tick */

/* A wish: type, kind, how many (buildings or units, counting the queued ones). */
static const nox_u8 WISH_Q[][3] = {
    {WISH_BUILD, NOX_B_HIVE, 1}, {WISH_FIELD, NOX_B_HIVE, 0}, {WISH_MAKE, NOX_U_MOTE, 4},
    {WISH_BUILD, NOX_B_PETALS, 1}, {WISH_BUILD, NOX_B_FOUNDRY, 1}, {WISH_MAKE, NOX_U_SPARK, 4},
    {WISH_BUILD, NOX_B_MAST, 1}, {WISH_MAKE, NOX_U_STILT, 3}, {WISH_BUILD, NOX_B_LATTICE, 1},
    {WISH_BUILD, NOX_B_THORN, 1}, {WISH_MAKE, NOX_U_LANCE, 2}, {WISH_MAKE, NOX_U_WATCHER, 1},
    {WISH_BUILD, NOX_B_PETALS, 2}, {WISH_MAKE, NOX_U_RELAY, 1}, {WISH_BUILD, NOX_B_GLASS, 1},
    {WISH_MAKE, NOX_U_SPARK, 8}, {WISH_MAKE, NOX_U_STILT, 8}, {WISH_BUILD, NOX_B_PETALS, 3},
    {WISH_BUILD, NOX_B_THORN, 3}, {WISH_MAKE, NOX_U_LANCE, 4}, {WISH_BUILD, NOX_B_MAST, 2},
    {WISH_BUILD, NOX_B_PETALS, 4}, {WISH_MAKE, NOX_U_STILT, 14}
};
static const nox_u8 WISH_M[][3] = {
    {WISH_BUILD, NOX_B_REFINERY, 1}, {WISH_FIELD, NOX_B_REFINERY, 0}, {WISH_BUILD, NOX_B_PANELS, 1},
    {WISH_BUILD, NOX_B_BAY, 1}, {WISH_MAKE, NOX_U_HAULER, 2}, {WISH_BUILD, NOX_B_BARRACKS, 1},
    {WISH_MAKE, NOX_U_TROOPER, 4}, {WISH_MAKE, NOX_U_BULWARK, 3}, {WISH_BUILD, NOX_B_PANELS, 2},
    {WISH_BUILD, NOX_B_PAD, 1}, {WISH_MAKE, NOX_U_PETREL, 2}, {WISH_BUILD, NOX_B_GATEKEEPER, 1},
    {WISH_BUILD, NOX_B_PANELS, 3}, {WISH_MAKE, NOX_U_BULWARK, 6}, {WISH_MAKE, NOX_U_PETREL, 4},
    {WISH_MAKE, NOX_U_MENDER, 1}, {WISH_BUILD, NOX_B_DRIVER, 1}, {WISH_MAKE, NOX_U_TROOPER, 8},
    {WISH_BUILD, NOX_B_PANELS, 4}, {WISH_MAKE, NOX_U_HAULER, 4}, {WISH_BUILD, NOX_B_REFINERY, 2},
    {WISH_MAKE, NOX_U_BULWARK, 10}, {WISH_MAKE, NOX_U_PETREL, 8}
};

/* Per side (slot): what the player knows and wants. */
static nox_u8 a_hx[2], a_hy[2], a_hv[2];        /* main building position */
static nox_u8 a_tx[2], a_ty[2], a_tv[2];        /* attack point */
static nox_u8 a_attack[2];                      /* attack mode on */
static nox_u8 a_cand[2];                        /* placement candidate counter */
static nox_u8 a_ord[2];                         /* next unit to order */
static nox_u8 a_dd[2], a_dx[2], a_dy[2];        /* nearest dark sand to home */
static nox_u8 a_sd[2], a_sx[2], a_sy[2];        /* nearest sand to home */
static nox_u8 a_ucount[2][NOX_NUNITS];          /* counts, rebuilt at each wish */
static nox_u8 a_bcount[2][NOX_NBLDS];
static nox_u8 a_qcount[2][NOX_NUNITS];          /* packs queued */
static nox_u16 a_sweep;                         /* next map tile of the sweep */

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

static int imax(int a, int b)
{
    return a > b ? a : b;
}

/* Main building of the slot (the core or the landing): position and whether it stands. */
static void find_home(nox_u8 s)
{
    nox_u8 b, main = (g_slot_side[s] == NOX_SIDE_QUORUM) ? NOX_B_CORE : NOX_B_LANDING;

    a_hv[s] = 0;
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == main && b_slot[b] == s) {
            a_hx[s] = b_x[b];
            a_hy[s] = b_y[b];
            a_hv[s] = 1;
            return;
        }
    }
}

/* The sweep: 32 tiles of the map a tick; the nearest dark and plain sand to home. The
 * best starts again at the end of each sweep. */
static void sweep_step(void)
{
    nox_u8 s, g;
    int i, x, y, d;
    nox_u16 t;

    for (i = 0; i < SWEEP_TILES; i++) {
        t = a_sweep;
        a_sweep = (nox_u16)((a_sweep + 1) & (NOX_TILES - 1));
        if (a_sweep == 0) {
            for (s = 0; s < 2; s++) {
                a_dd[s] = 255;
                a_sd[s] = 255;
            }
        }
        g = ground_at(t);
        if ((g != NOX_G_SAND && g != NOX_G_DARK) || m_amount[t] == 0) {
            continue;
        }
        x = t & (NOX_W - 1);
        y = t >> NOX_WS;
        for (s = 0; s < 2; s++) {
            if (!a_hv[s]) {
                continue;
            }
            d = imax(iabs(x - a_hx[s]), iabs(y - a_hy[s]));
            if (d > 24) {
                continue;
            }
            if (g == NOX_G_DARK) {
                if (d < a_dd[s] && (g_slot_side[s] != NOX_SIDE_QUORUM || in_signal(s, x, y))) {
                    a_dd[s] = (nox_u8)d;
                    a_dx[s] = (nox_u8)x;
                    a_dy[s] = (nox_u8)y;
                }
            } else if (d < a_sd[s] && (g_slot_side[s] != NOX_SIDE_QUORUM || in_signal(s, x, y))) {
                a_sd[s] = (nox_u8)d;
                a_sx[s] = (nox_u8)x;
                a_sy[s] = (nox_u8)y;
            }
        }
    }
}

/* Counts of the slot, one pass: units, buildings, queued packs. */
static void count_all(nox_u8 s)
{
    nox_u8 u, b, k, kind;

    for (k = 0; k < NOX_NUNITS; k++) {
        a_ucount[s][k] = 0;
        a_qcount[s][k] = 0;
    }
    for (k = 0; k < NOX_NBLDS; k++) {
        a_bcount[s][k] = 0;
    }
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE && u_slot[u] == s) {
            a_ucount[s][u_kind[u]]++;
        }
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE || b_slot[b] != s) {
            continue;
        }
        a_bcount[s][b_kind[b]]++;
        for (k = 0; k < b_qn[b]; k++) {
            kind = b_qk[b * NOX_QMAX + k];
            a_qcount[s][kind]++;
        }
    }
}

/* A finished building of the slot that makes the kind, with room in its queue. */
static nox_u8 producer(nox_u8 s, nox_u8 kind)
{
    nox_u8 b;

    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == nox_u_made_at[kind] && b_slot[b] == s && (b_flags[b] & BF_DONE) &&
            b_qn[b] < NOX_QMAX) {
            return b;
        }
    }
    return NOX_NONE;
}

/* 1 when no building stands on the ring round the footprint: a gap of one tile, so
 * that collectors and walkers are not walled in between two buildings. */
static nox_u8 gap_free(nox_u8 kind, int x, int y)
{
    int i, j, xx, yy;

    for (j = -1; j <= nox_b_h[kind]; j++) {
        for (i = -1; i <= nox_b_w[kind]; i++) {
            xx = x + i;
            yy = y + j;
            if (xx < 0 || yy < 0 || xx >= NOX_W || yy >= NOX_H) {
                continue;
            }
            if (m_occ[TILE(xx, yy)] & 0x80) {
                return 0;
            }
        }
    }
    return 1;
}

/* Tries a few spots for a building kind round home. */
static nox_u8 try_build(nox_u8 s, nox_u8 kind)
{
    nox_u8 side = g_slot_side[s], k;
    int idx, dx, dy, x, y;

    if (!a_hv[s]) {
        return 0;
    }
    for (k = 0; k < 4; k++) {
        idx = a_cand[s];
        a_cand[s] = (nox_u8)((a_cand[s] + 1) % 210);
        dx = (idx * 5) % 21 - 10;
        dy = (idx * 7) % 21 - 10;
        x = (int)a_hx[s] + dx;
        y = (int)a_hy[s] + dy;
        if (x < 0 || y < 0 || x >= NOX_W || y >= NOX_H) {
            continue;
        }
        if (!gap_free(kind, x, y)) {
            continue;
        }
        if (nox_build(side, kind, (nox_u8)x, (nox_u8)y) != NOX_NONE) {
            return 1;
        }
    }
    return 0;
}

/* A collector of the kind gets a field: the nearest dark sand (else sand) to home. A
 * field that has lost its sand is given a new one. */
static void field_step(nox_u8 s, nox_u8 kind)
{
    nox_u8 bld, fx, fy;

    for (bld = 0; bld < NOX_MAX_BLDS; bld++) {
        if (b_kind[bld] == kind && b_slot[bld] == s && (b_flags[bld] & BF_DONE)) {
            break;
        }
    }
    if (bld == NOX_MAX_BLDS) {
        return;
    }
    if (b_fx[bld] != NOX_NONE && b_fx[bld] < NOX_W && b_fy[bld] < NOX_H &&
        m_amount[TILE(b_fx[bld], b_fy[bld])] > 0) {
        return;
    }
    if (a_dd[s] != 255) {
        fx = a_dx[s];
        fy = a_dy[s];
    } else if (a_sd[s] != 255) {
        fx = a_sx[s];
        fy = a_sy[s];
    } else {
        return;
    }
    nox_field(g_slot_side[s], bld, fx, fy);
}

/* Works the wish list: each wish not yet met is tried in order, and the first one that
 * can be paid and placed (or made) is done. A wish short of sand or helium is passed
 * over, so cheap wishes go on while the collectors bring the rest in. */
static void wish_step(nox_u8 s)
{
    const nox_u8 (*list)[3];
    nox_u8 n, i, type, kind, want, have, bld;
    nox_u16 sand_need, he_need;
    nox_u8 side = g_slot_side[s];

    if (side == NOX_SIDE_QUORUM) {
        list = WISH_Q;
        n = (nox_u8)(sizeof(WISH_Q) / sizeof(WISH_Q[0]));
    } else {
        list = WISH_M;
        n = (nox_u8)(sizeof(WISH_M) / sizeof(WISH_M[0]));
    }
    count_all(s);
    for (i = 0; i < n; i++) {
        type = list[i][0];
        kind = list[i][1];
        want = list[i][2];
        if (type == WISH_BUILD) {
            have = a_bcount[s][kind];
            if (have >= want) {
                continue;
            }
            sand_need = nox_b_sand[kind];
            he_need = (nox_u16)(nox_b_helium[kind] * 4);
            if (g_sand[s] < sand_need || g_he4[s] < he_need) {
                continue;
            }
            if (try_build(s, kind)) {
                return;
            }
        } else if (type == WISH_MAKE) {
            have = (nox_u8)(a_ucount[s][kind] + a_qcount[s][kind]);
            if (have >= want) {
                continue;
            }
            bld = producer(s, kind);
            if (bld == NOX_NONE) {
                continue;
            }
            sand_need = nox_u_sand[kind];
            he_need = (nox_u16)(nox_u_helium[kind] * 4);
            if (g_sand[s] < sand_need || g_he4[s] < he_need) {
                continue;
            }
            if (nox_make(side, bld, kind)) {
                return;
            }
        } else if (type == WISH_FIELD) {
            field_step(s, kind);
        }
    }
}

/* The attack point: the enemy building nearest to home. Attack mode when the army
 * is big enough, or late in the game. */
static void target_step(nox_u8 s)
{
    nox_u8 b, u, armed = 0, best = NOX_NONE;
    int d, bestd = 1000, hx, hy;
    nox_u8 e = 1 - s;

    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE && u_slot[u] == s && nox_u_damage[u_kind[u]] != 0) {
            armed++;
        }
    }
    if (armed >= ATTACK_AT || g_tick >= ATTACK_TICK) {
        a_attack[s] = 1;
    }
    if (!a_hv[s]) {
        find_home(s);
    }
    hx = a_hv[s] ? a_hx[s] : 0;
    hy = a_hv[s] ? a_hy[s] : 0;
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE || b_slot[b] != e) {
            continue;
        }
        d = imax(iabs((int)b_x[b] - hx), iabs((int)b_y[b] - hy));
        if (d < bestd) {
            bestd = d;
            best = b;
        }
    }
    a_tv[s] = 0;
    if (best != NOX_NONE) {
        a_tx[s] = b_x[best];
        a_ty[s] = b_y[best];
        a_tv[s] = 1;
    }
}

/* Orders: 8 units a tick, round the list. Armed units, menders and the watcher go to the
 * attack point when idle; a crew goes to the main building (to give its sand back). */
static void order_step(nox_u8 s)
{
    nox_u8 i, u, kind, side = g_slot_side[s];

    if (!a_attack[s] || (!a_tv[s] && !a_hv[s])) {
        return;
    }
    for (i = 0; i < ORDER_UNITS; i++) {
        u = a_ord[s];
        a_ord[s] = (nox_u8)((a_ord[s] + 1) % NOX_MAX_UNITS);
        kind = u_kind[u];
        if (kind == NOX_NONE || u_slot[u] != s || (u_flags[u] & UF_ORDER)) {
            continue;
        }
        if (nox_u_carries[kind] != 0) {
            continue;
        }
        if (u_carry[u] > 0) {
            if (a_hv[s]) {
                nox_order(side, NOX_ORDER_MOVE, u, a_hx[s], a_hy[s]);
            }
            continue;
        }
        if (nox_u_damage[kind] != 0 || kind == NOX_U_MENDER || kind == NOX_U_WATCHER) {
            if (a_tv[s]) {
                nox_order(side, NOX_ORDER_MOVE, u, a_tx[s], a_ty[s]);
            }
        }
    }
}

/* The big weapons fire at the attack point when they are charged. */
static void fire_step(nox_u8 s)
{
    nox_u8 b, side = g_slot_side[s];

    if (!a_tv[s]) {
        return;
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_slot[b] == s && b_kind[b] != NOX_NONE &&
            (b_kind[b] == NOX_B_GLASS || b_kind[b] == NOX_B_DRIVER)) {
            nox_fire(side, b, a_tx[s], a_ty[s]);
        }
    }
}

void nox_ai_on(nox_u8 side)
{
    nox_u8 s = side <= 2 ? g_side_slot[side] : NOX_NONE;

    if (s == NOX_NONE) {
        return;
    }
    g_ai[s] = 1;
    a_hv[s] = 0;
    a_tv[s] = 0;
    a_attack[s] = 0;
    a_cand[s] = 0;
    a_ord[s] = 0;
    a_dd[s] = 255;
    a_sd[s] = 255;
    a_sweep = 0;
    find_home(s);
}

void ai_tick(void)
{
    nox_u8 s;

    sweep_step();
    for (s = 0; s < 2; s++) {
        if (!g_ai[s]) {
            continue;
        }
        if (!a_hv[s]) {
            find_home(s);
        }
        if (((g_tick + s) & 3) == 0) {
            wish_step(s);
        }
        if (((g_tick + s) & 15) == 2) {
            target_step(s);
        }
        if (((g_tick + s) & 7) == 5) {
            fire_step(s);
        }
        order_step(s);
    }
}
