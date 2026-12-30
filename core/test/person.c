/* A made-up person plays slot 0 of the rules core, the computer plays slot 1 at a level. The person uses the core's orders only
 * (nox_build, nox_make, nox_order); it reads its own things, its sand, helium and power, and of the enemy only what the fog shows:
 * a thing of the enemy counts as seen when its cell is fresh in the fog. It sees the sand of ground the fog has shown. It gives one order at a time:
 * one look every 6 to 14 s (beginner), 3 to 8 s (ordinary) or 1.5 to 4 s (good), drawn for each game from its seed (persona). Nothing of the
 * computer's counts or start is read.
 *
 *   person KIND LEVEL MAP SIDE_P SIDE_C SEED LIMIT
 *   person mission KIND LEVEL NR SEED LIMIT [TRACE]: a mission (NOX_MISSIONS build), its goal from its rules; TRACE ticks a line.
 *   KIND 0 beginner, 1 ordinary, 2 good. LEVEL 0 easy, 1 normal, 2 hard (the computer). MAP 0..7 as in game.c. Sides 0 Quorum,
 *   1 Mandate, 2 Remnant. SEED 1: the person's main building top left, 2: bottom right. LIMIT: ticks.
 * Prints: kind level map side_p side_c seed win|lose|none ticks checksum found: the tick it first saw an enemy building, -1 none. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../nox.h"
#include "../maps/maps.h"
#ifdef NOX_MISSIONS
#include "../mission.h"
#include "../missions.h"
#endif
#ifdef NOX_REC
#include "rec_person.h"                     /* the orders go through link_do and are written down: a recording (tools/war_file.py record) */
#endif

#define BEG 0
#define ORD 1
#define GOOD 2
#define NB 8                                /* the most buildings in a panel, with the end mark */
#define END NOX_NONE
#define GLASS_READY 225                    /* the Burning Glass is charged: GLASS_CHG in nox_int.h, 180 s */
#define EXTRA_SAND 400                      /* sand a beginner sits on before it builds another house */
#ifndef GOOD_COUNTER
#define GOOD_COUNTER 1
#endif
#ifndef THR_GOOD
#define THR_GOOD -1                         /* the fighters a good sends at a threat: -1 any, NOX_STOP idle ones */
#endif
#ifndef STALE
#define STALE 1200                          /* ticks without a group going out, then a group of 4 goes */
#endif
/* fighters a person has before the houses are finished: the ordinary 4, the good 6 (it defends its base sooner) */
static const int EARLY_OF[3] = {4, 4, 6};
#ifndef EXTRA_HOME_SAND
#define EXTRA_HOME_SAND 300
#endif
#ifndef COLL_ORD
#define COLL_ORD 3                          /* collectors the ordinary keeps */
#endif
#ifndef COLL_GOOD
#define COLL_GOOD 4                         /* collectors the good keeps for each house that gathers */
#endif
#ifdef NOX_MISSIONS
#ifndef MCOLL_B
#define MCOLL_B 3
#endif
#ifndef MCOLL_O
#define MCOLL_O 5
#endif
#ifndef MCOLL_G
#define MCOLL_G 6
#endif
/* collectors a person keeps in a mission: the beginner, the ordinary, the good */
static const int MCOLL[3] = {MCOLL_B, MCOLL_O, MCOLL_G};
#endif
#define NEAR_HOME 8                         /* tiles: an enemy this near the main building is a threat */

/* the person of a game is drawn from its seed (persona): ticks between two looks, by kind (beginner 6 to 14 s, ordinary 3 to 8,
 * good 1.5 to 4) */
static const int LOOK_LO[3] = {60, 30, 15}, LOOK_HI[3] = {140, 80, 40};
#ifndef GROUP_GOOD
#define GROUP_GOOD 10
#endif
static const int GROUP[3] = {6, 10, GROUP_GOOD};    /* fighters that go out together */

/* The panel of each side, top down: the buildings a person can put up. */
static const nox_u8 PANEL_B[3][NB] = {
    {NOX_B_MAST, NOX_B_PETALS, NOX_B_HIVE, NOX_B_FOUNDRY, NOX_B_THORN, NOX_B_LATTICE, NOX_B_GLASS, END},
    {NOX_B_PANELS, NOX_B_REFINERY, NOX_B_BARRACKS, NOX_B_GATEKEEPER, NOX_B_BAY, NOX_B_PAD, NOX_B_DRIVER, END},
    {NOX_B_KETTLE, NOX_B_BURROW, NOX_B_NAILER, NOX_B_YARD, NOX_B_DEN, NOX_B_HAMMER, END, END}};
/* how many of each the ordinary (row 0) and the good (row 1) want */
static const nox_u8 WANT[2][3][NB] = {
    {{1, 1, 2, 1, 1, 1, 0, 0}, {2, 1, 1, 1, 1, 1, 0, 0}, {1, 1, 1, 1, 1, 0, 0, 0}},
    {{1, 2, 2, 1, 2, 1, 1, 0}, {2, 2, 1, 1, 2, 1, 1, 0}, {2, 2, 2, 1, 1, 1, 0, 0}}};
/* the fighters of each side by role: fast, heavy, long */
static const nox_u8 PANEL_U[3][3] = {
    {NOX_U_SPARK, NOX_U_STILT, NOX_U_LANCE}, {NOX_U_TROOPER, NOX_U_BULWARK, NOX_U_PETREL}, {NOX_U_RIDER, NOX_U_OX, NOX_U_THROWER}};
static const nox_u8 COLL[3] = {NOX_U_MOTE, NOX_U_HAULER, NOX_U_BORER};   /* the collectors of each side */
static const nox_u8 HOME[3] = {NOX_B_HIVE, NOX_B_REFINERY, NOX_B_MINEHEAD};   /* the house that gathers: the collectors come from it */
static const nox_u8 ARMY[3] = {NOX_B_FOUNDRY, NOX_B_BARRACKS, NOX_B_BURROW};   /* the house that makes the first fighter */
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
/* the turret of each side: a beginner stands its turret before it makes a fighter, so the sand is saved for it */
static const nox_u8 TURRET[3] = {NOX_B_THORN, NOX_B_GATEKEEPER, NOX_B_NAILER};
static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};

#ifdef NOX_MISSIONS
#define MAY_B(k) nox_may_build((nox_u8)(k))
#define MAY_U(k) nox_may_make((nox_u8)(k))
#else
#define MAY_B(k) 1
#define MAY_U(k) 1
#endif
#ifdef NOX_MISSIONS
/* The goal of a mission, read from the line of its win conditions: what the words say and the goal line shows. Named
 * things are ours; the person knows them by the words. Nothing of the timetable is read. */
static int gl_at_mask, gl_at_n, gl_at_x, gl_at_y;        /* at N of the tags in the mask, within 2 of x, y */
static int gl_stand, gl_stand_r, gl_stand_x, gl_stand_y;  /* a fighter of ours within r of x, y */
static int gl_free_n, gl_free_r[3], gl_free_x[3], gl_free_y[3];  /* no enemy unit within r of x, y */
static int gl_nh, gl_hk[4], gl_hn[4];                    /* houses: at least n of kind k */
static int gl_nu, gl_uk[4], gl_un[4];                    /* units: at least n of kind k */
static int gl_gone_foe;                                  /* a win: some of the enemy's things gone (attack) */
static int gl_gone_mask, gl_escort, gl_last_hit;          /* the named things to destroy; when the escort set out; the last hit */
static int gl_last_stand, gl_last_free;                  /* when the last such order went */
static int tag_unit[8], tag_bld[8];                      /* the tags seen as a unit or a house, for the reason of a loss */

