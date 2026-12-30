/* Missions: see mission.h. */
#include "nox_int.h"
#include "mission.h"
#ifdef NOX_DUMP
#include <stdio.h>
#endif
#ifdef NOX_SAVE
#include "save.h"
#endif

#define HEAD 128

u8 g_mission;
u16 g_limit;
u8 g_tag[8];
u8 m_head[HEAD];                           /* not static: the C64 looks up its goal in it */
static u8 m_line[6];                         /* the next line of the timetable */
static u16 m_at;                             /* where the one after it lies */
static u16 m_due;                            /* the tick it is for */
static u8 m_new[8], m_n;                     /* units put since the last order */
static u8 m_held;
static u8 m_keep;                            /* 1 only while nox_mission calls nox_start: the head it loaded stays */
#ifdef NOX_SAVE
static u8 m_nr = NOX_NONE;                   /* the number the caller gave for this mission (save.h); not part of the war */
#endif

#ifdef NOX_MISSION_FAR
extern void nox_far(u8 *to, u16 at, u8 n);
#else
static const u8 *m_all;
static void nox_far(u8 *to, u16 at, u8 n)
{
    while (n) {
        *to++ = m_all[at++];
        n--;
    }
}
#endif

static u8 bit_of(u8 at, u8 n) { return (u8)(m_head[at + (n >> 3)] & (u8)(1 << (n & 7))); }

nox_u8 nox_may_build(nox_u8 kind) { return !g_mission || bit_of(10, kind); }
nox_u8 nox_may_make(nox_u8 kind) { return !g_mission || bit_of(13, kind); }

void mission_gone(u8 code)
{
    u8 i;
    for (i = 0; i < 8; i++) {
        if (g_tag[i] == code) {
            g_tag[i] = NOX_GONE;
        }
    }
}

static void next_line(void)
{
    nox_far(m_line, m_at, 6);
    m_at += 6;
    m_due += (u16)(m_line[0] * 10);
}

/* Distance as a square: the larger of the two. */
static u8 within(u8 x, u8 y, u8 r, u8 cx, u8 cy)
{
    return (u8)(x + r - cx) <= (u8)(r << 1) && (u8)(y + r - cy) <= (u8)(r << 1);
}

/* On the tile or the nearest free one, in squares outwards. */
static void put_near(u8 kind, u8 tag, u8 cx, u8 cy)
{
    u16 t = room_near(kind, cx, cy);
    u8 u = t ? nox_put_unit(kind, (u8)(t & (NOX_W - 1)), (u8)(t >> NOX_WS)) : NOX_NONE;
    if (u != NOX_NONE) {
        if (tag < 8) {
            g_tag[tag] = u;
        }
        if (m_n < 8) {
            m_new[m_n++] = u;
        }
    }
}

static void send(u8 u, u8 mode, u8 x, u8 y)
{
    if (u_kind[u] != NOX_NONE) {
        nox_order(u, nox_u_damage[u_kind[u]] ? mode : NOX_MOVE, x, y);
    }
}

static const u8 AWAY[5] = {0, 1, 255, 2, 254};

static void do_line(void)
{
    u8 op = m_line[1], a = m_line[2], b = m_line[3], x = m_line[4], y = m_line[5], i, h, row = 0, col = 0;
    switch (op) {
    case NOX_MO_UNIT:
        put_near(a, b, x, y);
        break;
    case NOX_MO_HOUSE:
    case NOX_MO_RAISE:
        for (i = 0; i < 25; i++) {           /* somebody may stand there: then beside it; no division (C64: 8-bit code) */
            h = bld_put(a, (u8)(x + AWAY[col]), (u8)(y + AWAY[row]),
                        (u8)(op == NOX_MO_RAISE ? (nox_b_seconds[a] * 5) >> 1 : 0));
            if (h != NOX_NONE) {
                if (b < 8) {
                    g_tag[b] = (u8)(h | NOX_BLD);
                }
                break;
            }
            if (++col == 5) {
                col = 0;
                row++;
            }
        }
        break;
    case NOX_MO_GO:
        for (i = 0; i < m_n; i++) {
            send(m_new[i], a, x, y);
        }
        m_n = 0;
        break;
    case NOX_MO_HUNT:
        for (i = 0; i < m_n; i++) {
            if (g_tag[a] < NOX_GONE) {
                nox_hit(m_new[i], g_tag[a]);
            }
        }
        m_n = 0;
        break;
    case NOX_MO_SAY:
        if (g_nev == NOX_EVENTS) {
            g_nev--;                         /* words are never lost */
        }
        event(NOX_EV_SAY, a, 0, 0);
        break;
    case NOX_MO_COMPUTER:
        g_ai[a & 1] = b;
        break;
    case NOX_MO_STONE:
        event(NOX_EV_BIG, NOX_B_DRIVER, x, y);
        area_hit((u8)(x - 1), (u8)(y - 1), 3, 3, a);
        break;
    case NOX_MO_DUST:
        for (i = 0; i < 4; i++) {
            m_ground[NOX_TILE(x + (i & 1), y + (i >> 1))] = NOX_G_DUST;
            m_amt[NOX_TILE(x + (i & 1), y + (i >> 1))] = 0;
            event(NOX_EV_GROUND, 0, (u8)(x + (i & 1)), (u8)(y + (i >> 1)));
        }
        way_changed();
        break;
    case NOX_MO_RICH:
        g_sand[a & 1] += (u16)(b * 10);
        g_he4[a & 1] += (u16)(x << 2);
        break;
    case NOX_MO_MARCH:
        for (i = NOX_UPS; i < g_utop[1]; i++) {
            if (u_kind[i] != NOX_NONE && nox_u_damage[u_kind[i]]) {
                send(i, a, x, y);
            }
        }
        break;
    default:
        break;
    }
}

