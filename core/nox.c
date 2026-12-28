/* Mare Nox rules core: state, start, spawns, orders, the tick, checksum, queries.
 * Movement: move.c. Sight and shadow: see.c. Economy and buildings: econ.c.
 * Fighting and healing: fight.c. The computer player: ai.c. C89, no library. */
#include "nox_int.h"

void (*nox_mark)(int part) = 0;

/* ---- state ---- */
nox_u8 u_kind[NOX_MAX_UNITS];
nox_u8 u_slot[NOX_MAX_UNITS];
nox_u8 u_x[NOX_MAX_UNITS];
nox_u8 u_y[NOX_MAX_UNITS];
nox_u8 u_fx[NOX_MAX_UNITS];
nox_u8 u_fy[NOX_MAX_UNITS];
nox_u8 u_tx[NOX_MAX_UNITS];
nox_u8 u_ty[NOX_MAX_UNITS];
nox_u8 u_cool[NOX_MAX_UNITS];
nox_u8 u_dir[NOX_MAX_UNITS];
nox_u8 u_hand[NOX_MAX_UNITS];
nox_u8 u_blk[NOX_MAX_UNITS];
nox_u8 u_flags[NOX_MAX_UNITS];
nox_u8 u_hp[NOX_MAX_UNITS];
nox_u8 u_rel[NOX_MAX_UNITS];
nox_u8 u_tgt[NOX_MAX_UNITS];
nox_u8 u_kills[NOX_MAX_UNITS];
nox_u8 u_job[NOX_MAX_UNITS];
nox_u8 u_load[NOX_MAX_UNITS];
nox_u8 u_dark[NOX_MAX_UNITS];
nox_u8 u_home[NOX_MAX_UNITS];
nox_u8 u_seek[NOX_MAX_UNITS];
nox_u8 u_aux[NOX_MAX_UNITS];
nox_u8 u_carry[NOX_MAX_UNITS];
nox_u8 u_try[NOX_MAX_UNITS];
nox_u8 u_trip[NOX_MAX_UNITS];

nox_u8 b_kind[NOX_MAX_BLDS];
nox_u8 b_slot[NOX_MAX_BLDS];
nox_u8 b_x[NOX_MAX_BLDS];
nox_u8 b_y[NOX_MAX_BLDS];
nox_u8 b_hp[NOX_MAX_BLDS];
nox_u8 b_flags[NOX_MAX_BLDS];
nox_u16 b_left[NOX_MAX_BLDS];
nox_u8 b_qn[NOX_MAX_BLDS];
nox_u8 b_qk[NOX_MAX_BLDS * NOX_QMAX];
nox_u16 b_pl[NOX_MAX_BLDS];
nox_u8 b_pn[NOX_MAX_BLDS];
nox_u8 b_fx[NOX_MAX_BLDS];
nox_u8 b_fy[NOX_MAX_BLDS];
nox_u16 b_chg[NOX_MAX_BLDS];
nox_u8 b_bt[NOX_MAX_BLDS];
nox_u8 b_bx[NOX_MAX_BLDS];
nox_u8 b_by[NOX_MAX_BLDS];
nox_u8 b_rel[NOX_MAX_BLDS];
nox_u8 b_tgt[NOX_MAX_BLDS];
nox_u8 b_pad[NOX_MAX_BLDS];
nox_u8 b_seek[NOX_MAX_BLDS];

nox_u8 m_ground[NOX_TILES / 2];
nox_u8 m_amount[NOX_TILES];
nox_u8 m_occ[NOX_TILES];
nox_u8 m_rowboulder[NOX_H];
const nox_u8 *m_route[2];

nox_u8 s_vis[2][NOX_H][NOX_ROWBYTES];
nox_u8 s_seen[2][NOX_H][NOX_ROWBYTES];