/* The goal of mission nr, from its rules (missions.h): the win conditions, 6 bytes each, after the offset in head byte 16. */
static void read_goal(const nox_u8 *m)
{
    const nox_u8 *c;
    int i;
    gl_at_mask = gl_at_n = gl_stand = gl_free_n = gl_nh = gl_nu = gl_gone_foe = gl_gone_mask = 0;
    gl_escort = -1000;
    for (c = m + m[16]; *c; c += 6) {
        switch (c[0]) {
        case NOX_MC_AT:
            gl_at_mask = c[1];
            gl_at_n = c[2];
            gl_at_x = c[3];
            gl_at_y = c[4];
            break;
        case NOX_MC_STAND:
            gl_stand = 1;
            gl_stand_r = c[2];
            gl_stand_x = c[3];
            gl_stand_y = c[4];
            break;
        case NOX_MC_FREE:
            if (gl_free_n < 3) {
                gl_free_r[gl_free_n] = c[2];
                gl_free_x[gl_free_n] = c[3];
                gl_free_y[gl_free_n] = c[4];
                gl_free_n++;
            }
            break;
        case NOX_MC_HOUSES:
            if (gl_nh < 4) {
                gl_hk[gl_nh] = c[1];
                gl_hn[gl_nh++] = c[2];
            }
            break;
        case NOX_MC_UNITS:
            if (gl_nu < 4) {
                gl_uk[gl_nu] = c[1];
                gl_un[gl_nu++] = c[2];
            }
            break;
        case NOX_MC_NO_HOUSES:
            gl_gone_foe = 1;
            break;
        case NOX_MC_GONE:
            gl_gone_foe = 1;
            gl_gone_mask |= c[1];
            break;
        default:
            break;
        }
    }
    for (i = 0; i < 8; i++) {
        tag_unit[i] = tag_bld[i] = 0;
    }
    gl_last_stand = gl_last_free = gl_last_hit = -1000;
}

#endif

static int in_mission;                                      /* a mission is played: the goal and its lists are on */
#ifdef NOX_MISSIONS
static int last_field;
#endif
static int kind_, side_, hx, hy, aim, launched, sc, sci, sct, la, lax, lay;   /* sc: the scout, sci: its target, sct: when ordered */
static int found = -1;                                      /* the tick of the last group that went out */
/* the person of this game (persona): ticks between two looks, fighters it gathers (plus or minus 30 %), and the chances in percent
 * of forgetting to build a house at a look, of overlooking a hurt fighter at a look, of choosing the second best place for a house */
static int per_look, per_group, per_forget, per_over, per_second;
static int last_go;                                      /* the tick it first saw an enemy building, -1: none yet */
static unsigned long rs;
static nox_u8 eb_k[NOX_BPS], eb_x[NOX_BPS], eb_y[NOX_BPS];   /* the enemy's buildings it has seen: kind, or NOX_NONE */
static nox_u8 known[256];                                   /* cells of fog it has ever seen */
/* where the scout looks: the corners and the middles of the edges, then the inside of the map, in tiles */
#define FAR (NOX_W - 4)
#define MID (NOX_W / 2)
#define NSCOUT 17
static const nox_u8 SCOUT_X[NSCOUT] = {3, MID, FAR, FAR, FAR, MID, 3, 3, 8, 16, 24, 8, 16, 24, 8, 16, 24};
static const nox_u8 SCOUT_Y[NSCOUT] = {3, 3, 3, MID, FAR, FAR, FAR, MID, 8, 8, 8, 16, 16, 16, 24, 24, 24};

static int rnd(int n)
{
    rs = (rs * 1103515245UL + 12345UL) & 0xFFFFFFFFUL;   /* 32 bits on every host: unsigned long is 64 bits on Linux */
    return (int)((rs >> 16) % (unsigned long)n);
}

/* The person of this game, from its seed (rs): the same seed gives the same person. Ranges: looks 6 to 14 s, 3 to 8 s, 1.5 to 4 s;
 * fighters 70 to 130 % of the group; forgets to build 0 to 10 %, overlooks a hurt fighter 0 to 30 %, second best place 0 to 30 %.
 * The beginner has no hurt-fighter care and no second-best places (it places by the first it can). */
static void persona(void)
{
    /* the chances fall with the kind: a good person forgets less, overlooks less, picks the second best place less */
    static const int FORGET[3] = {11, 6, 3}, OVER[3] = {1, 11, 6}, SECOND[3] = {1, 11, 6};
    per_look = LOOK_LO[kind_] + rnd(LOOK_HI[kind_] - LOOK_LO[kind_] + 1);
    per_group = (GROUP[kind_] * (70 + rnd(61)) + 50) / 100;
    per_forget = rnd(FORGET[kind_]);
    per_over = rnd(OVER[kind_]);
    per_second = rnd(SECOND[kind_]);
}

static int dist(int x, int y, int x2, int y2)
{
    int dx = abs(x - x2), dy = abs(y - y2);
    return dx > dy ? dx : dy;
}

static int seen(int x, int y)
{
    return s_fog[0][NOX_CELL(x, y)] >= 2;
}

/* The sand of a tile the fog has ever shown (seen once or now, as the screen shows the ground); unseen ground is black. */
static int sand_at(int x, int y)
{
    if (x < 0 || y < 0 || x >= NOX_W || y >= NOX_W || !s_fog[0][NOX_CELL(x, y)]) {
        return 0;
    }
    return m_amt[NOX_TILE(x, y)] > 0;
}

/* own finished buildings of a kind, and all of it, unfinished too */
static int have(int kind)
{
    int b, n = 0;
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == kind && !b_left[b]) {
            n++;
        }
    }
    return n;
}

static int placed(int kind)
{
    int b, n = 0;
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == kind) {
            n++;
        }
    }
    return n;
}

static int unfinished(int kind)
{
    int b;
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == kind && b_left[b]) {
            return 1;
        }
    }
    return 0;
}

static int needs_ok(int need)
{
    return need == NOX_NONE || have(need);
}

/* sand the person keeps back for its next collector (see collector_reserve): a house or a fighter waits until the sand is there for both */
static nox_u16 reserve;

static int afford(int sand, int helium)
{
    return g_sand[0] >= sand + reserve && g_he4[0] >= (nox_u16)(helium * 4);
}

/* the own finished building that makes a kind, with room in its queue; -1 when there is none */
static int factory(int k)
{
    int b;
    if (!needs_ok(nox_u_needs[k])) {
        return -1;
    }
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == nox_u_made_at[k] && !b_left[b] && b_qn[b] < NOX_QUEUE && (!b_qn[b] || b_qk[b] == k)) {
            return b;
        }
    }
    return -1;
}

/* A factory of the unit is busy with another kind: a queue holds one kind, so the person waits for it to empty. */
static int busy(int k)
{
    int b;
    if (!needs_ok(nox_u_needs[k])) {
        return 0;
    }
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == nox_u_made_at[k] && !b_left[b] && b_qn[b] && b_qk[b] != k) {
            return 1;
        }
    }
    return 0;
}

static int do_make(int k)
{
    int b = MAY_U(k) ? factory(k) : -1;
    return b >= 0 && afford(nox_u_sand[k], nox_u_helium[k]) && nox_make((nox_u8)b, (nox_u8)k);
}

