/* The state, the start, the tick, orders and the checksum. */
#include "nox_int.h"
#ifdef NOX_MISSIONS
#include "mission.h"
#endif
#ifdef NOX_DUMP
#include <stdio.h>
#endif

u8 u_kind[NOX_UNITS], u_x[NOX_UNITS], u_y[NOX_UNITS], u_dir[NOX_UNITS], u_hp[NOX_UNITS];
u8 u_mode[NOX_UNITS], u_wake[NOX_UNITS], u_tgt[NOX_UNITS], u_kills[NOX_UNITS], u_load[NOX_UNITS];
u8 u_cell[NOX_UNITS], u_tx[NOX_UNITS], u_ty[NOX_UNITS], u_shot[NOX_UNITS], u_prey[NOX_UNITS];
u8 u_stuck[NOX_UNITS], u_way[NOX_UNITS], u_job[NOX_UNITS], u_dark[NOX_UNITS], u_home[NOX_UNITS];

u8 b_kind[NOX_BLDS], b_x[NOX_BLDS], b_y[NOX_BLDS], b_hp[NOX_BLDS], b_left[NOX_BLDS];
u8 b_qn[NOX_BLDS], b_qk[NOX_BLDS], b_ql[NOX_BLDS], b_chg[NOX_BLDS], b_qo[NOX_BLDS];
u8 b_fx[NOX_BLDS], b_fy[NOX_BLDS], b_dx[NOX_BLDS], b_dy[NOX_BLDS], b_tgt[NOX_BLDS], b_wake[NOX_BLDS];
u8 b_ax[NOX_BLDS], b_ay[NOX_BLDS], b_aim[NOX_BLDS];

u8 m_ground[NOX_TILES], m_occ[NOX_TILES], m_amt[NOX_TILES];
u8 s_fog[2][256], s_sig[256];

u8 c_unit[NOX_NUNITS], c_bld[NOX_NBLDS];
u16 g_sand[2], g_he4[2], g_tick, g_rng;
u8 g_made[2], g_used[2], g_side[2], g_front, g_nev, g_ev[NOX_EVENTS][4];
u8 g_nb[2], g_now, g_seeks, g_busy, g_power, g_lack[2], g_ai[2], g_utop[2], g_btop[2];
u8 g_alarm[2], g_alx[2], g_aly[2], g_help[2], g_hx[2], g_hy[2];
static u8 g_sun;
u8 g_won, g_live, g_third;

const int D8[8] = {1, NOX_W + 1, NOX_W, NOX_W - 1, -1, -NOX_W - 1, -NOX_W, -NOX_W + 1};
const u8 SQ[12] = {0, 1, 4, 9, 16, 25, 36, 49, 64, 81, 100, 121};
const u8 R2[12] = {0, 2, 6, 12, 20, 30, 42, 56, 72, 90, 110, 132};

/* The sizes the shapes of the program lean on: a build that breaks one does not compile. */
typedef char size_u8[sizeof(nox_u8) == 1 ? 1 : -1];
typedef char size_u16[sizeof(nox_u16) == 2 ? 1 : -1];
typedef char size_units[NOX_UNITS <= 126 && NOX_BLDS <= 126 ? 1 : -1];

void event(u8 what, u8 a, u8 b, u8 c)
{
    u8 *e;
    if (g_nev < NOX_EVENTS) {
        e = g_ev[g_nev];
        e[0] = what;
        e[1] = a;
        e[2] = b;
        e[3] = c;
        g_nev++;
    }
}

u8 random8(void)
{
    g_rng ^= (u16)(g_rng << 7);
    g_rng ^= (u16)(g_rng >> 9);
    g_rng ^= (u16)(g_rng << 8);
    return (u8)g_rng;
}

u8 slot_of(u8 side)
{
    return side == g_side[0] ? 0 : side == g_side[1] || g_third ? 1 : NOX_NONE;
}

u8 far(u8 a, u8 b) { return a > b ? (u8)(a - b) : (u8)(b - a); }

u8 steps(u8 u, u8 x, u8 y)
{
    x = far(u_x[u], x);
    y = far(u_y[u], y);
    return x > y ? x : y;
}