nox_u16 g_sand[2];
nox_u16 g_he4[2];
nox_u16 g_made[2];
nox_u16 g_used[2];
nox_u8 g_lack[2];
nox_u8 g_nb[2];
nox_u8 g_had[2];
nox_u8 g_ai[2];
nox_u8 g_sig_n[2];
nox_u8 g_sig_x[2][NOX_SIG_MAX];
nox_u8 g_sig_y[2][NOX_SIG_MAX];
nox_u8 g_sig_r[2][NOX_SIG_MAX];
nox_u8 g_sig_dirty;

nox_u16 g_tick;
nox_u8 g_sun_t;
nox_u8 g_band;
nox_u16 g_rng;
nox_u8 g_ready;
nox_u8 g_side_slot[3];
nox_u8 g_slot_side[2];
nox_u16 g_dirty[NOX_DIRTY_MAX];
nox_u8 g_ndirty;
nox_u8 g_dirty_all;
nox_u8 g_seeks;
nox_u8 g_over;
nox_u8 g_winner;

/* ---- helpers ---- */
nox_u8 ground_at(nox_u16 t)
{
    nox_u8 b = m_ground[t >> 1];
    if (t & 1) {
        return (nox_u8)(b >> 4);
    }
    return (nox_u8)(b & 15);
}

void set_ground(nox_u16 t, nox_u8 g)
{
    if (t & 1) {
        m_ground[t >> 1] = (nox_u8)((m_ground[t >> 1] & 0x0F) | (g << 4));
    } else {
        m_ground[t >> 1] = (nox_u8)((m_ground[t >> 1] & 0xF0) | g);
    }
}

void dirty_add(nox_u16 t)
{
    if (g_ndirty < NOX_DIRTY_MAX) {
        g_dirty[g_ndirty] = t;
        g_ndirty++;
    } else {
        g_dirty_all = 1;
    }
}

/* First free tile for a class on the rings r = rmin..rmax around the rectangle
 * x0, y0, w x h (ring r = the tiles r steps outside it). 1 and *ox, *oy when found. */
int ring_free(nox_u8 mv, int x0, int y0, int w, int h, int rmin, int rmax, int *ox, int *oy)
{
    int r, xx, yy, x1, y1;

    for (r = rmin; r <= rmax; r++) {
        x1 = x0 + w - 1 + r;
        y1 = y0 + h - 1 + r;
        for (yy = y0 - r; yy <= y1; yy++) {
            if (yy < 0 || yy >= NOX_H) {
                continue;
            }
            for (xx = x0 - r; xx <= x1; xx++) {
                if (xx < 0 || xx >= NOX_W) {
                    continue;
                }
                if (!(yy == y0 - r || yy == y1 || xx == x0 - r || xx == x1)) {
                    continue;
                }
                if (move_class_ok(mv, TILE(xx, yy))) {
                    *ox = xx;
                    *oy = yy;
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* The first finished building of a kind for a side (NOX_NONE when none). */
nox_u8 find_done(nox_u8 kind, nox_u8 slot)
{
    nox_u8 b;
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == kind && b_slot[b] == slot && (b_flags[b] & BF_DONE)) {
            return b;
        }
    }
    return NOX_NONE;
}

/* The finished building of a kind for a side nearest to x, y (Chebyshev). */
nox_u8 find_near_done(nox_u8 kind, nox_u8 slot, int x, int y)
{
    nox_u8 b, best = NOX_NONE;
    int d, dx, dy, bestd = 1000;

    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == kind && b_slot[b] == slot && (b_flags[b] & BF_DONE)) {
            dx = (int)b_x[b] - x;
            dy = (int)b_y[b] - y;
            if (dx < 0) {
                dx = -dx;
            }
            if (dy < 0) {
                dy = -dy;
            }
            d = dx > dy ? dx : dy;
            if (d < bestd) {
                bestd = d;
                best = b;
            }
        }
    }
    return best;
}

/* The home of a new collector: the nearest finished hive (motes) or refinery (haulers). */
nox_u8 home_for(nox_u8 kind, nox_u8 slot, nox_u8 x, nox_u8 y)
{
    if (kind == NOX_U_MOTE) {
        return find_near_done(NOX_B_HIVE, slot, x, y);
    }
    if (kind == NOX_U_HAULER) {
        return find_near_done(NOX_B_REFINERY, slot, x, y);
    }
    return NOX_NONE;
}

nox_u8 unit_make(nox_u8 kind, nox_u8 slot, nox_u8 x, nox_u8 y)
{
    nox_u8 u;
    nox_u16 t = TILE(x, y);

    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE) {
            break;
        }
    }
    if (u == NOX_MAX_UNITS) {
        return NOX_NONE;
    }
    u_kind[u] = kind;
    u_slot[u] = slot;
    u_x[u] = x;
    u_y[u] = y;
    u_fx[u] = x;
    u_fy[u] = y;
    u_tx[u] = x;
    u_ty[u] = y;
    u_cool[u] = 0;
    u_dir[u] = 0;
    u_hand[u] = 0;
    u_blk[u] = 0;
    u_flags[u] = 0;
    u_hp[u] = nox_u_hp[kind];
    u_rel[u] = 0;
    u_tgt[u] = NOX_NONE;
    u_kills[u] = 0;
    u_job[u] = JOB_NONE;
    u_load[u] = 0;
    u_dark[u] = 0;
    u_home[u] = NOX_NONE;
    u_seek[u] = 0;
    u_aux[u] = 0;
    u_carry[u] = 0;
    u_try[u] = 0;
    u_trip[u] = 0;
    m_occ[t] = (nox_u8)(u + 1);
    g_sig_dirty = 1;
    dirty_add(t);
    return u;
}