/* A street of one tile is kept free round every house, so that the units of the houses can get out. */
static int street(int kind, int x, int y)
{
    int dx, dy, t;
    for (dy = -1; dy <= nox_b_h[kind]; dy++) {
        for (dx = -1; dx <= nox_b_w[kind]; dx++) {
            t = x + dx < 0 || y + dy < 0 || x + dx >= NOX_W || y + dy >= NOX_W ? 0 : (int)m_occ[NOX_TILE(x + dx, y + dy)];
            if (t & NOX_BLD) {
                return 0;
            }
        }
    }
    return 1;
}

/* Every tile of a house and of the street round it is in sight: the person checks no tile it cannot see, so a building
 * it cannot see never shows in its choice of place. */
static int area_seen(int kind, int x, int y)
{
    int dx, dy;
    for (dy = -1; dy <= nox_b_h[kind]; dy++) {
        for (dx = -1; dx <= nox_b_w[kind]; dx++) {
            if (x + dx < 0 || y + dy < 0 || x + dx >= NOX_W || y + dy >= NOX_W) {
                continue;
            }
            if (!seen(x + dx, y + dy)) {
                return 0;
            }
        }
    }
    return 1;
}

/* A place for a house near home, legal by the rules. A hive or refinery takes the spot with most sand round it. */
static int put(int kind)
{
    int n, x, y, dx, dy, sc, best = -1, bx = 0, by = 0, second = -1, sx = 0, sy = 0, scored;
    if (!MAY_B(kind)) {
        return 0;
    }
    scored = (kind == NOX_B_HIVE || kind == NOX_B_REFINERY) && kind_ != BEG;
    for (n = 0; n < 60; n++) {
        x = hx - 8 + rnd(17);
        y = hy - 8 + rnd(17);
        if (x < 1 || y < 1 || x >= NOX_W - 1 || y >= NOX_W - 1 || !area_seen(kind, x, y) ||
            !nox_can_build((nox_u8)kind, (nox_u8)x, (nox_u8)y) || !street(kind, x, y)) {
            continue;
        }
        sc = 0;
        if ((kind == NOX_B_HIVE || kind == NOX_B_REFINERY) && kind_ != BEG) {
            for (dy = -3; dy <= 3; dy++) {
                for (dx = -3; dx <= 3; dx++) {
                    sc += sand_at(x + dx, y + dy);
                }
            }
        }
        if (sc > best) {
            second = best;
            sx = bx;
            sy = by;
            best = sc;
            bx = x;
            by = y;
        } else if (sc > second) {
            second = sc;
            sx = x;
            sy = y;
        }
    }
    if (scored && second >= 0 && rnd(100) < per_second) {
        /* the second best place: the person did not see the best one as best */
        bx = sx;
        by = sy;
    }
    return best >= 0 && nox_build((nox_u8)kind, (nox_u8)bx, (nox_u8)by) != NOX_NONE;
}

/* What the fog shows of the enemy's buildings: seen now, they are remembered; a remembered place seen empty is forgotten.
 * Every cell of fog it has ever seen is noted, for the scout. */
static void look(void)
{
    int i, b, c;
    for (c = 0; c < 256; c++) {
        if (s_fog[0][c]) {
            known[c] = 1;
        }
    }
    for (i = 0; i < NOX_BPS; i++) {
        b = NOX_BPS + i;
        if (b_kind[b] != NOX_NONE && seen(b_x[b], b_y[b])) {
            if (found < 0) {
                found = (int)nox_ticks();
            }
            eb_k[i] = b_kind[b];
            eb_x[i] = b_x[b];
            eb_y[i] = b_y[b];
        } else if (eb_k[i] != NOX_NONE && seen(eb_x[i], eb_y[i])) {
            eb_k[i] = NOX_NONE;
        }
    }
}

/* the enemy's fighters in sight: how many of each role, and the nearest one that is near home (1 when there is one) */
#ifdef NOX_MISSIONS
/* whether a fighter of its side may be made in this mission */
static int any_fighter_allowed(void)
{
    int r;
    for (r = 0; r < 3; r++) {
        if (nox_may_make(PANEL_U[side_][r])) {
            return 1;
        }
    }
    return 0;
}
#endif

/* The distance of a tile to the person's own finished houses, the nearest; to home when it has none. A threat near any of them
 * is a threat (a mission may name a house that is far from home). */
static int house_dist(int x, int y)
{
    int b, d, bd = 999;
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] != NOX_NONE && !b_left[b]) {
            d = dist(x, y, b_x[b], b_y[b]);
            if (d < bd) {
                bd = d;
            }
        }
    }
    return bd == 999 ? dist(x, y, hx, hy) : bd;
}

static int scan(int comp[3], int *tx, int *ty)
{
    int u, k, d, bd = 99, found = 0;
    for (u = NOX_UPS; u < NOX_UNITS; u++) {
        k = u_kind[u];
        if (k == NOX_NONE || nox_u_role[k] > NOX_ROLE_LONG || NOX_HIDDEN(u) || !seen(u_x[u], u_y[u])) {
            continue;
        }
        comp[nox_u_role[k]]++;
        d = in_mission ? house_dist(u_x[u], u_y[u]) : dist(u_x[u], u_y[u], hx, hy);
        if (d <= NEAR_HOME && d < bd) {
            bd = d;
            *tx = u_x[u];
            *ty = u_y[u];
            found = 1;
            la = 1;                      /* where the last attackers were seen */
            lax = u_x[u];
            lay = u_y[u];
        }
    }
    return found;
}

static int fighter(int u)
{
    return u < NOX_UPS && u_kind[u] != NOX_NONE && nox_u_role[u_kind[u]] <= NOX_ROLE_LONG;
}

static int count_mode(int mode)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (fighter(u) && u_mode[u] == mode) {
            n++;
        }
    }
    return n;
}

static int role_count(int r)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] != NOX_NONE && nox_u_role[u_kind[u]] == r) {
            n++;
        }
    }
    return n;
}

static int coll_count(void)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] != NOX_NONE && nox_u_role[u_kind[u]] == NOX_ROLE_COLLECTOR) {
            n++;
        }
    }
    return n;
}

/* one order for a group: every fighter standing in mode from goes to mode to at x, y; the number that went */
static int send_group(int from, int to, int x, int y)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (fighter(u) && (from < 0 || u_mode[u] == from)) {
            nox_order((nox_u8)u, (nox_u8)to, (nox_u8)x, (nox_u8)y);
            n++;
        }
    }
    return n;
}

/* a remembered enemy turret of the kind the enemy side has: 1 when the building at i stands within 6 tiles of one */
static int guarded(int i)
{
    int j;
    for (j = 0; j < NOX_BPS; j++) {
        if (eb_k[j] != NOX_NONE && nox_b_damage[eb_k[j]] && dist(eb_x[i], eb_y[i], eb_x[j], eb_y[j]) <= 6) {
            return 1;
        }
    }
    return 0;
}

/* the enemy building nearest to home that is remembered; its index, or -1. A good person goes first for one with no turret
 * within 6 tiles of it (a turret of the enemy shows in the fog as a building of a turret kind). */
