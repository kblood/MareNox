/* What the browser needs beside the core: places in memory it can write to, and the core's constants. */
#include "../core/nox_int.h"
#include "../core/maps/maps.h"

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
/* the two main buildings of the trial, and a computer player for the second side */
void web_trial(nox_u8 a, nox_u8 b, nox_u8 front, nox_u16 seed, nox_u8 watch)
{
    static const nox_u8 main_of[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
    nox_start(web_map, a, b, front, seed);
    nox_put_bld(main_of[a], 3, 3);
    nox_put_bld(main_of[b], 26, 27);
    nox_computer(1);
    if (watch) nox_computer(0);
}
/* any memcpy or memset the compiler puts in */
void *memset(void *p, int c, unsigned long n) { nox_u8 *q = p; while (n--) *q++ = (nox_u8)c; return p; }
void *memcpy(void *p, const void *s, unsigned long n) { nox_u8 *q = p; const nox_u8 *r = s; while (n--) *q++ = *r++; return p; }
