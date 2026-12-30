/* A recorder for long wars (tools/war_file.py long): a made-up person's rate of orders from both slots, seeded. Like rec.c, every order goes
 * through link_do (core/link.c) as the net will send it, and the bytes of each order the core takes are written to stderr ("link tick T
 * slot S hex H"); an order it refuses is not written. Each slot's person gives an order every 1.5 to 4 seconds (15 to 40 steps, drawn
 * from the seed: the rate of the good person in core/test/person.c), of a kind drawn at random: a move, an attack or a hit on an enemy
 * (a person keeps its units in its own half, and hits what is near), a house, or a unit made in one of its houses. Most orders are for
 * houses and units, so a war lasts. The war has a main and six fighters a side, as rec.c and war.c start it.
 * Usage: rate MAP SIDE0 SIDE1 SEED FRONT STEPS
 * stdout: the checksums every 10 steps, as play prints them. stderr: the link lines, "sum32 tick T hex H" (the 32-bit sums at the same
 * steps) and "end tick T winner W". The journal is made by tools/war_file.py long; the same war plays as WebAssembly (play.js). */
#include <stdio.h>
#include <stdlib.h>
#include "war.h"
#include "../../link.h"

static nox_u8 start[18];
static unsigned long rs;                       /* the generator: 32 bits, kept by a mask so every machine draws the same numbers */

static unsigned long rnd(unsigned long n)
{
    rs = (rs * 1103515245UL + 12345UL) & 0xFFFFFFFFUL;
    return ((rs >> 8) & 0xFFFFFFUL) % n;
}

/* gives o to slot; written to stderr only when the core takes it (tools/war_file.py refuses a journal with a refused line) */
static void give(war_u32 tick, nox_u8 slot, const struct link_order *o)
{
    nox_u8 buf[LINK_LONGEST], n, i;
    if (link_do(slot, o) == LINK_NO) {
        return;
    }
    n = link_write(buf, o);
    fprintf(stderr, "link tick %lu slot %u hex ", (unsigned long)tick, (unsigned)slot);
    for (i = 0; i < n; i++) {
        fprintf(stderr, "%02x", (unsigned)buf[i]);
    }
    fprintf(stderr, "\n");
}

/* a random unit of slot s that stands (kind set); NOX_UNITS when none is found in 60 draws */
static nox_u8 pick_unit(nox_u8 s)
{
    war_u32 k;
    for (k = 0; k < 60; k++) {
        nox_u8 u = (nox_u8)(s * NOX_UPS + rnd(NOX_UPS));
        if (u_kind[u] != NOX_NONE) {
            return u;
        }
    }
    return NOX_UNITS;
}

/* a tile in the seat's own half of the map (the wall ring is 0 and 31): slot 0 from 2 to 15, slot 1 from 16 to 29 */
static nox_u8 own_tile(nox_u8 s)
{
    return (nox_u8)(s == 0 ? 2 + rnd(14) : 16 + rnd(14));
}

/* the tiles of two units are near: within 8 tiles each way */
static int near(nox_u8 a, nox_u8 b)
{
    int dx = (int)u_x[a] - (int)u_x[b], dy = (int)u_y[a] - (int)u_y[b];
    return dx >= -8 && dx <= 8 && dy >= -8 && dy <= 8;
}