/* ---- life ---- */
int nox_start(const nox_u8 *map, nox_u8 side_a, nox_u8 side_b, nox_u16 seed)
{
    int x, y, i;
    nox_u16 t;
    nox_u8 letter, g;

    g_ready = 0;
    if (map == 0 || side_a > 2 || side_b > 2 || side_a == side_b) {
        return 1;
    }
    for (i = 0; i < 3; i++) {
        g_side_slot[i] = NOX_NONE;
    }
    g_side_slot[side_a] = 0;
    g_side_slot[side_b] = 1;
    g_slot_side[0] = side_a;
    g_slot_side[1] = side_b;

    /* letters: one per 2 x 2 tiles, 32 to a row */
    for (y = 0; y < NOX_H; y++) {
        m_rowboulder[y] = 0;
        for (x = 0; x < NOX_W; x++) {
            t = TILE(x, y);
            letter = map[((y >> 1) << (NOX_WS - 1)) | (x >> 1)];
            g = nox_letter_ground[letter];
            if (g == 255) {
                g = NOX_G_DUST;
            }
            set_ground(t, g);
            if (g == NOX_G_SAND || g == NOX_G_DARK) {
                m_amount[t] = NOX_SAND_LOADS;
            } else if (g == NOX_G_BOULDER) {
                m_amount[t] = NOX_BOULDER_HP;
                m_rowboulder[y]++;
            } else {
                m_amount[t] = 0;
            }
            m_occ[t] = 0;
        }
    }
    m_route[0] = map + NOX_MAP_LETTERS;
    m_route[1] = map + NOX_MAP_LETTERS + NOX_AREAS * NOX_AREAS;

    for (i = 0; i < NOX_MAX_UNITS; i++) {
        u_kind[i] = NOX_NONE;
        u_flags[i] = 0;
        u_tgt[i] = NOX_NONE;
    }
    for (i = 0; i < NOX_MAX_BLDS; i++) {
        b_kind[i] = NOX_NONE;
        b_flags[i] = 0;
        b_qn[i] = 0;
        b_pn[i] = 0;
        b_pl[i] = 0;
        b_fx[i] = NOX_NONE;
        b_fy[i] = NOX_NONE;
        b_chg[i] = 0;
        b_bt[i] = 0;
        b_rel[i] = 0;
        b_tgt[i] = NOX_NONE;
        b_pad[i] = 0;
        b_seek[i] = 0;
    }
    for (i = 0; i < 2; i++) {
        g_sand[i] = NOX_START_SAND;
        g_he4[i] = (nox_u16)(NOX_START_HELIUM * 4);
        g_made[i] = 0;
        g_used[i] = 0;
        g_lack[i] = 0;
        g_nb[i] = 0;
        g_had[i] = 0;
        g_ai[i] = 0;
        g_sig_n[i] = 0;
    }
    for (i = 0; i < 2 * NOX_H * NOX_ROWBYTES; i++) {
        ((nox_u8 *)s_vis)[i] = 0;
        ((nox_u8 *)s_seen)[i] = 0;
    }
    g_tick = 0;
    g_sun_t = 0;
    g_band = (nox_u8)(seed & (NOX_H - 1));
    g_rng = (nox_u16)(seed ^ 0x5A3C);
    g_ndirty = 0;
    g_dirty_all = 0;
    g_seeks = 0;
    g_over = 0;
    g_winner = NOX_NONE;
    g_sig_dirty = 1;
    see_refresh(0);
    see_refresh(1);
    g_ready = 1;
    return 0;
}

