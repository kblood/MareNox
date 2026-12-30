/* The orders as bytes (core/link.c) and the 32-bit sum (nox_checksum32, save.c).
 *
 *   round trips     link_read and link_write turned round, for every code and for random bytes
 *   refusals        each refusal of docs/MULTIPLAYER.md "The orders": the sum is the same after it; its allowed twin changes it
 *   missions        a mission refuses the houses and units it does not allow, for slot 0
 *   the sum         a single changed byte of the save's list changes nox_checksum32 (g_nev and g_ev are not in the sum)
 *   junk            link_junk: random bytes into running wars (free wars, all pairs of sides, missions); the same number on the
 *                   PC (-O0, -O2, sanitizers) and as WebAssembly (run.py)
 *
 * PC: built with -DLINK_MAIN, it prints the checks, the time of the sum and the junk number. Without it the file uses no library.
 * Built with -DNOX_LINK -DNOX_SAVE -DNOX_MISSIONS. */
#include "../nox.h"
#include "../nox_int.h"
#include "../link.h"
#include "../mission.h"
#include "../missions.h"
#include "../maps/maps.h"
#ifdef LINK_MAIN
#include <stdio.h>
#include <time.h>
#endif

#ifndef LINK_BYTES
#define LINK_BYTES 1000000UL             /* the bytes fed into the wars by link_junk */
#endif

static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const nox_u8 PAIRS[3][2] = {{0, 1}, {0, 2}, {1, 2}};

static int fails;
static unsigned long checks;
static unsigned long rs = 1;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        fails++;
#ifdef LINK_MAIN
        printf("FAIL %s\n", what);
#endif
    }
}

static nox_u8 rb(void)
{
    rs = (rs * 1103515245UL + 12345UL) & 0xFFFFFFFFUL;
    return (nox_u8)(rs >> 16);
}

/* a free war: sides a and b on a map, both sides by the computer */
static void fresh(nox_u8 a, nox_u8 b, nox_u8 map_nr)
{
    nox_start(MAPS[map_nr], a, b, 0, 7);
    nox_computer(0);
    nox_computer(1);
}

static void one_unit(nox_u8 *mask, nox_u8 unit)
{
    link_mask_none(mask);
    link_mask_add(mask, unit);
}

static void mk(struct link_order *o, nox_u8 code, const nox_u8 *mask, nox_u8 what, nox_u8 kind, nox_u8 made, nox_u8 x, nox_u8 y)
{
    nox_u8 i;
    o->code = code;
    for (i = 0; i < LINK_MASK; i++) {
        o->mask[i] = mask ? mask[i] : 0;
    }
    o->what = what;
    o->kind = kind;
    o->made = made;
    o->x = x;
    o->y = y;
}

/* the order is refused: nothing at all changes, and link_do says so */
static void refused(const char *what, nox_u8 slot, const struct link_order *o)
{
    unsigned long before = nox_checksum32();
    nox_u8 r = link_do(slot, o);
    check(r == LINK_NO && nox_checksum32() == before, what);
}

/* the allowed twin: it is taken and the war changes */
static void allowed(const char *what, nox_u8 slot, const struct link_order *o)
{
    unsigned long before = nox_checksum32();
    nox_u8 r = link_do(slot, o);
    check(r != LINK_NO && nox_checksum32() != before, what);
}

