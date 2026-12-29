/* playcli: the replay driver of tools/playcli.py. Not part of the rules core: it includes the core's files and reads their state.
 * Only the orders change the game, through the core's own calls; the core's files are not changed.
 *
 * Input on stdin, one line each. Entries are numbered from 0 in order:
 *   START M <mission index> <seed>                    a mission: nox_msn_rules[index] (missions.h)
 *   START W <side a> <side b> <level> <map> <seed>    a free war, set up as pc/game.c free_game sets it
 *   ORD <text>      an order now: build K X Y | make B K N | field B X Y | fire B X Y | move U X Y | attack U X Y | stop U | hit U T | close
 *                   B: our building number, or k<kind> (the first of ours of that kind)
 *                   U: unit numbers as 3,5,9, or all, or k<kind>
 *                   T: a target code: an enemy unit e<n> is 40 + n; an enemy building eb<n> is (24 + n) | 128
 *   GOAL <bits> <x> <y> <need>   a get-out goal: the named units (bit i of the tags) within 2 tiles of x,y, need of them (no entry)
 *   ADV <tick>      run on to this tick, silently (a replay of an earlier wait)
 *   WAIT <seconds> [q]  run on up to this long; stops early on what matters (see stop_now) and prints what the player saw.
 *                   hits never stop it (they are counted); q: finished buildings do not stop it either; losses and words still do
 *   Q STATUS | Q LOOK | Q CAN | Q END    what the player may see now
 * After each entry: S <n> <tick> <checksum>.
 * Results: R <n> <code> <a> <b> <c> after an ORD (code 0 is OK: a units taken, b skipped, c the code of the first skipped one),
 *          W <n> <tick> <sand before> <sand after> <helium before> <helium after> <winner>, E <n> <tick> ... during a WAIT.
 *          WS <n> <say>: the words that are up when an order is refused by them (-1 none; 0 the task; else the mission's list)
 * Codes are the enum below; playcli.py has their words. A bad script prints ERR and exits 2.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nox_int.h"
#include "mission.h"
#include "missions.h"
#include "maps/maps.h"

#define WORDS_TICKS 120            /* the words of a mission stay up 12 s (pc/hand.c HAND_SAY_TICKS) */
#define MAX_TICK 36000             /* an hour of game: the core's tick is 16 bits, this keeps far away from its wrap */
#define LOOK_RANGE 6               /* tiles from the base where a building may stand (NEAR_BASE) */
#define NONE_WINNER 255

enum {
    R_OK, R_NOT_OWN_KIND, R_MISSION, R_MAX, R_NEEDS, R_SAND, R_HE, R_SAND_BELOW, R_BLOCKED, R_SIGNAL, R_FAR, R_EDGE, R_CANT,
    R_QUEUE_FULL, R_QUEUE_OTHER, R_BUILDING, R_CHARGING, R_NO_BLD, R_NOT_MAKER, R_NO_UNIT, R_UNIT_AUTO, R_UNIT_BUSY,
    R_NO_TARGET, R_CANT_SHOOT, R_NOT_HOST, R_NO_BIG, R_SHADOW, R_NO_LINE, R_TILE, R_WORDS, R_OVER, R_NO_MATCH, R_BAD
};

static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

static int started, live, cur_n, stop_now;
static int words_say = -1;                 /* the words that are up: the number in the mission's list (0 the task), -1 none */
static int quiet_wait;                     /* WAIT <s> q: finished buildings are listed but do not stop the wait */
static nox_u16 words_until;                /* the words are up while g_tick is below this */
static int shots_n;
static nox_u8 shot_a[NOX_EVENTS], shot_b[NOX_EVENTS];
static nox_u8 pu_k[NOX_UNITS], pu_x[NOX_UNITS], pu_y[NOX_UNITS], pu_hp[NOX_UNITS], vis_prev[NOX_UNITS], pu_hid[NOX_UNITS];
static nox_u8 pb_k[NOX_BLDS], pb_x[NOX_BLDS], pb_y[NOX_BLDS], pb_hp[NOX_BLDS], pb_l[NOX_BLDS];
static nox_u8 mb_known[NOX_BLDS], mb_k[NOX_BLDS], mb_x[NOX_BLDS], mb_y[NOX_BLDS];
static nox_u8 memg[NOX_TILES];             /* the ground last seen: 255 never */
static nox_u16 st_made[2][2][24], st_lost[2][2][24];   /* side (0 ours, 1 theirs), 0 unit 1 building, kind */
static nox_u8 me_side, them_side;
/* a get-out goal (GOAL line): the one "at" win line of the mission. Counted here the way mission.c counts it, for the words only:
 * named units within 2 tiles of the place, and how many ticks in a row that is enough. */
static int goal_on;
static nox_u8 goal_mask, goal_x, goal_y, goal_need;
static nox_u16 goal_held;                  /* ticks in a row with enough of them there */
static nox_u8 goal_here;                   /* the names (bits) that are there now */

/* the fog: 0 never seen, 1 seen before, 2 or more (FOG_FRESH 3 fades to 2) seen now (see_mark, fight.c) */
#define SEE(x, y) (s_fog[0][NOX_CELL((x), (y))] >= 2)
#define EMIT if (live) printf("E %d %u", cur_n, (unsigned)g_tick)
#define OWN_U(u) ((u) < NOX_UPS)
#define HAS_UNIT(u) (u_kind[u] != NOX_NONE)

/* ---- what the player may use ---- */
/* a finished building of ours of this kind */
static int finished_kind(int k)
{
    int b;
    for (b = 0; b < NOX_BPS; b++) if (b_kind[b] == k && b_left[b] == 0) return 1;
    return 0;
}