nox_u8 nox_spawn(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    nox_u8 u, slot;
    nox_u16 t;

    if (!g_ready || kind >= NOX_NUNITS || x >= NOX_W || y >= NOX_H) {
        return NOX_NONE;
    }
    slot = g_side_slot[nox_u_side[kind]];
    if (slot == NOX_NONE) {
        return NOX_NONE;
    }
    t = TILE(x, y);
    if (!move_class_ok(nox_u_move[kind], t)) {
        return NOX_NONE;
    }
    u = unit_make(kind, slot, x, y);
    if (u != NOX_NONE) {
        u_home[u] = home_for(kind, slot, x, y);
    }
    return u;
}

nox_u8 nox_spawn_building(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    if (!g_ready || kind >= NOX_NBLDS || x >= NOX_W || y >= NOX_H) {
        return NOX_NONE;
    }
    if (g_side_slot[nox_b_side[kind]] == NOX_NONE) {
        return NOX_NONE;
    }
    if (!place_ok(x, y, nox_b_w[kind], nox_b_h[kind])) {
        return NOX_NONE;
    }
    return bld_place(g_side_slot[nox_b_side[kind]], kind, x, y, 1);
}

void nox_order(nox_u8 side, nox_u8 kind, nox_u8 who, nox_u8 x, nox_u8 y)
{
    nox_u8 slot, mv, i;
    int dx, dy, r, tx, ty, nx, ny, found;

    if (!g_ready || who >= NOX_MAX_UNITS || u_kind[who] == NOX_NONE || side > 2) {
        return;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE || slot != u_slot[who] || x >= NOX_W || y >= NOX_H) {
        return;
    }
    if (kind == NOX_ORDER_STOP) {
        u_flags[who] = (nox_u8)(u_flags[who] & ~UF_ORDER);
        return;
    }
    if (kind != NOX_ORDER_MOVE) {
        return;
    }
    /* the target: the tile, or else the nearest free tile within 2 (no search: a ring) */
    mv = nox_u_move[u_kind[who]];
    tx = x;
    ty = y;
    if (!move_class_ok(mv, TILE(x, y))) {
        found = 0;
        for (r = 1; r <= 2 && !found; r++) {
            for (dy = -r; dy <= r && !found; dy++) {
                for (dx = -r; dx <= r && !found; dx++) {
                    nx = x + dx;
                    ny = y + dy;
                    if (nx >= 0 && ny >= 0 && nx < NOX_W && ny < NOX_H &&
                        move_class_ok(mv, TILE(nx, ny))) {
                        tx = nx;
                        ty = ny;
                        found = 1;
                    }
                }
            }
        }
        if (!found) {
            return;
        }
    }
    i = who;
    u_tx[i] = (nox_u8)tx;
    u_ty[i] = (nox_u8)ty;
    u_flags[i] = (nox_u8)(u_flags[i] | UF_ORDER);
    u_blk[i] = 0;
    u_hand[i] = 0;
}