static int nearest(int *ox, int *oy)
{
    int i, best = -1, bd = 999, d, pass;
    for (pass = 0; pass < 2 && best < 0; pass++) {
        for (i = 0; i < NOX_BPS; i++) {
            if (eb_k[i] == NOX_NONE) {
                continue;
            }
            if (pass == 0 && kind_ == GOOD && (nox_b_damage[eb_k[i]] || guarded(i))) {
                continue;
            }
            d = dist(eb_x[i], eb_y[i], hx, hy);
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    }
    if (best >= 0) {
        *ox = eb_x[best];
        *oy = eb_y[best];
    }
    return best;
}

/* The group goes out when it has need idle fighters: to the nearest enemy building known, else to where the last attackers were
 * seen. With neither it waits at home for the scout. */
static int launch(int need)
{
    int x = 0, y = 0, i, alive;
    if (count_mode(NOX_STOP) < need) {
        return 0;
    }
    i = nearest(&x, &y);
    if (i < 0) {
        if (!la) {
            return 0;
        }
        x = lax;
        y = lay;
    }
    alive = count_mode(NOX_ATTACK);
    aim = i;
    launched = alive + send_group(NOX_STOP, NOX_ATTACK, x, y);
    last_go = (int)nox_ticks();
    return 1;
}

/* A group that goes to a building which is gone, or to where the attackers were, goes on to the first building known. */
static int retarget(void)
{
    int i, x = 0, y = 0;
    if (!count_mode(NOX_ATTACK) || (aim >= 0 && eb_k[aim] != NOX_NONE)) {
        return 0;
    }
    i = nearest(&x, &y);
    if (i < 0) {
        return 0;
    }
    aim = i;
    return send_group(NOX_ATTACK, NOX_ATTACK, x, y) > 0;
}

/* Half the group lost: it comes home. */
static int retreat(void)
{
    int g = count_mode(NOX_ATTACK);
    if (!g) {
        launched = 0;
        return 0;
    }
    if (2 * g < launched) {
        launched = 0;
        /* a tile beside the main building: the building's own tile is no place to stand */
        return send_group(NOX_ATTACK, NOX_MOVE, hx < NOX_W / 2 ? hx + 3 : hx - 3, hy < NOX_W / 2 ? hy + 3 : hy - 3) > 0;
    }
    return 0;
}

/* The scout is the first fast fighter that stands idle. It goes to the corner or edge middle nearest to it that it has not seen,
 * and goes on from there, until every one is seen. A target is seen when the scout is within 2 tiles of it, or when the scout
 * stands short of it, or 40 s after the order (a place it cannot reach). Nothing of the enemy's start is used. */
static int scout(void)
{
    int u, i, best, bd, d;
#ifdef NOX_MISSIONS
    /* the Remnant's missions with a place to hold: the fast units stay with the named unit, they do not explore */
    if (in_mission && side_ == NOX_SIDE_REMNANT && (gl_at_mask || gl_free_n)) {
        return 0;
    }
#endif
    if (sc < 0 || u_kind[sc] == NOX_NONE || nox_u_role[u_kind[sc]] != NOX_ROLE_FAST) {
        sc = -1;
        sci = -1;
        for (u = 0; u < NOX_UPS && sc < 0; u++) {
            if (u_kind[u] != NOX_NONE && nox_u_role[u_kind[u]] == NOX_ROLE_FAST && u_mode[u] == NOX_STOP) {
                sc = u;
            }
        }
        if (sc < 0) {
            return 0;
        }
    }
    if (sci >= 0) {
        if (dist(u_x[sc], u_y[sc], SCOUT_X[sci], SCOUT_Y[sci]) <= 2 || u_mode[sc] == NOX_STOP || (int)nox_ticks() - sct > 400) {
            known[NOX_CELL(SCOUT_X[sci], SCOUT_Y[sci])] = 1;
            sci = -1;
        }
    }
    if (sci >= 0) {
        return 0;                        /* still on its way to the target */
    }
    best = -1;
    bd = 999;
    for (i = 0; i < NSCOUT; i++) {
        if (known[NOX_CELL(SCOUT_X[i], SCOUT_Y[i])]) {
            continue;
        }
        d = dist(u_x[sc], u_y[sc], SCOUT_X[i], SCOUT_Y[i]);
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    if (best < 0) {
        return 0;
    }
    nox_order((nox_u8)sc, NOX_MOVE, SCOUT_X[best], SCOUT_Y[best]);
    sci = best;
    sct = (int)nox_ticks();
    return 1;
}

/* A beginner with nothing on the panel to make, and a heap of sand, builds another house of the first kind it can pay for: up to
 * three of a kind. Less sand than that is kept for the house it still needs. */
static int extra(void)
{
    int i, k;
    if (g_sand[0] < EXTRA_SAND) {
        return 0;
    }
    for (i = 0; i < NB; i++) {
        k = PANEL_B[side_][i];
        if (k == END) {
            break;
        }
        if (k != NOX_B_PAD && placed(k) < 3 && needs_ok(nox_b_needs[k]) && afford(nox_b_sand[k], nox_b_helium[k]) && put(k)) {
            return 1;
        }
    }
    return 0;
}

/* Power before houses: when the power is short, a power house, unless one is still going up. */
static int power(void)
{
    int i, k;
    if (g_used[0] < g_made[0]) {
        return 0;
    }
    for (i = 0; i < NB; i++) {
        k = PANEL_B[side_][i];
        if (k == END) {
            break;
        }
        if (nox_b_power[k] > 0) {
            if (unfinished(k) || !needs_ok(nox_b_needs[k]) || !afford(nox_b_sand[k], nox_b_helium[k])) {
                return 0;
            }
            return put(k);
        }
    }
    return 0;
}

/* The income first: while the house that gathers and the house that makes the collectors stand, and the collectors are fewer than
 * wanted, the sand for the next collector is kept (the hauler of the Mandate costs 150 sand). Without it the sand went to fighters
 * and houses at once and the economy stayed at one collector (test: good against normal, Mandate on map 2). The beginner keeps none. */
static nox_u16 collector_reserve(void)
{
    int want, f = nox_u_made_at[COLL[side_]];
    if (kind_ == BEG || !MAY_U(COLL[side_]) || !have(HOME[side_])) {
        return 0;
    }
    if (!have(f)) {
        return 0;                        /* the house that makes them is first (build), its sand is not kept back */
    }
    want = kind_ == GOOD ? COLL_GOOD * have(HOME[side_]) : COLL_ORD;
    return coll_count() >= want ? 0 : nox_u_sand[COLL[side_]];
}

static int coll(void)
{
    /* the good keeps four collectors for each house that gathers, the ordinary three, the beginner what comes with the house */
    int want = kind_ == GOOD ? COLL_GOOD * have(HOME[side_]) : kind_ == ORD ? COLL_ORD : 2;
#ifdef NOX_MISSIONS
    if (in_mission && MAY_U(COLL[side_])) {
        /* a mission's helium is the dark sand the collectors bring: as many as the sand pays for, up to the number below */
        want = MCOLL[kind_];
    }
#endif
    if (coll_count() >= want) {
        return 0;
    }
    return do_make(COLL[side_]);
}

/* The beginner builds the panel from the top down, the first thing it can pay for; the ordinary and the good build what
 * they want of each kind. The beginner builds no pad: it repairs nothing. */
static int build(void)
{
    int i, k;
    if (rnd(100) < per_forget) {
        return 0;                        /* the person forgets to build at this look */
    }
    if (kind_ != BEG) {
        /* the income first, then the house that makes the first fighter: it saves for them, before anything else. The fighter's
         * house waits for the one it needs to be finished, and the sand waits with it. */
        k = HOME[side_];
        if (MAY_B(k) && !placed(k)) {
            return afford(nox_b_sand[k], nox_b_helium[k]) && put(k);
        }
        if (kind_ == GOOD && MAY_B(HOME[side_]) && placed(HOME[side_]) < 2 && coll_count() >= 4 && g_sand[0] >= EXTRA_HOME_SAND &&
            afford(nox_b_sand[HOME[side_]], nox_b_helium[HOME[side_]])) {
            /* a second house that gathers, once the first has its collectors and the sand is there */
            return put(HOME[side_]);
        }
        /* the house that makes the collectors (the Mandate's bay): the income cannot start without it */
        k = nox_u_made_at[COLL[side_]];
        if (MAY_B(k) && !placed(k) && needs_ok(nox_b_needs[k])) {
            return g_sand[0] >= nox_b_sand[k] && g_he4[0] >= (nox_u16)(nox_b_helium[k] * 4) && put(k);   /* its own sand, not the reserve */
        }
        k = ARMY[side_];
        if (MAY_B(k) && !placed(k) && (nox_b_needs[k] == NOX_NONE || placed(nox_b_needs[k]))) {
            return needs_ok(nox_b_needs[k]) && afford(nox_b_sand[k], nox_b_helium[k]) && put(k);
        }
        /* a good person stands its turret at home as soon as the house that makes fighters stands */
        k = TURRET[side_];
        if (kind_ == GOOD && !placed(k) && placed(ARMY[side_]) && afford(nox_b_sand[k], nox_b_helium[k]) && put(k)) {
            return 1;
        }
    }
    for (i = 0; i < NB; i++) {
        k = PANEL_B[side_][i];
        if (k == END) {
            break;
        }
        if (kind_ == BEG ? (k == NOX_B_PAD || placed(k)) : placed(k) >= WANT[kind_ - 1][side_][i]) {
            continue;
        }
        if (needs_ok(nox_b_needs[k]) && afford(nox_b_sand[k], nox_b_helium[k]) && put(k)) {
            return 1;
        }
    }
    return 0;
}

/* Fighters: the beginner takes the first of the panel it can make, not knowing the enemy. The ordinary takes the role it has the
 * fewest of, for a mixed group. The good takes the role that beats the enemy's most common one (fast beats long, heavy beats fast,
 * long beats heavy), else the fewest. Nothing more while it has three groups. */
static int units(const int comp[3])
{
    int r, i, j, t, best, first, cnt[3], order[3], n = 0, k;
    if (kind_ == BEG) {
        if (MAY_B(TURRET[side_]) && !have(TURRET[side_])) {
            return 0;                    /* no turret yet: the sand is kept for it */
        }
        for (r = 0; r < 3; r++) {
            order[r] = r;
        }
    } else {
        for (r = 0; r < 3; r++) {
            cnt[r] = role_count(r);
            n += cnt[r];
            order[r] = r;
        }
        if (n >= 3 * per_group) {
            return 0;
        }
        for (i = 0; i < 3; i++) {
            for (j = i + 1; j < 3; j++) {
                if (cnt[order[j]] < cnt[order[i]]) {
                    t = order[i];
                    order[i] = order[j];
                    order[j] = t;
                }
            }
        }
        if (GOOD_COUNTER && kind_ == GOOD && (comp[0] || comp[1] || comp[2])) {
            best = 0;
            for (r = 1; r < 3; r++) {
                if (comp[r] > comp[best]) {
                    best = r;
                }
            }
            first = (best + 1) % 3;
        if (!have(nox_u_made_at[PANEL_U[side_][first]]) || !afford(nox_u_sand[PANEL_U[side_][first]], nox_u_helium[PANEL_U[side_][first]])) {
            first = order[0];
        }
            for (i = 0; order[i] != first; i++) {
            }
            for (; i > 0; i--) {
                order[i] = order[i - 1];
            }
            order[0] = first;
        }
    }
    /* the first role in order whose house stands is the one wanted: the person waits for its queue and for its sand */
    for (r = 0; r < 3; r++) {
        k = PANEL_U[side_][order[r]];
        if (!MAY_U(k) || !needs_ok(nox_u_needs[k]) || !have(nox_u_made_at[k])) {
            continue;
        }
        if (nox_u_helium[k] && g_he4[0] < (nox_u16)(nox_u_helium[k] * 4)) {
            continue;                    /* no helium for it: the next role */
        }
        if (!busy(k) && afford(nox_u_sand[k], nox_u_helium[k])) {
            do_make(k);
        }
        return 1;
    }
    return 0;
}

#ifdef NOX_MISSIONS
/* A thing of the enemy's the fog shows within r of x, y: any enemy unit. */
static int enemy_near(int r, int x, int y)
{
    int u;
    for (u = NOX_UPS; u < NOX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE && dist(u_x[u], u_y[u], x, y) <= r && seen(u_x[u], u_y[u])) {
            return 1;
        }
    }
    return 0;
}

/* Our fighters that stand idle go to x, y with NOX_ATTACK: the group that holds a place or clears a ring. */
static int gather(int x, int y)
{
    return send_group(NOX_STOP, NOX_ATTACK, x, y) > 0;
}

/* The Remnant's missions: the plans of their own (only for the Remnant's goals, with the same numbers in every build).
 * A named unit that stands at its place: the idle fighters go there and hold it, when it has come up (not while it digs in,
 * which hurts those beside it), and at once when the fog shows an enemy within 5 tiles of the place. */
static int rem_last = -1000;
static int rem_hold(void)
{
    int i, t, here = 0;
    if (side_ != NOX_SIDE_REMNANT || !gl_at_mask || (int)nox_ticks() - rem_last < 25) {
        return 0;
    }
    for (i = 0; i < 8; i++) {
        if (!((gl_at_mask >> i) & 1)) {
            continue;
        }
        t = g_tag[i];
        if (t < NOX_BLD && u_kind[t] != NOX_NONE && u_mode[t] == NOX_STOP && dist(u_x[t], u_y[t], gl_at_x, gl_at_y) <= 2) {
            here = 1;
        }
    }
    if (!here && !enemy_near(5, gl_at_x, gl_at_y)) {
        return 0;
    }
    rem_last = (int)nox_ticks();
    return gather(gl_at_x, gl_at_y);
}

/* The Remnant's escort waits 4 tiles off its place, on the home side: a mole that comes up hurts all within 1 tile. Elsewhere it is the place. */
static int rem_stage_x(void)
{
    if (side_ != NOX_SIDE_REMNANT) {
        return gl_at_x;
    }
    return gl_at_x + (hx > gl_at_x ? 4 : hx < gl_at_x ? -4 : 0);
}

static int rem_stage_y(void)
{
    if (side_ != NOX_SIDE_REMNANT) {
        return gl_at_y;
    }
    return gl_at_y + (hy > gl_at_y ? 4 : hy < gl_at_y ? -4 : 0);
}

/* One order for the goal: a named unit of ours goes to its place with an escort first, the fighters hold the stand place or clear
 * a ring, and the fighters hit a named thing of the enemy's when the fog shows it. */
static int goal_order(void)
{
    int i, t, j, near, n = 0;
    if (gl_gone_mask && (int)nox_ticks() - gl_last_hit > 100) {
        for (i = 0; i < 8; i++) {
            if (!((gl_gone_mask >> i) & 1)) {
                continue;
            }
            t = g_tag[i];
            if (t == NOX_GONE || t == NOX_NONE) {
                continue;
            }
            if (t < NOX_BLD ? (u_kind[t] != NOX_NONE && seen(u_x[t], u_y[t])) : (b_kind[t & 127] != NOX_NONE && seen(b_x[t & 127], b_y[t & 127]))) {
                for (j = 0; j < NOX_UPS; j++) {
                    if (fighter(j)) {
                        nox_hit((nox_u8)j, (nox_u8)t);
                        n++;
                    }
                }
                gl_last_hit = (int)nox_ticks();
                if (n) {
                    return 1;
                }
            }
        }
    }
    for (i = 0; i < 8; i++) {
        if (!((gl_at_mask >> i) & 1)) {
            continue;
        }
        t = g_tag[i];
        if (t < NOX_BLD && u_kind[t] != NOX_NONE && u_mode[t] != NOX_MOVE && dist(u_x[t], u_y[t], gl_at_x, gl_at_y) > 2) {
            /* the escort first: the fighters go to the place, and the named one follows when they are there or 15 s have gone */
            if (gl_escort < -999) {
                gl_escort = (int)nox_ticks();
                if (gather(rem_stage_x(), rem_stage_y())) {
                    return 1;
                }
            }
            near = 0;
            for (j = 0; j < NOX_UPS; j++) {
                if (fighter(j) && dist(u_x[j], u_y[j], gl_at_x, gl_at_y) <= 3) {
                    near = 1;
                }
            }
            if (!near && (int)nox_ticks() - gl_escort < 150) {
                return 0;
            }
            nox_order((nox_u8)t, NOX_MOVE, (nox_u8)gl_at_x, (nox_u8)gl_at_y);
            return 1;
        }
    }
    if (gl_stand && (int)nox_ticks() - gl_last_stand > 300) {
        near = 0;
        for (j = 0; j < NOX_UPS; j++) {
            if (fighter(j) && dist(u_x[j], u_y[j], gl_stand_x, gl_stand_y) <= gl_stand_r) {
                near = 1;
            }
        }
        gl_last_stand = (int)nox_ticks();
        if (!near && gather(gl_stand_x, gl_stand_y)) {
            return 1;
        }
    }
    for (j = 0; j < gl_free_n; j++) {
        if (!enemy_near(gl_free_r[j], gl_free_x[j], gl_free_y[j]) || (int)nox_ticks() - gl_last_free < 150) {
            continue;
        }
        gl_last_free = (int)nox_ticks();
        if (gather(gl_free_x[j], gl_free_y[j])) {
            return 1;
        }
    }
    return 0;
}

/* Our units of a kind, all of them, unfinished or not: the goal's units count. */
static int kind_count(int k)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] == k) {
            n++;
        }
    }
    return n;
}