/* ---- round trips ---- */
static void round_trips(void)
{
    struct link_order o, back;
    nox_u8 buf[LINK_LONGEST + 4], again[LINK_LONGEST + 4], m[LINK_MASK];
    nox_u8 code, i, n, k, bad = 0;
    for (code = 0; code < LINK_CODES; code++) {
        for (k = 0; k < 64; k++) {
            for (i = 0; i < LINK_MASK; i++) {
                m[i] = rb();
            }
            mk(&o, code, m, rb(), rb(), rb(), rb(), rb());
            n = link_write(buf, &o);
            if (n == 0 || link_read(buf, n, &back) != n || back.code != code) {
                bad++;
                continue;
            }
            if (link_write(again, &back) != n) {
                bad++;
                continue;
            }
            for (i = 0; i < n; i++) {
                if (again[i] != buf[i]) {
                    bad++;
                    break;
                }
            }
        }
    }
    check(bad == 0, "every code: write, read, write give the same bytes");
    /* the lengths of the form table */
    mk(&o, LINK_STOP, 0, 0, 0, 0, 0, 0);
    check(link_write(buf, &o) == 6, "a stop is 6 bytes");
    mk(&o, LINK_MOVE, 0, 0, 0, 0, 0, 0);
    check(link_write(buf, &o) == 8, "a move is 8 bytes");
    mk(&o, LINK_BUILD, 0, 0, 0, 0, 0, 0);
    check(link_write(buf, &o) == 4, "a build is 4 bytes");
    mk(&o, LINK_GIVE_UP, 0, 0, 0, 0, 0, 0);
    check(link_write(buf, &o) == 1 && link_read(buf, 1, &back) == 1, "a give-up is 1 byte");
    mk(&o, LINK_CODES, 0, 0, 0, 0, 0, 0);
    check(link_write(buf, &o) == 0, "no such code writes nothing");
    buf[0] = LINK_CODES;
    check(link_read(buf, 8, &back) == 0, "no such code reads nothing");
    buf[0] = LINK_MOVE;
    check(link_read(buf, 7, &back) == 0, "a move cut short reads nothing");
    check(link_read(buf, 0, &back) == 0, "an empty bundle reads nothing");
}