/* ---- tick ---- */
static void mark(int part)
{
    if (nox_mark != 0) {
        nox_mark(part);
    }
}

/* The units' turn: a collector with no order works its job; the rest is only moving. */
static void units_move(void)
{
    nox_u8 u, kind;

    for (u = 0; u < NOX_MAX_UNITS; u++) {
        kind = u_kind[u];
        if (kind == NOX_NONE) {
            continue;
        }
        /* motes stop outside the signal: they keep their load and wait */
        if (kind == NOX_U_MOTE && !in_signal(u_slot[u], u_x[u], u_y[u])) {
            continue;
        }
        /* a collector's trip that takes too long is given up (walled in): the job
         * then sees that it did not arrive and tries another tile */
        if ((u_flags[u] & UF_ORDER) && (u_job[u] == JOB_OUT || u_job[u] == JOB_HOME)) {
            if (u_trip[u] < 255) {
                u_trip[u]++;
            }
            if (u_trip[u] > NOX_TRIP_MAX) {
                u_flags[u] = (nox_u8)(u_flags[u] & ~UF_ORDER);
            }
        }
        if (u_flags[u] & UF_ORDER) {
            if (u_cool[u] != 0) {
                u_cool[u]--;
            } else {
                unit_step(u);
            }
        } else if (u_job[u] != JOB_NONE || nox_u_carries[kind] != 0) {
            if (u_cool[u] != 0) {
                u_cool[u]--;
            } else {
                job_step(u);
            }
        } else if (u_cool[u] != 0) {
            u_cool[u]--;
        }
    }
}

void nox_tick(void)
{
    int i;

    if (!g_ready || g_over) {
        return;
    }
    mark(NOX_PART_POWER);
    g_tick++;
    g_sun_t++;
    if (g_sun_t >= NOX_SUN_TILE_TICKS) {
        g_sun_t = 0;
        g_band = (nox_u8)((g_band + NOX_H - 1) & (NOX_H - 1));  /* north, one tile */
    }
    g_ndirty = 0;
    g_dirty_all = 0;
    power_tick();
    mark(NOX_PART_BLD);
    bld_tick();
    mark(NOX_PART_FIGHT);
    fight_tick();
    heal_tick();
    mark(NOX_PART_MOVE);
    units_move();
    mark(NOX_PART_SIGHT);
    if ((g_tick & (NOX_VIS_EVERY - 1)) == 0) {
        see_refresh(0);
    } else if ((g_tick & (NOX_VIS_EVERY - 1)) == NOX_VIS_EVERY / 2) {
        see_refresh(1);
    }
    mark(NOX_PART_AI);
    for (i = 0; i < 2; i++) {
        if (g_ai[i] != 0) {
            ai_tick();
            break;
        }
    }
    /* the end: a side with no building left (after it had one) loses */
    if (g_had[0] && g_had[1] && (g_nb[0] == 0 || g_nb[1] == 0)) {
        g_over = 1;
        if (g_nb[0] == 0 && g_nb[1] != 0) {
            g_winner = g_slot_side[1];
        } else if (g_nb[1] == 0 && g_nb[0] != 0) {
            g_winner = g_slot_side[0];
        } else {
            g_winner = NOX_NONE;
        }
    }
    g_rng = (nox_u16)(((unsigned long)g_rng * 25173UL + 13849UL) & 0xFFFFUL);
    mark(NOX_PART_END);
}

nox_u16 nox_ticks(void)
{
    return g_tick;
}

nox_u8 nox_over(void)
{
    return g_over;
}

