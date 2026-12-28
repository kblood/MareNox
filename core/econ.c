/* Economy and buildings: power and its shortage, the signal, placing and building
 * (four steps), production queues, the big weapons' charges, and the jobs of the
 * collectors (motes and haulers: field, load, dock, unload). C89, no library. */
#include "nox_int.h"

#define SIG_CORE 10
#define SIG_MAST 8
#define SIG_RELAY 6

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

static int imax(int a, int b)
{
    return a > b ? a : b;
}

/* ---- power and signal, once a tick ---- */
void power_tick(void)
{
    nox_u8 b, s, kind;
    int p;

    for (s = 0; s < 2; s++) {
        g_made[s] = 0;
        g_used[s] = 0;
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        kind = b_kind[b];
        if (kind == NOX_NONE || !(b_flags[b] & BF_DONE)) {
            continue;
        }
        s = b_slot[b];
        p = nox_b_power[kind];
        if (p > 0) {
            /* solar gives nothing in the shadow band */
            if (!(nox_b_solar[kind] && in_shadow_row(b_y[b]))) {
                g_made[s] = (nox_u16)(g_made[s] + p);
            }
        } else {
            g_used[s] = (nox_u16)(g_used[s] - p);
        }
    }
    for (s = 0; s < 2; s++) {
        g_lack[s] = (nox_u8)(g_used[s] > g_made[s]);
    }
    sig_build();
}

/* The signal sources of each side: cores (10), masts (8) and relays (6, a unit). */
void sig_build(void)
{
    nox_u8 u, b, s, n;

    for (s = 0; s < 2; s++) {
        g_sig_n[s] = 0;
    }
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE && u_kind[u] == NOX_U_RELAY) {
            s = u_slot[u];
            n = g_sig_n[s];
            if (n < NOX_SIG_MAX) {
                g_sig_x[s][n] = u_x[u];
                g_sig_y[s][n] = u_y[u];
                g_sig_r[s][n] = SIG_RELAY;
                g_sig_n[s] = (nox_u8)(n + 1);
            }
        }
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE || !(b_flags[b] & BF_DONE)) {
            continue;
        }
        if (b_kind[b] != NOX_B_CORE && b_kind[b] != NOX_B_MAST) {
            continue;
        }
        s = b_slot[b];
        n = g_sig_n[s];
        if (n < NOX_SIG_MAX) {
            g_sig_x[s][n] = b_x[b];
            g_sig_y[s][n] = b_y[b];
            g_sig_r[s][n] = (b_kind[b] == NOX_B_CORE) ? SIG_CORE : SIG_MAST;
            g_sig_n[s] = (nox_u8)(n + 1);
        }
    }
    g_sig_dirty = 0;
}

nox_u8 in_signal(nox_u8 slot, int x, int y)
{
    nox_u8 i, n;

    if (g_sig_dirty) {
        sig_build();
    }
    n = g_sig_n[slot];
    for (i = 0; i < n; i++) {
        if (imax(iabs(x - g_sig_x[slot][i]), iabs(y - g_sig_y[slot][i])) <= g_sig_r[slot][i]) {
            return 1;
        }
    }
    return 0;
}

/* ---- placing ---- */
/* 1 when every tile of the footprint is free of units and buildings, and is not a
 * boulder or rubble. */
nox_u8 place_ok(int x, int y, int w, int h)
{
    int i, j;
    nox_u16 t;
    nox_u8 g;

    if (x < 0 || y < 0 || x + w > NOX_W || y + h > NOX_H) {
        return 0;
    }
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            t = TILE(x + i, y + j);
            if (m_occ[t] != 0) {
                return 0;
            }
            g = ground_at(t);
            if (g == NOX_G_BOULDER || g == NOX_G_RIM) {
                return 0;
            }
        }
    }
    return 1;
}

/* A building with a number: free slot, footprint marked, counted. done = 1 finishes
 * it at once (start setup, tests). Returns the number or NOX_NONE. */
