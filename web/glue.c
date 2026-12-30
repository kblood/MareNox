/* What the browser needs beside the core: places in memory it can write to, and the core's constants. */
#include "../core/nox_int.h"
#include "../core/maps/maps.h"
#include "../core/save.h"

nox_u8 web_map[256];
/* sizes the page must not guess; web/core.js reads them in this order */
const nox_u16 web_size[] = {NOX_W, NOX_UPS, NOX_BPS, NOX_NUNITS, NOX_NBLDS, NOX_EVENTS, NOX_SUN_ROWS, NOX_SUN_LOOP, NOX_FS,
                            NOX_LOADS, NOX_START_SAND, GLASS_CHG, DRIVER_CHG};

/* the eight maps of the PC game (core/test/game.c), in the same order */
static const nox_u8 *const WEB_MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};

nox_u8 web_maps(void) { return 8; }
/* copies a map that came with the core */
void web_take_map(nox_u8 n)
{
    const nox_u8 *m = WEB_MAPS[n & 7];
    nox_u16 i;
    for (i = 0; i < 256; i++) web_map[i] = m[i];
}
/* the two main buildings of the trial, and a computer player for the side that is not the player's (me: slot 0 or 1). 0 when the war starts; else nox_start's
 * code (1: the sides are not two different ones), and nothing is placed */