nox_u8 nox_winner(void)
{
    return g_winner;
}

/* ---- checksum: 16 bits over everything that is state (Fletcher-16 on 8-bit sums) ---- */
static nox_u8 ck_s1;
static nox_u8 ck_s2;

static void ck_byte(nox_u8 b)
{
    ck_s1 = (nox_u8)(ck_s1 + b);
    ck_s2 = (nox_u8)(ck_s2 + ck_s1);
}

static void ck_bytes(const nox_u8 *p, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        ck_byte(p[i]);
    }
}

static void ck_u16s(const nox_u16 *p, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        ck_byte((nox_u8)(p[i] & 0xFF));
        ck_byte((nox_u8)(p[i] >> 8));
    }
}

nox_u16 nox_checksum(void)
{
    ck_s1 = 0x1D;
    ck_s2 = 0x0F;
    ck_bytes(u_kind, NOX_MAX_UNITS);
    ck_bytes(u_slot, NOX_MAX_UNITS);
    ck_bytes(u_x, NOX_MAX_UNITS);
    ck_bytes(u_y, NOX_MAX_UNITS);
    ck_bytes(u_fx, NOX_MAX_UNITS);
    ck_bytes(u_fy, NOX_MAX_UNITS);
    ck_bytes(u_tx, NOX_MAX_UNITS);
    ck_bytes(u_ty, NOX_MAX_UNITS);
    ck_bytes(u_cool, NOX_MAX_UNITS);
    ck_bytes(u_dir, NOX_MAX_UNITS);
    ck_bytes(u_hand, NOX_MAX_UNITS);
    ck_bytes(u_blk, NOX_MAX_UNITS);
    ck_bytes(u_flags, NOX_MAX_UNITS);
    ck_bytes(u_hp, NOX_MAX_UNITS);
    ck_bytes(u_rel, NOX_MAX_UNITS);
    ck_bytes(u_tgt, NOX_MAX_UNITS);
    ck_bytes(u_kills, NOX_MAX_UNITS);
    ck_bytes(u_job, NOX_MAX_UNITS);
    ck_bytes(u_load, NOX_MAX_UNITS);
    ck_bytes(u_dark, NOX_MAX_UNITS);
    ck_bytes(u_home, NOX_MAX_UNITS);
    ck_bytes(u_seek, NOX_MAX_UNITS);
    ck_bytes(u_aux, NOX_MAX_UNITS);
    ck_bytes(u_carry, NOX_MAX_UNITS);
    ck_bytes(u_try, NOX_MAX_UNITS);
    ck_bytes(u_trip, NOX_MAX_UNITS);
    ck_bytes(b_kind, NOX_MAX_BLDS);
    ck_bytes(b_slot, NOX_MAX_BLDS);
    ck_bytes(b_x, NOX_MAX_BLDS);
    ck_bytes(b_y, NOX_MAX_BLDS);
    ck_bytes(b_hp, NOX_MAX_BLDS);
    ck_bytes(b_flags, NOX_MAX_BLDS);
    ck_u16s(b_left, NOX_MAX_BLDS);
    ck_bytes(b_qn, NOX_MAX_BLDS);
    ck_bytes(b_qk, NOX_MAX_BLDS * NOX_QMAX);
    ck_u16s(b_pl, NOX_MAX_BLDS);
    ck_bytes(b_pn, NOX_MAX_BLDS);
    ck_bytes(b_fx, NOX_MAX_BLDS);
    ck_bytes(b_fy, NOX_MAX_BLDS);
    ck_u16s(b_chg, NOX_MAX_BLDS);
    ck_bytes(b_bt, NOX_MAX_BLDS);
    ck_bytes(b_bx, NOX_MAX_BLDS);
    ck_bytes(b_by, NOX_MAX_BLDS);
    ck_bytes(b_rel, NOX_MAX_BLDS);
    ck_bytes(b_tgt, NOX_MAX_BLDS);
    ck_bytes(b_pad, NOX_MAX_BLDS);
    ck_bytes(b_seek, NOX_MAX_BLDS);
    ck_bytes(m_ground, NOX_TILES / 2);
    ck_bytes(m_amount, NOX_TILES);
    ck_bytes(m_occ, NOX_TILES);
    ck_bytes((const nox_u8 *)s_vis, 2 * NOX_H * NOX_ROWBYTES);
    ck_bytes((const nox_u8 *)s_seen, 2 * NOX_H * NOX_ROWBYTES);
    ck_u16s(g_sand, 2);
    ck_u16s(g_he4, 2);
    ck_bytes(g_nb, 2);
    ck_bytes(g_had, 2);
    ck_bytes(g_ai, 2);
    ck_bytes(g_lack, 2);
    ck_byte((nox_u8)(g_tick & 0xFF));
    ck_byte((nox_u8)(g_tick >> 8));
    ck_byte(g_sun_t);
    ck_byte(g_band);
    ck_byte((nox_u8)(g_rng & 0xFF));
    ck_byte((nox_u8)(g_rng >> 8));
    ck_byte(g_over);
    ck_byte(g_winner);
    return (nox_u16)((ck_s2 << 8) | ck_s1);
}

