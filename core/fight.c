/* What a unit does when its time has come: shoot, walk, work or look about. Turrets, wounds, deaths. */
#include "nox_int.h"

/* steps outside a stretch of w tiles that begins at a */
static u8 off(u8 x, u8 a, u8 w)
{
    if (x < a) {
        return (u8)(a - x);
    }
    a = (u8)(a + w - 1);
    return x > a ? (u8)(x - a) : 0;
}

/* Square of the distance from x, y to a target, 255 when it is gone or too far to matter. */
static u8 dist(u8 x, u8 y, u8 tg)
{
    u8 dx, dy, k;
    if (tg & NOX_BLD) {
        tg &= 0x7F;
        k = b_kind[tg];
        if (k == NOX_NONE) {
            return 255;
        }
        dx = off(x, b_x[tg], nox_b_w[k]);
        dy = off(y, b_y[tg], nox_b_h[k]);
    } else {
        if (u_kind[tg] == NOX_NONE || u_mode[tg] == NOX_UNDER) {
            return 255;
        }
        dx = far(x, u_x[tg]);
        dy = far(y, u_y[tg]);
    }
    if (dx > 10 || dy > 10) {
        return 255;
    }
    return (u8)(SQ[dx] + SQ[dy]);
}

static u8 seen(u8 slot, u8 tg)
{
    if (tg & NOX_BLD) {
        tg &= 0x7F;
        return s_fog[slot][NOX_CELL(b_x[tg], b_y[tg])] > 1;
    }
    return s_fog[slot][u_cell[tg]] > 1;
}

/* It has been seen, or it moved or shot. */
static void found(u8 u)
{
    if (u_kind[u] >= NOX_U_RIDER) {
        u_dark[u] = 0;
    }
}

/* The next machine or man of the enemy from number j on, within r tiles. */
NOX_LATE static u8 next_near(u8 u, u8 j, u8 r)
{
    u8 end = g_utop[NOX_USLOT(u) ^ 1];
    for (; j < end; j++) {
        if (u_kind[j] != NOX_NONE && u_mode[j] != NOX_UNDER && steps(j, u_x[u], u_y[u]) <= r) {
            return j;
        }
    }
    return NOX_NONE;
}

/* A watcher finds who hides. */
NOX_LATE static void watch(u8 u)
{
    u8 j = NOX_USLOT(u) ? 0 : NOX_UPS;
    while ((j = next_near(u, j, 5)) != NOX_NONE) {
        found(j++);
    }
}

/* A free unit number on this side? */
static u8 room_in(u8 slot)
{
    u8 u = slot ? NOX_UPS : 0, end = (u8)(u + NOX_UPS);
    for (; u < end; u++) {
        if (u_kind[u] == NOX_NONE) {
            return 1;
        }
    }
    return 0;
}

/* The whisper talks to a machine that is more than half broken: after 40 ticks beside it, it is ours. */
NOX_LATE static void whisper(u8 u)
{
    u8 j = NOX_USLOT(u) ? 0 : NOX_UPS, n, k, x, y, hp;
    while ((j = next_near(u, j, 3)) != NOX_NONE) {
        k = u_kind[j];
        hp = u_hp[j];
        if (k != NOX_U_TROOPER && u_mode[j] != NOX_FLY && hp < (nox_u_hp[k] >> 1)) {
            break;
        }
        j++;
    }
    if (j != u_tgt[u]) {
        u_tgt[u] = j;
        u_stuck[u] = 0;
    }
    if (j == NOX_NONE) {
        return;
    }
    found(u);
    event(NOX_EV_SHOT, u, j, 0);
    if (u_stuck[u] < 6) {
        u_stuck[u]++;
    }
    if (u_stuck[u] == 6) {
        n = NOX_USLOT(u);
        if (!room_in(n)) {
            return;                      /* no number left for it: the machine is not taken, and nothing is paid */
        }
        g_sand[n] += u_load[j];
        x = u_x[j];
        y = u_y[j];
        unit_gone(j);
        n = unit_put(n, k, x, y);
        if (n != NOX_NONE) {
            u_hp[n] = hp;
        }
        u_tgt[u] = NOX_NONE;
    }
}