static int words_left(void)
{
    return g_tick < words_until ? (int)((words_until - g_tick + 9) / 10) : 0;
}

/* the first code that stops an order of ours now: words, the war over */
static int order_block(int *arg)
{
    *arg = 0;
    if (nox_winner() != NONE_WINNER) return R_OVER;
    if (g_tick < words_until) {
        *arg = words_left();
        printf("WS %d %d\n", cur_n, words_say);
        return R_WORDS;
    }
    return R_OK;
}

/* ---- events and bookkeeping, one tick at a time ---- */
static void scan_events(void)
{
    int i;
    shots_n = 0;
    for (i = 0; i < g_nev; i++) {
        if (g_ev[i][0] == NOX_EV_SHOT) {
            if (shots_n < NOX_EVENTS) {
                shot_a[shots_n] = g_ev[i][1];
                shot_b[shots_n] = g_ev[i][2];
                shots_n++;
            }
        } else if (g_ev[i][0] == NOX_EV_SAY) {
            words_until = (nox_u16)(g_tick + WORDS_TICKS);
            words_say = g_ev[i][1];
            EMIT, printf(" SAY %d\n", g_ev[i][1]);
            stop_now = 1;
        }
    }
}

/* the shot that hit target code t, or NONE */
static int find_shot(int t)
{
    int i;
    for (i = 0; i < shots_n; i++) if (shot_b[i] == t) return i;
    return -1;
}

/* the shooter of a shot, for a line of what was seen: A <U|B|-> kind x y seen */
static void print_attacker(int i)
{
    int code, g, kind = -1, x = 0, y = 0, seen = 0;
    char what = '-';
    if (!live) return;
    if (i < 0) {
        printf(" A - -1 0 0 0\n");
        return;
    }
    code = shot_a[i];
    if (code & NOX_BLD) {
        g = code & 127;
        what = 'B';
        if (b_kind[g] != NOX_NONE) { kind = b_kind[g]; x = b_x[g]; y = b_y[g]; }
        else { kind = pb_k[g]; x = pb_x[g]; y = pb_y[g]; }
    } else {
        g = code;
        what = 'U';
        if (u_kind[g] != NOX_NONE) { kind = u_kind[g]; x = u_x[g]; y = u_y[g]; }
        else { kind = pu_k[g]; x = pu_x[g]; y = pu_y[g]; }
    }
    if (kind == NOX_NONE) kind = -1;
    seen = SEE(x, y) ? 1 : 0;
    printf(" A %c %d %d %d %d\n", what, kind, x, y, seen);
}

/* what changed since the last tick: losses, finished buildings, sightings, the ground seen. Our own things that are hit stop a wait. */
static void watch(void)
{
    int u, b, sl, t;
    nox_u8 nk, pk, nb, pbk;
    for (u = 0; u < NOX_UNITS; u++) {
        nk = u_kind[u];
        pk = pu_k[u];
        sl = OWN_U(u) ? 0 : 1;
        if (pk != nk) {
            if (pk != NOX_NONE) {
                st_lost[sl][0][pk]++;
                if (OWN_U(u)) {
                    EMIT, printf(" LOST U %d %d %d %d\n", u, pk, pu_x[u], pu_y[u]);
                    print_attacker(find_shot(u));
                    stop_now = 1;
                } else if (SEE(pu_x[u], pu_y[u])) {
                    /* a hidden Remnant unit is not named: the player never saw what it was (kind 255 = something) */
                    if (pu_hid[u]) {
                        EMIT, printf(" KILL U -1 255 %d %d\n", pu_x[u], pu_y[u]);
                    } else {
                        EMIT, printf(" KILL U %d %d %d %d\n", u - NOX_UPS, pk, pu_x[u], pu_y[u]);
                    }
                }
            }
            if (nk != NOX_NONE) st_made[sl][0][nk]++;
        } else if (nk != NOX_NONE && OWN_U(u) && u_hp[u] < pu_hp[u]) {
            EMIT, printf(" HIT U %d %d %d %d\n", u, nk, u_x[u], u_y[u]);
            print_attacker(find_shot(u));
        }
    }
    for (b = 0; b < NOX_BLDS; b++) {
        nb = b_kind[b];
        pbk = pb_k[b];
        sl = NOX_BSLOT(b) ? 1 : 0;
        if (pbk != nb) {
            if (pbk != NOX_NONE) {
                st_lost[sl][1][pbk]++;
                if (!NOX_BSLOT(b)) {
                    EMIT, printf(" LOST B %d %d %d %d\n", b, pbk, pb_x[b], pb_y[b]);
                    print_attacker(find_shot(b | NOX_BLD));
                    stop_now = 1;
                } else if (SEE(pb_x[b], pb_y[b])) {
                    EMIT, printf(" KILL B %d %d %d %d\n", b - NOX_BPS, pbk, pb_x[b], pb_y[b]);
                }
            }
        } else if (nb != NOX_NONE && !NOX_BSLOT(b) && pb_l[b] && !b_left[b]) {
            st_made[0][1][nb]++;
            EMIT, printf(" DONE B %d %d %d %d\n", b, nb, b_x[b], b_y[b]);
            if (!quiet_wait) stop_now = 1;
        } else if (nb != NOX_NONE && NOX_BSLOT(b) && pb_l[b] && !b_left[b]) {
            st_made[1][1][nb]++;                 /* a finished building of theirs: counted for the end line, not reported */
        } else if (nb != NOX_NONE && !NOX_BSLOT(b) && b_hp[b] < pb_hp[b]) {
            EMIT, printf(" HIT B %d %d %d %d\n", b, nb, b_x[b], b_y[b]);
            print_attacker(find_shot(b | NOX_BLD));
        }
    }
    /* sightings: enemy units and buildings that come into view */
    for (u = NOX_UPS; u < NOX_UNITS; u++) {
        int vis = u_kind[u] != NOX_NONE && u_mode[u] != NOX_UNDER && SEE(u_x[u], u_y[u]) && !NOX_HIDDEN(u);
        if (vis && !vis_prev[u]) {
            EMIT, printf(" SEEN U %d %d %d %d\n", u - NOX_UPS, u_kind[u], u_x[u], u_y[u]);
        }
        vis_prev[u] = (nox_u8)vis;
    }
    for (b = NOX_BPS; b < NOX_BLDS; b++) {
        if (b_kind[b] != NOX_NONE && SEE(b_x[b], b_y[b])) {
            if (!mb_known[b]) {
                EMIT, printf(" SEEN B %d %d %d %d\n", b - NOX_BPS, b_kind[b], b_x[b], b_y[b]);
            }
            mb_known[b] = 1;
            mb_k[b] = b_kind[b];
            mb_x[b] = b_x[b];
            mb_y[b] = b_y[b];
        } else if (mb_known[b] && SEE(mb_x[b], mb_y[b]) &&
                   (b_kind[b] == NOX_NONE || b_kind[b] != mb_k[b] || b_x[b] != mb_x[b] || b_y[b] != mb_y[b])) {
            mb_known[b] = 0;
        }
    }
    for (t = 0; t < NOX_TILES; t++) {
        int x = t & (NOX_W - 1), y = t >> NOX_WS;
        if (SEE(x, y)) memg[t] = (nox_u8)(m_ground[t] & 7);
    }
    for (u = 0; u < NOX_UNITS; u++) {
        pu_k[u] = u_kind[u];
        pu_x[u] = u_x[u];
        pu_y[u] = u_y[u];
        pu_hp[u] = u_hp[u];
        pu_hid[u] = (HAS_UNIT(u) && NOX_HIDDEN(u)) ? 1 : 0;
    }
    for (b = 0; b < NOX_BLDS; b++) {
        pb_k[b] = b_kind[b];
        pb_x[b] = b_x[b];
        pb_y[b] = b_y[b];
        pb_hp[b] = b_hp[b];
        pb_l[b] = b_left[b];
    }
}