/* ---- refusals with their twins ---- */
static void refusals(void)
{
    struct link_order o;
    nox_u8 m0[LINK_MASK], m3[LINK_MASK], mall[LINK_MASK];
    nox_u8 mq, mm, hive, bay, glass, core, land, t, i, spot_x, spot_y;
    const nox_u8 k_lance = NOX_U_LANCE, k_trooper = NOX_U_TROOPER, k_mote = NOX_U_MOTE, k_hauler = NOX_U_HAULER;
    const nox_u8 k_hive = NOX_B_HIVE, k_bay = NOX_B_BAY, k_glass = NOX_B_GLASS;

    /* the engine's codes are not the core's; a code that does not exist is nothing */
    fresh(0, 1, 0);
    mq = nox_put_unit(k_mote, 10, 10);
    one_unit(m0, mq);
    for (i = LINK_PAUSE; i < LINK_CODES; i++) {
        mk(&o, i, m0, 1, 1, 0, 5, 5);
        refused("an order of the engine (codes 8 to 14) is refused by the core", 0, &o);
    }
    mk(&o, 15, m0, 0, 0, 0, 5, 5);
    refused("a code that does not exist is refused", 0, &o);

    /* units: moves and attacks; the wall ring, the map's edge, units that are not there */
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 0, 5);
    refused("a move to the wall ring (x 0) is refused", 0, &o);
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 31, 5);
    refused("a move to x 31 is refused", 0, &o);
    mk(&o, LINK_ATTACK, m0, 0, 0, 0, 5, 0);
    refused("an attack to the wall ring (y 0) is refused", 0, &o);
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 40, 5);
    refused("a move out of the map (x 40) is refused", 0, &o);
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 1, 1);
    allowed("a move to the first inner tile (1, 1) is taken", 0, &o);
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 30, 30);
    allowed("a move to the last inner tile (30, 30) is taken", 0, &o);
    one_unit(m3, 5);                         /* no unit of slot 0 there */
    mk(&o, LINK_MOVE, m3, 0, 0, 0, 12, 12);
    refused("a move of a unit that is not there is refused", 0, &o);
    mk(&o, LINK_ATTACK, m3, 0, 0, 0, 12, 12);
    refused("an attack of a unit that is not there is refused", 0, &o);

    /* a slot's mask names its own units: slot 1's bit 3 is unit 43, which is not there */
    mm = nox_put_unit(k_hauler, 30, 30);     /* slot 1's first unit: number 40 */
    check(mm == 40, "the Mandate unit is number 40");
    one_unit(m3, 3);
    mk(&o, LINK_MOVE, m3, 0, 0, 0, 12, 12);
    refused("slot 1's bit 3 is unit 43: not there, nothing", 1, &o);
    one_unit(m3, 0);
    mk(&o, LINK_MOVE, m3, 0, 0, 0, 20, 20);
    allowed("slot 0's bit 0 is its unit 0 (the mote), which moves", 0, &o);
    allowed("slot 1's bit 0 (unit 40) moves when slot 1 orders it", 1, &o);

    /* a unit under the ground or in the air takes no order */
    u_mode[mq] = NOX_UNDER;
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 12, 12);
    refused("a unit under the ground takes no move", 0, &o);
    u_mode[mq] = NOX_FLY;
    mk(&o, LINK_ATTACK, m0, 0, 0, 0, 12, 12);
    refused("a unit in the air takes no attack", 0, &o);
    u_mode[mq] = NOX_STOP;
    mk(&o, LINK_ATTACK, m0, 0, 0, 0, 12, 12);
    allowed("a unit that stands takes the attack", 0, &o);

    /* several units: taken when one took it; refused when none did */
    fresh(0, 1, 0);
    mq = nox_put_unit(k_mote, 10, 10);
    hive = nox_put_unit(k_lance, 12, 10);
    link_mask_none(mall);
    link_mask_add(mall, mq);
    link_mask_add(mall, hive);
    link_mask_add(mall, 3);                  /* not there */
    u_mode[hive] = NOX_UNDER;
    mk(&o, LINK_MOVE, mall, 0, 0, 0, 14, 14);
    allowed("several units: one that takes it is enough", 0, &o);
    u_mode[mq] = NOX_UNDER;
    mk(&o, LINK_MOVE, mall, 0, 0, 0, 14, 14);
    refused("several units: none takes it, nothing", 0, &o);

    /* a stop has no place, and needs a unit */
    fresh(0, 1, 0);
    mq = nox_put_unit(k_mote, 10, 10);
    one_unit(m0, mq);
    nox_order(mq, NOX_MOVE, 20, 20);         /* a stop changes something only for a unit that goes */
    mk(&o, LINK_STOP, m0, 0, 0, 0, 0, 0);
    allowed("a stop of a moving unit is taken", 0, &o);
    link_mask_none(m0);
    mk(&o, LINK_STOP, m0, 0, 0, 0, 0, 0);
    refused("a stop with no unit in the mask is refused", 0, &o);

    /* hits: a target of the other slot, of the kind the sender saw */
    fresh(0, 1, 0);
    mq = nox_put_unit(k_lance, 10, 10);
    t = nox_put_unit(k_trooper, 14, 14);     /* slot 1 */
    check(mq != NOX_NONE && t != NOX_NONE, "hit: two units are put");
    one_unit(m0, mq);
    mk(&o, LINK_HIT, m0, mq, k_lance, 0, 0, 0);
    refused("a hit at a unit of the own slot is refused", 0, &o);
    mk(&o, LINK_HIT, m0, t, k_hive, 0, 0, 0);
    refused("a hit where the sender saw another kind is refused", 0, &o);
    mk(&o, LINK_HIT, m0, 50, k_trooper, 0, 0, 0);
    refused("a hit at a number with no unit is refused", 0, &o);
    mk(&o, LINK_HIT, m0, 100, k_trooper, 0, 0, 0);
    refused("a hit at a number above the units is refused", 0, &o);
    mk(&o, LINK_HIT, m0, t, k_trooper, 0, 0, 0);
    allowed("a hit at the other slot's unit of the kind seen is taken", 0, &o);
    check(u_prey[mq] == t, "the hit sets the target of the unit");
    core = nox_put_bld(NOX_B_CORE, 3, 3);
    land = nox_put_bld(NOX_B_LANDING, 24, 24);
    check(core != NOX_NONE && land != NOX_NONE, "hit: two buildings are put");
    mk(&o, LINK_HIT, m0, 0x80 | core, NOX_B_CORE, 0, 0, 0);
    refused("a hit at a building of the own slot is refused", 0, &o);
    mk(&o, LINK_HIT, m0, 0x80 | land, NOX_B_LANDING, 0, 0, 0);
    allowed("a hit at the other slot's building of the kind seen is taken", 0, &o);
    mk(&o, LINK_HIT, m0, 0x80 | 47, NOX_B_LANDING, 0, 0, 0);
    refused("a hit at a building number with no building is refused", 0, &o);
    mk(&o, LINK_HIT, m0, 0x80 | 60, NOX_B_LANDING, 0, 0, 0);
    refused("a hit at a building number past the list is refused", 0, &o);

    /* a house: its kind belongs to the slot's side, and to the place */
    fresh(0, 1, 0);
    core = nox_put_bld(NOX_B_CORE, 10, 10);
    check(core != NOX_NONE, "build: the core is put");
    mk(&o, LINK_BUILD, 0, 0, NOX_B_LANDING, 0, 14, 12);
    refused("a house of the other side is refused for slot 0", 0, &o);
    mk(&o, LINK_BUILD, 0, 0, NOX_B_MAST, 0, 0, 5);
    refused("a house on the wall ring is refused", 0, &o);
    mk(&o, LINK_BUILD, 0, 0, NOX_B_MAST, 0, 31, 10);
    refused("a house past the map is refused", 0, &o);
    mk(&o, LINK_BUILD, 0, 0, NOX_B_MAST, 0, 25, 25);
    refused("a house far from any house of the side is refused", 0, &o);
    mk(&o, LINK_BUILD, 0, 0, 200, 0, 14, 10);
    refused("a kind that does not exist is refused", 0, &o);
    mk(&o, LINK_BUILD, 0, 0, NOX_B_MAST, 0, 14, 10);
    refused("a house of slot 0's side is not built for slot 1", 1, &o);
    mk(&o, LINK_BUILD, 0, 0, NOX_B_MAST, 0, 14, 10);
    allowed("a house of the own side beside the core is built", 0, &o);

    /* the third side: its houses belong to slot 1 only where the mission says so (g_third) */
    fresh(0, 1, 0);
    land = nox_put_bld(NOX_B_LANDING, 20, 20);
    check(land != NOX_NONE, "third side: the landing is put");
    mk(&o, LINK_BUILD, 0, 0, NOX_B_SHAFT, 0, 24, 20);
    refused("third side: a house of the third side is refused without g_third", 1, &o);
    g_third = 1;
    spot_x = 0;
    for (spot_y = 14; spot_y < 28 && !spot_x; spot_y++) {
        for (spot_x = 14; spot_x < 28 && !nox_can_build(NOX_B_SHAFT, spot_x, spot_y); spot_x++) {
        }
        if (spot_x == 28) {
            spot_x = 0;
        }
    }
    spot_y--;
    check(spot_x != 0, "third side: a place for a shaft beside the landing is found");
    mk(&o, LINK_BUILD, 0, 0, NOX_B_SHAFT, 0, spot_x, spot_y);
    refused("third side: a house of the third side is refused for slot 0", 0, &o);
    mk(&o, LINK_BUILD, 0, 0, NOX_B_SHAFT, 0, spot_x, spot_y);
    allowed("third side: with g_third it is slot 1's, and is built", 1, &o);
    g_third = 0;

    /* make: from a finished house of the slot, a unit of the slot's side */
    fresh(0, 1, 0);
    hive = nox_put_bld(NOX_B_HIVE, 8, 8);
    bay = nox_put_bld(NOX_B_BAY, 20, 20);
    check(hive != NOX_NONE && bay != NOX_NONE, "make: a hive and a bay are put");
    mk(&o, LINK_MAKE, 0, hive, k_hive + 1, k_mote, 0, 0);
    refused("make: a house of another kind is refused", 0, &o);
    mk(&o, LINK_MAKE, 0, hive, k_hive, k_hauler, 0, 0);
    refused("make: a unit of the other side is refused", 0, &o);
    mk(&o, LINK_MAKE, 0, bay, k_bay, k_hauler, 0, 0);
    refused("make: a house of the other slot is refused", 0, &o);
    mk(&o, LINK_MAKE, 0, bay, k_bay, k_hauler, 0, 0);
    allowed("make: a unit of the slot's side from the slot's house", 1, &o);
    mk(&o, LINK_MAKE, 0, hive, k_hive, k_mote, 0, 0);
    allowed("make: a mote from the hive", 0, &o);
    mk(&o, LINK_MAKE, 0, hive, k_hive, 200, 0, 0);
    refused("make: a unit that does not exist is refused", 0, &o);
    mk(&o, LINK_MAKE, 0, 200, k_hive, k_mote, 0, 0);
    refused("make: a house that does not exist is refused", 0, &o);

    /* field and fire */
    fresh(0, 1, 0);
    hive = nox_put_bld(NOX_B_HIVE, 8, 8);
    glass = nox_put_bld(NOX_B_GLASS, 20, 20);
    check(hive != NOX_NONE && glass != NOX_NONE, "field: a hive and a glass are put");
    mk(&o, LINK_FIELD, 0, hive, k_hive, 0, 0, 12);
    refused("field: a place on the wall is refused", 0, &o);
    mk(&o, LINK_FIELD, 0, hive, NOX_B_MAST, 0, 12, 12);
    refused("field: a house of another kind is refused", 0, &o);
    mk(&o, LINK_FIELD, 0, hive, k_hive, 0, 12, 12);
    allowed("field: a place for the hive is set", 0, &o);
    mk(&o, LINK_FIRE, 0, glass, k_glass, 0, 15, 15);
    refused("fire: the glass is not charged: nothing", 0, &o);
    b_chg[glass] = GLASS_CHG;
    mk(&o, LINK_FIRE, 0, glass, k_glass, 0, 0, 15);
    refused("fire: a place on the wall is refused", 0, &o);
    mk(&o, LINK_FIRE, 0, glass, k_glass, 0, 15, 15);
    allowed("fire: the charged glass is aimed", 0, &o);
    mk(&o, LINK_FIRE, 0, glass, k_glass, 0, 15, 15);
    refused("fire: the glass of the other slot is refused", 1, &o);
    /* a house under construction takes its field (nox_field has no such check; the release set it at once, and same_war compares) */
    b_left[hive] = 8;
    mk(&o, LINK_FIELD, 0, hive, k_hive, 0, 14, 14);
    allowed("field: a house under construction takes its field", 0, &o);
    b_left[hive] = 0;
    mk(&o, LINK_FIELD, 0, hive, k_hive, 0, 11, 11);     /* other coordinates: the state must change */
    allowed("field: the same house, finished, takes it", 0, &o);
    b_chg[glass] = GLASS_CHG;
    b_left[glass] = 8;
    mk(&o, LINK_FIRE, 0, glass, k_glass, 0, 15, 15);
    refused("fire: a house under construction fires nothing", 0, &o);
    b_left[glass] = 0;

    /* the values: a pause 0 or 1, a speed 1 or 2, a level 0 to 2, a place inside the ring */
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 0, 1);
    check(link_sane(&o) == 0, "a move to x 0 is not sane");
    mk(&o, LINK_MOVE, m0, 0, 0, 0, 1, 1);
    check(link_sane(&o) == 1, "a move to (1, 1) is sane");
    mk(&o, LINK_PAUSE, 0, 2, 0, 0, 0, 0);
    check(link_sane(&o) == 0, "pause 2 is not sane");
    mk(&o, LINK_SPEED, 0, 3, 0, 0, 0, 0);
    check(link_sane(&o) == 0, "speed 3 is not sane");
    mk(&o, LINK_COMPUTER, 0, 1, 3, 0, 0, 0);
    check(link_sane(&o) == 0, "a level 3 is not sane");
    mk(&o, LINK_COMPUTER, 0, 1, 2, 0, 0, 0);
    check(link_sane(&o) == 1, "a level 2 on slot 1 is sane");
    mk(&o, LINK_MAKE, 0, 0, 0, NOX_NUNITS, 0, 0);
    check(link_sane(&o) == 0, "a unit kind past the list is not sane");
}