/* A trooper or an ox beside the boulder it was sent to: one blow. The seventh of a trooper breaks it, the first of an ox. */
NOX_LATE static u8 blow(u8 u)
{
    u8 x = u_tx[u], y = u_ty[u];
    u16 t = NOX_TILE(x, y);
    if (GROUND(t) != NOX_G_BOULDER || steps(u, x, y) > 1 || (u8)(x - 1) >= NOX_W - 2 || (u8)(y - 1) >= NOX_W - 2) {
        return 0;
    }
    u_wake[u] = (u8)(g_now + 6);
    event(NOX_EV_BLOW, u, x, y);
    m_ground[t] = (u8)(m_ground[t] + 8);
    if (u_kind[u] == NOX_U_OX || (m_ground[t] & 0x38) == 0x38) {
        m_ground[t] = NOX_G_SAND;
        m_amt[t] = 30;
        way_changed();
        event(NOX_EV_GROUND, 0, x, y);
    }
    return 1;
}

/* It drove on a mine. */
static void on_mine(u8 u)
{
    u8 x = u_x[u], y = u_y[u], k = u_kind[u];
    u16 t = NOX_TILE(x, y);
    if ((m_ground[t] & NOX_MINE) && nox_u_move[k] != NOX_MOVE_HOVER && nox_u_side[k] != NOX_SIDE_REMNANT) {
        m_ground[t] ^= NOX_MINE;
        event(NOX_EV_MINE, u, x, y);
        event(NOX_EV_GROUND, 0, x, y);
        hurt(u, MINE_DMG, NOX_NONE);
    }
}

/* The nearest enemy within r2 (a square), not nearer than least. Units before buildings. */
static u8 look(u8 slot, u8 x, u8 y, u8 r, u8 r2, u8 least)
{
    u8 best = NOX_NONE, j, end, d, dx, k;
    const u8 *fog = s_fog[slot];
    r2++;
    j = slot ? 0 : NOX_UPS;
    end = g_utop[slot ^ 1];
    for (; j < end; j++) {
        d = u_x[j];
        dx = d > x ? (u8)(d - x) : (u8)(x - d);
        if (dx > r) {
            continue;
        }
        d = u_y[j];
        d = d > y ? (u8)(d - y) : (u8)(y - d);
        if (d > r) {
            continue;
        }
        d = (u8)(SQ[d] + SQ[dx]);
        if (d < r2 && d >= least && u_kind[j] != NOX_NONE && fog[u_cell[j]] > 1 && u_mode[j] != NOX_UNDER &&
            (d <= 6 || !NOX_HIDDEN(j))) {
            r2 = d;
            best = j;
        }
    }
    if (best != NOX_NONE) {
        found(best);
        return best;
    }
    j = slot ? 0 : NOX_BPS;
    end = g_btop[slot ^ 1];
    for (; j < end; j++) {
        k = b_kind[j];
        if (k == NOX_NONE) {
            continue;
        }
        dx = off(x, b_x[j], nox_b_w[k]);
        if (dx > r) {
            continue;
        }
        d = off(y, b_y[j], nox_b_h[k]);
        if (d > r) {
            continue;
        }
        d = (u8)(SQ[d] + SQ[dx]);
        if (d < r2 && seen(slot, (u8)(j | NOX_BLD))) {
            r2 = d;
            best = (u8)(j | NOX_BLD);
        }
    }
    return best;
}

/* How many of three other Quorum fighters stand within a tile or two and have a target. */
static u8 swarm(u8 u)
{
    u16 t = NOX_TILE(u_x[u], u_y[u]);
    u8 k, o, n = 0, tx = NOX_USLOT(u);
    for (k = 0; k < 8; k++) {
        o = m_occ[t + D8[k]];
        if (o && !(o & NOX_BLD)) {
            o--;
            if (NOX_USLOT(o) == tx && u_tgt[o] != NOX_NONE) {
                if (++n == 3) {
                    break;
                }
            }
        }
    }
    return n;
}

