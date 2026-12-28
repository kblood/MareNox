/* Fighting: targets (seeks budgeted per tick), shots with reload, minimum range,
 * the damage table, the bonuses (swarm, veterans, shadow and signal for the
 * Quorum), turrets, deaths, crew, flat area hits (glass, driver), healing (mender,
 * veterans) and the crew's sand. C89, no library. */
#include "nox_int.h"

#define TGT_NONE NOX_NONE

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

static int imax(int a, int b)
{
    return a > b ? a : b;
}

/* The tile of a target (unit or building centre); 0 when it is gone. */
static nox_u8 target_pos(nox_u8 tgt, int *tx, int *ty)
{
    nox_u8 b;

    if (tgt == TGT_NONE) {
        return 0;
    }
    if (tgt < TGT_BLD) {
        if (tgt >= NOX_MAX_UNITS || u_kind[tgt] == NOX_NONE) {
            return 0;
        }
        *tx = u_x[tgt];
        *ty = u_y[tgt];
        return 1;
    }
    b = (nox_u8)(tgt & 0x7F);
    if (b >= NOX_MAX_BLDS || b_kind[b] == NOX_NONE) {
        return 0;
    }
    *tx = b_x[b] + nox_b_w[b_kind[b]] / 2;
    *ty = b_y[b] + nox_b_h[b_kind[b]] / 2;
    return 1;
}

static nox_u8 target_slot(nox_u8 tgt)
{
    if (tgt < TGT_BLD) {
        return u_slot[tgt];
    }
    return b_slot[tgt & 0x7F];
}

/* 1 when the tile is seen now by the slot. */
static nox_u8 seen(nox_u8 slot, int x, int y)
{
    return (nox_u8)((s_vis[slot][y][x >> 3] >> (x & 7)) & 1);
}

/* 1 when a target of the other side is still there, seen, and in reach. */
static nox_u8 tgt_ok(nox_u8 slot, int x, int y, int rng, int minr, nox_u8 tgt)
{
    int tx, ty, d;

    if (!target_pos(tgt, &tx, &ty) || target_slot(tgt) == slot) {
        return 0;
    }
    if (!seen(slot, tx, ty)) {
        return 0;
    }
    d = imax(iabs(x - tx), iabs(y - ty));
    return d <= rng && d >= minr;
}

/* The nearest target in reach that the slot sees: units first on a tie. */
static nox_u8 find_target(nox_u8 slot, int x, int y, int rng, int minr)
{
    nox_u8 j, b, best = TGT_NONE;
    int tx, ty, d, bestd = 1000;

    for (j = 0; j < NOX_MAX_UNITS; j++) {
        if (u_kind[j] == NOX_NONE || u_slot[j] == slot) {
            continue;
        }
        tx = u_x[j];
        ty = u_y[j];
        d = imax(iabs(x - tx), iabs(y - ty));
        if (d <= rng && d >= minr && d < bestd && seen(slot, tx, ty)) {
            bestd = d;
            best = j;
        }
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE || b_slot[b] == slot) {
            continue;
        }
        target_pos(TGT_BLD | b, &tx, &ty);
        d = imax(iabs(x - tx), iabs(y - ty));
        if (d <= rng && d >= minr && d < bestd && seen(slot, tx, ty)) {
            bestd = d;
            best = TGT_BLD | b;
        }
    }
    return best;
}

/* Swarm: +10 % for each other fighting Quorum unit within 2 tiles, at most +30 %. */
static nox_u8 swarm_pct(nox_u8 u)
{
    int dx, dy, x = u_x[u], y = u_y[u], xx, yy;
    nox_u8 occ, j, n = 0;

    for (dy = -2; dy <= 2; dy++) {
        for (dx = -2; dx <= 2; dx++) {
            xx = x + dx;
            yy = y + dy;
            if (xx < 0 || yy < 0 || xx >= NOX_W || yy >= NOX_H || (dx == 0 && dy == 0)) {
                continue;
            }
            occ = m_occ[TILE(xx, yy)];
            if (occ == 0 || (occ & 0x80)) {
                continue;
            }
            j = (nox_u8)(occ - 1);
            if (u_kind[j] != NOX_NONE && u_slot[j] == u_slot[u] &&
                nox_u_side[u_kind[j]] == NOX_SIDE_QUORUM && u_tgt[j] != TGT_NONE) {
                n++;
            }
        }
    }
    if (n > 3) {
        n = 3;
    }
    return (nox_u8)(n * 10);
}