/* The houses and units the goal names, when fewer than asked stand or are made, what it can pay for. */
static int goal_build(void)
{
    int i, k;
    for (i = 0; i < gl_nh; i++) {
        k = gl_hk[i];
        if (k < NOX_NBLDS && nox_may_build((nox_u8)k) && have(k) < gl_hn[i] && placed(k) < gl_hn[i] + 1 && needs_ok(nox_b_needs[k]) &&
            afford(nox_b_sand[k], nox_b_helium[k]) && put(k)) {
            return 1;
        }
    }
    for (i = 0; i < gl_nu; i++) {
        k = gl_uk[i];
        if (k < NOX_NUNITS && nox_may_make((nox_u8)k) && kind_count(k) < gl_un[i] && do_make(k)) {
            return 1;
        }
    }
    return 0;
}

/* The enemy's unit the fog shows nearest to home (for a goal that names a unit): its place, 1 when there is one. */
static int seen_enemy(int *ox, int *oy)
{
    int u, d, bd = 999, n = 0;
    for (u = NOX_UPS; u < NOX_UNITS; u++) {
        if (u_kind[u] != NOX_NONE && seen(u_x[u], u_y[u])) {
            d = dist(u_x[u], u_y[u], hx, hy);
            if (d < bd) {
                bd = d;
                *ox = u_x[u];
                *oy = u_y[u];
                n = 1;
            }
        }
    }
    return n;
}
/* The gathering place of the helium: the tile of dark sand the fog shows, with most dark sand round it (2 tiles) and near home.
 * Every house that gathers is set to it. Helium comes from dark sand only, so the motes must stay on it. */
