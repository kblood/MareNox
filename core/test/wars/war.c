/* A war from a journal: see war.h. The record and order layouts are docs/MULTIPLAYER.md's and core/link.h's; a change there is a change here.
 * Built with -DNOX_LINK -DNOX_SAVE -DNOX_MISSIONS: core/link.c reads and checks the orders, nox_checksum32 (save.c) gives the 32-bit
 * sums, and a mission (mission.c, missions.h) starts from its number in the start record. */
#include "war.h"
#include "../../maps/maps.h"
#include "../../tables.h"
#include "../../link.h"
#include "../../mission.h"
#include "../../missions.h"

#define REC_START 1
#define REC_BUNDLE 2
#define REC_PROGRESS 3
#define REC_END 4
#define REC_SUM 5
#define REC_CLOSED 6
#define MAGIC_LEN 8
#define FINGER_LEN 4
#define START_LEN 18
#define FIRST_RECORD (MAGIC_LEN + FINGER_LEN)

/* the maps of core/test/game.c */
static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
static const nox_u8 FIGHT[6] = {NOX_U_LANCE, NOX_U_TROOPER, NOX_U_LANCE, NOX_U_TROOPER, NOX_U_LANCE, NOX_U_TROOPER};

static nox_u8 war_in[WAR_IN];
static nox_u16 war_out[3 * WAR_OUT];
static nox_u16 outs;                      /* checksum records written */
static war_u32 ticks;                     /* steps run */
static nox_u8 begun;
static war_u32 sum_step[WAR_SUMS];        /* the journal's 32-bit sums: the step and the sum */
static war_u32 sum_val[WAR_SUMS];
static nox_u16 sums_in;
static nox_u8 sum_done[WAR_SUMS];          /* the sum was checked at its step: a sum the war never reaches is a failure */
static nox_u16 refused;
static nox_u8 rules_differ;
static nox_u8 sum_bad;
static war_u32 sum_bad_at;

nox_u8 *war_in_ptr(void) { return war_in; }
nox_u16 *war_out_ptr(void) { return war_out; }
nox_u16 war_refused(void) { return refused; }
nox_u8 war_rules_differ(void) { return rules_differ; }
nox_u8 war_sum_bad(void) { return sum_bad; }
war_u32 war_sum_at(void) { return sum_bad_at; }

static nox_u16 rd16(const nox_u8 *p) { return (nox_u16)(p[0] | (p[1] << 8)); }
static war_u32 rd32(const nox_u8 *p) { return (war_u32)p[0] | ((war_u32)p[1] << 8) | ((war_u32)p[2] << 16) | ((war_u32)p[3] << 24); }

/* a mission of one seat (net/net.h: NET_WAR_MISSION_ALONE, war byte 4): the mission's number is the map byte; its level is the
 * computer's, as person.c starts it (nox_mission, then nox_level of slot 1). The seed is the one person.c gives nox_mission */
static nox_u8 war_begin_mission(const nox_u8 *s)
{
    nox_u8 nr = s[9];
    if (nr >= 18 || !nox_msn_rules[nr] || nox_mission(nox_msn_rules[nr], nox_msn_map[nr], rd16(s + 1))) {
        return 0;
    }
    nox_level(1, s[14]);
    return 1;
}

nox_u8 war_begin(const nox_u8 *s)
{
    nox_u8 side0 = s[10], side1 = s[11], map = s[9], front = s[15], i;
    nox_u16 seed = rd16(s + 1);
    if (s[8] == 4) {
        return war_begin_mission(s);
    }
    if (map >= 8 || side0 > 2 || side1 > 2 || side0 == side1) {
        return 0;
    }
    if (nox_start(MAPS[map], side0, side1, front, seed)) {
        return 0;
    }
    /* the mains, then six fighters a side (a tile that is not free is skipped, the same on every machine). A computer takes a
     * slot by order 12 in the journal, not here: its orders are its own, made the same way in every play */
    nox_put_bld(MAIN[side0], 3, 3);
    nox_put_bld(MAIN[side1], 26, 27);
    for (i = 0; i < 6; i++) {
        nox_put_unit(FIGHT[i], (nox_u8)(6 + i), 8);
        nox_put_unit(FIGHT[i], (nox_u8)(22 + i), 22);
    }
    return 1;
}