/* a mission refuses the houses and units it does not allow, for slot 0 */
static void missions_check(void)
{
    struct link_order o;
    unsigned long before;
    nox_u8 k, bad = 0, found = 0, i, hive;
    for (i = 0; i < 18; i++) {
        if (!nox_msn_rules[i]) {
            continue;
        }
        if (nox_mission(nox_msn_rules[i], nox_msn_map[i], (nox_u16)(77 + i))) {
            check(0, "a mission starts");
            continue;
        }
        for (k = 0; k < NOX_NBLDS; k++) {
            if (slot_of(nox_b_side[k]) == 0 && !nox_may_build(k)) {
                before = nox_checksum32();
                mk(&o, LINK_BUILD, 0, 0, k, 0, 14, 14);
                if (link_do(0, &o) != LINK_NO || nox_checksum32() != before) {
                    bad++;
                }
                found++;
            }
        }
        for (k = 0; k < NOX_NUNITS; k++) {
            if (slot_of(nox_u_side[k]) == 0 && !nox_may_make(k) && nox_u_made_at[k] < NOX_NBLDS) {
                hive = nox_put_bld(nox_u_made_at[k], 14, 14);
                if (hive == NOX_NONE) {
                    continue;
                }
                before = nox_checksum32();
                mk(&o, LINK_MAKE, 0, hive, nox_u_made_at[k], k, 0, 0);
                if (link_do(0, &o) != LINK_NO || nox_checksum32() != before) {
                    bad++;
                }
                found++;
            }
        }
    }
    check(bad == 0 && found > 0, "a mission refuses what it does not allow (house and unit, slot 0)");
}