nox_u8 bld_place(nox_u8 slot, nox_u8 kind, nox_u8 x, nox_u8 y, nox_u8 done)
{
    nox_u8 b, i, j, w, h;
    nox_u16 t;

    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) {
            break;
        }
    }
    if (b == NOX_MAX_BLDS) {
        return NOX_NONE;
    }
    w = nox_b_w[kind];
    h = nox_b_h[kind];
    b_kind[b] = kind;
    b_slot[b] = slot;
    b_x[b] = x;
    b_y[b] = y;
    b_hp[b] = nox_b_hp[kind];
    b_flags[b] = 0;
    b_left[b] = (nox_u16)(nox_b_seconds[kind] * 10);
    b_qn[b] = 0;
    b_pn[b] = 0;
    b_pl[b] = 0;
    b_fx[b] = NOX_NONE;
    b_fy[b] = NOX_NONE;
    b_chg[b] = 0;
    b_bt[b] = 0;
    b_rel[b] = 0;
    b_tgt[b] = NOX_NONE;
    b_pad[b] = 0;
    b_seek[b] = 0;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            t = TILE(x + i, y + j);
            m_occ[t] = (nox_u8)(0x80 | b);
            dirty_add(t);
        }
    }
    g_nb[slot]++;
    g_had[slot] = 1;
    g_sig_dirty = 1;
    if (done) {
        b_left[b] = 0;
        bld_finish(b);
    }
    return b;
}

/* A building is done: it works, and its free units come out. */
void bld_finish(nox_u8 b)
{
    nox_u8 kind = b_kind[b], slot = b_slot[b], u, mv, n, k;
    int ox, oy, w = nox_b_w[kind], h = nox_b_h[kind];

    b_flags[b] = (nox_u8)(b_flags[b] | BF_DONE);
    b_left[b] = 0;
    g_sig_dirty = 1;
    if (kind == NOX_B_HIVE) {
        k = NOX_U_MOTE;
        n = 2;
    } else if (kind == NOX_B_REFINERY) {
        k = NOX_U_HAULER;
        n = 1;
    } else {
        return;
    }
    mv = nox_u_move[k];
    while (n > 0) {
        if (!ring_free(mv, b_x[b], b_y[b], w, h, 1, 3, &ox, &oy)) {
            break;
        }
        u = unit_make(k, slot, (nox_u8)ox, (nox_u8)oy);
        if (u == NOX_NONE) {
            break;
        }
        u_home[u] = b;
        n--;
    }
}

/* ---- production and building, every tick ---- */
static nox_u8 needs_ok(nox_u8 kind, nox_u8 slot)
{
    nox_u8 need = nox_u_needs[kind];
    if (need == 255) {
        return 1;
    }
    return find_done(need, slot) != NOX_NONE;
}

/* The head pack of a building comes out: all its units on the ring round the
 * building. A pack that cannot come out whole waits (its units already out stay). */
static void produce(nox_u8 b)
{
    nox_u8 kind = b_qk[b * NOX_QMAX], slot = b_slot[b], u, k;
    int ox, oy, w = nox_b_w[b_kind[b]], h = nox_b_h[b_kind[b]];

    if (!needs_ok(kind, slot)) {
        return;
    }
    if (b_pn[b] == 0) {
        b_pn[b] = nox_u_pack[kind];
    }
    while (b_pn[b] > 0) {
        if (!ring_free(nox_u_move[kind], b_x[b], b_y[b], w, h, 1, 3, &ox, &oy)) {
            return;
        }
        u = unit_make(kind, slot, (nox_u8)ox, (nox_u8)oy);
        if (u == NOX_NONE) {
            return;
        }
        if (nox_u_carries[kind] != 0) {
            u_home[u] = (kind == NOX_U_MOTE) ? b : home_for(kind, slot, (nox_u8)ox, (nox_u8)oy);
        }
        b_pn[b]--;
    }
    /* the pack is out: the queue moves on */
    for (k = 0; k + 1 < b_qn[b]; k++) {
        b_qk[b * NOX_QMAX + k] = b_qk[b * NOX_QMAX + k + 1];
    }
    b_qn[b]--;
    if (b_qn[b] > 0) {
        b_pl[b] = (nox_u16)(nox_u_seconds[b_qk[b * NOX_QMAX]] * 10);
    } else {
        b_pl[b] = 0;
    }
}