/* the checksum, the winner and the 32-bit sum, every 10 steps (and at the start); a journal's sum that differs stops the war */
static void note(void)
{
    war_u32 s32;
    nox_u16 j;
    if (outs < WAR_OUT) {
        war_out[3 * outs] = (nox_u16)ticks;
        war_out[3 * outs + 1] = nox_checksum();
        war_out[3 * outs + 2] = nox_winner();
        outs++;
    }
    for (j = 0; j < sums_in; j++) {
        if (sum_step[j] == ticks) {
            s32 = (war_u32)nox_checksum32();
            sum_done[j] = 1;
            if (s32 != sum_val[j] && !sum_bad) {
                sum_bad = 1;
                sum_bad_at = ticks;
            }
        }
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

/* one order of a bundle, for seat's slot, from p (n bytes left): its length, or 0 when it cannot be read. The orders of the
 * core (0 to 7) go through link_do, which checks them all first; a refused one changes nothing and is counted. Codes 8 to 11
 * and 13 to 14 are the engine's and have nothing to do here. 12 is a computer taking a slot: the level, then the computer. */
static nox_u8 carry(nox_u8 slot, const nox_u8 *p, nox_u16 n)
{
    struct link_order o;
    nox_u8 k = link_read(p, n, &o);
    if (!k) {
        return 0;
    }
    if (o.code == LINK_COMPUTER) {
        if (!link_sane(&o)) {
            refused++;
        } else {
            nox_level(o.what, o.kind);
            nox_computer(o.what);
        }
    } else if (o.code < LINK_PAUSE && link_do(slot, &o) == LINK_NO) {
        refused++;
    }
    return k;
}

/* the orders of a bundle, for slot; 0 when they cannot be read */
static nox_u8 carry_all(nox_u8 slot, const nox_u8 *p, nox_u16 n)
{
    nox_u16 i = 0;
    nox_u8 k;
    while (i < n) {
        k = carry(slot, p + i, (nox_u16)(n - i));
        if (!k) {
            return 0;
        }
        i = (nox_u16)(i + k);
    }
    return 1;
}

/* the journal's 32-bit sum records, before the war runs (they come after the bundles): 0 when the records cannot be walked */
static nox_u8 scan_sums(const nox_u8 *p, war_u32 n)
{
    war_u32 at = FIRST_RECORD + 3 + START_LEN, len;
    sums_in = 0;
    while (at < n) {
        switch (p[at]) {
        case REC_BUNDLE:
            if (at + 4 > n) { return 0; }
            len = (nox_u16)(4 + rd16(p + at + 2));
            break;
        case REC_PROGRESS:
            if (at + 2 > n) { return 0; }
            len = (nox_u16)(2 + 4 * p[at + 1]);
            break;
        case REC_SUM:
            len = 10;
            if (at + len <= n) {
                if (sums_in >= WAR_SUMS || p[at + 9] > 1) {
                    return 0;            /* more sums than the program keeps: not checked all, so not played; the seat is 0 or 1 */
                }
                sum_done[sums_in] = 0;
                sum_step[sums_in] = rd32(p + at + 1);
                sum_val[sums_in] = rd32(p + at + 5);
                sums_in++;
            }
            break;
        case REC_CLOSED:
            len = 6;
            break;
        case REC_END:
            return 1;
        default:
            return 0;
        }
        if (at + len > n) {
            return 0;
        }
        at = at + len;
    }
    return 0;
}

nox_u16 war_run(war_u32 n)
{
    const nox_u8 *p = war_in;
    war_u32 at = FIRST_RECORD;
    nox_u16 i;
    war_u32 len, step, to = 0;
    nox_u8 flags, seat, count, k;
    const nox_u8 *body;
    const char *magic = "NOXJRNL1";

    outs = 0;
    ticks = 0;
    begun = 0;
    refused = 0;
    sum_bad = 0;
    sum_bad_at = 0;
    sums_in = 0;
    if (n < FIRST_RECORD + 3) {
        return 0;
    }
    for (i = 0; i < MAGIC_LEN; i++) {
        if (p[i] != (nox_u8)magic[i]) {
            return 0;
        }
    }
    rules_differ = rd32(p + MAGIC_LEN) != (war_u32)WAR_RULES;
    /* the first record is the start */
    if (p[at] != REC_START || rd16(p + at + 1) != START_LEN || at + 3 + START_LEN > n || !war_begin(p + at + 3)) {
        return 0;
    }
    if (!scan_sums(p, n)) {
        return 0;
    }
    begun = 1;
    note();
    at = at + 3 + START_LEN;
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
            at = at + 4 + len;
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
            at = at + 2 + 4 * count;
        } else if (p[at] == REC_END) {
            break;
        } else if (p[at] == REC_SUM) {
            at = at + 10;     /* checked at its step, in note() */
        } else if (p[at] == REC_CLOSED) {
            at = at + 6;      /* seat 1, step 4 */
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
    /* every sum of the journal must have been checked: one at a step the war does not reach, or at a step that is not a multiple
     * of 10 (note() checks those), is not a war this program can play */
    for (i = 0; i < sums_in; i++) {
        if (!sum_done[i] && !sum_bad) {
            sum_bad = 1;
            sum_bad_at = sum_step[i];
        }
    }
    if (sum_bad) {
        return 0;
    }
    return outs;
}
