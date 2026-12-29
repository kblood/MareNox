/* Buildings and those who gather: placing, building, making units, power, sand and the big weapons. */
#include "nox_int.h"
#ifdef NOX_MISSIONS
#include "mission.h"
#ifdef NOX_DUMP
#include <stdio.h>
#endif
#endif

/* The ring of tiles round a building, one after the other from under its south-west corner.
 * Finds the first where a unit can stand. */
static u8 ring(u8 b, u8 shut, u8 *ox, u8 *oy)
{
    u8 w = nox_b_w[b_kind[b]], h = nox_b_h[b_kind[b]], n = (u8)(2 * (w + h) + 4), x, y, dx = 1, dy = 0;
    u16 t;
    x = b_x[b];
    y = (u8)(b_y[b] + h);
    while (n) {
        t = NOX_TILE(x, y);
        if (x < NOX_W && y < NOX_W && !(m_ground[t] & shut) && !m_occ[t]) {
            *ox = x;
            *oy = y;
            return 1;
        }
        if (dx == 1 && x == (u8)(b_x[b] + w)) {
            dx = 0;
            dy = 0xFF;
        } else if (dy == 0xFF && y == (u8)(b_y[b] - 1)) {
            dx = 0xFF;
            dy = 0;
        } else if (dx == 0xFF && x == (u8)(b_x[b] - 1)) {
            dx = 0;
            dy = 1;
        }
        x = (u8)(x + dx);
        y = (u8)(y + dy);
        n--;
    }
    return 0;
}

static u8 shut_of(u8 kind)
{
    return nox_u_move[kind] == NOX_MOVE_HOVER ? SHUT_AIR : SHUT_WALK;
}

static u8 born_at(u8 b, u8 kind)
{
    u8 x, y, u;
    if (!ring(b, shut_of(kind), &x, &y)) {
        return NOX_NONE;
    }
    u = unit_new(kind, x, y);
    if (u != NOX_NONE) {
        u_home[u] = b;
    }
    return u;
}

/* The nearest tile with sand within r of x, y where nobody stands: squares outwards. */
u8 sand_near(u8 x, u8 y, u8 from, u8 r, u8 *ox, u8 *oy)
{
    u8 k, n, i, px, py;
    u16 t;
    for (k = from; k <= r; k++) {
        n = (u8)(k << 1);
        for (i = 0; i <= n; i++) {
            u8 side;
            for (side = 0; side < 4; side++) {
                if (side < 2) {
                    px = (u8)(x - k + i);
                    py = side ? (u8)(y + k) : (u8)(y - k);
                } else {
                    py = (u8)(y - k + i);
                    px = side == 3 ? (u8)(x + k) : (u8)(x - k);
                }
                if (px >= NOX_W || py >= NOX_W) {
                    continue;
                }
                t = NOX_TILE(px, py);
                if (m_amt[t] && !m_occ[t]) {
                    *ox = px;
                    *oy = py;
                    return 1;
                }
            }
        }
    }
    return 0;
}

static void place(u8 b, u8 on)
{
    u8 w = nox_b_w[b_kind[b]], h = nox_b_h[b_kind[b]], i;
    u16 t = NOX_TILE(b_x[b], b_y[b]);
    for (; h; h--) {
        for (i = 0; i < w; i++) {
            if (on) {
                m_occ[t + i] = (u8)(b | NOX_BLD);
                m_ground[t + i] |= SHUT_AIR | SHUT_WALK;
            } else {
                m_occ[t + i] = 0;
                m_ground[t + i] &= 7;
            }
        }
        t += NOX_W;
    }
    way_changed();
}

static u8 sig_of(u8 kind)
{
    return kind == NOX_B_CORE ? SIG_CELLS(10) : kind == NOX_B_MAST ? SIG_CELLS(8) : 0;
}

static void done(u8 b)
{
    u8 k = b_kind[b], slot = NOX_BSLOT(b), x, y;
    c_bld[k]++;
    g_power = 1;
    b_wake[b] = (u8)(g_now + IDLE + (b & 7));
    see_mark(slot, NOX_CELL(b_x[b] + 1, b_y[b] + 1), nox_b_sight[k], b_y[b]);
    if (sig_of(k)) {
        sig_disc(NOX_CELL(b_x[b] + 1, b_y[b]), sig_of(k), 1);
    }
    if (k == NOX_B_HIVE || k == NOX_B_REFINERY || k == NOX_B_MINEHEAD) {
        x = b_x[b];
        y = b_y[b];
        if (sand_near(x, y, 1, NOX_W / 2, &x, &y)) {
            b_fx[b] = x;
            b_fy[b] = y;
        }
        if (k == NOX_B_HIVE) {
            born_at(b, NOX_U_MOTE);
            born_at(b, NOX_U_MOTE);
        } else if (k == NOX_B_REFINERY) {
            born_at(b, NOX_U_HAULER);
        }
    }
    event(NOX_EV_BLD, b, b_x[b], b_y[b]);
}