/* ---- questions for a view ---- */
nox_u8 nox_changed_count(void)
{
    return g_ndirty;
}

nox_u16 nox_changed_tile(nox_u8 i)
{
    if (i >= g_ndirty) {
        return 0xFFFF;
    }
    return g_dirty[i];
}

nox_u8 nox_changed_all(void)
{
    return g_dirty_all;
}

nox_u8 nox_visible(nox_u8 side, nox_u8 x, nox_u8 y)
{
    nox_u8 slot;
    if (side > 2 || x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE) {
        return 0;
    }
    return (nox_u8)((s_vis[slot][y][x >> 3] >> (x & 7)) & 1);
}

nox_u8 nox_explored(nox_u8 side, nox_u8 x, nox_u8 y)
{
    nox_u8 slot;
    if (side > 2 || x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE) {
        return 0;
    }
    return (nox_u8)((s_seen[slot][y][x >> 3] >> (x & 7)) & 1);
}

nox_u8 nox_ground(nox_u8 x, nox_u8 y)
{
    if (x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    return ground_at(TILE(x, y));
}

nox_u8 nox_amount(nox_u8 x, nox_u8 y)
{
    if (x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    return m_amount[TILE(x, y)];
}

nox_u8 nox_occupant(nox_u8 x, nox_u8 y)
{
    if (x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    return m_occ[TILE(x, y)];
}

nox_u8 nox_unit_pos(nox_u8 u, nox_u8 *x, nox_u8 *y, nox_u8 *fx, nox_u8 *fy, nox_u8 *left)
{
    if (u >= NOX_MAX_UNITS || u_kind[u] == NOX_NONE) {
        return 0;
    }
    *x = u_x[u];
    *y = u_y[u];
    *fx = u_fx[u];
    *fy = u_fy[u];
    *left = u_cool[u];
    return 1;
}

nox_u8 nox_unit_kind(nox_u8 u)
{
    if (u >= NOX_MAX_UNITS) {
        return NOX_NONE;
    }
    return u_kind[u];
}

nox_u8 nox_unit_slot(nox_u8 u)
{
    if (u >= NOX_MAX_UNITS || u_kind[u] == NOX_NONE) {
        return NOX_NONE;
    }
    return u_slot[u];
}

nox_u8 nox_unit_hp(nox_u8 u)
{
    if (u >= NOX_MAX_UNITS || u_kind[u] == NOX_NONE) {
        return 0;
    }
    return u_hp[u];
}

nox_u8 nox_unit_job(nox_u8 u)
{
    if (u >= NOX_MAX_UNITS || u_kind[u] == NOX_NONE) {
        return 0;
    }
    return u_job[u];
}

nox_u8 nox_unit_load(nox_u8 u)
{
    if (u >= NOX_MAX_UNITS || u_kind[u] == NOX_NONE) {
        return 0;
    }
    return u_load[u];
}

nox_u8 nox_bld_kind(nox_u8 b)
{
    if (b >= NOX_MAX_BLDS) {
        return NOX_NONE;
    }
    return b_kind[b];
}

nox_u8 nox_bld_slot(nox_u8 b)
{
    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE) {
        return NOX_NONE;
    }
    return b_slot[b];
}

nox_u8 nox_bld_pos(nox_u8 b, nox_u8 *x, nox_u8 *y)
{
    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE) {
        return 0;
    }
    *x = b_x[b];
    *y = b_y[b];
    return 1;
}

nox_u8 nox_bld_hp(nox_u8 b)
{
    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE) {
        return 0;
    }
    return b_hp[b];
}

