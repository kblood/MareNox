/* A million calls of the rules core with orders for things that do not exist, from a fixed seed: units, buildings, kinds, levels,
 * sides and goals that are out of range, and ordinary ones among them. The core must not read outside its arrays and must not
 * change in a call it refuses: a refused order leaves the checksum as it was. junk.py builds this on the PC (with the sanitizers
 * when clang has them) and as WebAssembly, and compares the number it prints (JUNK_N calls; a million by default).
 *
 * PC:   clang -DJUNK_MAIN ... junk.c  -> prints "junk calls N, refused R, changed C, sum XXXX" and a line for each 100000 calls.
 * wasm: junk() returns the same sum (no library: see junk.py). */
#include "../nox.h"
#include "../tables.h"
#include "../maps/maps.h"

#ifndef JUNK_N
#define JUNK_N 1000000UL
#endif

static nox_u16 st = 0xACE1;             /* a 16-bit LCG: the high byte is the number */
static nox_u8 rnd(void)
{
    st = (nox_u16)(st * 25173u + 13849u);
    return (nox_u8)(st >> 8);
}

/* a coordinate: mostly on the map, often on the ring or past the map's edge */
static nox_u8 coord(void)
{
    nox_u8 r = rnd();
    if (r < 160) return (nox_u8)(rnd() & (NOX_W - 1));
    if (r < 200) return (nox_u8)(rnd() % (NOX_W + 3));
    return rnd();
}

static nox_u16 acc;                     /* the checksums, folded into one number */
static unsigned long refused, changed;

static void one(void)
{
    nox_u8 op = rnd() % 16, a = rnd(), b = rnd(), x = coord(), y = coord();
    nox_u16 before;
    switch (op) {
    case 0:
        /* an order above the last one (a random unit, a random goal): refused, so the state stays */
        before = nox_checksum();
        b = (nox_u8)(NOX_ATTACK + 1 + rnd() % 253);
        nox_order(a, b, x, y);
        if (nox_checksum() != before) changed++; else refused++;
        break;
    case 1:
        /* a goal on the wall, a real unit, a real order: refused unless it is a stop */
        before = nox_checksum();
        a = (nox_u8)(rnd() % NOX_UNITS);
        b = (nox_u8)(1 + rnd() % 2);
        x = (nox_u8)(rnd() & 1 ? 0 : NOX_W - 1);
        y = coord();
        nox_order(a, b, x, y);
        if (nox_checksum() != before) changed++; else refused++;
        break;
    case 2:
        /* the arguments are made one by one: the order in which C evaluates them is not fixed */
        a = (nox_u8)(rnd() % NOX_UNITS);
        b = (nox_u8)(rnd() % 3);
        x = (nox_u8)(1 + rnd() % (NOX_W - 2));
        y = (nox_u8)(1 + rnd() % (NOX_W - 2));
        nox_order(a, b, x, y);
        break;
    case 3:
        nox_hit(a, b);
        break;
    case 4:
        before = nox_checksum();
        a = (nox_u8)(rnd() % NOX_UNITS);
        b = (nox_u8)(NOX_UNITS + rnd() % (128 - NOX_UNITS));
        nox_hit(a, b);                  /* no such target: refused */
        if (nox_checksum() != before) changed++; else refused++;
        break;
    case 5:
        /* a kind that does not exist: no building can be built, nothing is said yes */
        if (a >= NOX_NBLDS && nox_can_build(a, x, y)) changed++; else if (a >= NOX_NBLDS) refused++;
        else nox_can_build(a, x, y);
        break;
    case 6:
        nox_build(a, x, y);
        break;
    case 7:
        nox_make(a, b);
        break;
    case 8:
        nox_field(a, x, y);
        break;
    case 9:
        nox_fire(a, x, y);
        break;
    case 10:
        before = nox_checksum();
        a = (nox_u8)(rnd() & 1);
        b = (nox_u8)(3 + rnd() % 253);
        nox_level(a, b);                /* no such level: refused */
        if (nox_checksum() != before) changed++; else refused++;
        break;
    case 11:
        a = (nox_u8)(rnd() & 1);
        b = (nox_u8)(rnd() % 3);
        nox_level(a, b);
        break;
    case 12:
        nox_put_unit(a, x, y);
        break;
    case 13:
        nox_put_bld(a, x, y);
        break;
    case 14:
        nox_computer(a);
        break;
    default:
        a = (nox_u8)(rnd() % NOX_UNITS);
        b = (nox_u8)((rnd() % NOX_BLDS) | NOX_BLD);
        nox_hit(a, b);
        break;
    }
}

static void start(void)
{
    nox_u8 i;
    nox_start(map_open, 0, 1, 3, 4242);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 26, 27);
    for (i = 0; i < 12; i++) {
        nox_put_unit(NOX_U_TROOPER, (nox_u8)(5 + i), 8);
        nox_put_unit(NOX_U_HAULER, (nox_u8)(20 + i), 20);
    }
    nox_computer(1);
}

/* the whole run: a number from the checksums of every 100000 calls, and of the ticks */
nox_u16 junk(void)
{
    unsigned long i;
    nox_u16 sum = 0;
    refused = changed = 0;
    acc = 0;
    start();
    for (i = 0; i < JUNK_N; i++) {
        one();
        if (i % 2000 == 0) nox_tick();
        if (i % 100000 == 0) acc = (nox_u16)(acc * 31u + nox_checksum());
    }
    sum = (nox_u16)(acc * 31u + nox_checksum() + refused * 7ul + changed);
    return sum;
}

#ifdef JUNK_MAIN
#include <stdio.h>
int main(void)
{
    nox_u16 sum = junk();
    printf("junk calls %lu, refused %lu, changed %lu, sum %04x\n", (unsigned long)JUNK_N, refused, changed, (unsigned)sum);
    return changed ? 1 : 0;
}
#endif