static void field(void)
{
    int x, y, dx, dy, sc, best = -1, bx = 0, by = 0, b;
    for (y = 1; y < NOX_W - 1; y++) {
        for (x = 1; x < NOX_W - 1; x++) {
            if (!s_fog[0][NOX_CELL(x, y)] || !m_amt[NOX_TILE(x, y)] || (m_ground[NOX_TILE(x, y)] & 7) != NOX_G_DARK) {
                continue;
            }
            sc = 0;
            for (dy = -2; dy <= 2; dy++) {
                for (dx = -2; dx <= 2; dx++) {
                    if (x + dx >= 0 && y + dy >= 0 && x + dx < NOX_W && y + dy < NOX_W && s_fog[0][NOX_CELL(x + dx, y + dy)] &&
                        m_amt[NOX_TILE(x + dx, y + dy)] && (m_ground[NOX_TILE(x + dx, y + dy)] & 7) == NOX_G_DARK) {
                        sc++;
                    }
                }
            }
            sc = sc * 64 - dist(x, y, hx, hy);
            if (sc > best) {
                best = sc;
                bx = x;
                by = y;
            }
        }
    }
    if (best < 0) {
        return;
    }
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == HOME[side_] && !b_left[b]) {
            nox_field((nox_u8)b, (nox_u8)bx, (nox_u8)by);
        }
    }
}
#endif

#ifdef NOX_MISSIONS
/* ---- The plans of the missions (plans/<side>-<nr>.h, one file each; the includes are above run_plan). Each is what a sensible
 * person does from the words and from the map and the fog: no timetable is read, and no tile is known that the map does not show.
 * A plan gives one order at a time and returns 1; 0 leaves the rest to the generic goal above. Quorum 3 and 5 have plans; the
 * other files are empty (they return 0). */
static int plan_nr = -1;                    /* the mission being played (mission_main); -1 none */
static int plan_stage;                      /* where the plan stands */

/* our first unit of a kind, or NOX_NONE */
static int first_of(int k)
{
    int u;
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] == k) {
            return u;
        }
    }
    return NOX_NONE;
}

/* the first unit named in the goal that stands, or NOX_NONE: the freight of Q5 is named there */
static int named_unit(void)
{
    int i;
    for (i = 0; i < 8; i++) {
        if (((gl_gone_mask >> i) & 1) && g_tag[i] < NOX_BLD && u_kind[g_tag[i]] != NOX_NONE) {
            return g_tag[i];
        }
    }
    return NOX_NONE;
}

/* One file a mission (plans/<side>-<nr>.h, nr 1..6 as in missions/): the plan of a mission, or none. A plan gives one order at a time */
/* and returns 1; 0 leaves the rest to the generic goal. Each file is an ordinary C function, the helpers above are its own. */
#include "plans/quorum-1.h"
#include "plans/quorum-2.h"
#include "plans/quorum-3.h"
#include "plans/quorum-4.h"
#include "plans/quorum-5.h"
#include "plans/quorum-6.h"
#include "plans/mandate-1.h"
#include "plans/mandate-2.h"
#include "plans/mandate-3.h"
#include "plans/mandate-4.h"
#include "plans/mandate-5.h"
#include "plans/mandate-6.h"
#include "plans/remnant-1.h"
#include "plans/remnant-2.h"
#include "plans/remnant-3.h"
#include "plans/remnant-4.h"
#include "plans/remnant-5.h"
#include "plans/remnant-6.h"