nox_u8 nox_bld_done(nox_u8 b)
{
    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE) {
        return 0;
    }
    return (nox_u8)((b_flags[b] & BF_DONE) != 0);
}

nox_u8 nox_bld_stage(nox_u8 b)
{
    nox_u16 total, elapsed;

    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE) {
        return 0;
    }
    if (b_flags[b] & BF_DONE) {
        return 5;
    }
    total = (nox_u16)(nox_b_seconds[b_kind[b]] * 10);
    elapsed = (nox_u16)(total - b_left[b]);
    return (nox_u8)(1 + (elapsed * 4) / total);
}

nox_u8 nox_bld_queue(nox_u8 b)
{
    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE) {
        return 0;
    }
    return b_qn[b];
}

nox_u8 nox_bld_field(nox_u8 b, nox_u8 *x, nox_u8 *y)
{
    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE || b_fx[b] == NOX_NONE) {
        return 0;
    }
    *x = b_fx[b];
    *y = b_fy[b];
    return 1;
}

nox_u16 nox_sand(nox_u8 side)
{
    nox_u8 slot = side <= 2 ? g_side_slot[side] : NOX_NONE;
    return slot == NOX_NONE ? 0 : g_sand[slot];
}

nox_u16 nox_helium(nox_u8 side)
{
    nox_u8 slot = side <= 2 ? g_side_slot[side] : NOX_NONE;
    return slot == NOX_NONE ? 0 : (nox_u16)(g_he4[slot] / 4);
}

nox_u8 nox_power(nox_u8 side, nox_u16 *made, nox_u16 *used)
{
    nox_u8 slot = side <= 2 ? g_side_slot[side] : NOX_NONE;
    if (slot == NOX_NONE) {
        *made = 0;
        *used = 0;
        return 0;
    }
    *made = g_made[slot];
    *used = g_used[slot];
    return g_lack[slot];
}

nox_u8 nox_in_signal(nox_u8 side, nox_u8 x, nox_u8 y)
{
    nox_u8 slot = side <= 2 ? g_side_slot[side] : NOX_NONE;
    if (slot == NOX_NONE) {
        return 0;
    }
    return in_signal(slot, x, y);
}

nox_u8 nox_count_units(nox_u8 side)
{
    nox_u8 u, n = 0, slot = side <= 2 ? g_side_slot[side] : NOX_NONE;
    if (slot == NOX_NONE) {
        return 0;
    }
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE && u_slot[u] == slot) {
            n++;
        }
    }
    return n;
}

nox_u8 nox_count_blds(nox_u8 side)
{
    nox_u8 slot = side <= 2 ? g_side_slot[side] : NOX_NONE;
    if (slot == NOX_NONE) {
        return 0;
    }
    return g_nb[slot];
}

void nox_shadow(nox_u8 *top, nox_u8 *rows)
{
    *top = g_band;
    *rows = NOX_SUN_ROWS;
}

nox_u8 nox_in_shadow(nox_u8 y)
{
    return in_shadow_row(y);
}