static u8 bld_new(u8 kind, u8 x, u8 y, u8 left)
{
    u8 slot = slot_of(nox_b_side[kind]), b = slot ? NOX_BPS : 0, end = (u8)(b + NOX_BPS);
    while (b_kind[b] != NOX_NONE) {
        b++;
        if (b == end) {
            return NOX_NONE;
        }
    }
    b_kind[b] = kind;
    b_x[b] = x;
    b_y[b] = y;
    b_hp[b] = nox_b_hp[kind];
    b_left[b] = left;
    b_qn[b] = 0;
    b_qo[b] = 0;
    b_ql[b] = 0;
    b_chg[b] = 0;
    b_aim[b] = 0;
    b_fx[b] = NOX_NONE;
    b_tgt[b] = NOX_NONE;
    g_nb[slot]++;
    if (b >= g_btop[slot]) {
        g_btop[slot] = (u8)(b + 1);
    }
    place(b, 1);
    if (left) {
        event(NOX_EV_BLD, b, x, y);
    } else {
        done(b);
    }
    return b;
}

void bld_gone(u8 b)
{
    u8 k = b_kind[b], slot = NOX_BSLOT(b);
    event(NOX_EV_DIE, (u8)(k | NOX_BLD), b_x[b], b_y[b]);
    if (b_left[b] == 0) {
        c_bld[k]--;
        if (sig_of(k)) {
            sig_disc(NOX_CELL(b_x[b] + 1, b_y[b]), sig_of(k), 0xFF);
        }
    }
    place(b, 0);
    b_kind[b] = NOX_NONE;
    g_nb[slot]--;
    g_power = 1;
#ifdef NOX_MISSIONS
    mission_gone((u8)(b | NOX_BLD));
#endif
    event(NOX_EV_BLD, b, b_x[b], b_y[b]);
}

/* ---- power ---- */
void power_count(void)
{
    u8 b, k, s;
    u16 made[2], used[2];          /* exact sums: 24 buildings of up to 127 each fit */
    signed char p;
    g_power = 0;
    made[0] = made[1] = used[0] = used[1] = 0;
    for (b = 0; b < NOX_BLDS; b++) {
        k = b_kind[b];
        if (k == NOX_NONE || b_left[b]) {
            continue;
        }
        s = NOX_BSLOT(b);
        p = nox_b_power[k];
        if (p < 0) {
            used[s] = (u16)(used[s] - p);
        } else if (!(nox_b_solar[k] && NOX_DARK(b_y[b]))) {
            made[s] = (u16)(made[s] + p);
        }
    }
    for (s = 0; s < 2; s++) {
        /* the shortage is decided on the exact sums; the stored counts stop at 255 (they no longer wrap) */
        g_made[s] = (u8)(made[s] > 255 ? 255 : made[s]);
        g_used[s] = (u8)(used[s] > 255 ? 255 : used[s]);
        g_lack[s] = used[s] > made[s];
    }
}

/* ---- the buildings' work: every fourth tick, a quarter of them a tick ---- */
static void heal_beside(u8 b)
{
    /* the pad: 4 hp to one hurt friend beside it, 1 sand */
    u8 u = NOX_BSLOT(b) ? NOX_UPS : 0, end = g_utop[NOX_BSLOT(b)], k;
    if (!g_sand[NOX_BSLOT(b)]) {
        return;
    }
    for (; u < end; u++) {
        k = u_kind[u];
        if (k != NOX_NONE && u_hp[u] < nox_u_hp[k] && beside(u, b)) {
            k = nox_u_hp[k];
            u_hp[u] = (u8)(k - u_hp[u]) < 4 ? k : (u8)(u_hp[u] + 4);
            g_sand[NOX_BSLOT(b)]--;
            return;
        }
    }
}