/* mission.c's within (radius 2) */
static int goal_near(nox_u8 x, nox_u8 y)
{
    return (nox_u8)(x + 2 - goal_x) <= 4 && (nox_u8)(y + 2 - goal_y) <= 4;
}

static void goal_watch(void)
{
    int i, n = 0;
    nox_u8 here = 0;
    if (!goal_on) return;
    for (i = 0; i < 8; i++) {
        nox_u8 t;
        if (!(goal_mask & (1 << i))) continue;
        t = g_tag[i];
        if (t < NOX_BLD && goal_near(u_x[t], u_y[t])) {
            here |= (nox_u8)(1 << i);
            n++;
        }
    }
    goal_here = here;
    if (n >= goal_need) {
        if (goal_held < 65535) goal_held++;
    } else {
        goal_held = 0;
    }
}

static void step(void)
{
    nox_tick();
    scan_events();
    watch();
    goal_watch();
}

/* the state at the start, before any tick: what the player has seen, and the things as they stand */
static void prime(void)
{
    int t;
    for (t = 0; t < NOX_TILES; t++) memg[t] = 255;
    memset(pu_k, NOX_NONE, sizeof pu_k);
    memset(pb_k, NOX_NONE, sizeof pb_k);
    memset(st_made, 0, sizeof st_made);
    memset(st_lost, 0, sizeof st_lost);
    memset(mb_known, 0, sizeof mb_known);
    memset(vis_prev, 0, sizeof vis_prev);
    shots_n = 0;
    live = 0;
    watch();
    memset(st_made, 0, sizeof st_made);
    memset(st_lost, 0, sizeof st_lost);
}

/* ---- starts ---- */
static int start_mission(int idx, int seed)
{
    if (idx < 0 || idx >= 18 || !nox_msn_rules[idx] || !nox_msn_map[idx]) return 0;
    if (nox_mission(nox_msn_rules[idx], nox_msn_map[idx], (nox_u16)seed)) return 0;
    me_side = g_side[0];
    them_side = g_side[1];
    words_until = WORDS_TICKS;     /* the task is up at the start: a player reads it before any click */
    words_say = 0;
    prime();
    return 1;
}

static int start_war(int a, int b, int level, int map, int seed)
{
    if (a < 0 || a > 2 || b < 0 || b > 2 || a == b || map < 0 || map > 7 || level < 0 || level > 2) return 0;
    nox_start(MAPS[map], (nox_u8)a, (nox_u8)b, (nox_u8)(seed % NOX_SUN_LOOP), (nox_u16)seed);
    nox_put_bld(MAIN[a], 3, 3);
    nox_put_bld(MAIN[b], 26, 27);
    nox_computer(1);
    nox_level(1, (nox_u8)level);
    me_side = g_side[0];
    them_side = g_side[1];
    words_until = 0;
    prime();
    return 1;
}

/* ---- finding things by what the script says ---- */
/* our building: a number, or k<kind> for the first of ours of that kind; -1 none */
static int find_bld(const char *t)
{
    int b, k;
    if (t[0] == 'k') {
        k = atoi(t + 1);
        for (b = 0; b < NOX_BPS; b++) if (b_kind[b] == k) return b;
        return -1;
    }
    b = atoi(t);
    if (b < 0 || b >= NOX_BPS || b_kind[b] == NOX_NONE) return -1;
    return b;
}