/* A pad heals the unit standing on it: 1 hp every 2 ticks; 1 sand for every 5 hp. */
static void pad_heal(nox_u8 b)
{
    nox_u8 slot = b_slot[b], i, j, occ, u;
    nox_u16 t;

    for (j = 0; j < nox_b_h[NOX_B_PAD]; j++) {
        for (i = 0; i < nox_b_w[NOX_B_PAD]; i++) {
            t = TILE(b_x[b] + i, b_y[b] + j);
            occ = m_occ[t];
            if (occ == 0 || (occ & 0x80)) {
                continue;
            }
            u = (nox_u8)(occ - 1);
            if (u_slot[u] != slot || u_hp[u] >= nox_u_hp[u_kind[u]]) {
                continue;
            }
            if (b_pad[b] + 1 >= NOX_POD_PER_SAND) {
                if (g_sand[slot] == 0) {
                    return;
                }
                g_sand[slot]--;
                b_pad[b] = 0;
            } else {
                b_pad[b]++;
            }
            u_hp[u]++;
            return;
        }
    }
}

void bld_tick(void)
{
    nox_u8 b, kind, slot, lack;

    for (b = 0; b < NOX_MAX_BLDS; b++) {
        kind = b_kind[b];
        if (kind == NOX_NONE) {
            continue;
        }
        slot = b_slot[b];
        if (!(b_flags[b] & BF_DONE)) {
            if (b_left[b] > 0) {
                b_left[b]--;
                if (b_left[b] == 0) {
                    bld_finish(b);
                }
            }
            continue;
        }
        /* short of power: production and charges go at half pace */
        lack = g_lack[slot] && (g_tick & 1);
        if (b_qn[b] > 0 && !lack) {
            if (b_pl[b] > 0) {
                b_pl[b]--;
            }
            if (b_pl[b] == 0) {
                produce(b);
            }
        }
        if (kind == NOX_B_PAD && !(g_tick & 1)) {
            pad_heal(b);
        }
        if ((kind == NOX_B_GLASS || kind == NOX_B_DRIVER) && !lack) {
            if (b_chg[b] < 65535) {
                b_chg[b]++;
            }
        }
        if (b_bt[b] > 0) {
            b_bt[b]--;
            if (b_bt[b] == 0) {
                area_hit((int)b_bx[b] - 1, (int)b_by[b] - 1, 3, 3, NOX_GLASS_DMG);
            }
        }
    }
}

/* ---- collectors: one job step when the unit is idle and its countdown is out ---- */
static nox_u8 sandy(nox_u16 t)
{
    nox_u8 g = ground_at(t);
    return (g == NOX_G_SAND || g == NOX_G_DARK) && m_amount[t] > 0;
}

/* 1 when the unit stands next to the footprint of building b. */
static nox_u8 adjacent(nox_u8 u, nox_u8 b)
{
    int dx = (int)u_x[u] - b_x[b], dy = (int)u_y[u] - b_y[b];
    int w = nox_b_w[b_kind[b]], h = nox_b_h[b_kind[b]];
    return dx >= -1 && dy >= -1 && dx <= w && dy <= h;
}