u16 room_near(u8 kind, u8 cx, u8 cy)
{
    u8 r, x, y, shut = nox_u_move[kind] == NOX_MOVE_HOVER ? SHUT_AIR : SHUT_WALK;
    u16 t;
    for (r = 0; r < 7; r++) {
        for (y = (u8)(cy - r); y != (u8)(cy + r + 1); y++) {
            for (x = (u8)(cx - r); x != (u8)(cx + r + 1); x++) {
                if (x >= NOX_W || y >= NOX_W || (x != (u8)(cx - r) && x != (u8)(cx + r) && y != (u8)(cy - r) && y != (u8)(cy + r))) {
                    continue;
                }
                t = NOX_TILE(x, y);
                if (!m_occ[t] && !(m_ground[t] & shut)) {
                    return t;
                }
            }
        }
    }
    return 0;
}

void unit_stand(u8 u, u8 x, u8 y)
{
    u8 k = u_kind[u];
    u_x[u] = u_tx[u] = x;
    u_y[u] = u_ty[u] = y;
    u_mode[u] = NOX_STOP;
    u_wake[u] = (u8)(g_now + 1 + (u & 7));
    u_job[u] = JOB_NONE;
    u_stuck[u] = 0;
    u_way[u] = NOX_NONE;
    u_dark[u] = 0;
    u_cell[u] = NOX_CELL(x, y);
    m_occ[NOX_TILE(x, y)] = (u8)(u + 1);
    see_mark(NOX_USLOT(u), u_cell[u], nox_u_sight[k], y);
    event(NOX_EV_BORN, u, x, y);
}

/* A new unit on a free tile. NOX_NONE when the side has no number left. */
u8 unit_new(u8 kind, u8 x, u8 y)
{
    u8 slot = slot_of(nox_u_side[kind]);
    return slot == NOX_NONE ? NOX_NONE : unit_put(slot, kind, x, y);
}

u8 unit_put(u8 slot, u8 kind, u8 x, u8 y)
{
    u8 u, end;
    u = slot ? NOX_UPS : 0;
    end = (u8)(u + NOX_UPS);
    while (u_kind[u] != NOX_NONE) {
        u++;
        if (u == end) {
            return NOX_NONE;
        }
    }
    u_kind[u] = kind;
    u_dir[u] = 2;
    u_hp[u] = nox_u_hp[kind];
    u_shot[u] = g_now;
    u_tgt[u] = NOX_NONE;
    u_prey[u] = NOX_NONE;
    u_kills[u] = 0;
    u_load[u] = 0;
    u_home[u] = NOX_NONE;
    c_unit[kind]++;
    if (u >= g_utop[slot]) {
        g_utop[slot] = (u8)(u + 1);
    }
    unit_stand(u, x, y);
    if (kind == NOX_U_RELAY) {
        sig_disc(u_cell[u], SIG_CELLS(6), 1);
    }
    return u;
}

/* A unit leaves the map (dead, or gone home). */
void unit_gone(u8 u)
{
    u8 kind = u_kind[u], j, end;
    if (kind == NOX_U_MOLE || kind == NOX_U_HOPPER) {
        /* whoever rides with it dies with it, here and now: its number may be given to a new unit this same tick */
        for (j = NOX_USLOT(u) ? NOX_UPS : 0, end = (u8)(j + NOX_UPS); j < end; j++) {
            if (u_kind[j] != NOX_NONE && u_job[j] == JOB_RIDE && u_home[j] == u) {
                event(NOX_EV_DIE, u_kind[j], u_x[j], u_y[j]);
                unit_gone(j);
            }
        }
    }
    if (u_mode[u] < NOX_UNDER) {
        m_occ[NOX_TILE(u_x[u], u_y[u])] = 0;
    }
    if (kind == NOX_U_RELAY) {
        sig_disc(u_cell[u], SIG_CELLS(6), 0xFF);
    }
    c_unit[kind]--;
    u_kind[u] = NOX_NONE;
#ifdef NOX_MISSIONS
    mission_gone(u);
#endif
}