/* our units: fills sel[] (own unit numbers); returns the number of units named, -1 when the text is wrong */
static int find_units(const char *t, nox_u8 *sel)
{
    int u, n = 0, k;
    memset(sel, 0, NOX_UPS);
    if (!strcmp(t, "all")) {
        for (u = 0; u < NOX_UPS; u++) if (u_kind[u] != NOX_NONE) { sel[u] = 1; n++; }
        return n;
    }
    if (t[0] == 'k') {
        k = atoi(t + 1);
        for (u = 0; u < NOX_UPS; u++) if (u_kind[u] == k) { sel[u] = 1; n++; }
        return n;
    }
    {
        char buf[256];
        char *p, *tok;
        strncpy(buf, t, sizeof buf - 1);
        buf[sizeof buf - 1] = 0;
        for (p = buf; *p; p++) if (*p == ',') *p = ' ';
        for (tok = strtok(buf, " "); tok; tok = strtok(NULL, " ")) {
            u = atoi(tok);
            if (u < 0 || u >= NOX_UPS) return -1;
            if (!sel[u]) { sel[u] = 1; n++; }
        }
    }
    return n;
}

/* why one of our units cannot take an order now (0: it can) */
static int unit_block(int u, int *arg)
{
    *arg = 0;
    if (u_kind[u] == NOX_NONE) return R_NO_UNIT;
    if (u_kind[u] == NOX_U_MOTE || u_kind[u] == NOX_U_HAULER) return R_UNIT_AUTO;
    if (u_mode[u] == NOX_UNDER) { *arg = 1; return R_UNIT_BUSY; }
    if (u_mode[u] == NOX_FLY) { *arg = 2; return R_UNIT_BUSY; }
    return R_OK;
}

static int in_map(int x, int y)
{
    return x >= 1 && y >= 1 && x <= 30 && y <= 30;
}

/* ---- the building reasons, as the PC's build list says them ---- */
static int price_block(nox_u16 sand, nox_u8 helium, int *arg)
{
    *arg = 0;
    if (g_sand[0] < sand) { *arg = sand; return R_SAND; }
    if (g_he4[0] < (nox_u16)helium * 4) { *arg = helium; return R_HE; }
    return R_OK;
}

static int build_block(int k, int *arg)
{
    int ok = nox_may_build((nox_u8)k);
    *arg = 0;
    if (!ok) return R_MISSION;
    if (g_nb[0] >= NOX_BPS) return R_MAX;
    if (nox_b_needs[k] != NOX_NONE && !finished_kind(nox_b_needs[k])) { *arg = nox_b_needs[k]; return R_NEEDS; }
    return price_block(nox_b_sand[k], nox_b_helium[k], arg);
}

/* the ground and the place, as the PC checks them; R_OK when the core will build there.
   at[0], at[1]: the footprint tile that refuses; at[2]: what stands there (m_occ, 0 for the ground) */
static int place_block(int k, int x, int y, int *at)
{
    int w = nox_b_w[k], h = nox_b_h[k], i, j, t, g, near = 0, b;
    at[0] = x;
    at[1] = y;
    at[2] = 0;
    if (x < 1 || y < 1 || x + w >= NOX_W || y + h >= NOX_W) return R_EDGE;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            t = (y + j) * NOX_W + x + i;
            g = m_ground[t];
            at[0] = x + i;
            at[1] = y + j;
            at[2] = m_occ[t];
            if (m_occ[t] || (g & SHUT_WALK)) return R_BLOCKED;
            if ((g & 7) == NOX_G_SAND || (g & 7) == NOX_G_DARK) return R_SAND_BELOW;
        }
    }
    if (nox_b_side[k] == NOX_SIDE_QUORUM && k != NOX_B_CORE) return s_sig[NOX_CELL(x, y)] ? R_OK : R_SIGNAL;
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        if (b_x[b] - x <= LOOK_RANGE && x - b_x[b] <= LOOK_RANGE && b_y[b] - y <= LOOK_RANGE && y - b_y[b] <= LOOK_RANGE) near = 1;
    }
    return near ? R_OK : R_FAR;
}

/* ---- orders ---- */
static void order_build(int k, int x, int y)
{
    int arg, r, at[3];
    if (k < 0 || k >= NOX_NBLDS || nox_b_side[k] != g_side[0]) { printf("R %d %d 0 0 0\n", cur_n, R_NOT_OWN_KIND); return; }
    r = order_block(&arg);
    if (!r) r = build_block(k, &arg);
    if (!r && !in_map(x, y)) r = R_TILE;
    if (!r) r = place_block(k, x, y, at);
    if (r == R_BLOCKED || r == R_SAND_BELOW) { printf("R %d %d %d %d %d\n", cur_n, r, at[2], at[0], at[1]); return; }
    if (!r && !nox_can_build((nox_u8)k, (nox_u8)x, (nox_u8)y)) r = R_CANT;
    if (!r) {
        nox_u8 nb = nox_build((nox_u8)k, (nox_u8)x, (nox_u8)y);
        if (nb == NOX_NONE) r = R_CANT;
        else { printf("R %d 0 %d 0 0\n", cur_n, nb); return; }
    }
    printf("R %d %d %d 0 0\n", cur_n, r, arg);
}

