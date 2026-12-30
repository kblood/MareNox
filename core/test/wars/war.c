/* A war from a journal: see war.h. The record and order layouts are docs/MULTIPLAYER.md's and core/link.h's; a change there is a change here. */
#include "war.h"
#include "../../maps/maps.h"
#include "../../tables.h"

#define REC_START 1
#define REC_BUNDLE 2
#define REC_PROGRESS 3
#define REC_END 4
#define REC_SUM 5
#define REC_CLOSED 6
#define MAGIC_LEN 8
#define FINGER_LEN 4
#define START_LEN 18

/* the bytes of each order, by code (core/link.h: the table's "bytes in all") */
static const nox_u8 order_bytes[15] = {6, 8, 8, 8, 4, 4, 5, 5, 2, 2, 1, 2, 3, 3, 6};
/* the maps of core/test/game.c */
static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
static const nox_u8 FIGHT[6] = {NOX_U_LANCE, NOX_U_TROOPER, NOX_U_LANCE, NOX_U_TROOPER, NOX_U_LANCE, NOX_U_TROOPER};

static nox_u8 war_in[WAR_IN];
static nox_u16 war_out[3 * WAR_OUT];
static nox_u16 outs;                      /* checksum records written */
static war_u32 ticks;                     /* steps run */
static nox_u8 begun;

nox_u8 *war_in_ptr(void) { return war_in; }
nox_u16 *war_out_ptr(void) { return war_out; }

static nox_u16 rd16(const nox_u8 *p) { return (nox_u16)(p[0] | (p[1] << 8)); }
static war_u32 rd32(const nox_u8 *p) { return (war_u32)p[0] | ((war_u32)p[1] << 8) | ((war_u32)p[2] << 16) | ((war_u32)p[3] << 24); }

nox_u8 war_begin(const nox_u8 *s)
{
    nox_u8 side0 = s[10], side1 = s[11], map = s[9], front = s[15], level = s[14], i;
    nox_u16 seed = rd16(s + 1);
    if (map >= 8 || side0 > 2 || side1 > 2 || side0 == side1 || level > 2) {  /* level: for a computer slot, none here */
        return 0;
    }
    if (nox_start(MAPS[map], side0, side1, front, seed)) {
        return 0;
    }
    /* the mains, then six fighters a side (a tile that is not free is skipped, the same on every machine). No computer:
     * the AI would make its own orders, which are not in the journal; the war is the orders of the journal only */
    nox_put_bld(MAIN[side0], 3, 3);
    nox_put_bld(MAIN[side1], 26, 27);
    for (i = 0; i < 6; i++) {
        nox_put_unit(FIGHT[i], (nox_u8)(6 + i), 8);
        nox_put_unit(FIGHT[i], (nox_u8)(22 + i), 22);
    }
    return 1;
}

/* the checksum and the winner, every 10 steps (and at the start) */
static void note(void)
{
    if (outs < WAR_OUT) {
        war_out[3 * outs] = (nox_u16)ticks;
        war_out[3 * outs + 1] = nox_checksum();
        war_out[3 * outs + 2] = nox_winner();
        outs++;
    }
}

/* runs steps until the war is at step `to` (the steps are run even when the war is won: the core does nothing then) */
static void run_to(war_u32 to)
{
    while (ticks < to) {
        nox_tick();
        ticks++;
        if (ticks % 10 == 0) {
            note();
        }
    }
}

/* one order from a bundle's bytes, for slot; 0: it cannot be read (a code the core does not know, or cut short) */
static nox_u8 carry(nox_u8 slot, const nox_u8 *o)
{
    nox_u8 code = o[0], i, unit;
    nox_u8 base = (nox_u8)(slot * NOX_UPS);
    if (code >= 15) {
        return 0;
    }
    switch (code) {
    case NOX_STOP:
    case NOX_MOVE:
    case NOX_ATTACK:
    case 3:                               /* LINK_HIT */
        for (i = 0; i < NOX_UPS; i++) {
            if (o[1 + i / 8] & (1 << (i & 7))) {
                unit = (nox_u8)(base + i);
                if (code == 3) {
                    nox_hit(unit, o[6]);
                } else {
                    nox_order(unit, code, code == NOX_STOP ? 0 : o[6], code == NOX_STOP ? 0 : o[7]);
                }
            }
        }
        break;
    case 4:                               /* LINK_BUILD: kind, x, y */
        nox_build(o[1], o[2], o[3]);
        break;
    case 5:                               /* LINK_MAKE: what, kind (the building's), made */
        nox_make(o[1], o[3]);
        break;
    case 6:                               /* LINK_FIELD */
        nox_field(o[1], o[3], o[4]);
        break;
    case 7:                               /* LINK_FIRE */
        nox_fire(o[1], o[3], o[4]);
        break;
    default:                              /* 8..14: the engine's own orders, the core has nothing to do */
        break;
    }
    return 1;
}