/* The plan of mission nr (0..17, the order of the names above): 1 when it gave an order. */
static int run_plan(int nr)
{
    switch (nr) {
    case 0:
        return plan_quorum_1();
    case 1:
        return plan_quorum_2();
    case 2:
        return plan_quorum_3();
    case 3:
        return plan_quorum_4();
    case 4:
        return plan_quorum_5();
    case 5:
        return plan_quorum_6();
    case 6:
        return plan_mandate_1();
    case 7:
        return plan_mandate_2();
    case 8:
        return plan_mandate_3();
    case 9:
        return plan_mandate_4();
    case 10:
        return plan_mandate_5();
    case 11:
        return plan_mandate_6();
    case 12:
        return plan_remnant_1();
    case 13:
        return plan_remnant_2();
    case 14:
        return plan_remnant_3();
    case 15:
        return plan_remnant_4();
    case 16:
        return plan_remnant_5();
    case 17:
        return plan_remnant_6();
    default:
        return 0;
    }
}
#endif

/* A fighter under half its hp, out in a fight, comes home, unless the person overlooks it at this look (per_over). */
static int hurt_home(void)
{
    int u;
    if (rnd(100) < per_over) {
        return 0;
    }
    for (u = 0; u < NOX_UPS; u++) {
        if (fighter(u) && u_mode[u] == NOX_ATTACK && 2 * u_hp[u] < nox_u_hp[u_kind[u]]) {
            nox_order((nox_u8)u, NOX_MOVE, (nox_u8)(hx < NOX_W / 2 ? hx + 3 : hx - 3), (nox_u8)(hy < NOX_W / 2 ? hy + 3 : hy - 3));
            return 1;
        }
    }
    return 0;
}

/* One order at most: the beginner builds, then sends six; the ordinary and the good defend first, come home when half is lost,
 * power, collectors, houses, then the group, then fighters. */
static void act(void)
{
    int comp[3] = {0, 0, 0}, tx = 0, ty = 0, thr;
    look();
    thr = scan(comp, &tx, &ty);
    reserve = 0;
#ifdef NOX_MISSIONS
    /* the plan of the mission comes first: the generic orders below would pull the escort off its place */
    if (in_mission && run_plan(plan_nr)) {
        return;
    }
#endif
    if (kind_ != BEG) {
        if (thr && send_group(kind_ == GOOD ? THR_GOOD : NOX_STOP, NOX_ATTACK, tx, ty) > 0) {
            return;
        }
        if (retreat()) {
            return;
        }
        if (hurt_home()) {
            return;
        }
        if (power()) {
            return;
        }
    }
#ifdef NOX_MISSIONS
    if (in_mission && (int)nox_ticks() - last_field >= 300) {
        last_field = (int)nox_ticks();
        field();
    }
    if (in_mission && goal_order()) {
        return;
    }
    if (in_mission && rem_hold()) {
        return;
    }
#endif
    if (scout()) {
        return;
    }
    if (retarget()) {
        return;
    }
    if (kind_ != BEG && MAY_B(HOME[side_]) && !placed(HOME[side_])) {
        /* the house that gathers is gone: the sand is kept for it, nothing else is paid until it stands */
        build();
        return;
    }
    if (coll()) {
        return;
    }
    reserve = collector_reserve();
    if (kind_ != BEG && count_mode(NOX_STOP) + count_mode(NOX_ATTACK) < 4 && role_count(0) + role_count(1) + role_count(2) < EARLY_OF[kind_]) {
        if (units(comp)) {               /* a few fighters before the houses: the base is not left empty */
            return;
        }
    }
#ifdef NOX_MISSIONS
    if (in_mission && goal_build()) {
        return;
    }
#endif
    if (build()) {
        return;
    }
#ifdef NOX_MISSIONS
    if (in_mission && gl_gone_foe && count_mode(NOX_STOP) >= per_group && nearest(&tx, &ty) < 0 && seen_enemy(&tx, &ty)) {
        /* a goal that names a unit of the enemy's, and no building of it known: the group goes where the fog shows one */
        if (gather(tx, ty)) {
            return;
        }
    }
#endif
    /* a group that has waited for 2 minutes goes out with 4: the sand may never make the full one */
    if (launch((int)nox_ticks() - last_go > STALE ? 4 : kind_ == GOOD && comp[0] + comp[1] + comp[2] <= 2 ? 8 : per_group)) {
        return;
    }
#ifdef NOX_MISSIONS
    /* a mission that allows no fighter to be made: the fighters it has go out as they are */
    if (in_mission && !any_fighter_allowed() && launch(1)) {
        return;
    }
#endif
    if (!units(comp) && kind_ == BEG) {
        extra();
    }
}

#ifdef NOX_TUNE
/* MN_TUNE, for sweeps: "t=a,b,..." sets the table of ai.c in order: PAY (9: level, then side), DIG (3), MAXW (3), FIRSTW (3), FIRSTT (3) */
static void tune(void)
{
    const char *env = getenv("MN_TUNE"), *p;
    char *e;
    int i;
    if (!env || !(p = strstr(env, "t="))) {
        return;
    }
    p += 2;
    for (i = 0; i < 21 && *p; i++) {
        nox_tune((nox_u8)i, (nox_u16)strtol(p, &e, 10));
        p = e;
        if (*p == ',') {
            p++;
        }
    }
}
#endif

#ifdef NOX_MISSIONS
/* Whether a lose condition is true now, and the word for why: time, core (a house of ours gone), died (a unit gone), other. */
static const char *why_lost(const nox_u8 *m)
{
    const nox_u8 *c;
    int i, a;
    for (c = m + m[17]; *c; c += 6) {
        a = c[1] + 256 * c[2];
        if (c[0] == NOX_MC_TIME && (int)nox_ticks() >= 10 * a) {
            return "time";
        }
        if (c[0] == NOX_MC_GONE) {
            for (i = 0; i < 8; i++) {
                if (((c[1] >> i) & 1) && g_tag[i] == NOX_GONE) {
                    return tag_bld[i] && !tag_unit[i] ? "core" : "died";
                }
            }
        }
        if (c[0] == NOX_MC_NO_FIGHTERS) {
            return "died";
        }
    }
    return "other";
}