/* why a building of ours can make one more pack of this unit now (R_OK: it can; the core pays when it queues) */
static int make_block(int b, int k, int *arg)
{
    int r;
    *arg = 0;
    r = order_block(arg);
    if (r) return r;
    if (k < 0 || k >= NOX_NUNITS || nox_u_side[k] != g_side[0]) return R_NOT_OWN_KIND;
    if (!nox_may_make((nox_u8)k)) return R_MISSION;
    if (nox_u_made_at[k] != b_kind[b]) { *arg = nox_u_made_at[k]; return R_NOT_MAKER; }
    if (b_left[b]) { *arg = (b_left[b] * 4 + 9) / 10; return R_BUILDING; }
    if (nox_u_needs[k] != NOX_NONE && !finished_kind(nox_u_needs[k])) { *arg = nox_u_needs[k]; return R_NEEDS; }
    if (b_qn[b] >= NOX_QUEUE) return R_QUEUE_FULL;
    if (b_qn[b] && b_qk[b] != k) { *arg = b_qk[b]; return R_QUEUE_OTHER; }
    return price_block(nox_u_sand[k], nox_u_helium[k], arg);
}

static void order_make(int b, int k, int n)
{
    int arg = 0, r = R_OK, done = 0;
    if (b < 0) { printf("R %d %d 0 0 0\n", cur_n, R_NO_BLD); return; }
    while (done < n) {
        r = make_block(b, k, &arg);
        if (r) break;
        if (!nox_make((nox_u8)b, (nox_u8)k)) { r = R_CANT; break; }
        done++;
    }
    if (done) printf("R %d 0 %d %d %d %d\n", cur_n, done, n - done, r, arg);
    else printf("R %d %d %d 0 0\n", cur_n, r, arg);
}

static void order_field(int b, int x, int y)
{
    int arg = 0, r;
    if (b < 0) { printf("R %d %d 0 0 0\n", cur_n, R_NO_BLD); return; }
    r = order_block(&arg);
    if (r) { printf("R %d %d 0 0 0\n", cur_n, r); return; }
    if (b_kind[b] != NOX_B_HIVE && b_kind[b] != NOX_B_REFINERY) { printf("R %d %d 0 0 0\n", cur_n, R_NOT_HOST); return; }
    if (!in_map(x, y)) { printf("R %d %d 0 0 0\n", cur_n, R_TILE); return; }
    nox_field((nox_u8)b, (nox_u8)x, (nox_u8)y);
    printf("R %d 0 1 0 0\n", cur_n);
}

static void order_fire(int b, int x, int y)
{
    int k, arg = 0, r;
    if (b < 0) { printf("R %d %d 0 0 0\n", cur_n, R_NO_BLD); return; }
    r = order_block(&arg);
    k = b_kind[b];
    if (!r && k != NOX_B_GLASS && k != NOX_B_DRIVER && k != NOX_B_HAMMER) r = R_NO_BIG;
    if (!r && b_left[b]) { r = R_BUILDING; arg = (b_left[b] * 4 + 9) / 10; }
    if (!r) {
        nox_u8 need = k == NOX_B_GLASS ? GLASS_CHG : k == NOX_B_DRIVER ? DRIVER_CHG : HAMMER_CHG;
        if (b_chg[b] < need) { r = R_CHARGING; arg = ((need - b_chg[b]) * 8 + 9) / 10; }
    }
    if (!r && !in_map(x, y)) r = R_TILE;
    if (!r && k == NOX_B_GLASS && (NOX_DARK(y) || NOX_DARK(b_y[b]))) r = R_SHADOW;
    if (!r && k == NOX_B_DRIVER) r = price_block(DRIVER_SAND, 0, &arg);
    if (!r) {
        if (nox_fire((nox_u8)b, (nox_u8)x, (nox_u8)y)) { printf("R %d 0 1 0 0\n", cur_n); return; }
        r = k == NOX_B_HAMMER ? R_NO_LINE : R_CANT;
    }
    printf("R %d %d %d 0 0\n", cur_n, r, arg);
}

/* a unit order (move, attack, stop): each named unit that can take it, or the first reason */
static void order_units(const char *ut, int mode, int x, int y, int stop)
{
    nox_u8 sel[NOX_UPS];
    int u, n, acc = 0, skip = 0, first = 0, arg, r;
    r = order_block(&arg);
    if (r) { printf("R %d %d %d 0 0\n", cur_n, r, arg); return; }
    if (!stop && !in_map(x, y)) { printf("R %d %d 0 0 0\n", cur_n, R_TILE); return; }
    n = find_units(ut, sel);
    if (n < 0) { printf("R %d %d 0 0 0\n", cur_n, R_BAD); return; }
    if (n == 0) { printf("R %d %d 0 0 0\n", cur_n, R_NO_UNIT); return; }
    for (u = 0; u < NOX_UPS; u++) {
        int m = mode;
        if (!sel[u]) continue;
        r = unit_block(u, &arg);
        if (r) { if (!skip) first = r * 1000 + arg; skip++; continue; }
        if (!stop && mode == NOX_ATTACK && (m_ground[NOX_TILE(x, y)] & 7) == NOX_G_BOULDER) m = NOX_ATTACK;
        if (!stop && mode == NOX_MOVE && (m_ground[NOX_TILE(x, y)] & 7) == NOX_G_BOULDER &&
            (u_kind[u] == NOX_U_TROOPER || u_kind[u] == NOX_U_OX)) m = NOX_ATTACK;
        nox_order((nox_u8)u, stop ? NOX_STOP : (nox_u8)m, (nox_u8)x, (nox_u8)y);
        acc++;
    }
    if (!acc) {
        printf("R %d %d %d 0 0\n", cur_n, first / 1000, first % 1000);
        return;
    }
    printf("R %d 0 %d %d %d %d\n", cur_n, acc, skip, skip ? first / 1000 : 0, skip ? first % 1000 : 0);
}