static void bld_act(u8 b)
{
    u8 k = b_kind[b], n, pk;
    if (b_left[b]) {
        if (--b_left[b] == 0) {
            done(b);
        }
        return;
    }
    if (b_aim[b] && --b_aim[b] == 0) {
        area_hit((u8)(b_ax[b] - 1), (u8)(b_ay[b] - 1), 3, 3, GLASS_DMG);
    }
    if (g_lack[NOX_BSLOT(b)] && (g_now & 8)) {
        return;                          /* short of power: half the pace; the same halving applies to the work below */
    }
    if (b_qn[b]) {
        if (b_ql[b]) {
            b_ql[b]--;
        } else {
            pk = b_qk[b];
            n = b_qo[b] ? b_qo[b] : nox_u_pack[pk];      /* units of the front pack still to come */
            while (n && born_at(b, pk) != NOX_NONE) {
                n--;
            }
            b_qo[b] = n;                                 /* the rest waits for room; its price is paid already */
            if (!n) {
                b_qn[b]--;
                b_ql[b] = (u8)((nox_u_seconds[pk] * 5) >> 1);
            }
        }
    }
    if ((g_now & (g_lack[NOX_BSLOT(b)] ? 0x3C : 0x1C)) == 4 && (k == NOX_B_CORE || k == NOX_B_LANDING || k == NOX_B_MINEHEAD)) {
        g_sand[NOX_BSLOT(b)]++;          /* scraped together round the main building: never quite out of the game */
    }
    if (g_now & 4) {
        if (k == NOX_B_GLASS || k == NOX_B_DRIVER || k == NOX_B_HAMMER) {
            if (b_chg[b] < 255) {
                b_chg[b]++;
            }
        } else if (k == NOX_B_PAD) {
            heal_beside(b);
        }
    }
}

void bld_tick(void)
{
    u8 b;
    for (b = g_now & 3; b < NOX_BLDS; b += 4) {
        if (b_kind[b] != NOX_NONE) {
            bld_act(b);
        }
    }
    /* only turrets have a range */
    for (b = 0; b < NOX_BLDS; b++) {
        if (b_wake[b] == g_now && b_kind[b] != NOX_NONE && !b_left[b] && nox_b_range[b_kind[b]]) {
            turret_act(b);
        }
    }
}

/* ---- gathering ---- */
u8 beside(u8 u, u8 b)
{
    u8 k = b_kind[b];
    return (u8)(u_x[u] + 1 - b_x[b]) <= (u8)(nox_b_w[k] + 1) && (u8)(u_y[u] + 1 - b_y[b]) <= (u8)(nox_b_h[k] + 1);
}

