/* The mirror test: one war with slot 0 at the north-west and slot 1 at the south-east (A), and the same war with the places
 * changed (B: slot 0 at the south-east). B turned by 180 degrees (tile (x, y) against (31 - x, 31 - y), as mapgen.py checks)
 * should be A at every tick. The core keeps one war at a time, so A's states are kept first, then B is compared with them.
 *   mirror map seed limit
 * Prints the first tick and the variable that is not the turn of the other (or "same" up to the end). Sand is per slot, so it
 * is compared as it is. The units compare by kind and slot, not by number: the numbers follow the order of creation. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/nox_int.h"
#include "../core/maps/maps.h"

static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
#define SNAP (NOX_TILES * 3 + 4)

/* one tile's class: occupant: 0 none, else unit kind and slot, or building kind and slot */
static nox_u16 occ_class(nox_u16 t)
{
    nox_u8 o = m_occ[t];
    if (!o) {
        return 0;
    }
    if (o & NOX_BLD) {
        return (nox_u16)(0x100 + b_kind[o & 0x7F] * 2 + NOX_BSLOT(o & 0x7F));
    }
    return (nox_u16)(0x400 + u_kind[o - 1] * 2 + NOX_USLOT(o - 1));
}

/* one snapshot: per tile ground, sand, occupant class (in that order), then the sand of each slot */
static void snap(nox_u16 *out)
{
    nox_u16 t;
    for (t = 0; t < NOX_TILES; t++) {
        out[3 * t] = m_ground[t];
        out[3 * t + 1] = m_amt[t];
        out[3 * t + 2] = occ_class(t);
    }
    out[3 * NOX_TILES] = g_sand[0];
    out[3 * NOX_TILES + 1] = g_sand[1];
    out[3 * NOX_TILES + 2] = 0;
    out[3 * NOX_TILES + 3] = 0;
}

static const char *what(nox_u16 k)
{
    return k == 0 ? "ground" : k == 1 ? "sand" : k == 2 ? "occupant" : "sand per slot";
}

static void start(nox_u8 map, nox_u8 seed, int swap)
{
    nox_start(MAPS[map], 0, 1, (nox_u8)(seed * 7 % NOX_SUN_LOOP), (nox_u16)(seed * 7919 + 1));
    if (!swap) {
        nox_put_bld(MAIN[0], 3, 3);
        nox_put_bld(MAIN[1], 26, 27);
    } else {
        nox_put_bld(MAIN[0], 26, 27);
        nox_put_bld(MAIN[1], 3, 3);
    }
    nox_computer(0);
    nox_computer(1);
}

int main(int argc, char **argv)
{
    int map = atoi(argv[1]), seed = atoi(argv[2]), limit = atoi(argv[3]), tick, i, n = 0;
    nox_u16 *a, *b = malloc(sizeof(nox_u16) * SNAP), *ta;
    if (argc != 4) {
        return 1;
    }
    a = malloc(sizeof(nox_u16) * SNAP * (size_t)(limit + 1));
    start((nox_u8)map, (nox_u8)seed, 0);
    for (tick = 0; tick <= limit && nox_winner() == NOX_NONE; tick++) {
        snap(a + (size_t)SNAP * tick);
        if (tick < limit) {
            nox_tick();
        }
        n = tick;
    }
    start((nox_u8)map, (nox_u8)seed, 1);
    for (tick = 0; tick <= n; tick++) {
        snap(b);
        /* B turned: tile t is A's tile 1023 - t */
        ta = a + (size_t)SNAP * tick;
        for (i = 0; i < NOX_TILES; i++) {
            nox_u16 k, bi = (nox_u16)(NOX_TILES - 1 - i);
            for (k = 0; k < 3; k++) {
                if (ta[3 * i + k] != b[3 * bi + k]) {
                    printf("map%d seed%d: first difference at tick %d, %s at tile %d,%d: A %x, B turned %x\n", map, seed, tick,
                           what(k), i % NOX_W, i / NOX_W, ta[3 * i + k], b[3 * bi + k]);
                    return 0;
                }
            }
        }
        if (ta[3 * NOX_TILES] != b[3 * NOX_TILES] || ta[3 * NOX_TILES + 1] != b[3 * NOX_TILES + 1]) {
            printf("map%d seed%d: first difference at tick %d, sand per slot: A %u %u, B %u %u\n", map, seed, tick,
                   ta[3 * NOX_TILES], ta[3 * NOX_TILES + 1], b[3 * NOX_TILES], b[3 * NOX_TILES + 1]);
            return 0;
        }
        if (tick < n) {
            nox_tick();
        }
    }
    printf("map%d seed%d: same to tick %d\n", map, seed, n);
    return 0;
}