static void order_hit(const char *ut, int t)
{
    nox_u8 sel[NOX_UPS];
    int u, n, acc = 0, skip = 0, arg = 0, r, first = 0, nt = t;
    r = order_block(&arg);
    if (r) { printf("R %d %d %d 0 0\n", cur_n, r, arg); return; }
    n = find_units(ut, sel);
    if (n < 0) { printf("R %d %d 0 0 0\n", cur_n, R_BAD); return; }
    if (n == 0) { printf("R %d %d 0 0 0\n", cur_n, R_NO_UNIT); return; }
    if (nt & NOX_BLD) {
        int b = nt & 127;
        if (b < NOX_BPS || b >= NOX_BLDS || b_kind[b] == NOX_NONE || !SEE(b_x[b], b_y[b])) { printf("R %d %d 0 0 0\n", cur_n, R_NO_TARGET); return; }
    } else {
        if (nt < NOX_UPS || nt >= NOX_UNITS || u_kind[nt] == NOX_NONE || u_mode[nt] == NOX_UNDER || !SEE(u_x[nt], u_y[nt]) || NOX_HIDDEN(nt)) {
            printf("R %d %d 0 0 0\n", cur_n, R_NO_TARGET);
            return;
        }
    }
    for (u = 0; u < NOX_UPS; u++) {
        if (!sel[u]) continue;
        r = unit_block(u, &arg);
        if (!r && !nox_u_damage[u_kind[u]]) r = R_CANT_SHOOT;
        if (r) { if (!skip) first = r; skip++; continue; }
        nox_hit((nox_u8)u, (nox_u8)t);
        acc++;
    }
    if (!acc) { printf("R %d %d 0 0 0\n", cur_n, first); return; }
    printf("R %d 0 %d %d %d\n", cur_n, acc, skip, first);
}

/* close: a click closes the words of a mission at once (pc/hand.c hand_frame eats the click); R 0 1 closed them, R 0 0 none were up */
static void order_close(void)
{
    if (g_tick < words_until) {
        words_until = (nox_u16)g_tick;
        printf("R %d 0 1 0 0\n", cur_n);
    } else {
        printf("R %d 0 0 0 0\n", cur_n);
    }
}

/* an ORD line: its text after the word ORD */
static void do_order(char *text)
{
    char *w[8];
    int nw = 0;
    char *tok;
    char buf[256];
    strncpy(buf, text, sizeof buf - 1);
    buf[sizeof buf - 1] = 0;
    for (tok = strtok(buf, " \t\r\n"); tok && nw < 8; tok = strtok(NULL, " \t\r\n")) w[nw++] = tok;
    if (!nw) { printf("R %d %d 0 0 0\n", cur_n, R_BAD); return; }
    if (!strcmp(w[0], "build") && nw == 4) order_build(atoi(w[1]), atoi(w[2]), atoi(w[3]));
    else if (!strcmp(w[0], "make") && nw == 4) {
        int b = find_bld(w[1]);
        order_make(b, atoi(w[2]), atoi(w[3]));
    } else if (!strcmp(w[0], "field") && nw == 4) order_field(find_bld(w[1]), atoi(w[2]), atoi(w[3]));
    else if (!strcmp(w[0], "fire") && nw == 4) order_fire(find_bld(w[1]), atoi(w[2]), atoi(w[3]));
    else if (!strcmp(w[0], "move") && nw == 4) order_units(w[1], NOX_MOVE, atoi(w[2]), atoi(w[3]), 0);
    else if (!strcmp(w[0], "attack") && nw == 4) order_units(w[1], NOX_ATTACK, atoi(w[2]), atoi(w[3]), 0);
    else if (!strcmp(w[0], "stop") && nw == 2) order_units(w[1], NOX_STOP, 0, 0, 1);
    else if (!strcmp(w[0], "hit") && nw == 3) order_hit(w[1], atoi(w[2]));
    else if (!strcmp(w[0], "close") && nw == 1) order_close();
    else { printf("R %d %d 0 0 0\n", cur_n, R_BAD); }
}

/* ---- waits and runs ---- */
static void run_to(int tick)
{
    while (g_tick < tick && nox_winner() == NONE_WINNER) step();
}

static void do_wait(int secs)
{
    int i, n = secs * 10;
    nox_u16 sand0 = g_sand[0], sand1;
    nox_u16 he0 = (nox_u16)(g_he4[0] / 4), he1;
    stop_now = 0;
    live = 1;
    for (i = 0; i < n && nox_winner() == NONE_WINNER; i++) {
        step();
        if (stop_now) break;
    }
    live = 0;
    if (nox_winner() != NONE_WINNER) printf("E %d %u END %d\n", cur_n, (unsigned)g_tick, nox_winner());
    sand1 = g_sand[0];
    he1 = (nox_u16)(g_he4[0] / 4);
    printf("W %d %u %u %u %u %u %d\n", cur_n, (unsigned)g_tick, (unsigned)sand0, (unsigned)sand1, (unsigned)he0, (unsigned)he1,
           nox_winner() == NONE_WINNER ? -1 : (int)nox_winner());
}