/* The finished building of this kind, one of the unit's own, that is nearest to it (the first one of its kind on a tie). */
static u8 nearest_home(u8 u, u8 kind)
{
    u8 b = NOX_USLOT(u) ? NOX_BPS : 0, end = g_btop[NOX_USLOT(u)], best = NOX_NONE, d, e, least = 0xFF;
    for (; b < end; b++) {
        if (b_kind[b] == kind && !b_left[b]) {
            d = far(u_x[u], b_x[b]);
            e = far(u_y[u], b_y[b]);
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

/* A mote delivers to the nearest own hive, or else to its core: the hive it came from may be gone. */
static u8 find_home(u8 u, u8 kind)
{
    u8 b = nearest_home(u, kind);
    return b == NOX_NONE && kind == NOX_B_HIVE ? nearest_home(u, NOX_B_CORE) : b;
}

static void walk(u8 u, u8 x, u8 y, u8 job)
{
    unit_goto(u, NOX_MOVE, x, y);
    u_job[u] = job;
    u_wake[u] = (u8)(g_now + 1);
}

/* The borer: loads sand from its own tile or one within 2, and sends it home. It stays where it stands; it does not dig in. */
static void borer(u8 u)
{
    u8 x = u_x[u], y = u_y[u], slot = NOX_USLOT(u);
    u16 t = NOX_TILE(x, y);
    if (u_job[u] == JOB_LOAD) {
        if (!m_amt[t] && sand_near(x, y, 1, 2, &x, &y)) {
            t = NOX_TILE(x, y);
        }
        if (m_amt[t]) {
            m_amt[t]--;
            g_sand[slot]++;
            if (GROUND(t) == NOX_G_DARK) {
                g_he4[slot]++;
            }
            if (!m_amt[t]) {
                m_ground[t] = (u8)((m_ground[t] & 0xF8) | NOX_G_DUST);
                event(NOX_EV_GROUND, 0, x, y);
            }
            u_wake[u] = (u8)(g_now + ai_dig(slot));
            return;
        }
        u_job[u] = JOB_NONE;
        u_wake[u] = (u8)(g_now + 60);
        return;
    }
    if (m_amt[t]) {
        u_job[u] = JOB_LOAD;
        u_wake[u] = (u8)(g_now + 60);
        return;
    }
    if (sand_near(x, y, 1, NOX_W / 2, &x, &y)) {
        walk(u, x, y, JOB_OUT);
        return;
    }
    u_wake[u] = (u8)(g_now + 100);
}

/* A collector with no step to take: the next part of its round. */
void job_act(u8 u)
{
    u8 k = u_kind[u], home = u_home[u], slot = NOX_USLOT(u), x = u_x[u], y = u_y[u], n, hk;
    u16 t = NOX_TILE(x, y);

    if (k == NOX_U_BORER) {
        borer(u);
        return;
    }
    hk = k == NOX_U_MOTE ? NOX_B_HIVE : NOX_B_REFINERY;
    if (home == NOX_NONE || b_kind[home] != hk || b_left[home]) {
        home = find_home(u, hk);
        u_home[u] = home;
        if (home == NOX_NONE) {
            u_wake[u] = (u8)(g_now + 50);
            return;
        }
    }
    if (u_job[u] == JOB_LOAD && m_amt[t] && u_load[u] < nox_u_carries[k]) {
        /* eight loads at a time, or what there is */
        n = (u8)(nox_u_carries[k] - u_load[u]);
        if (n > 8) {
            n = 8;
        }
        if (n > m_amt[t]) {
            n = m_amt[t];
        }
        u_load[u] = (u8)(u_load[u] + n);
        m_amt[t] = (u8)(m_amt[t] - n);
        if (GROUND(t) == NOX_G_DARK) {
            u_dark[u] = (u8)(u_dark[u] + n);
        }
        if (!m_amt[t]) {
            m_ground[t] = (u8)((m_ground[t] & 0xF8) | NOX_G_DUST);
            event(NOX_EV_GROUND, 0, x, y);
        }
        u_wake[u] = (u8)(g_now + n);
        return;
    }
    if (u_load[u] && beside(u, home)) {
        /* the hauler gives 8 sand a second, the mote all it has; a computer's level pays it in eighths (ai.c) */
        n = u_load[u] > 8 ? 8 : u_load[u];
        u_load[u] = (u8)(u_load[u] - n);
        g_sand[slot] += ai_pay(slot, n);
        if (n > u_dark[u]) {
            n = u_dark[u];
        }
        u_dark[u] = (u8)(u_dark[u] - n);
        g_he4[slot] += n;
        u_job[u] = JOB_UNLOAD;
        u_wake[u] = (u8)(g_now + 10);
        return;
    }
    if (u_load[u] >= nox_u_carries[k] || (u_load[u] && u_job[u] != JOB_OUT)) {
        if (u_load[u] < nox_u_carries[k] && sand_near(x, y, 1, 2, &x, &y)) {
            walk(u, x, y, JOB_OUT);
            return;
        }
        walk(u, b_x[home], b_y[home], JOB_HOME);
        return;
    }
    if (m_amt[t]) {
        u_job[u] = JOB_LOAD;
        u_wake[u] = (u8)(g_now + 2);
        return;
    }
    /* out to the field, to the nearest sand round it */
    x = b_fx[home];
    y = b_fy[home];
    if (x != NOX_NONE && (m_amt[NOX_TILE(x, y)] == 0 || m_occ[NOX_TILE(x, y)]) &&
        !sand_near(x, y, 1, 4, &x, &y)) {
        if (m_amt[NOX_TILE(b_fx[home], b_fy[home])] == 0) {
            /* this field is empty: the next one */
            x = b_fx[home];
            y = b_fy[home];
            if (sand_near(x, y, 5, NOX_W - 1, &x, &y)) {
                b_fx[home] = x;
                b_fy[home] = y;
            } else {
                b_fx[home] = NOX_NONE;
            }
        }
        u_wake[u] = (u8)(g_now + 15);
        return;
    }
    if (x == NOX_NONE) {
        if (u_load[u]) {
            walk(u, b_x[home], b_y[home], JOB_HOME);
        } else {
            u_wake[u] = (u8)(g_now + 100);
        }
        return;
    }
    walk(u, x, y, JOB_OUT);
}

/* ---- what a player does ---- */
nox_u8 nox_can_build(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    u8 w, h, i, j, g, b, slot, end, need;
    u16 t;
    if (kind >= NOX_NBLDS) {
        return 0;
    }
    slot = slot_of(nox_b_side[kind]);
    if (slot == NOX_NONE) {
        return 0;
    }
#ifdef NOX_MISSIONS
    if (!slot && !nox_may_build(kind)) {
        return 0;
    }
#endif
    need = nox_b_needs[kind];
    if (need != NOX_NONE && !c_bld[need]) {
        return 0;
    }
    w = nox_b_w[kind];
    h = nox_b_h[kind];
    if (x < 1 || y < 1 || x + w >= NOX_W || y + h >= NOX_W) {
        return 0;
    }
    t = NOX_TILE(x, y);
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            /* the ground type is bits 0..2; a mine (bit 3) on sand or dark ground does not make it buildable */
            g = m_ground[t + i];
            if (m_occ[t + i] || (g & SHUT_WALK) || (g & 7) == NOX_G_SAND || (g & 7) == NOX_G_DARK) {
                return 0;
            }
        }
        t += NOX_W;
    }
    if (nox_b_side[kind] == NOX_SIDE_QUORUM && kind != NOX_B_CORE) {
        return s_sig[NOX_CELL(x, y)] != 0;
    }
    b = slot ? NOX_BPS : 0;
    end = g_btop[slot];
    for (; b < end; b++) {
        if (b_kind[b] != NOX_NONE && (u8)(b_x[b] - x + NEAR_BASE) <= 2 * NEAR_BASE &&
            (u8)(b_y[b] - y + NEAR_BASE) <= 2 * NEAR_BASE) {
            return 1;
        }
    }
    return 0;
}

static u8 pay(u8 slot, u16 sand, u16 helium)
{
    helium <<= 2;
    if (g_sand[slot] < sand || g_he4[slot] < helium) {
        return 0;
    }
    g_sand[slot] -= sand;
    g_he4[slot] -= helium;
    return 1;
}

static nox_u8 build_at(nox_u8 kind, nox_u8 x, nox_u8 y);
static nox_u8 make_at(nox_u8 bld, nox_u8 kind);

/* NOX_DUMP: a build or a make that is done prints its tick (the rest are refused and print nothing; make returns 1 when queued) */
nox_u8 nox_build(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    nox_u8 r = build_at(kind, x, y);
#ifdef NOX_DUMP
    if (r != NOX_NONE) fprintf(stderr, "build tick %u kind %u x %u y %u\n", (unsigned)nox_ticks(), (unsigned)kind, (unsigned)x, (unsigned)y);
#endif
    return r;
}

nox_u8 nox_make(nox_u8 bld, nox_u8 kind)
{
    nox_u8 r = make_at(bld, kind);
#ifdef NOX_DUMP
    if (r) fprintf(stderr, "make tick %u bld %u kind %u\n", (unsigned)nox_ticks(), (unsigned)bld, (unsigned)kind);
#endif
    return r;
}

static nox_u8 build_at(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    u8 slot, b;
    if (kind >= NOX_NBLDS || !nox_can_build(kind, x, y)) {
        return NOX_NONE;
    }
    slot = slot_of(nox_b_side[kind]);
    if (g_nb[slot] == NOX_BPS || !pay(slot, nox_b_sand[kind], nox_b_helium[kind])) {
        return NOX_NONE;
    }
    b = bld_new(kind, x, y, (u8)((nox_b_seconds[kind] * 5) >> 1));
    return b;
}

u8 bld_put(u8 kind, u8 x, u8 y, u8 left)
{
    u8 w, h, i, j;
    if (kind >= NOX_NBLDS || slot_of(nox_b_side[kind]) == NOX_NONE) {
        return NOX_NONE;
    }
    w = nox_b_w[kind];
    h = nox_b_h[kind];
    if (x < 1 || y < 1 || x + w >= NOX_W || y + h >= NOX_W) {
        return NOX_NONE;
    }
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            u16 t = NOX_TILE(x + i, y + j);
            if (m_occ[t] || (m_ground[t] & SHUT_WALK)) {
                return NOX_NONE;
            }
            m_amt[t] = 0;
        }
    }
    return bld_new(kind, x, y, left);
}