NOX_COLD nox_u8 nox_start(const nox_u8 *map, nox_u8 side_a, nox_u8 side_b, nox_u8 front, nox_u16 seed)
{
    u16 t = 0, i;
    u8 x, y, g;
    if (side_a > 2 || side_b > 2 || side_a == side_b || front >= NOX_SUN_LOOP) {
        return 1;
    }
    for (y = 0; y < NOX_W; y++) {
        for (x = 0; x < NOX_W; x++) {
            g = nox_letter_ground[map[((u16)(y >> 1) << (NOX_WS - 1)) | (x >> 1)]];
            if (g == 255) {
                return 2;
            }
            m_amt[t] = 0;
            m_occ[t] = 0;
            if (g == NOX_G_SAND || g == NOX_G_DARK) {
                m_amt[t] = NOX_LOADS;
            } else if (g == NOX_G_BOULDER) {
                g |= SHUT_AIR | SHUT_WALK;
            } else if (g == NOX_G_RIM) {
                g |= SHUT_WALK;
            }
            if (x == 0 || y == 0 || x == NOX_W - 1 || y == NOX_W - 1) {
                g |= SHUT_AIR | SHUT_WALK;
                m_amt[t] = 0;
            }
            m_ground[t] = g;
            t++;
        }
    }
    for (i = 0; i < 256; i++) {
        s_fog[0][i] = 0;
        s_fog[1][i] = 0;
        s_sig[i] = 0;
    }
    for (x = 0; x < NOX_UNITS; x++) {
        u_kind[x] = NOX_NONE;
        u_x[x] = u_y[x] = u_dir[x] = u_hp[x] = u_mode[x] = u_wake[x] = u_tgt[x] = u_kills[x] = 0;
        u_load[x] = u_cell[x] = u_tx[x] = u_ty[x] = u_shot[x] = u_prey[x] = u_stuck[x] = 0;
        u_way[x] = u_job[x] = u_dark[x] = u_home[x] = 0;
    }
    for (x = 0; x < NOX_BLDS; x++) {
        b_kind[x] = NOX_NONE;
        b_x[x] = b_y[x] = b_hp[x] = b_left[x] = b_qn[x] = b_qk[x] = b_ql[x] = b_chg[x] = b_qo[x] = 0;
        b_fx[x] = b_fy[x] = b_dx[x] = b_dy[x] = b_tgt[x] = b_wake[x] = b_ax[x] = b_ay[x] = b_aim[x] = 0;
    }
    for (x = 0; x < NOX_NUNITS; x++) {
        c_unit[x] = 0;
    }
    for (x = 0; x < NOX_NBLDS; x++) {
        c_bld[x] = 0;
    }
    g_side[0] = side_a;
    g_side[1] = side_b;
    for (x = 0; x < 2; x++) {
        g_sand[x] = NOX_START_SAND;
        g_he4[x] = NOX_START_HELIUM * 4;
        g_made[x] = g_used[x] = g_nb[x] = g_lack[x] = g_ai[x] = g_alarm[x] = g_alx[x] = g_aly[x] = g_help[x] = 0;
        g_hx[x] = g_hy[x] = 0;
        g_utop[x] = x ? NOX_UPS : 0;
        g_btop[x] = x ? NOX_BPS : 0;
    }
    g_tick = 0;
    g_now = 0;
    g_sun = 0;
    g_front = front;
    g_rng = seed ? seed : 1;
    g_won = NOX_NONE;
    g_live = 0;
    g_third = 0;
#ifdef NOX_MISSIONS
    g_mission = 0;
    g_limit = 0;                             /* a free war after a mission has no clock */
    for (i = 0; i < 8; i++) {
        g_tag[i] = NOX_NONE;                 /* the tags of a mission are not the next war's (mission_gone writes them in every war) */
    }
    mission_reset();                         /* the timetable and head of the last mission are not the next war's */
#endif
    g_power = 1;
    g_nev = 0;
    g_seeks = 0;                             /* scratch of the tick, but in the sum: a war must not begin with the last one's */
    g_busy = 0;
    way_reset();
    ai_reset();
    return 0;
}

NOX_HIGH static void units_of(u8 slot)
{
    u8 u = slot ? NOX_UPS : 0, end = g_utop[slot], now = g_now;
    u8 left = ACTS;
    g_seeks = SEEKS;
    for (; u < end; u++) {
        if (u_wake[u] == now && u_kind[u] != NOX_NONE) {
            if (left) {
                left--;
                unit_act(u);
            } else {
                u_wake[u] = (u8)(now + 1);   /* too much at once: a tick later */
            }
        }
    }
    g_busy = (u8)(g_busy + ACTS - left);
}

nox_u16 nox_ticks(void) { return g_tick; }
nox_u8 nox_winner(void) { return g_won; }