/* a bundle's orders for slot; 0 when they cannot be read */
static nox_u8 carry_all(nox_u8 slot, const nox_u8 *p, nox_u16 n)
{
    nox_u16 i = 0;
    nox_u8 len;
    while (i < n) {
        len = p[i] < 15 ? order_bytes[p[i]] : 0;
        if (!len || i + len > n) {
            return 0;
        }
        if (!carry(slot, p + i)) {
            return 0;
        }
        i = (nox_u16)(i + len);
    }
    return 1;
}

nox_u16 war_run(nox_u16 n)
{
    const nox_u8 *p = war_in;
    nox_u16 at = MAGIC_LEN + FINGER_LEN, i;
    war_u32 len, step, to = 0;
    nox_u8 flags, seat, count, k;
    const nox_u8 *body;
    const char *magic = "NOXJRNL1";

    outs = 0;
    ticks = 0;
    begun = 0;
    if (n < MAGIC_LEN + FINGER_LEN + 3) {
        return 0;
    }
    for (i = 0; i < MAGIC_LEN; i++) {
        if (p[i] != (nox_u8)magic[i]) {
            return 0;
        }
    }
    /* the first record is the start */
    if (p[at] != REC_START || rd16(p + at + 1) != START_LEN || at + 3 + START_LEN > n || !war_begin(p + at + 3)) {
        return 0;
    }
    begun = 1;
    note();
    at = (nox_u16)(at + 3 + START_LEN);
    while (at < n) {
        if (p[at] == REC_BUNDLE) {
            if (at + 4 > n) {
                return 0;
            }
            seat = p[at + 1];
            len = rd16(p + at + 2);
            if (seat > 1 || at + 4 + len > n || len < 7) {
                return 0;
            }
            body = p + at + 4;
            step = rd32(body);
            flags = body[4];
            if (flags & 0xFC) {
                return 0;
            }
            /* the orders' length comes after the step and the flags (and the checksum when flags bit 1 is set) */
            k = (nox_u8)(flags & 2 ? 13 : 5);
            if (len < (war_u32)k + 2 || (war_u32)k + 2 + rd16(body + k) != len) {
                return 0;
            }
            if (step < ticks) {          /* a bundle that comes after its step has gone: the journal is wrong */
                return 0;
            }
            run_to(step);
            if (!carry_all(seat, body + k + 2, rd16(body + k))) {
                return 0;
            }
            at = (nox_u16)(at + 4 + len);
        } else if (p[at] == REC_PROGRESS) {
            if (at + 2 > n) {
                return 0;
            }
            count = p[at + 1];
            if (at + 2 + 4 * (war_u32)count > n || count == 0) {
                return 0;
            }
            /* the steps run: the least of the seats' next steps */
            to = rd32(p + at + 2);
            for (i = 1; i < count; i++) {
                if (rd32(p + at + 2 + 4 * i) < to) {
                    to = rd32(p + at + 2 + 4 * i);
                }
            }
            run_to(to);
            at = (nox_u16)(at + 2 + 4 * count);
        } else if (p[at] == REC_END) {
            break;
        } else if (p[at] == REC_SUM) {
            at = (nox_u16)(at + 10);     /* step 4, sum 4, seat 1: checked by the 32-bit sums, not here */
        } else if (p[at] == REC_CLOSED) {
            at = (nox_u16)(at + 6);      /* seat 1, step 4 */
        } else {
            return 0;
        }
    }
    if (!begun) {
        return 0;
    }
    if (ticks % 10 != 0) {
        note();                          /* the last step, too */
    }
    return outs;
}