nox_u8 web_trial_as(nox_u8 a, nox_u8 b, nox_u8 front, nox_u16 seed, nox_u8 watch, nox_u8 me)
{
    static const nox_u8 main_of[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
    nox_u8 code;
    if (me > 1) me = 0;
    code = nox_start(web_map, a, b, front, seed);
    if (code) return code;
    nox_put_bld(main_of[a], 3, 3);
    nox_put_bld(main_of[b], 26, 27);
    /* the computer plays the slot that is not the player's; a watched war has it on both */
    nox_computer(1 - me);
    if (watch) nox_computer(me);
    return 0;
}
/* the war as slot 0 (the player is slot 0, the missions' way) */
nox_u8 web_trial(nox_u8 a, nox_u8 b, nox_u8 front, nox_u16 seed, nox_u8 watch)
{
    return web_trial_as(a, b, front, seed, watch, 0);
}
/* any memcpy or memset the compiler puts in */
void *memset(void *p, int c, unsigned long n) { nox_u8 *q = p; while (n--) *q++ = (nox_u8)c; return p; }
void *memcpy(void *p, const void *s, unsigned long n) { nox_u8 *q = p; const nox_u8 *r = s; while (n--) *q++ = *r++; return p; }

/* ---- the campaign: the 18 missions of core/missions.h (made by core/missions.py) ---- */
#include "../core/missions.h"
#include "../core/mission.h"
#define WEB_MISSIONS 18

nox_u8 web_msn_count(void) { return WEB_MISSIONS; }
/* 1 when the mission is made (its rules are there) */
nox_u8 web_msn_made(nox_u8 n) { return n < WEB_MISSIONS && nox_msn_rules[n] != 0; }
/* starts mission n with the seed: its map is the mission's own. 0 when all is well */
nox_u8 web_mission(nox_u8 n, nox_u16 seed)
{
    nox_u16 i;
    if (!web_msn_made(n)) return 255;
    for (i = 0; i < 256; i++) web_map[i] = nox_msn_map[n][i];
    return nox_mission(nox_msn_rules[n], web_map, seed);
}
/* word k of mission n: k 0 the task, 1 won, 2 lost, then the words of the timetable; each is English, Danish pairs
 * (k = 2 * number + lang). 0 when there is none. */
const char *web_word(nox_u8 n, nox_u16 k)
{
    if (n >= WEB_MISSIONS || !nox_msn_words[n]) return 0;
    {
        nox_u16 i;
        for (i = 0; nox_msn_words[n][i]; i++) if (i == k) return nox_msn_words[n][i];
    }
    return 0;
}
/* the goal line of mission n: lang 0 English, 1 Danish; 0 when there is none */
const char *web_goal(nox_u8 n, nox_u8 lang)
{
    if (n >= WEB_MISSIONS || !nox_msn_goal[n]) return 0;
    return nox_msn_goal[n][lang ? 1 : 0];
}
/* How far a lost mission is: the first win condition that is not met. web_progress returns 0 when none stands, 1 helium (web_prog_a
 * banked of web_prog_b), 2 things still to destroy (web_prog_a), 3 time missing (web_prog_a seconds). As in pc/game.c. */
nox_u16 web_prog_a, web_prog_b;
nox_u8 web_progress(nox_u8 n)
{
    const nox_u8 *m, *c;
    nox_u16 secs, v;
    nox_u8 i, gone;
    if (n >= WEB_MISSIONS || !nox_msn_rules[n]) return 0;
    m = nox_msn_rules[n];
    secs = (nox_u16)(nox_ticks() / 10);
    for (c = m + m[16]; *c; c += 6) {
        v = (nox_u16)(c[1] | (c[2] << 8));
        if (c[0] == NOX_MC_HELIUM && (nox_u16)(g_he4[0] >> 2) < v) {
            web_prog_a = (nox_u16)(g_he4[0] >> 2), web_prog_b = v;
            return 1;
        }
        if (c[0] == NOX_MC_GONE) {
            for (gone = 0, i = 0; i < 8; i++) if ((c[1] & (1 << i)) && g_tag[i] == NOX_GONE) gone++;
            if (gone < c[2]) {
                web_prog_a = (nox_u16)(c[2] - gone);
                return 2;
            }
        }
        if (c[0] == NOX_MC_TIME && secs < v) {
            web_prog_a = (nox_u16)(v - secs);
            return 3;
        }
    }
    return 0;
}
/* The places of a mission's win line (at, free, stand) or its lose line: web_win_places / web_lose_places give their number
 * (8 at most); web_win_get(i, j) and web_lose_get(i, j) give the byte j of place i: x, y, then the radius in tiles (2 for at,
 * never 0). The byte 16 of a rule block is where its win list starts, 17 where its lose list starts (core/mission.h).
 * The same reading as pc/game.c mission_places. */
static nox_u8 win_pl[24], lose_pl[24];
static nox_u8 places_into(nox_u8 *pl, nox_u8 n, nox_u8 list)
{
    const nox_u8 *c;
    nox_u8 k = 0;
    if (n >= WEB_MISSIONS || !nox_msn_rules[n]) return 0;
    for (c = nox_msn_rules[n] + nox_msn_rules[n][list]; *c && k < 8; c += 6) {
        if (c[0] != NOX_MC_AT && c[0] != NOX_MC_FREE && c[0] != NOX_MC_STAND) continue;
        pl[3 * k] = c[3];
        pl[3 * k + 1] = c[4];
        pl[3 * k + 2] = c[0] == NOX_MC_AT ? 2 : (nox_u8)(c[2] ? c[2] : 1);
        k++;
    }
    return k;
}
nox_u8 web_win_places(nox_u8 n) { return places_into(win_pl, n, 16); }
nox_u8 web_lose_places(nox_u8 n) { return places_into(lose_pl, n, 17); }
nox_u8 web_win_get(nox_u8 i, nox_u8 j) { return i < 8 && j < 3 ? win_pl[3 * i + j] : 0; }
nox_u8 web_lose_get(nox_u8 i, nox_u8 j) { return i < 8 && j < 3 ? lose_pl[3 * i + j] : 0; }
/* 1 when the goal must be held before the war is won, else 0: byte 9 of the rule block is the looks of the hold, and 1 when there is none */
nox_u8 web_hold(nox_u8 n) { return n < WEB_MISSIONS && nox_msn_rules[n] && nox_msn_rules[n][9] > 1 ? 1 : 0; }
/* a Remnant fighter the enemy does not see (NOX_HIDDEN in core/nox.h) */
nox_u8 web_hidden(nox_u8 u) { return NOX_HIDDEN(u) ? 1 : 0; }

/* ---- saved games: the bytes go through web_io, the page copies them to and from its storage ---- */
#define WEB_IO_MAX 16384
nox_u8 web_io[WEB_IO_MAX];                /* a save, as the page reads it (web/core.js) */
nox_u16 web_io_len;                       /* its length */
static nox_u16 web_io_pos;                /* the read place of a load */

static void web_put(const void *bytes, nox_u16 n)
{
    const nox_u8 *b = bytes;
    while (n-- && web_io_len < WEB_IO_MAX) web_io[web_io_len++] = *b++;
}
static nox_u16 web_get(void *bytes, nox_u16 n)
{
    nox_u8 *b = bytes;
    nox_u16 got = 0;
    while (got < n && web_io_pos < web_io_len) {
        b[got++] = web_io[web_io_pos++];
    }
    return got;
}
/* the mission's row for saving and loading a mission war: nr is its number (web_mission's n), 255 for a free war */
void web_save_mission(nox_u8 nr)
{
    if (nr < WEB_MISSIONS) nox_save_mission(nr, nox_msn_rules[nr]);
}
/* writes the war into web_io; the length, 0 when it saves nothing (a mission war without its number) */
nox_u16 web_save(void)
{
    web_io_len = 0;
    nox_save(web_put);
    if (web_io_len >= WEB_IO_MAX) return 0;   /* did not fit: nothing to keep */
    return web_io_len;
}
/* reads n bytes of web_io as the war; nr as web_save_mission. Returns NOX_SAVE_OK or the code of save.h */
nox_u8 web_load(nox_u16 n, nox_u8 nr)
{
    if (n > WEB_IO_MAX) n = WEB_IO_MAX;
    web_io_len = n;
    web_io_pos = 0;
    web_save_mission(nr);
    return nox_load(web_get);
}

/* ---- the war through net/ (docs/MULTIPLAYER.md): one engine, alone with one seat and lead 0. The page writes an order into
 * web_ord and calls web_net_order; the answers and the news come back in web_ev, a ring the page reads after every step. ---- */
#include "../net/net.h"
#define WEB_EV_MAX 256
#define WEB_EV_BYTES 12           /* type, seat, code, answer, x, y, what, kind, made, value (2), and one spare */
#define WEB_EV_DONE 1             /* an order has had its step: code, answer, and the order's fields */
#define WEB_EV_NEWS 2             /* the engine's news (net.h NET_NEWS_...): code is the news, value the number */
nox_u8 web_ord[11];               /* code, mask (5), what, kind, made, x, y: the order as the page gives it */
nox_u8 web_ev[WEB_EV_MAX * WEB_EV_BYTES];
nox_u16 web_ev_head, web_ev_tail; /* records written and read, counted up; the ring is full when they differ by WEB_EV_MAX */
nox_u16 web_ev_lost;              /* records dropped because the page did not read them in time */
static struct net web_net;
static struct net_war web_war;

static void ev_put(nox_u8 type, nox_u8 seat, nox_u8 code, nox_u8 answer, const struct link_order *o, nox_u16 value)
{
    nox_u8 *r;
    /* the counts wrap at 65536: the difference is taken as 16 bits, so a full ring is seen across the wrap too */
    if ((nox_u16)(web_ev_head - web_ev_tail) >= WEB_EV_MAX) {
        web_ev_lost++;
        return;
    }
    r = web_ev + (web_ev_head % WEB_EV_MAX) * WEB_EV_BYTES;
    web_ev_head++;
    r[0] = type;
    r[1] = seat;
    r[2] = code;
    r[3] = answer;
    r[4] = o ? o->x : 0;
    r[5] = o ? o->y : 0;
    r[6] = o ? o->what : 0;
    r[7] = o ? o->kind : 0;
    r[8] = o ? o->made : 0;
    r[9] = (nox_u8)(value & 255);
    r[10] = (nox_u8)(value >> 8);
    r[11] = 0;
}

/* the war's callbacks (net.h). The page starts the war itself (web_trial, web_mission, web_load) before web_net_alone */
static void wc_start(void *who, const struct net_start *s) { (void)who; (void)s; }
static nox_u8 wc_order(void *who, nox_u8 slot, const struct link_order *o) { (void)who; return link_do(slot, o); }
static void wc_tick(void *who) { (void)who; nox_tick(); }
static net_u32 wc_sum(void *who) { (void)who; return (net_u32)nox_checksum32(); }
static nox_u8 wc_over(void *who) { (void)who; return nox_winner() != NOX_NONE; }
static void wc_lost(void *who, nox_u8 slot) { (void)who; nox_end(slot); }
static void wc_computer(void *who, nox_u8 slot, nox_u8 level) { (void)who; nox_level(slot, level); nox_computer(slot); }
static void wc_send(void *who, const nox_u8 *m, nox_u16 n) { (void)who; (void)m; (void)n; }
static void wc_keep(void *who, const nox_u8 *r, nox_u16 n) { (void)who; (void)r; (void)n; }
static void wc_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) { (void)who; ev_put(WEB_EV_NEWS, seat, news, 0, 0, value); }
static void wc_done(void *who, nox_u8 seat, const struct link_order *o, nox_u8 answer) { (void)who; ev_put(WEB_EV_DONE, seat, o->code, answer, o, 0); }