/* NOX_DUMP (core/test/trace.py only): every tick prints its checksum and winner, every order its tick, so two programs can be compared */
#ifdef NOX_DUMP
static void tick_body(void);
void nox_tick(void)
{
    tick_body();
    fprintf(stderr, "tick %u sum %04x won %u\n", (unsigned)g_tick, (unsigned)nox_checksum(), (unsigned)g_won);
}
static void tick_body(void)
#else
void nox_tick(void)
#endif
{
    u8 first;
    if (g_won != NOX_NONE) {
        return;
    }
    g_tick++;
    g_now = (u8)g_tick;
    g_nev = 0;
    if (g_help[0]) {
        g_help[0]--;
    }
    if (g_help[1]) {
        g_help[1]--;
    }
    if (++g_sun == NOX_SUN_TILE_TICKS) {
        g_sun = 0;
        if (++g_front == NOX_SUN_LOOP) {
            g_front = 0;
        }
        g_power = 1;
    }
    MARK(0);
    bld_tick();
    if (g_power) {
        power_count();
    }
    MARK(1);
    /* neither side is always first */
    g_busy = 0;
    first = (u8)(g_now & 1);
    units_of(first);
    units_of((u8)(first ^ 1));
    MARK(2);
    see_tick();
    MARK(3);
    way_tick();
    MARK(4);
    if ((g_now & 7) == 3 && g_ai[(g_now >> 3) & 1]) {
        ai_tick((u8)((g_now >> 3) & 1));
    }
    MARK(5);
#ifdef NOX_MISSIONS
    if (g_mission) {
        if ((g_now & 7) == 5) {
            mission_tick();
        }
        return;
    }
#endif
    if (g_nb[0] && g_nb[1]) {
        g_live = 1;
    } else if (g_live) {
        g_won = g_nb[0] ? g_side[0] : g_side[1];
        if (!g_nb[0] && !g_nb[1]) {
            g_won = NOX_DRAW;
        }
    }
}

void nox_computer(nox_u8 slot) { g_ai[slot & 1] = 1; }

#ifdef NOX_LINK
/* A slot gives up (the other side wins), or both agree on a draw (NOX_NONE, 0xFF). Nothing once the war is over. */
void nox_end(nox_u8 slot)
{
    if (g_won != NOX_NONE) {
        return;
    }
    if (slot == NOX_NONE) {
        g_won = NOX_DRAW;
    } else if (slot < 2) {
        g_won = g_side[slot ^ 1];
    }
}
#endif

nox_u8 nox_put_unit(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    u16 t;
    if (kind >= NOX_NUNITS || x >= NOX_W || y >= NOX_W) {
        return NOX_NONE;
    }
    t = NOX_TILE(x, y);
    if (m_occ[t] || (m_ground[t] & (nox_u_move[kind] == NOX_MOVE_HOVER ? SHUT_AIR : SHUT_WALK))) {
        return NOX_NONE;
    }
    return unit_new(kind, x, y);
}

void nox_order(nox_u8 unit, nox_u8 order, nox_u8 x, nox_u8 y)
{
#ifdef NOX_DUMP
    fprintf(stderr, "order tick %u unit %u order %u x %u y %u\n", (unsigned)g_tick, (unsigned)unit, (unsigned)order, (unsigned)x, (unsigned)y);
#endif
    /* the goal is on the wall (nothing can stand or drive there) unless the order is a stop: refused */
    if (unit >= NOX_UNITS || u_kind[unit] == NOX_NONE || u_mode[unit] >= NOX_UNDER || order > NOX_ATTACK) {
        return;
    }
    if (order != NOX_STOP && !NOX_INNER(x, y)) {
        return;
    }
    u_prey[unit] = NOX_NONE;
    u_job[unit] = JOB_NONE;
    if (order == NOX_STOP) {
        u_mode[unit] = NOX_STOP;
        return;
    }
    unit_send(unit, order, x, y);
}

void nox_hit(nox_u8 unit, nox_u8 target)
{
#ifdef NOX_DUMP
    fprintf(stderr, "hit tick %u unit %u target %u\n", (unsigned)g_tick, (unsigned)unit, (unsigned)target);
#endif
    if (unit < NOX_UNITS && u_kind[unit] != NOX_NONE && u_mode[unit] < NOX_UNDER && nox_u_damage[u_kind[unit]] &&
        (target & NOX_BLD ? (u8)(target & 0x7F) < NOX_BLDS && b_kind[target & 0x7F] != NOX_NONE :
                            target < NOX_UNITS && u_kind[target] != NOX_NONE)) {
        unit_goto(unit, NOX_ATTACK, u_x[unit], u_y[unit]);
        u_prey[unit] = target;
    }
}

/* ---- checksum: two sums of 8 bits (Fletcher) over all that is state ---- */
static u8 ck1, ck2;

static void ck(const u8 *p, u16 n)
{
    u8 a = ck1, b = ck2;
    while (n) {
        a = (u8)(a + *p++);
        b = (u8)(b + a);
        n--;
    }
    ck1 = a;
    ck2 = b;
}

