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
/* the two main buildings of the trial, and a computer player for the second side. 0 when the war starts; else nox_start's
 * code (1: the sides are not two different ones), and nothing is placed */
nox_u8 web_trial(nox_u8 a, nox_u8 b, nox_u8 front, nox_u16 seed, nox_u8 watch)
{
    static const nox_u8 main_of[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
    nox_u8 code = nox_start(web_map, a, b, front, seed);
    if (code) return code;
    nox_put_bld(main_of[a], 3, 3);
    nox_put_bld(main_of[b], 26, 27);
    nox_computer(1);
    if (watch) nox_computer(0);
    return 0;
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