/* one order of slot s: its kind is drawn; a refused order is simply not written */
static void order(war_u32 tick, nox_u8 s)
{
    struct link_order o;
    nox_u8 u, e, b, k;
    o.code = LINK_STOP;
    for (k = 0; k < LINK_MASK; k++) {
        o.mask[k] = 0;
    }
    o.what = 0;
    o.kind = 0;
    o.made = 0;
    o.x = 0;
    o.y = 0;
    switch (rnd(10)) {
    case 0:
    case 1:
    case 2:                                    /* a move of one unit to a tile of the seat's half */
        u = pick_unit(s);
        if (u == NOX_UNITS) {
            return;
        }
        o.code = LINK_MOVE;
        link_mask_add(o.mask, (nox_u8)(u - s * NOX_UPS));
        o.x = own_tile(s);
        o.y = own_tile(s);
        give(tick, s, &o);
        break;
    case 3:                                    /* an attack: the unit goes there and fights on the way */
        u = pick_unit(s);
        if (u == NOX_UNITS) {
            return;
        }
        o.code = LINK_ATTACK;
        link_mask_add(o.mask, (nox_u8)(u - s * NOX_UPS));
        o.x = own_tile(s);
        o.y = own_tile(s);
        give(tick, s, &o);
        break;
    case 4:                                    /* a hit on an enemy unit near one of ours */
        u = pick_unit(s);
        e = pick_unit((nox_u8)(1 - s));
        if (u == NOX_UNITS || e == NOX_UNITS || !near(u, e)) {
            return;
        }
        o.code = LINK_HIT;
        link_mask_add(o.mask, (nox_u8)(u - s * NOX_UPS));
        o.what = e;
        o.kind = u_kind[e];
        give(tick, s, &o);
        break;
    case 5:
    case 6:
    case 7:                                    /* a house of a kind drawn at random, on a tile of the seat's half */
        o.code = LINK_BUILD;
        o.kind = (nox_u8)rnd(NOX_B_HAMMER + 1);
        o.x = own_tile(s);
        o.y = own_tile(s);
        give(tick, s, &o);
        break;
    default:                                   /* a unit made in one of the seat's houses */
        b = (nox_u8)(s * NOX_BPS + rnd(NOX_BPS));
        if (b_kind[b] == NOX_NONE) {
            return;
        }
        o.code = LINK_MAKE;
        o.what = b;
        o.kind = b_kind[b];
        o.made = (nox_u8)rnd(NOX_U_HOPPER + 1);
        give(tick, s, &o);
        break;
    }
}

int main(int argc, char **argv)
{
    war_u32 t, steps, next[2], seed_long;
    nox_u8 map, side0, side1, front, k, s, seed_lo, seed_hi;
    nox_u16 seed;
    if (argc != 7) {
        fprintf(stderr, "usage: rate MAP SIDE0 SIDE1 SEED FRONT STEPS\n");
        return 2;
    }
    map = (nox_u8)atoi(argv[1]);
    side0 = (nox_u8)atoi(argv[2]);
    side1 = (nox_u8)atoi(argv[3]);
    seed = (nox_u16)atoi(argv[4]);
    front = (nox_u8)atoi(argv[5]);
    steps = (war_u32)atol(argv[6]);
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
    start[14] = 1;                               /* level (not used by a war of two people) */
    start[15] = front;
    start[16] = 10;                              /* sums every 10 steps */
    if (!war_begin(start)) {
        fprintf(stderr, "the war cannot begin\n");
        return 1;
    }
    /* the generator starts from the seed and the mains' sides, so every seed is a different person's rate and kinds */
    seed_long = (war_u32)seed * 2654435761UL + (war_u32)map * 40503UL + (war_u32)side0 * 7UL + (war_u32)side1 * 13UL;
    rs = seed_long & 0xFFFFFFFFUL;
    next[0] = 15 + rnd(26);
    next[1] = 15 + rnd(26);
    printf("step 0 sum %04x won %u\n", (unsigned)nox_checksum(), (unsigned)nox_winner());
    fprintf(stderr, "sum32 tick 0 hex %08lx\n", (unsigned long)nox_checksum32());
    for (t = 0; t < steps && nox_winner() == NOX_NONE; t++) {
        for (s = 0; s < 2; s++) {
            if (nox_ticks() >= next[s]) {
                order(nox_ticks(), s);
                next[s] = nox_ticks() + 15 + rnd(26);
            }
        }
        nox_tick();
        if (nox_ticks() % 10 == 0) {
            printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
            fprintf(stderr, "sum32 tick %lu hex %08lx\n", (unsigned long)nox_ticks(), (unsigned long)nox_checksum32());
        }
    }
    if (nox_ticks() % 10 != 0) {
        printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
        fprintf(stderr, "sum32 tick %lu hex %08lx\n", (unsigned long)nox_ticks(), (unsigned long)nox_checksum32());
    }
    fprintf(stderr, "end tick %lu winner %u\n", (unsigned long)nox_ticks(), (unsigned)nox_winner());
    return 0;
}