static void ck16(u16 v)
{
    u8 b[2];
    b[0] = (u8)v;
    b[1] = (u8)(v >> 8);
    ck(b, 2);
}

nox_u16 nox_checksum(void)
{
    ck1 = 1;
    ck2 = 0;
    ck(u_kind, NOX_UNITS); ck(u_x, NOX_UNITS); ck(u_y, NOX_UNITS); ck(u_dir, NOX_UNITS);
    ck(u_hp, NOX_UNITS); ck(u_mode, NOX_UNITS); ck(u_wake, NOX_UNITS); ck(u_tgt, NOX_UNITS);
    ck(u_kills, NOX_UNITS); ck(u_load, NOX_UNITS); ck(u_tx, NOX_UNITS); ck(u_ty, NOX_UNITS);
    ck(u_shot, NOX_UNITS); ck(u_prey, NOX_UNITS); ck(u_stuck, NOX_UNITS); ck(u_way, NOX_UNITS);
    ck(u_job, NOX_UNITS); ck(u_dark, NOX_UNITS); ck(u_home, NOX_UNITS);
    ck(b_kind, NOX_BLDS); ck(b_x, NOX_BLDS); ck(b_y, NOX_BLDS); ck(b_hp, NOX_BLDS);
    ck(b_left, NOX_BLDS); ck(b_qn, NOX_BLDS); ck(b_qk, NOX_BLDS); ck(b_ql, NOX_BLDS); ck(b_qo, NOX_BLDS);
    ck(b_chg, NOX_BLDS); ck(b_fx, NOX_BLDS); ck(b_fy, NOX_BLDS); ck(b_tgt, NOX_BLDS);
    ck(b_wake, NOX_BLDS); ck(b_aim, NOX_BLDS);
    ck(m_ground, NOX_TILES); ck(m_occ, NOX_TILES); ck(m_amt, NOX_TILES);
    ck(s_fog[0], 512); ck(s_sig, 256);
    ck16(g_sand[0]); ck16(g_sand[1]); ck16(g_he4[0]); ck16(g_he4[1]);
    ck16(g_tick); ck16(g_rng);
    ck(&g_front, 1); ck(&g_won, 1);
    ck(g_help, 2); ck(g_hx, 2); ck(g_hy, 2); ck(g_alarm, 2); ck(g_alx, 2); ck(g_aly, 2); ck(g_ai, 2);
#ifdef NOX_MISSIONS
    if (g_mission) {
        ck16(mission_sum());
    }
#endif
    return (u16)(((u16)ck2 << 8) | ck1);
}

#if defined(NOX_SAVE) || defined(NOX_SAVE_FIELDS)
/* Every variable of the war that is not a table: see save.c. The order is the file's order: do not change it. */
STATE_BEGIN(nox_state)
    SV8(u_kind) SV8(u_x) SV8(u_y) SV8(u_dir) SV8(u_hp) SV8(u_mode) SV8(u_wake)
    SV8(u_tgt) SV8(u_kills) SV8(u_load) SV8(u_cell) SV8(u_tx) SV8(u_ty) SV8(u_shot)
    SV8(u_prey) SV8(u_stuck) SV8(u_way) SV8(u_job) SV8(u_dark) SV8(u_home)
    SV8(b_kind) SV8(b_x) SV8(b_y) SV8(b_hp) SV8(b_left) SV8(b_qn) SV8(b_qk) SV8(b_ql) SV8(b_qo)
    SV8(b_chg) SV8(b_fx) SV8(b_fy) SV8(b_dx) SV8(b_dy) SV8(b_tgt) SV8(b_wake) SV8(b_ax)
    SV8(b_ay) SV8(b_aim)
    SV8(m_ground) SV8(m_occ) SV8(m_amt)
    SV8(s_fog) SV8(s_sig)
    SV8(c_unit) SV8(c_bld)
    SV16(g_sand) SV16(g_he4) SV16(g_tick) SV16(g_rng)
    SV8(g_made) SV8(g_used) SV8(g_side) SV8(g_front) SV8(g_nev) SV8(g_ev)
    SV8(g_nb) SV8(g_now) SV8(g_seeks) SV8(g_busy) SV8(g_power) SV8(g_lack) SV8(g_ai)
    SV8(g_utop) SV8(g_btop) SV8(g_alarm) SV8(g_alx) SV8(g_aly) SV8(g_help) SV8(g_hx)
    SV8(g_hy) SV8(g_sun) SV8(g_won) SV8(g_live) SV8(g_third)
STATE_END
#endif