/* ---- what the player sees ---- */
static void q_status(void)
{
    int u, b, t, y;
    printf("V %u %u %u %u %u %u %d %d %d %d %d\n", (unsigned)g_tick, (unsigned)g_sand[0], (unsigned)(g_he4[0] / 4),
           (unsigned)g_made[0], (unsigned)g_used[0], (unsigned)g_front, (unsigned)g_limit, nox_winner() == NONE_WINNER ? -1 : (int)nox_winner(),
           (int)me_side, (int)them_side, words_left());
    for (u = 0; u < NOX_UPS; u++) {
        if (u_kind[u] == NOX_NONE) continue;
        printf("U %d %d %d %d %d %d %d %d %d %d %d %d\n", u, u_kind[u], u_x[u], u_y[u], u_hp[u], u_mode[u], u_tx[u], u_ty[u],
               u_load[u], u_job[u], u_tgt[u], NOX_HIDDEN(u) ? 1 : 0);
    }
    for (t = 0; t < 8; t++) {                   /* TG <tag> <unit>: the named units of the mission (the tag's index in mission.tags) */
        if (g_tag[t] < NOX_UPS) printf("TG %d %d\n", t, g_tag[t]);
    }
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        printf("B %d %d %d %d %d %d %d %d %d %d\n", b, b_kind[b], b_x[b], b_y[b], b_hp[b], b_left[b], b_qn[b], b_qk[b], b_ql[b], b_chg[b]);
    }
    for (u = NOX_UPS; u < NOX_UNITS; u++) {
        if (!(u_kind[u] != NOX_NONE && u_mode[u] != NOX_UNDER && SEE(u_x[u], u_y[u]) && !NOX_HIDDEN(u))) continue;
        printf("EU %d %d %d %d %d\n", u - NOX_UPS, u_kind[u], u_x[u], u_y[u], u_hp[u]);
    }
    for (b = NOX_BPS; b < NOX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE || !SEE(b_x[b], b_y[b])) continue;
        printf("EB %d %d %d %d %d\n", b - NOX_BPS, b_kind[b], b_x[b], b_y[b], b_hp[b]);
    }
    {
        int a = -1, z = -1;
        for (y = 0; y < NOX_W; y++) if (NOX_DARK(y)) { if (a < 0) a = y; z = y; }
        printf("DK %d %d\n", a, z);
    }
    if (goal_on) printf("GO %u %u %u %u %u %u\n", (unsigned)goal_held, (unsigned)goal_need, (unsigned)goal_here, (unsigned)goal_mask,
                        (unsigned)goal_x, (unsigned)goal_y);
    (void)t;
}

static void q_look(void)
{
    int x, y, u, b;
    printf("N %u %u\n", (unsigned)g_front, (unsigned)NOX_SUN_ROWS);
    for (y = 0; y < NOX_W; y++) {
        printf("G %d ", y);
        for (x = 0; x < NOX_W; x++) {
            int t = NOX_TILE(x, y);
            putchar(memg[t] == 255 ? '7' : '0' + memg[t]);
        }
        printf("\nF %d ", y);
        for (x = 0; x < NOX_W; x++) {
            int f = s_fog[0][NOX_CELL(x, y)];
            putchar('0' + (f == 0 ? 0 : f >= 2 ? 2 : 1));
        }
        printf("\nD %d %d\n", y, NOX_DARK(y) ? 1 : 0);
    }
    for (b = 0; b < NOX_BLDS; b++) {
        int own = !NOX_BSLOT(b);
        if (own) {
            if (b_kind[b] != NOX_NONE)
                printf("OB %d %d %d %d %d %d 1 1\n", b, b_kind[b], b_x[b], b_y[b], nox_b_w[b_kind[b]], nox_b_h[b_kind[b]]);
        } else if (b_kind[b] != NOX_NONE && SEE(b_x[b], b_y[b])) {
            printf("OB %d %d %d %d %d %d 0 1\n", b - NOX_BPS, b_kind[b], b_x[b], b_y[b], nox_b_w[b_kind[b]], nox_b_h[b_kind[b]]);
        } else if (mb_known[b]) {
            printf("OB %d %d %d %d %d %d 0 0\n", b - NOX_BPS, mb_k[b], mb_x[b], mb_y[b], nox_b_w[mb_k[b]], nox_b_h[mb_k[b]]);
        }
    }
    for (u = 0; u < NOX_UNITS; u++) {
        int own = OWN_U(u);
        if (u_kind[u] == NOX_NONE) continue;
        if (!own && !(u_mode[u] != NOX_UNDER && SEE(u_x[u], u_y[u]) && !NOX_HIDDEN(u))) continue;
        printf("OU %d %d %d %d %d\n", own ? u : u - NOX_UPS, u_kind[u], u_x[u], u_y[u], own ? 1 : 0);
    }
}

/* the place for a building of ours: the nearest tiles where it may stand, to our buildings */
/* what can be built now (for each kind of our side the mission allows: its first reason, and up to 4 places nearest our buildings),
 * and what our buildings can make now (one line each) */