static u8 plus(u8 v, u8 add)
{
    v = (u8)(v + add);
    return v < add ? 255 : v;
}

static u8 role_of(u8 tg)
{
    return tg & NOX_BLD ? NOX_ROLE_BUILDING : nox_u_role[u_kind[tg]];
}

static void unit_shoot(u8 u, u8 tg)
{
    u8 k = u_kind[u], dmg, tenth, wait, n;
    dmg = nox_dmg[(u8)(k * 6 + role_of(tg))];
    wait = nox_u_reload[k];
    if (k <= NOX_U_RELAY) {
        tenth = (u8)(((u16)dmg * 13) >> 7);
        for (n = swarm(u); n; n--) {
            dmg = plus(dmg, tenth);
        }
        if (NOX_DARK(u_y[u])) {
            wait = (u8)(wait - (wait >> 2));
        }
        if (!s_sig[u_cell[u]]) {
            wait = (u8)(wait + (wait >> 1));
        }
    } else if (k <= NOX_U_HOPPER) {
        if (u_kills[u] >= 2) {
            dmg = plus(dmg, (u8)(((u16)dmg * 19) >> 7));
        }
    } else if (k >= NOX_U_RIDER) {
        if (NOX_HIDDEN(u)) {
            dmg = plus(dmg, (u8)(dmg >> 1));    /* out of hiding */
        }
        u_dark[u] = 0;
    }
    u_shot[u] = (u8)(g_now + wait);
    event(NOX_EV_SHOT, u, tg, 0);
    hurt(tg, dmg, u);
}

/* The mender: 4 hp to the worst hurt friend beside it. */
static void mend(u8 u)
{
    u16 t = NOX_TILE(u_x[u], u_y[u]);
    u8 k, o, most, best = NOX_NONE, low = 255;
    for (k = 0; k < 8; k++) {
        o = m_occ[t + D8[k]];
        if (o && !(o & NOX_BLD)) {
            o--;
            if (NOX_USLOT(o) == NOX_USLOT(u) && u_hp[o] < low && u_hp[o] < nox_u_hp[u_kind[o]]) {
                low = u_hp[o];
                best = o;
            }
        }
    }
    if (best != NOX_NONE) {
        most = nox_u_hp[u_kind[best]];
        low = (u8)(low + 4);
        u_hp[best] = low > most ? most : low;
        event(NOX_EV_SHOT, u, best, 0);
    }
}

/* A crew without its vehicle stands beside a landing or a bay: the sand is given back. */
static void crew_home(u8 u)
{
    u8 b;
    for (b = NOX_USLOT(u) ? NOX_BPS : 0; b < g_btop[NOX_USLOT(u)]; b++) {
        if ((b_kind[b] == NOX_B_LANDING || b_kind[b] == NOX_B_BAY) && !b_left[b] && beside(u, b)) {
            g_sand[NOX_USLOT(u)] += u_load[u];
            u_load[u] = 0;
            return;
        }
    }
}