/* base + base * pct / 100, rounded down, at least 1; pct is one of the bonuses used. */
static nox_u8 with_pct(nox_u8 base, nox_u8 pct)
{
    int add = 0, r;

    switch (pct) {
    case 10:
        add = base / 10;
        break;
    case 15:
        add = (base * 3) / 20;
        break;
    case 20:
        add = base / 5;
        break;
    case 30:
        add = (base * 3) / 10;
        break;
    default:
        add = 0;
        break;
    }
    r = base + add;
    if (r < 1) {
        r = 1;
    }
    if (r > 255) {
        r = 255;
    }
    return (nox_u8)r;
}

/* Reload of a unit's shot: in the shadow a Quorum unit fires at 3/4 of its reload,
 * outside its signal at 3/2 (rounded up). */
static nox_u8 unit_reload(nox_u8 u)
{
    nox_u8 kind = u_kind[u];
    int r = nox_u_reload[kind];

    if (nox_u_side[kind] == NOX_SIDE_QUORUM) {
        if (in_shadow_row(u_y[u])) {
            r = (r * 3) / 4;
            if (r < 1) {
                r = 1;
            }
        }
        if (!in_signal(u_slot[u], u_x[u], u_y[u])) {
            r = (r * 3 + 1) / 2;
        }
    }
    return (nox_u8)r;
}

/* Damage to a target, a unit (killer: its number or NOX_NONE) or a building. */
static void hurt(nox_u8 tgt, nox_u8 dmg, nox_u8 killer)
{
    nox_u8 b;

    if (tgt < TGT_BLD) {
        if (u_hp[tgt] <= dmg) {
            kill_unit(tgt, killer);
        } else {
            u_hp[tgt] = (nox_u8)(u_hp[tgt] - dmg);
        }
        return;
    }
    b = (nox_u8)(tgt & 0x7F);
    if (b_hp[b] <= dmg) {
        kill_bld(b);
    } else {
        b_hp[b] = (nox_u8)(b_hp[b] - dmg);
    }
}

static void unit_fire(nox_u8 u, nox_u8 tgt)
{
    nox_u8 kind = u_kind[u], trole, base, pct = 0, eff;

    trole = (tgt < TGT_BLD) ? nox_u_role[u_kind[tgt]] : NOX_ROLE_BUILDING;
    base = nox_dmg[kind * NOX_NROLES + trole];
    if (nox_u_side[kind] == NOX_SIDE_QUORUM) {
        pct = swarm_pct(u);
    } else if (nox_u_side[kind] == NOX_SIDE_MANDATE && u_kills[u] >= 2) {
        pct = 15;
    }
    eff = with_pct(base, pct);
    u_rel[u] = unit_reload(u);
    hurt(tgt, eff, u);
}

static void unit_fight(nox_u8 u)
{
    nox_u8 kind = u_kind[u], slot = u_slot[u], tgt, minr;
    int x, y, rng;

    if (u_rel[u] > 0) {
        u_rel[u]--;
    }
    if (nox_u_damage[kind] == 0 || nox_u_range[kind] == 0) {
        return;
    }
    x = u_x[u];
    y = u_y[u];
    rng = nox_u_range[kind];
    /* long units cannot hit what is nearer than 2 tiles */
    minr = (nox_u_role[kind] == NOX_ROLE_LONG) ? 2 : 0;
    tgt = u_tgt[u];
    if (tgt != TGT_NONE && !tgt_ok(slot, x, y, rng, minr, tgt)) {
        tgt = TGT_NONE;
        u_tgt[u] = TGT_NONE;
    }
    if (tgt == TGT_NONE) {
        if (u_seek[u] > 0) {
            u_seek[u]--;
            return;
        }
        if (g_seeks == 0 || u_rel[u] != 0) {
            return;
        }
        g_seeks--;
        tgt = find_target(slot, x, y, rng, minr);
        u_tgt[u] = tgt;
        if (tgt == TGT_NONE) {
            u_seek[u] = NOX_SEEK_WAIT;
            return;
        }
    }
    if (u_rel[u] != 0) {
        return;
    }
    unit_fire(u, tgt);
}