static u8 some_near(u8 slot, u8 r, u8 x, u8 y)
{
    u8 u = slot ? NOX_UPS : 0, end = g_utop[slot];
    for (; u < end; u++) {
        if (u_kind[u] != NOX_NONE && within(u_x[u], u_y[u], r, x, y) && (slot || nox_u_damage[u_kind[u]])) {
            return 1;
        }
    }
    return 0;
}

static u8 is_true(const u8 *c)
{
    u8 a = c[1], b = c[2], i, n = 0, t;
    u16 v = (u16)(a | ((u16)b << 8));
    switch (c[0]) {
    case NOX_MC_TIME:
        return g_tick >= (u16)(v * 10);
    case NOX_MC_HELIUM:
        return (u16)(g_he4[0] >> 2) >= v;
    case NOX_MC_SAND:
        return g_sand[0] >= v;
    case NOX_MC_GONE:
    case NOX_MC_AT:
        for (i = 0; i < 8; i++) {
            if (!(a & (u8)(1 << i))) {
                continue;
            }
            t = g_tag[i];
            if (c[0] == NOX_MC_GONE ? t == NOX_GONE : t < NOX_BLD && within(u_x[t], u_y[t], 2, c[3], c[4])) {
                n++;
            }
        }
        return n >= b;
    case NOX_MC_NO_HOUSES:
        if (g_nb[a]) {
            return 0;
        }
        return a == 0 || m_head[20] == 0;    /* 20: the enemy's houses that the timetable still has */
    case NOX_MC_NO_FIGHTERS:
        i = a ? NOX_UPS : 0;
        for (; i < g_utop[a]; i++) {
            if (u_kind[i] != NOX_NONE && nox_u_damage[u_kind[i]]) {
                return 0;
            }
        }
        return 1;
    case NOX_MC_FREE:
        return !some_near(a, b, c[3], c[4]);
    case NOX_MC_STAND:
        return some_near(0, b, c[3], c[4]);
    case NOX_MC_HOUSES:
        return c_bld[a] >= b;
    case NOX_MC_UNITS:
        return c_unit[a] >= b;
    default:
        return 0;
    }
}

/* Each 0.8 seconds. */
void mission_tick(void)
{
    const u8 *c;
    u8 n = 6;
    while (n && m_line[1] != NOX_MO_END && g_tick >= m_due) {
        do_line();
        if ((m_line[1] == NOX_MO_HOUSE || m_line[1] == NOX_MO_RAISE) && nox_b_side[m_line[2]] != g_side[0]) {
            m_head[20]--;
        }
        next_line();
        n--;
    }
    if (!n) {
        return;                              /* more to come first */
    }
    for (c = m_head + m_head[17]; *c; c += 6) {
        if (is_true(c)) {
            g_won = g_side[1];
            return;
        }
    }
    for (c = m_head + m_head[16]; *c; c += 6) {
        if (!is_true(c)) {
            m_held = 0;
            return;
        }
    }
    if (++m_held >= m_head[9]) {
        g_won = g_side[0];
    }
}