nox_u8 nox_put_bld(nox_u8 kind, nox_u8 x, nox_u8 y) { return bld_put(kind, x, y, 0); }

/* A side with every unit number in use can take no unit: the order is refused before anything is paid. */
static u8 side_room(u8 kind)
{
    u8 slot = slot_of(nox_u_side[kind]), u, end;
    if (slot == NOX_NONE) {
        return 0;
    }
    u = slot ? NOX_UPS : 0;
    end = (u8)(u + NOX_UPS);
    for (; u != end; u++) {
        if (u_kind[u] == NOX_NONE) {
            return 1;
        }
    }
    return 0;
}

static nox_u8 make_at(nox_u8 bld, nox_u8 kind)
{
    u8 need;
    if (bld >= NOX_BLDS || kind >= NOX_NUNITS || b_kind[bld] == NOX_NONE || b_left[bld] ||
        nox_u_made_at[kind] != b_kind[bld] || !side_room(kind)) {
        return 0;
    }
#ifdef NOX_MISSIONS
    if (!NOX_BSLOT(bld) && !nox_may_make(kind)) {
        return 0;
    }
#endif
    need = nox_u_needs[kind];
    if ((need != NOX_NONE && !c_bld[need]) || b_qn[bld] == NOX_QUEUE || (b_qn[bld] && b_qk[bld] != kind)) {
        return 0;
    }
    if (!pay(NOX_BSLOT(bld), nox_u_sand[kind], nox_u_helium[kind])) {
        return 0;
    }
    if (!b_qn[bld]) {
        b_qk[bld] = kind;
        b_ql[bld] = (u8)((nox_u_seconds[kind] * 5) >> 1);
    }
    b_qn[bld]++;
    return 1;
}