static void q_can(void)
{
    int k, x, y, b, i, ns, r, arg, kk, lim = 4, spots[4][2], best[4];
    printf("CV %u %u\n", (unsigned)g_sand[0], (unsigned)(g_he4[0] / 4));
    for (k = 0; k < NOX_NBLDS; k++) {
        if (nox_b_side[k] != g_side[0]) continue;
        r = build_block(k, &arg);
        ns = 0;
        for (y = 1; y <= 30; y++) {
            for (x = 1; x <= 30; x++) {
                int d = 9999, pos, at[3];
                if (!nox_can_build((nox_u8)k, (nox_u8)x, (nox_u8)y) || place_block(k, x, y, at)) continue;
                for (b = 0; b < NOX_BPS; b++) {
                    int dx, dy, dd;
                    if (b_kind[b] == NOX_NONE) continue;
                    dx = b_x[b] - x; dy = b_y[b] - y;
                    if (dx < 0) dx = -dx;
                    if (dy < 0) dy = -dy;
                    dd = dx > dy ? dx : dy;
                    if (dd < d) d = dd;
                }
                if (d == 9999) continue;
                if (ns == lim) {
                    if (d >= best[lim - 1]) continue;
                    pos = lim - 1;
                } else {
                    pos = ns++;
                }
                while (pos > 0 && best[pos - 1] > d) {
                    best[pos] = best[pos - 1];
                    spots[pos][0] = spots[pos - 1][0];
                    spots[pos][1] = spots[pos - 1][1];
                    pos--;
                }
                best[pos] = d;
                spots[pos][0] = x;
                spots[pos][1] = y;
            }
        }
        printf("CB %d %d %d %d %u %u\n", k, r ? r : (ns ? R_OK : R_CANT), arg, ns, (unsigned)nox_b_sand[k], (unsigned)nox_b_helium[k]);
        for (i = 0; i < ns; i++) printf("CP %d %d %d\n", k, spots[i][0], spots[i][1]);
    }
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        for (kk = 0; kk < NOX_NUNITS; kk++) {
            if (nox_u_made_at[kk] != b_kind[b] || nox_u_side[kk] != g_side[0]) continue;
            r = make_block(b, kk, &arg);
            printf("CM %d %d %d %d %u %u\n", b, kk, r, arg, (unsigned)nox_u_sand[kk], (unsigned)nox_u_helium[kk]);
        }
    }
}

static void q_end(void)
{
    int sl, t, k, n;
    printf("X %u %d %d %d\n", (unsigned)g_tick, nox_winner() == NONE_WINNER ? -1 : (int)nox_winner(), (int)me_side, (int)them_side);
    for (sl = 0; sl < 2; sl++) {
        for (t = 0; t < 2; t++) {
            n = t ? 24 : 18;
            for (k = 0; k < n; k++) {
                if (!st_made[sl][t][k] && !st_lost[sl][t][k]) continue;
                printf("N %d %d %d %u %u\n", sl, t, k, (unsigned)st_made[sl][t][k], (unsigned)st_lost[sl][t][k]);
            }
        }
    }
}

static void do_query(const char *what)
{
    printf("QB %s\n", what);
    if (!strcmp(what, "STATUS")) q_status();
    else if (!strcmp(what, "LOOK")) q_look();
    else if (!strcmp(what, "CAN")) q_can();
    else if (!strcmp(what, "END")) q_end();
    else printf("ERR no such query %s\n", what);
    printf("QE\n");
}

int main(void)
{
    char line[512], *p;
    int n = 0, a, b, lev, map, seed;
    while (fgets(line, sizeof line, stdin)) {
        char *w[8];
        int nw = 0;
        char *tok, copy[512];
        strncpy(copy, line, sizeof copy - 1);
        copy[sizeof copy - 1] = 0;
        p = strchr(copy, '\n');
        if (p) *p = 0;
        if (!copy[0]) continue;
        /* the order text keeps its own spaces: split only the first words */
        if (!strncmp(copy, "ORD ", 4)) {
            cur_n = n;
            do_order(copy + 4);
            printf("S %d %u %04x\n", n, (unsigned)g_tick, (unsigned)nox_checksum());
            n++;
            continue;
        }
        for (tok = strtok(copy, " "); tok && nw < 8; tok = strtok(NULL, " ")) w[nw++] = tok;
        if (!strcmp(w[0], "START") && nw >= 3) {
            if (started) { printf("ERR started twice\n"); return 2; }
            if (!strcmp(w[1], "M") && nw == 4) {
                if (!start_mission(atoi(w[2]), atoi(w[3]))) { printf("ERR mission did not start\n"); return 2; }
            } else if (!strcmp(w[1], "W") && nw == 7) {
                a = atoi(w[2]); b = atoi(w[3]); lev = atoi(w[4]); map = atoi(w[5]); seed = atoi(w[6]);
                if (!start_war(a, b, lev, map, seed)) { printf("ERR war did not start\n"); return 2; }
            } else { printf("ERR bad START\n"); return 2; }
            started = 1;
            continue;
        }
        if (!started) { printf("ERR no START before %s\n", w[0]); return 2; }
        if (!strcmp(w[0], "GOAL") && nw == 5) {                 /* GOAL <name bits> <x> <y> <need>: no entry number */
            goal_mask = (nox_u8)atoi(w[1]);
            goal_x = (nox_u8)atoi(w[2]);
            goal_y = (nox_u8)atoi(w[3]);
            goal_need = (nox_u8)atoi(w[4]);
            goal_on = 1;
            goal_held = 0;
            continue;
        }
        if (!strcmp(w[0], "ADV") && nw == 2) {
            int t = atoi(w[1]);
            if (t > MAX_TICK) { printf("ERR tick past the hour\n"); return 2; }
            cur_n = n;
            run_to(t);
        } else if (!strcmp(w[0], "WAIT") && (nw == 2 || (nw == 3 && !strcmp(w[2], "q")))) {
            int s = atoi(w[1]), left;
            cur_n = n;
            quiet_wait = nw == 3;
            if (s < 0 || s > 60) { printf("ERR wait 0 to 60 seconds\n"); return 2; }
            left = (MAX_TICK - (int)g_tick) / 10;          /* seconds left in the hour: a wait stops there */
            if (left < 0) left = 0;
            do_wait(s < left ? s : left);
        } else if (!strcmp(w[0], "Q") && nw == 2) {
            do_query(w[1]);
            continue;
        } else {
            printf("ERR bad line: %s\n", w[0]);
            return 2;
        }
        printf("S %d %u %04x\n", n, (unsigned)g_tick, (unsigned)nox_checksum());
        n++;
    }
    return 0;
}