/* a war alone: me is the slot the player plays (0 or 1), front the first row of the night as the core has it. The sides are the core's now. */
nox_u8 web_net_alone(nox_u8 me, nox_u8 front)
{
    struct net_start s;
    if (me > 1) return 0;
    web_war.start = wc_start;
    web_war.order = wc_order;
    web_war.tick = wc_tick;
    web_war.sum = wc_sum;
    web_war.over = wc_over;
    web_war.lost = wc_lost;
    web_war.computer = wc_computer;
    web_war.send = wc_send;
    web_war.keep = wc_keep;
    web_war.tell = wc_tell;
    web_war.done = wc_done;
    s.flags = 0;
    s.seed = 0;
    s.draw = 0;
    s.pace = 10;
    s.war = NET_WAR_ALONE;
    s.map = 0;
    s.side[0] = g_side[0];
    s.side[1] = g_side[1];
    s.slot[0] = me;
    s.slot[1] = NET_NOBODY;
    s.level = 0;
    s.front = front;
    s.sums = 10;
    s.bits = 0;
    web_ev_head = web_ev_tail = web_ev_lost = 0;
    net_alone(&web_net, &web_war, 0, &s);
    return 1;
}
/* the order in web_ord, given now: 1 when it goes with the next bundle (its answer comes in web_ev), 0 when not */
nox_u8 web_net_order(void)
{
    struct link_order o;
    nox_u8 i;
    o.code = web_ord[0];
    for (i = 0; i < LINK_MASK; i++) o.mask[i] = web_ord[1 + i];
    o.what = web_ord[6];
    o.kind = web_ord[7];
    o.made = web_ord[8];
    o.x = web_ord[9];
    o.y = web_ord[10];
    return net_order(&web_net, &o);
}
/* one step is due at time now (ms): NET_RAN, NET_WAITING or NET_STOPPED */
nox_u8 web_net_step(net_u32 now) { return net_step(&web_net, now); }
nox_u8 web_net_paused(void) { return net_paused(&web_net); }
/* tests only: the lead the war uses (8 in a test: an order is carried out 8 steps after it is given). The page never calls this. */
void web_net_lead(nox_u8 n) { web_net.lead = n; }
nox_u8 web_net_speed(void) { return net_speed(&web_net); }
net_u32 web_net_steps(void) { return net_steps(&web_net); }
