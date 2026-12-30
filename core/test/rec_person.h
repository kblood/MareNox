/* Recording a person's war (tools/war_file.py record, the missions): built with -DNOX_REC, the person's orders go through link_do, as the
 * net will send them, and each one the core takes is written to stderr: "link tick T slot S hex H" (the bytes of core/link.h). An order
 * the core refuses changes nothing and is not written. The person is slot 0, so its units are 0 to 39 and its houses are of slot 0.
 * The functions below have the same return values as the core's calls they stand for, so person.c needs no other change. */
#include <stdio.h>
#include "../link.h"

static void rec_clear(struct link_order *o)
{
    nox_u8 k;
    o->code = 0;
    for (k = 0; k < LINK_MASK; k++) {
        o->mask[k] = 0;
    }
    o->what = 0;
    o->kind = 0;
    o->made = 0;
    o->x = 0;
    o->y = 0;
}

/* gives o to slot; LINK_NO when the core refuses it (nothing is written then) */
static nox_u8 rec_give(nox_u8 slot, const struct link_order *o)
{
    nox_u8 buf[LINK_LONGEST], n, i, r;
    r = link_do(slot, o);
    if (r == LINK_NO) {
        return LINK_NO;
    }
    n = link_write(buf, o);
    fprintf(stderr, "link tick %lu slot %u hex ", (unsigned long)nox_ticks(), (unsigned)slot);
    for (i = 0; i < n; i++) {
        fprintf(stderr, "%02x", (unsigned)buf[i]);
    }
    fprintf(stderr, "\n");
    return r;
}

/* nox_build: the new building's number, or NOX_NONE */
static nox_u8 rec_build(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    struct link_order o;
    rec_clear(&o);
    o.code = LINK_BUILD;
    o.kind = kind;
    o.x = x;
    o.y = y;
    return rec_give(0, &o);
}

/* nox_make: 1 when queued and paid */
static nox_u8 rec_make(nox_u8 bld, nox_u8 kind)
{
    struct link_order o;
    rec_clear(&o);
    o.code = LINK_MAKE;
    o.what = bld;
    o.kind = b_kind[bld];
    o.made = kind;
    return rec_give(0, &o) != LINK_NO;
}

/* nox_order: one of the person's units (0 to 39) to NOX_STOP, NOX_MOVE or NOX_ATTACK; a unit that is not the person's is not ordered */
static void rec_order(nox_u8 unit, nox_u8 order, nox_u8 x, nox_u8 y)
{
    struct link_order o;
    if (unit >= NOX_UPS) {
        return;
    }
    rec_clear(&o);
    o.code = order;
    link_mask_add(o.mask, unit);
    if (order != NOX_STOP) {
        o.x = x;
        o.y = y;
    }
    rec_give(0, &o);
}

/* nox_hit: one of the person's units hits target (a unit of the other slot, or a building with NOX_BLD); the kind is the one seen */
static void rec_hit(nox_u8 unit, nox_u8 target)
{
    struct link_order o;
    if (unit >= NOX_UPS) {
        return;
    }
    rec_clear(&o);
    o.code = LINK_HIT;
    link_mask_add(o.mask, unit);
    o.what = target;
    o.kind = (target & NOX_BLD) ? b_kind[target & 0x7F] : u_kind[target];
    rec_give(0, &o);
}

/* nox_field: the building gathers at x, y */
static void rec_field(nox_u8 bld, nox_u8 x, nox_u8 y)
{
    struct link_order o;
    rec_clear(&o);
    o.code = LINK_FIELD;
    o.what = bld;
    o.kind = b_kind[bld];
    o.x = x;
    o.y = y;
    rec_give(0, &o);
}

#define nox_build rec_build
#define nox_make rec_make
#define nox_order rec_order
#define nox_hit rec_hit
#define nox_field rec_field

/* the checksums as play prints them (every 10 steps, and the last step), and the 32-bit sums on stderr, as rec.c does */
static void rec_sums(void)
{
    printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
    fprintf(stderr, "sum32 tick %lu hex %08lx\n", (unsigned long)nox_ticks(), (unsigned long)nox_checksum32());
}

static void rec_start(void)
{
    rec_sums();
}

/* after every step: the sums at the steps of the journal's sums (every 10) */
static void rec_step(void)
{
    if (nox_ticks() % 10 == 0) {
        rec_sums();
    }
}

/* the war's end: the last step's sums when it is not a multiple of 10, then the winner (tools/war_file.py reads this line) */
static void rec_end(void)
{
    if (nox_ticks() % 10 != 0) {
        rec_sums();
    }
    fprintf(stderr, "end tick %lu winner %u\n", (unsigned long)nox_ticks(), (unsigned)nox_winner());
}