/* Clears all mission state, so a war does not depend on the last mission. */
void mission_reset(void)
{
    u8 i;
    if (!m_keep) {
        for (i = 0; i < HEAD; i++) {
            m_head[i] = 0;
        }
    }
    for (i = 0; i < 6; i++) {
        m_line[i] = 0;
    }
    for (i = 0; i < 8; i++) {
        g_tag[i] = NOX_NONE;                 /* the tags of a mission are not the next war's (mission_gone writes them in every war) */
    }
    for (i = 0; i < 8; i++) {
        m_new[i] = 0;
    }
    m_at = 0;
    m_due = 0;
    m_n = 0;
    m_held = 0;
}

NOX_COLD nox_u8 nox_mission(const nox_u8 *m, const nox_u8 *map, nox_u16 seed)
{
    u8 i;
#ifdef NOX_DUMP
    fprintf(stderr, "mission seed %u\n", (unsigned)seed);
#endif
#ifdef NOX_SAVE
    m_nr = NOX_NONE;                         /* the caller gives the number again: save.h */
#endif
#ifdef NOX_MISSION_FAR
    (void)m;
#else
    m_all = m;
#endif
    nox_far(m_head, 0, HEAD);
    m_keep = 1;                              /* nox_start must not clear the head that was just read */
    i = nox_start(map, m_head[0], m_head[1], m_head[3], seed);
    m_keep = 0;
    if (i) {
        return i;
    }
    g_mission = 1;
    g_third = (u8)(m_head[2] & NOX_MF_THIRD);
    g_sand[0] = (u16)(m_head[4] * 10);
    g_he4[0] = (u16)(m_head[5] << 4);
    g_sand[1] = (u16)(m_head[6] * 10);
    g_he4[1] = (u16)(m_head[7] << 4);
    g_limit = (u16)(m_head[8] << 3);
    m_at = (u16)(m_head[18] | ((u16)m_head[19] << 8));
    next_line();
    while (m_line[1] != NOX_MO_END && !m_due) {      /* what stands at the start; its words wait for the first look */
        if (m_line[1] == NOX_MO_SAY) {
            break;
        }
        do_line();
        if (m_line[1] == NOX_MO_HOUSE && nox_b_side[m_line[2]] != g_side[0]) {
            m_head[20]--;
        }
        next_line();
    }
    if (m_head[2] & NOX_MF_COMPUTER) {
        nox_computer(1);
    }
    return 0;
}

/* The goal of the war, for a view that draws it: the place of the first "at" win line, or the thing of the first "gone" win line
 * that slot 0 has seen (a unit or house named there; fog counts as seen once). Sets *x, *y to the tile and returns the radius in
 * tiles (2); returns 0 and leaves *x, *y alone when there is no goal to show. Not called by the rules: a build that does not call
 * it does not carry it. */
nox_u8 nox_goal(nox_u8 *x, nox_u8 *y)
{
    const u8 *c;
    u8 i, t, gx, gy;
    if (!g_mission) {
        return 0;
    }
    for (c = m_head + m_head[16]; *c; c += 6) {
        if (c[0] == NOX_MC_AT) {
            *x = c[3];
            *y = c[4];
            return 2;
        }
        if (c[0] != NOX_MC_GONE) {
            continue;
        }
        for (i = 0; i < 8; i++) {
            t = g_tag[i];
            if (!(c[1] & (u8)(1 << i)) || t == NOX_NONE || t == NOX_GONE) {
                continue;
            }
            if (t & NOX_BLD) {
                t &= 0x7F;
                gx = b_x[t];
                gy = b_y[t];
            } else {
                gx = u_x[t];
                gy = u_y[t];
            }
            if (see_ever(0, NOX_CELL(gx, gy))) {
                *x = gx;
                *y = gy;
                return 2;
            }
        }
    }
    return 0;
}

u16 mission_sum(void)
{
    u8 i, s = m_held;
    for (i = 0; i < 8; i++) {
        s = (u8)((s << 1) + (s >> 7) + g_tag[i]);
    }
    return (u16)(m_at + ((u16)s << 8));
}

#if defined(NOX_SAVE) || defined(NOX_SAVE_FIELDS)
/* The war's variables of a mission, in the order of the file. See save.c. */
STATE_BEGIN(mission_state)
    SV8(g_mission) SV16(g_limit) SV8(g_tag) SV8(m_head) SV8(m_line) SV16(m_at) SV16(m_due)
    SV8(m_new) SV8(m_n) SV8(m_held)
STATE_END
#endif

#ifdef NOX_SAVE

nox_u8 mission_nr(void)
{
    return m_nr;
}

void nox_save_mission(nox_u8 nr, const nox_u8 *m)
{
    m_nr = nr;
#ifdef NOX_MISSION_FAR
    (void)m;
#else
    m_all = m;
#endif
}
#endif