void unit_act(u8 u)
{
    u8 k = u_kind[u], tg, r, w, least, d;

    if (u_mode[u] >= NOX_UNDER) {
        unit_away(u);
        return;
    }
    if (k == NOX_U_HOPPER && u_dark[u]) {
        /* its rest counts down whether it fights, walks or stands: a landed hopper with a target in reach too */
        u_dark[u] = c_bld[NOX_B_PAD] && u_dark[u] > 3 ? (u8)(u_dark[u] - 3) : (u8)(u_dark[u] - 1);
    }
    if (nox_u_damage[k]) {
        r = nox_u_range[k];
        least = nox_u_role[k] == NOX_ROLE_LONG ? 4 : 0;
        tg = u_prey[u];
        if (tg != NOX_NONE) {
            /* told to get this one: follow it until it is in reach */
            d = (tg & NOX_BLD) ? b_kind[tg & 0x7F] : u_kind[tg];
            if (d == NOX_NONE) {
                u_prey[u] = NOX_NONE;
                u_mode[u] = NOX_STOP;
                tg = NOX_NONE;
            } else {
                if (tg & NOX_BLD) {
                    u_tx[u] = b_x[tg & 0x7F];
                    u_ty[u] = b_y[tg & 0x7F];
                } else {
                    u_tx[u] = u_x[tg];
                    u_ty[u] = u_y[tg];
                }
            }
        } else {
            tg = u_tgt[u];
        }
        if (tg != NOX_NONE) {
            d = dist(u_x[u], u_y[u], tg);
            if (d > R2[r] || (d < least && !(tg & NOX_BLD)) || !seen(NOX_USLOT(u), tg)) {
                tg = NOX_NONE;
            }
        }
        if (tg == NOX_NONE && g_seeks) {
            g_seeks--;
            tg = look(NOX_USLOT(u), u_x[u], u_y[u], r, R2[r], least);
        }
        u_tgt[u] = tg;
        w = (u8)(u_shot[u] - g_now);
        if (w == 0 || w > 127) {
            w = 0;
            u_shot[u] = g_now;
        }
        if (tg != NOX_NONE) {
            if (w == 0) {
                unit_shoot(u, tg);
                w = (u8)(u_shot[u] - g_now);
            }
            if (u_mode[u] != NOX_MOVE) {
                u_wake[u] = (u8)(g_now + w);
                return;
            }
        }
    } else if (k == NOX_U_MENDER && u_mode[u] == NOX_STOP) {
        mend(u);
        u_wake[u] = (u8)(g_now + 10);
        return;
    } else if (k == NOX_U_WATCHER) {
        watch(u);
    }
    if (u_job[u] == JOB_HOME && u_home[u] != NOX_NONE && b_kind[u_home[u]] != NOX_NONE && beside(u, u_home[u])) {
        u_mode[u] = NOX_STOP;
    }
    if (u_mode[u] != NOX_STOP) {
        if (!(u_mode[u] == NOX_ATTACK && (k == NOX_U_TROOPER || k == NOX_U_OX) && blow(u)) && !unit_leaves(u)) {
            unit_step(u);
            on_mine(u);
        }
        return;
    }
    if (nox_u_role[k] == NOX_ROLE_COLLECTOR) {
        job_act(u);
        return;
    }
    if (k == NOX_U_TROOPER && u_load[u]) {
        crew_home(u);
    }
    d = NOX_USLOT(u);
    if (k >= NOX_U_RIDER) {
        if (u_dark[u] < 4) {
            u_dark[u]++;
        }
        if (k == NOX_U_WHISPER) {
            whisper(u);
        } else if (k == NOX_U_RIDER && g_ai[d] && !random8()) {
            unit_send(u, NOX_MOVE, u_x[u], u_y[u]);      /* the computer mines the ground its riders stand on */
        }
    }
    /* somebody near is under fire: go and help */
    if (g_help[d] && nox_u_damage[k] && far(u_x[u], g_hx[d]) <= HELP_NEAR && far(u_y[u], g_hy[d]) <= HELP_NEAR) {
        unit_goto(u, NOX_ATTACK, g_hx[d], g_hy[d]);
        return;
    }
    u_wake[u] = (u8)(g_now + IDLE);
}