/* ---- the sum: a single changed byte of the list changes it, except g_nev and g_ev ---- */
static void *items[200];
static nox_u16 lens[200];
static nox_u8 widths[200], count;
static unsigned long list_bytes;

static void collect(void *p, nox_u16 n, nox_u8 w)
{
    if (count < 200) {
        items[count] = p;
        lens[count] = n;
        widths[count] = w;
        count++;
    }
}

static void sum_changes(void)
{
    nox_u8 *b, j;
    unsigned long base, s, bad = 0, bytes = 0;
    nox_u16 k, total;
    int view;
    fresh(0, 1, 1);
    nox_put_unit(NOX_U_LANCE, 10, 10);
    nox_put_unit(NOX_U_TROOPER, 20, 20);
    nox_put_bld(NOX_B_CORE, 5, 5);
    nox_put_bld(NOX_B_LANDING, 24, 24);
    nox_tick();
    nox_tick();
    base = nox_checksum32();
    count = 0;
    save_list(collect);
    for (j = 0; j < count; j++) {
        view = items[j] == (void *)&g_nev || items[j] == (void *)&g_ev[0][0];
        if (!view) {
            list_bytes += (unsigned long)lens[j] * widths[j];
        }
        total = (nox_u16)(lens[j] * widths[j]);
        for (k = 0; k < total; k++) {
            b = (nox_u8 *)items[j] + k;
            *b = (nox_u8)(*b ^ 0x5A);
            s = nox_checksum32();
            *b = (nox_u8)(*b ^ 0x5A);
            bytes++;
            if (view ? s != base : s == base) {
                bad++;
            }
        }
    }
    check(nox_checksum32() == base, "the sum is the same after every byte was put back");
    check(bad == 0, "a single changed byte of the save's list changes nox_checksum32 (g_nev, g_ev aside)");
#ifdef LINK_MAIN
    printf("sum: list %lu bytes, %lu single bytes tried, %lu wrong\n", list_bytes, bytes, bad);
#endif
}