/* A turret (a building with range and damage) fires at what it sees in reach. */
static void turret_fight(nox_u8 b)
{
    nox_u8 kind = b_kind[b], slot = b_slot[b], tgt, trole, eff, minr = 0;
    int x, y, rng;

    if (b_rel[b] > 0) {
        b_rel[b]--;
    }
    if (!(b_flags[b] & BF_DONE) || nox_b_damage[kind] == 0 || nox_b_range[kind] == 0) {
        return;
    }
    x = b_x[b] + nox_b_w[kind] / 2;
    y = b_y[b] + nox_b_h[kind] / 2;
    rng = nox_b_range[kind];
    tgt = b_tgt[b];
    if (tgt != TGT_NONE && !tgt_ok(slot, x, y, rng, minr, tgt)) {
        tgt = TGT_NONE;
        b_tgt[b] = TGT_NONE;
    }
    if (tgt == TGT_NONE) {
        if (b_seek[b] > 0) {
            b_seek[b]--;
            return;
        }
        if (g_seeks == 0 || b_rel[b] != 0) {
            return;
        }
        g_seeks--;
        tgt = find_target(slot, x, y, rng, minr);
        b_tgt[b] = tgt;
        if (tgt == TGT_NONE) {
            b_seek[b] = NOX_SEEK_WAIT;
            return;
        }
    }
    if (b_rel[b] != 0) {
        return;
    }
    trole = (tgt < TGT_BLD) ? nox_u_role[u_kind[tgt]] : NOX_ROLE_BUILDING;
    eff = nox_dmg[(NOX_NUNITS + kind) * NOX_NROLES + trole];
    if (eff < 1) {
        eff = 1;
    }
    b_rel[b] = (nox_u8)(nox_b_reload[kind] * (g_lack[slot] ? 2 : 1));
    hurt(tgt, eff, NOX_NONE);
}

void fight_tick(void)
{
    nox_u8 u, b;

    g_seeks = NOX_SEEK_PER_TICK;
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE) {
            unit_fight(u);
        }
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] != NOX_NONE) {
            turret_fight(b);
        }
    }
}

/* ---- deaths ---- */
void kill_unit(nox_u8 j, nox_u8 killer)
{
    nox_u8 kind = u_kind[j], slot = u_slot[j];
    nox_u16 t;
    int ox = 0, oy = 0;

    if (kind == NOX_NONE) {
        return;
    }
    t = TILE(u_x[j], u_y[j]);
    if (m_occ[t] == (nox_u8)(j + 1)) {
        m_occ[t] = 0;
    }
    dirty_add(t);
    if (killer != NOX_NONE && killer < NOX_MAX_UNITS && u_kind[killer] != NOX_NONE &&
        u_kills[killer] < 255) {
        u_kills[killer]++;
    }
    u_kind[j] = NOX_NONE;
    u_flags[j] = 0;
    u_tgt[j] = TGT_NONE;
    u_job[j] = JOB_NONE;
    u_carry[j] = 0;
    g_sig_dirty = 1;
    /* a Mandate vehicle leaves its crew: a trooper with a third of the health, and
     * half the vehicle's sand to give back at a landing or bay */
    if (nox_u_side[kind] == NOX_SIDE_MANDATE &&
        (kind == NOX_U_HAULER || kind == NOX_U_BULWARK || kind == NOX_U_PETREL ||
         kind == NOX_U_MENDER || kind == NOX_U_HOPPER)) {
        if (ring_free(NOX_MOVE_LEGS, u_x[j], u_y[j], 1, 1, 0, 2, &ox, &oy)) {
            nox_u8 c = unit_make(NOX_U_TROOPER, slot, (nox_u8)ox, (nox_u8)oy);
            if (c != NOX_NONE) {
                u_hp[c] = (nox_u8)(nox_u_hp[NOX_U_TROOPER] / 3);
                u_carry[c] = (nox_u8)(nox_u_sand[kind] / 2);
                u_home[c] = NOX_NONE;
            }
        }
    }
}

void kill_bld(nox_u8 b)
{
    nox_u8 kind = b_kind[b], slot = b_slot[b], i, j, u, w, h, home;
    nox_u16 t;

    if (kind == NOX_NONE) {
        return;
    }
    w = nox_b_w[kind];
    h = nox_b_h[kind];
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            t = TILE(b_x[b] + i, b_y[b] + j);
            if (m_occ[t] == (nox_u8)(0x80 | b)) {
                m_occ[t] = 0;
            }
            /* rubble: ground for walkers; no building goes on it */
            if (ground_at(t) != NOX_G_BOULDER) {
                set_ground(t, NOX_G_RIM);
            }
            dirty_add(t);
        }
    }
    g_nb[slot]--;
    b_kind[b] = NOX_NONE;
    b_flags[b] = 0;
    b_qn[b] = 0;
    b_pn[b] = 0;
    b_pl[b] = 0;
    b_bt[b] = 0;
    b_tgt[b] = TGT_NONE;
    b_seek[b] = 0;
    b_fx[b] = NOX_NONE;
    b_fy[b] = NOX_NONE;
    g_sig_dirty = 1;
    /* collectors go to another building of their kind, or stop */
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE && u_home[u] == b) {
            home = find_done(kind, slot);
            u_home[u] = home;
        }
    }
}