/* A sand tile for a collector at the field: the nearest free one within 3. */
static nox_u8 pick_field_tile(nox_u8 u, nox_u8 b, int *ox, int *oy)
{
    int r, xx, yy, fx = b_fx[b], fy = b_fy[b];
    nox_u8 mv = nox_u_move[u_kind[u]];
    nox_u8 skip = u_try[u];      /* the tiles of earlier failed trips are passed over */

    for (r = 0; r <= 3; r++) {
        for (yy = fy - r; yy <= fy + r; yy++) {
            for (xx = fx - r; xx <= fx + r; xx++) {
                if (xx < 0 || yy < 0 || xx >= NOX_W || yy >= NOX_H) {
                    continue;
                }
                if (iabs(xx - fx) != r && iabs(yy - fy) != r) {
                    continue;
                }
                if (sandy(TILE(xx, yy)) && move_class_ok(mv, TILE(xx, yy))) {
                    if (skip > 0) {
                        skip--;
                        continue;
                    }
                    *ox = xx;
                    *oy = yy;
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* Order to the field. Returns 1 when an order was given. */
static nox_u8 start_out(nox_u8 u)
{
    nox_u8 b = u_home[u];
    int ox = 0, oy = 0;

    if (b == NOX_NONE || b_kind[b] == NOX_NONE || !(b_flags[b] & BF_DONE) || b_fx[b] == NOX_NONE) {
        return 0;
    }
    if (!pick_field_tile(u, b, &ox, &oy)) {
        u_try[u] = 0;            /* no tile left to try: the next trip starts at the first */
        return 0;
    }
    u_tx[u] = (nox_u8)ox;
    u_ty[u] = (nox_u8)oy;
    u_flags[u] = (nox_u8)(u_flags[u] | UF_ORDER);
    u_blk[u] = 0;
    u_hand[u] = 0;
    u_job[u] = JOB_OUT;
    u_trip[u] = 0;
    return 1;
}

/* Order to the dock (a free tile next to the home building). A unit already next to
 * it goes in at once. */
static nox_u8 start_home(nox_u8 u)
{
    nox_u8 b = u_home[u];
    int ox = 0, oy = 0;

    if (b == NOX_NONE || b_kind[b] == NOX_NONE || !(b_flags[b] & BF_DONE)) {
        return 0;
    }
    if (adjacent(u, b)) {
        u_tx[u] = u_x[u];
        u_ty[u] = u_y[u];
    } else {
        if (!ring_free(nox_u_move[u_kind[u]], b_x[b], b_y[b], nox_b_w[b_kind[b]],
                       nox_b_h[b_kind[b]], 1, 1, &ox, &oy)) {
            return 0;
        }
        u_tx[u] = (nox_u8)ox;
        u_ty[u] = (nox_u8)oy;
        u_flags[u] = (nox_u8)(u_flags[u] | UF_ORDER);
        u_blk[u] = 0;
        u_hand[u] = 0;
    }
    u_job[u] = JOB_HOME;
    u_trip[u] = 0;
    return 1;
}

void job_step(nox_u8 u)
{
    nox_u8 kind = u_kind[u], slot = u_slot[u], n, dark, t_ok;
    nox_u16 t = TILE(u_x[u], u_y[u]);
    nox_u8 cap = nox_u_carries[kind];

    switch (u_job[u]) {
    case JOB_NONE:
        if (u_load[u] > 0) {
            if (start_home(u)) {
                return;
            }
            u_cool[u] = 5;
            return;
        }
        if (!start_out(u)) {
            u_cool[u] = 20;
        }
        return;
    case JOB_OUT:
        /* arrived (no order is left) or lost on the way */
        t_ok = (u_x[u] == u_tx[u] && u_y[u] == u_ty[u] && sandy(t));
        if (t_ok) {
            u_job[u] = JOB_LOAD;
            u_cool[u] = 1;
            u_try[u] = 0;
        } else {
            /* lost on the way (walled in): the next trip tries another tile */
            u_job[u] = JOB_NONE;
            u_cool[u] = 10;
            if (u_try[u] < 255) {
                u_try[u]++;
            }
        }
        return;
    case JOB_LOAD:
        if (!sandy(t) || u_load[u] >= cap) {
            if (!start_home(u)) {
                u_job[u] = JOB_HOME;
                u_cool[u] = 5;
            }
            return;
        }
        m_amount[t]--;
        u_load[u]++;
        if (ground_at(t) == NOX_G_DARK) {
            u_dark[u]++;
        }
        if (m_amount[t] == 0) {
            set_ground(t, NOX_G_DUST);
            dirty_add(t);
        }
        if (u_load[u] >= cap || !sandy(t)) {
            if (!start_home(u)) {
                u_job[u] = JOB_HOME;
                u_cool[u] = 5;
            }
        } else {
            u_cool[u] = 1;
        }
        return;
    case JOB_HOME:
        if (u_x[u] == u_tx[u] && u_y[u] == u_ty[u]) {
            u_job[u] = JOB_UNLOAD;
            u_cool[u] = 1;
            return;
        }
        if (!(u_flags[u] & UF_ORDER)) {
            if (!start_home(u)) {
                u_cool[u] = 5;
            }
        }
        return;
    case JOB_UNLOAD:
        if (u_load[u] == 0) {
            u_job[u] = JOB_NONE;
            u_cool[u] = 1;
            return;
        }
        /* a hauler unloads 4 sand every 5 ticks, a mote 1 every tick */
        n = (kind == NOX_U_HAULER) ? 4 : 1;
        if (n > u_load[u]) {
            n = u_load[u];
        }
        dark = (u_dark[u] < n) ? u_dark[u] : n;
        u_dark[u] = (nox_u8)(u_dark[u] - dark);
        u_load[u] = (nox_u8)(u_load[u] - n);
        g_sand[slot] = (nox_u16)(g_sand[slot] + n);
        g_he4[slot] = (nox_u16)(g_he4[slot] + dark);
        u_cool[u] = (kind == NOX_U_HAULER) ? 5 : 1;
        if (u_load[u] == 0) {
            u_job[u] = JOB_NONE;
        }
        return;
    }
    u_job[u] = JOB_NONE;
}

/* ---- the public calls: build, make, field, fire ---- */
nox_u8 nox_build(nox_u8 side, nox_u8 kind, nox_u8 x, nox_u8 y)
{
    nox_u8 slot, b, w, h, cx, cy, ok = 0;
    nox_u16 need_he;
    int i, dx, dy, icx, icy;

    if (!g_ready || side > 2 || kind >= NOX_NBLDS) {
        return NOX_NONE;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE || nox_b_side[kind] != side) {
        return NOX_NONE;
    }
    if (kind == NOX_B_CORE || kind == NOX_B_LANDING || kind == NOX_B_MINEHEAD) {
        return NOX_NONE;
    }
    if (nox_b_needs[kind] != 255 && find_done(nox_b_needs[kind], slot) == NOX_NONE) {
        return NOX_NONE;
    }
    w = nox_b_w[kind];
    h = nox_b_h[kind];
    if (!place_ok(x, y, w, h)) {
        return NOX_NONE;
    }
    icx = x + w / 2;
    icy = y + h / 2;
    if (side == NOX_SIDE_QUORUM) {
        if (!in_signal(slot, icx, icy)) {
            return NOX_NONE;
        }
    } else if (side == NOX_SIDE_MANDATE) {
        /* within 6 tiles of any own building (the edges, not the centres) */
        for (i = 0; i < NOX_MAX_BLDS && !ok; i++) {
            if (b_kind[i] == NOX_NONE || b_slot[i] != slot) {
                continue;
            }
            cx = b_x[i] + nox_b_w[b_kind[i]] / 2;
            cy = b_y[i] + nox_b_h[b_kind[i]] / 2;
            dx = (int)cx - icx;
            dy = (int)cy - icy;
            if (iabs(dx) <= 6 + (w + nox_b_w[b_kind[i]]) / 2 &&
                iabs(dy) <= 6 + (h + nox_b_h[b_kind[i]]) / 2) {
                ok = 1;
            }
        }
        if (!ok) {
            return NOX_NONE;
        }
    } else {
        return NOX_NONE;
    }
    need_he = (nox_u16)(nox_b_helium[kind] * 4);
    if (g_sand[slot] < nox_b_sand[kind] || g_he4[slot] < need_he) {
        return NOX_NONE;
    }
    b = bld_place(slot, kind, x, y, 0);
    if (b == NOX_NONE) {
        return NOX_NONE;
    }
    g_sand[slot] = (nox_u16)(g_sand[slot] - nox_b_sand[kind]);
    g_he4[slot] = (nox_u16)(g_he4[slot] - need_he);
    return b;
}

nox_u8 nox_make(nox_u8 side, nox_u8 bld, nox_u8 kind)
{
    nox_u8 slot, i, queued = 0, motes = 0, k;
    nox_u16 need_he;

    if (!g_ready || side > 2 || bld >= NOX_MAX_BLDS || kind >= NOX_NUNITS) {
        return 0;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE || b_kind[bld] == NOX_NONE || b_slot[bld] != slot ||
        !(b_flags[bld] & BF_DONE) || nox_u_side[kind] != side) {
        return 0;
    }
    if (nox_u_made_at[kind] != b_kind[bld] || !needs_ok(kind, slot)) {
        return 0;
    }
    if (b_qn[bld] >= NOX_QMAX) {
        return 0;
    }
    if (kind == NOX_U_MOTE) {
        for (i = 0; i < NOX_MAX_UNITS; i++) {
            if (u_kind[i] == NOX_U_MOTE && u_home[i] == bld) {
                motes++;
            }
        }
        for (k = 0; k < b_qn[bld]; k++) {
            if (b_qk[bld * NOX_QMAX + k] == NOX_U_MOTE) {
                queued++;
            }
        }
        if (motes + queued >= NOX_HIVE_MOTES) {
            return 0;
        }
    }
    need_he = (nox_u16)(nox_u_helium[kind] * 4);
    if (g_sand[slot] < nox_u_sand[kind] || g_he4[slot] < need_he) {
        return 0;
    }
    g_sand[slot] = (nox_u16)(g_sand[slot] - nox_u_sand[kind]);
    g_he4[slot] = (nox_u16)(g_he4[slot] - need_he);
    b_qk[bld * NOX_QMAX + b_qn[bld]] = kind;
    b_qn[bld]++;
    if (b_qn[bld] == 1) {
        b_pl[bld] = (nox_u16)(nox_u_seconds[kind] * 10);
    }
    return 1;
}

void nox_field(nox_u8 side, nox_u8 bld, nox_u8 x, nox_u8 y)
{
    nox_u8 slot;

    if (!g_ready || side > 2 || bld >= NOX_MAX_BLDS || x >= NOX_W || y >= NOX_H) {
        return;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE || b_kind[bld] == NOX_NONE || b_slot[bld] != slot) {
        return;
    }
    if (b_kind[bld] != NOX_B_HIVE && b_kind[bld] != NOX_B_REFINERY) {
        return;
    }
    b_fx[bld] = x;
    b_fy[bld] = y;
}

nox_u8 nox_fire(nox_u8 side, nox_u8 bld, nox_u8 x, nox_u8 y)
{
    nox_u8 slot, kind;

    if (!g_ready || side > 2 || bld >= NOX_MAX_BLDS || x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE || b_kind[bld] == NOX_NONE || b_slot[bld] != slot ||
        !(b_flags[bld] & BF_DONE)) {
        return 0;
    }
    kind = b_kind[bld];
    if (kind == NOX_B_GLASS) {
        /* sun to sun: the glass and the target both lie outside the band */
        if (b_chg[bld] < NOX_GLASS_TICKS || b_bt[bld] != 0 ||
            in_shadow_row(b_y[bld] + nox_b_h[kind] / 2) || in_shadow_row(y)) {
            return 0;
        }
        b_bt[bld] = NOX_GLASS_FIRE;
        b_bx[bld] = x;
        b_by[bld] = y;
        b_chg[bld] = 0;
        return 1;
    }
    if (kind == NOX_B_DRIVER) {
        if (b_chg[bld] < NOX_DRIVER_TICKS || g_sand[slot] < NOX_DRIVER_SAND) {
            return 0;
        }
        g_sand[slot] = (nox_u16)(g_sand[slot] - NOX_DRIVER_SAND);
        b_chg[bld] = 0;
        area_hit(x, y, 2, 2, NOX_DRIVER_DMG);
        return 1;
    }
    return 0;
}