void nox_field(nox_u8 bld, nox_u8 x, nox_u8 y)
{
    if (bld < NOX_BLDS && NOX_INNER(x, y)) {
        b_fx[bld] = x;
        b_fy[bld] = y;
    }
}

/* The Deep Hammer runs under the ground: 8 tiles straight north, south, east or west from a shaft, through x, y. */
NOX_LATE static u8 hammer(u8 slot, u8 x, u8 y)
{
    u8 b = slot ? NOX_BPS : 0, w, h, n, lo;
    for (; b < g_btop[slot]; b++) {
        if ((b_kind[b] == NOX_B_SHAFT || b_kind[b] == NOX_B_MINEHEAD) && !b_left[b]) {
            w = nox_b_w[b_kind[b]];
            h = nox_b_h[b_kind[b]];
            n = slot ? 0 : NOX_BPS;
            if ((u8)(y - b_y[b]) < h) {
                lo = x < b_x[b] ? (b_x[b] > 8 ? (u8)(b_x[b] - 8) : 0) : (u8)(b_x[b] + w);
                if ((u8)(x - lo) < 8) {
                    /* west of the shaft the line ends at the shaft, also where the map edge cut it short */
                    house_hit(n, (u8)(n + NOX_BPS), lo, y, x < b_x[b] ? (u8)(b_x[b] - lo) : 8, 1, HAMMER_DMG);
                    return 1;
                }
            } else if ((u8)(x - b_x[b]) < w) {
                lo = y < b_y[b] ? (b_y[b] > 8 ? (u8)(b_y[b] - 8) : 0) : (u8)(b_y[b] + h);
                if ((u8)(y - lo) < 8) {
                    /* north of the shaft the line ends at the shaft, also where the map edge cut it short */
                    house_hit(n, (u8)(n + NOX_BPS), x, lo, 1, y < b_y[b] ? (u8)(b_y[b] - lo) : 8, HAMMER_DMG);
                    return 1;
                }
            }
        }
    }
    return 0;
}

nox_u8 nox_fire(nox_u8 bld, nox_u8 x, nox_u8 y)
{
    u8 k, slot;
    if (bld >= NOX_BLDS || x < 1 || y < 1 || x >= NOX_W - 1 || y >= NOX_W - 1) {
        return 0;
    }
    k = b_kind[bld];
    slot = NOX_BSLOT(bld);
    if (k == NOX_B_GLASS && b_chg[bld] >= GLASS_CHG && !NOX_DARK(y) && !NOX_DARK(b_y[bld])) {
        b_ax[bld] = x;
        b_ay[bld] = y;
        b_aim[bld] = 10;                 /* 4 seconds */
    } else if (k == NOX_B_DRIVER && b_chg[bld] >= DRIVER_CHG && pay(slot, DRIVER_SAND, 0)) {
        area_hit(x, y, 2, 2, DRIVER_DMG);
    } else if (k != NOX_B_HAMMER || b_chg[bld] < HAMMER_CHG || !hammer(slot, x, y)) {
        return 0;
    }
    b_chg[bld] = 0;
    event(NOX_EV_BIG, k, x, y);
    return 1;
}