/* made-up person in a mission: person mission KIND LEVEL NR SEED LIMIT. Sides and map come from the mission. */
static int mission_main(int argc, char **argv)
{
    int kind, level, nr, seed, limit, t, i, w, sp, sc_side, b, u;
    const nox_u8 *rules;
    nox_u16 tk;
    if (argc < 7) {
        fprintf(stderr, "usage: person mission KIND LEVEL NR SEED LIMIT\n");
        return 2;
    }
    kind = atoi(argv[2]);
    level = atoi(argv[3]);
    nr = atoi(argv[4]);
    seed = atoi(argv[5]);
    limit = atoi(argv[6]);
    if (nr < 0 || nr >= 18 || !nox_msn_rules[nr]) {
        fprintf(stderr, "no mission %d\n", nr);
        return 2;
    }
    rules = nox_msn_rules[nr];
    if (nox_mission(rules, nox_msn_map[nr], (nox_u16)(seed * 7919 + nr)) != 0) {
        fprintf(stderr, "mission %d does not start\n", nr);
        return 1;
    }
    sp = rules[0];
    sc_side = rules[1];
    nox_level(1, (nox_u8)level);
    kind_ = kind;
    side_ = sp;
    in_mission = 1;
    last_field = -1000;
    plan_nr = nr;
    plan_stage = 0;
    read_goal(rules);
    /* the person's home: its first house, else its first unit, else the middle of the map */
    hx = hy = -1;
    for (b = 0; b < NOX_BPS && hx < 0; b++) {
        if (b_kind[b] != NOX_NONE) {
            hx = b_x[b];
            hy = b_y[b];
        }
    }
    for (u = 0; u < NOX_UPS && hx < 0; u++) {
        if (u_kind[u] != NOX_NONE) {
            hx = u_x[u];
            hy = u_y[u];
        }
    }
    if (hx < 0) {
        hx = hy = NOX_W / 2;
    }
    rs = ((unsigned long)seed * 2654435761UL + (unsigned long)kind) & 0xFFFFFFFFUL;
    persona();
    aim = -1;
    launched = 0;
    found = -1;
    last_go = 0;
    sc = -1;
    sci = -1;
    la = 0;
    for (i = 0; i < NOX_BPS; i++) {
        eb_k[i] = NOX_NONE;
    }
    for (i = 0; i < 256; i++) {
        known[i] = 0;
    }
#ifdef NOX_REC
    rec_start();
#endif
    for (t = 0; t < limit && nox_winner() == NOX_NONE; t++) {
        if (nox_ticks() % per_look == 0) {
            act();
        }
        nox_tick();
        if (argc > 7 && nox_ticks() % (unsigned)atoi(argv[7]) == 0) {
            int nu = 0, nb = 0, ne = 0;
            for (u = 0; u < NOX_UPS; u++) {
                nu += u_kind[u] != NOX_NONE;
            }
            for (b = 0; b < NOX_BPS; b++) {
                nb += b_kind[b] != NOX_NONE && !b_left[b];
            }
            for (u = NOX_UPS; u < NOX_UNITS; u++) {
                ne += u_kind[u] != NOX_NONE && seen(u_x[u], u_y[u]);
            }
            printf("t%5u sand %4u he %3u units %2d houses %2d seen enemy units %2d tags", (unsigned)nox_ticks(), (unsigned)g_sand[0],
                   (unsigned)(g_he4[0] / 4), nu, nb, ne);
            for (i = 0; i < 8; i++) {
                if (g_tag[i] < NOX_BLD) {
                    printf(" %d@%d,%d/m%d", i, u_x[g_tag[i]], u_y[g_tag[i]], u_mode[g_tag[i]]);
                } else if (g_tag[i] != NOX_GONE && g_tag[i] != NOX_NONE) {
                    printf(" %d=b%d", i, g_tag[i] & 127);
                } else if (g_tag[i] == NOX_GONE) {
                    printf(" %d=gone", i);
                }
            }
            if (getenv("MN_TRACE_ALL")) {
                for (u = 0; u < NOX_UPS; u++) {
                    if (u_kind[u] != NOX_NONE) {
                        printf(" [u%d k%d %d,%d m%d hp%d]", u, u_kind[u], u_x[u], u_y[u], u_mode[u], u_hp[u]);
                    }
                }
                for (u = NOX_UPS; u < NOX_UNITS; u++) {
                    if (u_kind[u] != NOX_NONE && seen(u_x[u], u_y[u])) {
                        printf(" <e%d k%d %d,%d>", u, u_kind[u], u_x[u], u_y[u]);
                    }
                }
            }
            printf("\n");
        }
        for (i = 0; i < 8; i++) {
            if (g_tag[i] < NOX_BLD) {
                tag_unit[i] = 1;
            } else if (g_tag[i] != NOX_GONE && g_tag[i] != NOX_NONE) {
                tag_bld[i] = 1;
            }
        }
#ifdef NOX_REC
        rec_step();
#endif
    }
#ifdef NOX_REC
    rec_end();
    return 0;
#endif
    w = nox_winner();
    tk = nox_ticks();
    printf("%d %d %d %d %d %d %s %u %04x %d %s\n", kind, level, nr, sp, sc_side, seed,
           w == NOX_NONE ? "none" : w == sp ? "win" : "lose", (unsigned)tk, (unsigned)nox_checksum(), found,
           w == sp || w == NOX_NONE ? "-" : why_lost(rules));
    return 0;
}
#endif

int main(int argc, char **argv)
{
    int kind, level, map, sp, sc_side, seed, limit, i, w, verb = 0, b, n;
    nox_u16 t;
#ifdef NOX_MISSIONS
    if (argc > 1 && !strcmp(argv[1], "mission")) {
        return mission_main(argc, argv);
    }
#endif
    if (argc < 8) {
        fprintf(stderr, "usage: person KIND LEVEL MAP SIDE_P SIDE_C SEED LIMIT\n");
        return 2;
    }
    kind = atoi(argv[1]);
    level = atoi(argv[2]);
    map = atoi(argv[3]);
    sp = atoi(argv[4]);
    sc_side = atoi(argv[5]);
    seed = atoi(argv[6]);
    limit = atoi(argv[7]);
    verb = argc > 8 ? atoi(argv[8]) : 0;
#ifdef NOX_TUNE
    tune();
#endif
    nox_start(MAPS[map & 7], (nox_u8)sp, (nox_u8)sc_side, (nox_u8)(seed * 7 % NOX_SUN_LOOP), (nox_u16)(seed * 7919 + 1));
    if (seed == 1) {
        nox_put_bld(MAIN[sp], 3, 3);
        nox_put_bld(MAIN[sc_side], 26, 27);
    } else {
        nox_put_bld(MAIN[sp], 26, 27);
        nox_put_bld(MAIN[sc_side], 3, 3);
    }
    nox_computer(1);
    nox_level(1, (nox_u8)level);
    kind_ = kind;
    side_ = sp;
    hx = b_x[0];
    hy = b_y[0];
    rs = ((unsigned long)seed * 2654435761UL + (unsigned long)kind) & 0xFFFFFFFFUL;
    persona();
    aim = -1;
    launched = 0;
    found = -1;
    last_go = 0;
    sc = -1;
    sci = -1;
    la = 0;
    for (i = 0; i < NOX_BPS; i++) {
        eb_k[i] = NOX_NONE;
    }
    for (i = 0; i < 256; i++) {
        known[i] = 0;
    }
    for (t = 0; t < limit && nox_winner() == NOX_NONE; t++) {
        if (nox_ticks() % per_look == 0) {
            act();
        }
        nox_tick();
        if (verb && nox_ticks() % verb == 0) {
            for (b = 0, n = 0; b < NOX_BPS; b++) {
                n += b_kind[b] != NOX_NONE && !b_left[b];
            }
            printf("t%5u sand %5u he %4u pow %2u/%2u blds %2d fight %2d coll %2d enemy blds seen %2d\n", (unsigned)nox_ticks(),
                   (unsigned)g_sand[0], (unsigned)(g_he4[0] / 4), (unsigned)g_used[0], (unsigned)g_made[0], n,
                   count_mode(NOX_STOP) + count_mode(NOX_ATTACK) + count_mode(NOX_MOVE), coll_count(),
                   (int)(eb_k[0] != NOX_NONE) + (int)(eb_k[1] != NOX_NONE));
            for (b = 0; b < NB && PANEL_B[side_][b] != END; b++) {
                printf(" %d:%d/%d", (int)PANEL_B[side_][b], have(PANEL_B[side_][b]), placed(PANEL_B[side_][b]));
            }
            for (b = 0; b < 3; b++) {
                printf(" u%d:%d", (int)PANEL_U[side_][b], role_count(b));
            }
            for (b = 0; b < NOX_BPS; b++) {
                if (b_kind[b] == NOX_B_FOUNDRY) {
                    printf(" F%d qn%d qk%d", b, b_qn[b], b_qk[b]);
                }
            }
            printf("\n");
        }
    }
    w = nox_winner();
    printf("%d %d %d %d %d %d %s %u %04x %d\n", kind, level, map, sp, sc_side, seed,
           w == NOX_NONE ? "none" : w == sp ? "win" : "lose", (unsigned)nox_ticks(), (unsigned)nox_checksum(), found);
    return 0;
}