/* ---- junk: random bytes into running wars ---- */
static unsigned long acc;

static void feed(nox_u8 slot, const nox_u8 *buf, nox_u16 n, unsigned long *fed)
{
    nox_u16 done = link_apply(slot, buf, n);
    *fed += n;
    acc = (((acc << 5) | (acc >> 27)) + nox_checksum32() + done) & 0xFFFFFFFFUL;
    nox_tick();
    nox_tick();
}

/* bytes fed to the wars: about a third are random bytes, the rest orders made from random numbers; the sum folds every step in */
unsigned long link_junk(unsigned long bytes)
{
    nox_u8 buf[300], slot, war, r, p;
    struct link_order o;
    unsigned long fed = 0, per;
    nox_u16 n, k;
    acc = 1;
    rs = 1;                                  /* the same bytes whatever ran before */
    for (war = 0; war < 9 && fed < bytes; war++) {
        if (war >= 6) {
            r = (nox_u8)((war - 6) * 6);
            if (!nox_msn_rules[r]) {
                continue;
            }
            nox_mission(nox_msn_rules[r], nox_msn_map[r], (nox_u16)(900 + r));
            nox_computer(1);
        } else {
            fresh(PAIRS[war % 3][0], PAIRS[war % 3][1], (nox_u8)war);
        }
        per = fed + bytes / 9;
        while (fed < per && fed < bytes) {
            n = 0;
            if (rb() % 3 == 0) {
                k = (nox_u16)(1 + rb() % 200);
                for (p = 0; p < k; p++) {
                    buf[p] = rb();
                }
                n = k;
            } else {
                while (n < 240) {
                    mk(&o, (nox_u8)(rb() % 16), 0, 0, 0, 0, 0, 0);
                    for (p = 0; p < LINK_MASK; p++) {
                        o.mask[p] = rb();
                    }
                    o.what = rb();
                    o.kind = (nox_u8)(rb() % 32);
                    o.made = (nox_u8)(rb() % 32);
                    o.x = (nox_u8)((rb() & 1) ? 1 + rb() % 30 : rb());
                    o.y = (nox_u8)((rb() & 1) ? 1 + rb() % 30 : rb());
                    p = link_write(buf + n, &o);
                    if (!p || n + p > 240) {
                        break;
                    }
                    n = (nox_u16)(n + p);
                }
            }
            slot = (nox_u8)(rb() & 1);
            if (!n) {
                fed++;                  /* an empty bundle still counts, so the loop ends */
                continue;
            }
            feed(slot, buf, n, &fed);
        }
    }
    return acc;
}

#ifdef LINK_MAIN
int main(void)
{
    clock_t t0, t1;
    unsigned long sum = 0, i;
    round_trips();
    refusals();
    missions_check();
    sum_changes();
    fresh(0, 1, 2);
    nox_put_unit(NOX_U_LANCE, 10, 10);
    t0 = clock();
    for (i = 0; i < 300; i++) {
        sum = nox_checksum32();
    }
    t1 = clock();
    printf("nox_checksum32 %08lx, %.3f ms a call (native, mean of 300)\n", sum, 1000.0 * (double)(t1 - t0) / CLOCKS_PER_SEC / 300);
    sum = link_junk(LINK_BYTES);
    printf("link junk: %lu bytes, sum %08lx\n", LINK_BYTES, sum);
    printf("link checks %lu, wrong %d\n", checks, fails);
    return fails ? 1 : 0;
}
#endif