void turret_act(u8 b)
{
    u8 k = b_kind[b], slot = NOX_BSLOT(b), tg = b_tgt[b], r = nox_b_range[k], w, d;
    if (tg != NOX_NONE) {
        d = dist(b_x[b], b_y[b], tg);
        if (d > R2[r] || !seen(slot, tg)) {
            tg = NOX_NONE;
        }
    }
    if (tg == NOX_NONE) {
        tg = look(slot, b_x[b], b_y[b], r, R2[r], 0);
    }
    b_tgt[b] = tg;
    if (tg == NOX_NONE) {
        b_wake[b] = (u8)(g_now + IDLE);
        return;
    }
    w = nox_b_reload[k];
    if (g_lack[slot]) {
        w = (u8)(w << 1);
    }
    b_wake[b] = (u8)(g_now + w);
    event(NOX_EV_SHOT, (u8)(b | NOX_BLD), tg, 0);
    hurt(tg, nox_dmg[(u8)((NOX_NUNITS + k) * 6 + role_of(tg))], (u8)(b | NOX_BLD));
}

static void unit_dies(u8 u)
{
    u8 k = u_kind[u], x = u_x[u], y = u_y[u], c;
    u16 t;
    event(NOX_EV_DIE, k, x, y);
    unit_gone(u);
    if (nox_u_side[k] == NOX_SIDE_MANDATE && k != NOX_U_TROOPER) {
        /* the crew gets out, with half the price in its pockets */
        t = room_near(NOX_U_TROOPER, x, y);
        c = t ? unit_new(NOX_U_TROOPER, (u8)(t & (NOX_W - 1)), (u8)(t >> NOX_WS)) : NOX_NONE;
        if (c != NOX_NONE) {
            u_hp[c] = 15;
            u_load[c] = (u8)(nox_u_sand[k] >> 1);
        }
    }
}

/* by: the unit or building code that did it, NOX_NONE for the sky. */
void hurt(u8 target, u8 dmg, u8 by)
{
    u8 b = target & 0x7F, slot = target & NOX_BLD ? NOX_BSLOT(b) : NOX_USLOT(b);
    if (by < NOX_BLD) {
        g_help[slot] = HELP_TICKS;
        g_hx[slot] = u_x[by];
        g_hy[slot] = u_y[by];
    }
    if (target & NOX_BLD) {
        if (by < NOX_BLD) {
            g_alarm[slot] = 1;
            g_alx[slot] = u_x[by];
            g_aly[slot] = u_y[by];
        }
        if (b_hp[b] > dmg) {
            b_hp[b] = (u8)(b_hp[b] - dmg);
            return;
        }
        bld_gone(b);
    } else {
        if (u_hp[target] > dmg) {
            u_hp[target] = (u8)(u_hp[target] - dmg);
            found(target);
            /* hit from out of its reach: it goes for the one who did it */
            if (by < NOX_BLD && u_mode[target] == NOX_STOP && u_tgt[target] == NOX_NONE &&
                nox_u_damage[u_kind[target]]) {
                unit_goto(target, NOX_ATTACK, u_x[by], u_y[by]);
            }
            return;
        }
        unit_dies(target);
    }
    if (by < NOX_BLD && u_kills[by] < 255) {
        u_kills[by]++;
    }
}

/* All buildings in a rectangle, from number j to end. */
NOX_LATE void house_hit(u8 j, u8 end, u8 x, u8 y, u8 w, u8 h, u8 dmg)
{
    u8 k;
    for (; j < end; j++) {
        k = b_kind[j];
        if (k != NOX_NONE && b_x[j] < x + w && b_x[j] + nox_b_w[k] > x && b_y[j] < y + h &&
            b_y[j] + nox_b_h[k] > y) {
            hurt((u8)(j | NOX_BLD), dmg, NOX_NONE);
        }
    }
}

/* The big weapons: everything in a rectangle, whoever it belongs to. */
NOX_HIGH void area_hit(u8 x, u8 y, u8 w, u8 h, u8 dmg)
{
    u8 j;
    for (j = 0; j < NOX_UNITS; j++) {
        if (u_kind[j] != NOX_NONE && u_mode[j] != NOX_UNDER && !off(u_x[j], x, w) && !off(u_y[j], y, h)) {
            hurt(j, dmg, NOX_NONE);
        }
    }
    house_hit(0, NOX_BLDS, x, y, w, h, dmg);
}
