/* A made-up person plays slot 0 of the rules core, the computer plays slot 1 at a level. The person uses the core's orders only
 * (nox_build, nox_make, nox_order); it reads its own things, its sand, helium and power, and of the enemy only what the fog shows:
 * a thing of the enemy counts as seen when its cell is fresh in the fog. It sees the sand of ground the fog has shown. It gives one order at a time:
 * one every 6 s (beginner), 2.5 s (ordinary) or 1 s (good). Nothing of the computer's counts or start is read.
 *
 *   person KIND LEVEL MAP SIDE_P SIDE_C SEED LIMIT
 *   KIND 0 beginner, 1 ordinary, 2 good. LEVEL 0 easy, 1 normal, 2 hard (the computer). MAP 0..7 as in game.c. Sides 0 Quorum,
 *   1 Mandate, 2 Remnant. SEED 1: the person's main building top left, 2: bottom right. LIMIT: ticks.
 * Prints: kind level map side_p side_c seed win|lose|none ticks checksum found: the tick it first saw an enemy building, -1 none. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../nox.h"
#include "../maps/maps.h"

#define BEG 0
#define ORD 1
#define GOOD 2
#define NB 8                                /* the most buildings in a panel, with the end mark */
#define END NOX_NONE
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
#define NEAR_HOME 8                         /* tiles: an enemy this near the main building is a threat */

#ifndef PERIOD_GOOD
#define PERIOD_GOOD 10
#endif
static const int PERIOD[3] = {60, 25, PERIOD_GOOD};  /* ticks between two orders: 6 s, 2.5 s, 1 s */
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

static int kind_, side_, hx, hy, aim, launched, sc, sci, sct, la, lax, lay;   /* sc: the scout, sci: its target, sct: when ordered */
static int found = -1;                                      /* the tick of the last group that went out */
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
    rs = rs * 1103515245UL + 12345UL;
    return (int)((rs >> 16) % (unsigned long)n);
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

static int afford(int sand, int helium)
{
    return g_sand[0] >= sand && g_he4[0] >= (nox_u16)(helium * 4);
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
    int b = factory(k);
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
    int n, x, y, dx, dy, sc, best = -1, bx = 0, by = 0;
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
            best = sc;
            bx = x;
            by = y;
        }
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
static int scan(int comp[3], int *tx, int *ty)
{
    int u, k, d, bd = 99, found = 0;
    for (u = NOX_UPS; u < NOX_UNITS; u++) {
        k = u_kind[u];
        if (k == NOX_NONE || nox_u_role[k] > NOX_ROLE_LONG || NOX_HIDDEN(u) || !seen(u_x[u], u_y[u])) {
            continue;
        }
        comp[nox_u_role[k]]++;
        d = dist(u_x[u], u_y[u], hx, hy);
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

static int coll(void)
{
    /* the good keeps four collectors for each house that gathers, the ordinary three, the beginner what comes with the house */
    int want = kind_ == GOOD ? COLL_GOOD * have(HOME[side_]) : kind_ == ORD ? COLL_ORD : 2;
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
    if (kind_ != BEG) {
        /* the income first, then the house that makes the first fighter: it saves for them, before anything else. The fighter's
         * house waits for the one it needs to be finished, and the sand waits with it. */
        k = HOME[side_];
        if (!placed(k)) {
            return afford(nox_b_sand[k], nox_b_helium[k]) && put(k);
        }
        if (kind_ == GOOD && placed(HOME[side_]) < 2 && coll_count() >= 4 && g_sand[0] >= EXTRA_HOME_SAND &&
            afford(nox_b_sand[HOME[side_]], nox_b_helium[HOME[side_]])) {
            /* a second house that gathers, once the first has its collectors and the sand is there */
            return put(HOME[side_]);
        }
        k = ARMY[side_];
        if (!placed(k) && (nox_b_needs[k] == NOX_NONE || placed(nox_b_needs[k]))) {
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
        if (!have(TURRET[side_])) {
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
        if (n >= 3 * GROUP[kind_]) {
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
        if (!needs_ok(nox_u_needs[k]) || !have(nox_u_made_at[k])) {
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

/* One order at most: the beginner builds, then sends six; the ordinary and the good defend first, come home when half is lost,
 * power, collectors, houses, then the group, then fighters. */
static void act(void)
{
    int comp[3] = {0, 0, 0}, tx = 0, ty = 0, thr;
    look();
    thr = scan(comp, &tx, &ty);
    if (kind_ != BEG) {
        if (thr && send_group(kind_ == GOOD ? THR_GOOD : NOX_STOP, NOX_ATTACK, tx, ty) > 0) {
            return;
        }
        if (retreat()) {
            return;
        }
        if (power()) {
            return;
        }
    }
    if (scout()) {
        return;
    }
    if (retarget()) {
        return;
    }
    if (kind_ != BEG && !placed(HOME[side_])) {
        /* the house that gathers is gone: the sand is kept for it, nothing else is paid until it stands */
        build();
        return;
    }
    if (coll()) {
        return;
    }
    if (kind_ != BEG && count_mode(NOX_STOP) + count_mode(NOX_ATTACK) < 4 && role_count(0) + role_count(1) + role_count(2) < EARLY_OF[kind_]) {
        if (units(comp)) {               /* a few fighters before the houses: the base is not left empty */
            return;
        }
    }
    if (build()) {
        return;
    }
    /* a group that has waited for 2 minutes goes out with 4: the sand may never make the full one */
    if (launch((int)nox_ticks() - last_go > STALE ? 4 : kind_ == GOOD && comp[0] + comp[1] + comp[2] <= 2 ? 8 : GROUP[kind_])) {
        return;
    }
    if (!units(comp) && kind_ == BEG) {
        extra();
    }
}

#ifdef NOX_TUNE
/* MN_TUNE, for sweeps: "t=a,b,..." sets the table of ai.c in order: PAY (9: level, then side), DIG (3), MAXW (3), FIRSTW (3) */
static void tune(void)
{
    const char *env = getenv("MN_TUNE"), *p;
    char *e;
    int i;
    if (!env || !(p = strstr(env, "t="))) {
        return;
    }
    p += 2;
    for (i = 0; i < 18 && *p; i++) {
        nox_tune((nox_u8)i, (nox_u16)strtol(p, &e, 10));
        p = e;
        if (*p == ',') {
            p++;
        }
    }
}
#endif

int main(int argc, char **argv)
{
    int kind, level, map, sp, sc_side, seed, limit, i, w, verb = 0, b, n;
    nox_u16 t;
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
    rs = (unsigned long)seed * 2654435761UL + (unsigned long)kind;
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
        if (nox_ticks() % PERIOD[kind] == 0) {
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