/* Flat damage on a rectangle: units standing in it, buildings touching it. */
void area_hit(int x0, int y0, int w, int h, nox_u8 dmg)
{
    nox_u8 j, b;
    int bx, by, bw, bh;

    for (j = 0; j < NOX_MAX_UNITS; j++) {
        if (u_kind[j] != NOX_NONE && u_x[j] >= x0 && u_x[j] < x0 + w &&
            u_y[j] >= y0 && u_y[j] < y0 + h) {
            hurt(j, dmg, NOX_NONE);
        }
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) {
            continue;
        }
        bx = b_x[b];
        by = b_y[b];
        bw = nox_b_w[b_kind[b]];
        bh = nox_b_h[b_kind[b]];
        if (bx < x0 + w && bx + bw > x0 && by < y0 + h && by + bh > y0) {
            hurt(TGT_BLD | b, dmg, NOX_NONE);
        }
    }
}

/* ---- healing and crew, every tick ---- */
/* The mender gives 4 hp to the hurt own unit next to it that has the least. */
static void mend(nox_u8 u)
{
    int dx, dy, xx, yy, x = u_x[u], y = u_y[u];
    nox_u8 occ, j, best = TGT_NONE, slot = u_slot[u];

    for (dy = -1; dy <= 1; dy++) {
        for (dx = -1; dx <= 1; dx++) {
            xx = x + dx;
            yy = y + dy;
            if ((dx == 0 && dy == 0) || xx < 0 || yy < 0 || xx >= NOX_W || yy >= NOX_H) {
                continue;
            }
            occ = m_occ[TILE(xx, yy)];
            if (occ == 0 || (occ & 0x80)) {
                continue;
            }
            j = (nox_u8)(occ - 1);
            if (u_slot[j] != slot || u_hp[j] >= nox_u_hp[u_kind[j]]) {
                continue;
            }
            if (best == TGT_NONE || u_hp[j] < u_hp[best]) {
                best = j;
            }
        }
    }
    if (best != TGT_NONE) {
        j = (nox_u8)(u_hp[best] + 4);
        if (j > nox_u_hp[u_kind[best]]) {
            j = nox_u_hp[u_kind[best]];
        }
        u_hp[best] = j;
    }
}

/* A crew next to an own landing or bay gives its sand back. */
static void deposit(nox_u8 u)
{
    int dx, dy, xx, yy, x = u_x[u], y = u_y[u];
    nox_u8 occ, b, slot = u_slot[u];

    for (dy = -1; dy <= 1; dy++) {
        for (dx = -1; dx <= 1; dx++) {
            xx = x + dx;
            yy = y + dy;
            if ((dx == 0 && dy == 0) || xx < 0 || yy < 0 || xx >= NOX_W || yy >= NOX_H) {
                continue;
            }
            occ = m_occ[TILE(xx, yy)];
            if (!(occ & 0x80)) {
                continue;
            }
            b = (nox_u8)(occ & 0x7F);
            if (b_kind[b] != NOX_NONE && b_slot[b] == slot && (b_flags[b] & BF_DONE) &&
                (b_kind[b] == NOX_B_LANDING || b_kind[b] == NOX_B_BAY)) {
                g_sand[slot] = (nox_u16)(g_sand[slot] + u_carry[u]);
                u_carry[u] = 0;
                return;
            }
        }
    }
}

void heal_tick(void)
{
    nox_u8 u, kind;

    for (u = 0; u < NOX_MAX_UNITS; u++) {
        kind = u_kind[u];
        if (kind == NOX_NONE) {
            continue;
        }
        if (kind == NOX_U_MENDER) {
            if (u_aux[u] > 0) {
                u_aux[u]--;
            } else {
                u_aux[u] = NOX_MEND_EVERY;
                mend(u);
            }
        } else if (nox_u_side[kind] == NOX_SIDE_MANDATE && u_kills[u] >= 5) {
            /* veterans heal 1 hp every 20 ticks */
            if (u_aux[u] > 0) {
                u_aux[u]--;
            } else {
                u_aux[u] = NOX_VET_EVERY;
                if (u_hp[u] < nox_u_hp[kind]) {
                    u_hp[u]++;
                }
            }
        }
        if (u_carry[u] > 0) {
            deposit(u);
        }
    }
}
