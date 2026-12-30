/* A recorder: plays a war the way a player's program does. Every order goes through link_do (core/link.c), as the net will send it, and
 * the order's bytes are written to stderr when the core takes it: "link tick T slot S hex H". A computer that takes a slot is order 12
 * (its level and slot), also written; the computer's own orders are not written, the replay makes them the same way.
 * Usage: rec MAP SIDE0 SIDE1 SEED FRONT STEPS EVERY COMPUTER
 *   COMPUTER: -1 nobody (both sides are people), 0 or 1 the slot the computer takes, 2 both slots.
 * stdout: the checksums every 10 steps, as play prints them. stderr: the link lines, "sum32 tick T hex H" (the 32-bit sums at the same
 * steps), "refused tick T slot S" for an order link_do said no to (tools/war_file.py stops on one), and "end tick T winner W".
 * Every EVERY steps the fighters of each side go to the other side's main and hit the first enemy unit they find. */
#include <stdio.h>
#include <stdlib.h>
#include "war.h"
#include "../../link.h"

static nox_u8 start[18];

/* writes one order to stderr, as its bytes; the order is given to the core by the caller */
static void say(const char *what, war_u32 tick, nox_u8 slot, const struct link_order *o)
{
    nox_u8 buf[LINK_LONGEST], n, i;
    n = link_write(buf, o);
    fprintf(stderr, "%s tick %lu slot %u hex ", what, (unsigned long)tick, (unsigned)slot);
    for (i = 0; i < n; i++) {
        fprintf(stderr, "%02x", (unsigned)buf[i]);
    }
    fprintf(stderr, "\n");
}

/* gives o for slot: link_do takes it, or it is refused (the line says so, and the journal is not made) */
static void give(war_u32 tick, nox_u8 slot, const struct link_order *o)
{
    if (link_do(slot, o) == LINK_NO) {
        fprintf(stderr, "refused tick %lu slot %u\n", (unsigned long)tick, (unsigned)slot);
        return;
    }
    say("link", tick, slot, o);
}

static void sum32(war_u32 tick)
{
    fprintf(stderr, "sum32 tick %lu hex %08lx\n", (unsigned long)tick, (unsigned long)nox_checksum32());
}

int main(int argc, char **argv)
{
    war_u32 t, steps, every, u, s, e, found;
    nox_u8 map, side0, side1, seed_lo, seed_hi, front, k, computer, slot, lvl;
    nox_u16 seed;
    war_u32 base;
    struct link_order o;
    if (argc != 9) {
        fprintf(stderr, "usage: rec MAP SIDE0 SIDE1 SEED FRONT STEPS EVERY COMPUTER\n");
        return 2;
    }
    map = (nox_u8)atoi(argv[1]);
    side0 = (nox_u8)atoi(argv[2]);
    side1 = (nox_u8)atoi(argv[3]);
    seed = (nox_u16)atoi(argv[4]);
    front = (nox_u8)atoi(argv[5]);
    steps = (war_u32)atol(argv[6]);
    every = (war_u32)atol(argv[7]);
    computer = (nox_u8)atoi(argv[8]);          /* -1 becomes 255: no slot takes the computer */
    /* the start record's 18 bytes, as the journal keeps them (net/net.h) */
    seed_lo = (nox_u8)(seed & 255);
    seed_hi = (nox_u8)(seed >> 8);
    for (k = 0; k < 18; k++) {
        start[k] = 0;
    }
    start[1] = seed_lo;
    start[2] = seed_hi;
    start[7] = 10;                               /* pace: 10 steps a second */
    start[8] = computer == 255 ? 0 : 1;          /* war: 0 one against one, 1 with a computer */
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
    sum32(0);
    /* the computers: order 12 at step 0, then the engine's own calls (as war.c does for the replay) */
    for (slot = 0; slot < 2; slot++) {
        if (computer != 2 && computer != slot) {
            continue;
        }
        lvl = 1;
        o.code = LINK_COMPUTER;
        o.what = slot;
        o.kind = lvl;
        if (!link_sane(&o)) {
            fprintf(stderr, "refused tick 0 slot %u\n", (unsigned)slot);
            return 1;
        }
        say("link", 0, slot, &o);
        nox_level(slot, lvl);
        nox_computer(slot);
    }
    for (t = 1; t <= steps && nox_winner() == NOX_NONE; t++) {
        /* the orders of this step are given before its tick, so they say tick t-1 */
        if (every && (t - 1) % every == 0) {
            for (s = 0; s < 2; s++) {
                if (computer == 2 || computer == s) {
                    continue;                    /* the computer's slot: no orders from us */
                }
                base = s * NOX_UPS;
                /* the fighters that can shoot and stand: all of them go to the other main (at most 6) */
                o.code = LINK_ATTACK;
                o.x = (nox_u8)(s == 0 ? 26 : 3);
                o.y = (nox_u8)(s == 0 ? 27 : 3);
                link_mask_none(o.mask);
                k = 0;
                for (u = base; u < base + NOX_UPS && k < 6; u++) {
                    if (u_kind[u] != NOX_NONE && nox_u_damage[u_kind[u]] && u_mode[u] < NOX_UNDER) {
                        link_mask_add(o.mask, (nox_u8)u);
                        k++;
                    }
                }
                if (k) {
                    give(nox_ticks(), (nox_u8)s, &o);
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
                        o.code = LINK_HIT;
                        link_mask_none(o.mask);
                        link_mask_add(o.mask, (nox_u8)u);
                        o.what = (nox_u8)found;
                        o.kind = u_kind[found];
                        give(nox_ticks(), (nox_u8)s, &o);
                        break;
                    }
                }
            }
        }
        nox_tick();
        if (nox_ticks() % 10 == 0) {
            printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
            sum32(nox_ticks());
        }
    }
    if (nox_ticks() % 10 != 0) {
        printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
        sum32(nox_ticks());
    }
    fprintf(stderr, "end tick %lu winner %u\n", (unsigned long)nox_ticks(), (unsigned)nox_winner());
    return 0;
}
