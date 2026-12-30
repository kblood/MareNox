/* A recorder: plays a war with its own orders (the same calls a player makes) and writes what it did, to be turned into a journal.
 * Usage: rec MAP SIDE0 SIDE1 SEED FRONT STEPS EVERY
 * Built with -DNOX_DUMP the core prints its "order" and "hit" lines on stderr; this program adds "hitkind tick T target G kind K" (the kind
 * of what was hit, which the dump does not give) and "end tick T winner W". The checksums go to stdout as play prints them.
 * Every EVERY steps the fighters of each side go to the other side's main and hit the first enemy unit they find. */
#include <stdio.h>
#include <stdlib.h>
#include "war.h"

static nox_u8 start[18];

int main(int argc, char **argv)
{
    war_u32 t, steps, every, u, s, e, found;
    nox_u8 map, side0, side1, seed_lo, seed_hi, front, k, tx, ty;
    nox_u16 seed;
    war_u32 base;
    if (argc != 8) {
        fprintf(stderr, "usage: rec MAP SIDE0 SIDE1 SEED FRONT STEPS EVERY\n");
        return 2;
    }
    map = (nox_u8)atoi(argv[1]);
    side0 = (nox_u8)atoi(argv[2]);
    side1 = (nox_u8)atoi(argv[3]);
    seed = (nox_u16)atoi(argv[4]);
    front = (nox_u8)atoi(argv[5]);
    steps = (war_u32)atol(argv[6]);
    every = (war_u32)atol(argv[7]);
    /* the start record's 18 bytes, as the journal keeps them (net/net.h) */
    seed_lo = (nox_u8)(seed & 255);
    seed_hi = (nox_u8)(seed >> 8);
    for (k = 0; k < 18; k++) {
        start[k] = 0;
    }
    start[1] = seed_lo;
    start[2] = seed_hi;
    start[7] = 10;                               /* pace: 10 steps a second */
    start[8] = 0;                                /* war: one against one */
    start[9] = map;
    start[10] = side0;
    start[11] = side1;
    start[12] = 0;                               /* slot of seat 0 */
    start[13] = 1;                               /* slot of seat 1 */
    start[14] = 1;                               /* level */
    start[15] = front;
    start[16] = 10;                              /* sums every 10 steps */
    if (!war_begin(start)) {
        fprintf(stderr, "the war cannot begin\n");
        return 1;
    }
    printf("step 0 sum %04x won %u\n", (unsigned)nox_checksum(), (unsigned)nox_winner());
    for (t = 1; t <= steps && nox_winner() == NOX_NONE; t++) {
        /* the orders of this step are given before its tick, so the dump says tick t-1 for them */
        if (every && (t - 1) % every == 0) {
            for (s = 0; s < 2; s++) {
                base = s * NOX_UPS;
                tx = s == 0 ? 26 : 3;
                ty = s == 0 ? 27 : 3;
                k = 0;
                for (u = base; u < base + NOX_UPS && k < 6; u++) {
                    if (u_kind[u] != NOX_NONE && nox_u_damage[u_kind[u]] && u_mode[u] < NOX_UNDER) {
                        nox_order((nox_u8)u, NOX_ATTACK, tx, ty);
                        k++;
                    }
                }
                /* the first enemy unit, for the first fighter of this side that can shoot */
                found = NOX_UNITS;
                for (e = (1 - s) * NOX_UPS; e < (2 - s) * NOX_UPS && found == NOX_UNITS; e++) {
                    if (u_kind[e] != NOX_NONE && u_mode[e] < NOX_UNDER) {
                        found = e;
                    }
                }
                for (u = base; u < base + NOX_UPS && found != NOX_UNITS; u++) {
                    if (u_kind[u] != NOX_NONE && nox_u_damage[u_kind[u]] && u_mode[u] < NOX_UNDER) {
                        fprintf(stderr, "hitkind tick %u target %u kind %u\n", (unsigned)nox_ticks(), (unsigned)found, (unsigned)u_kind[found]);
                        nox_hit((nox_u8)u, (nox_u8)found);
                        break;
                    }
                }
            }
        }
        nox_tick();
        if (nox_ticks() % 10 == 0) {
            printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
        }
    }
    if (nox_ticks() % 10 != 0) {
        printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
    }
    fprintf(stderr, "end tick %u winner %u\n", (unsigned)nox_ticks(), (unsigned)nox_winner());
    return 0;
}
