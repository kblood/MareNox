/* A recorded war on the 6502 (llvm-mos's simulator, as core/test/run.py runs the rules): the first PLAY_STEPS steps of a journal (net/net.h)
 * are played with the core's own orders (core/link.c: link_read, link_do), and the 16-bit checksum is printed every 10 steps, as play
 * prints it on the PC: "step S sum XXXX won W". The journal is in JOURNAL, made by tools/war_file.py mos as a header (core/built/wars).
 * Only the 16-bit checksum: the 32-bit sums of the journal and the missions are not on the 6502 (NOX_SAVE and NOX_MISSIONS are not built).
 * Built with -DNOX_LINK only: the cartridge has no orders from the net, and its orders are not the journal's. */
#include <stdio.h>
#include "war.h"
#include "../../maps/maps.h"
#include "../../tables.h"
#include "../../link.h"
#include "journal6502.h"

#ifndef PLAY_STEPS
#define PLAY_STEPS 100
#endif

#define START_LEN 18
#define FIRST_RECORD 12

static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
static const nox_u8 FIGHT[6] = {NOX_U_LANCE, NOX_U_TROOPER, NOX_U_LANCE, NOX_U_TROOPER, NOX_U_LANCE, NOX_U_TROOPER};
static const nox_u8 *const MAPS[3] = {map_open, map_crater, map_strait};   /* the maps of the journals played here */

static war_u32 rd32(const nox_u8 *p)
{
    return (war_u32)p[0] | ((war_u32)p[1] << 8) | ((war_u32)p[2] << 16) | ((war_u32)p[3] << 24);
}

static nox_u16 rd16(const nox_u8 *p)
{
    return (nox_u16)(p[0] | (p[1] << 8));
}

/* the war of the start record, as war.c begins it (the mains, then six fighters a side) */
static int begin(const nox_u8 *s)
{
    nox_u8 side0 = s[10], side1 = s[11], map = s[9], i;
    if (map > 2 || side0 > 2 || side1 > 2 || side0 == side1) {
        return 0;
    }
    if (nox_start(MAPS[map], side0, side1, s[15], rd16(s + 1))) {
        return 0;
    }
    nox_put_bld(MAIN[side0], 3, 3);
    nox_put_bld(MAIN[side1], 26, 27);
    for (i = 0; i < 6; i++) {
        nox_put_unit(FIGHT[i], (nox_u8)(6 + i), 8);
        nox_put_unit(FIGHT[i], (nox_u8)(22 + i), 22);
    }
    return 1;
}

static void sum(void)
{
    printf("step %u sum %04x won %u\n", (unsigned)nox_ticks(), (unsigned)nox_checksum(), (unsigned)nox_winner());
}

/* the steps up to `to`, the sums every 10 */
static void run_to(war_u32 to)
{
    while (nox_ticks() < to) {
        nox_tick();
        if (nox_ticks() % 10 == 0) {
            sum();
        }
    }
}

int main(void)
{
    const nox_u8 *p = JOURNAL;
    nox_u16 n = JOURNAL_LEN, at = FIRST_RECORD, len;
    war_u32 step;
    nox_u8 seat, flags, k;
    struct link_order o;
    if (n < FIRST_RECORD + 3 || p[FIRST_RECORD] != 1 || rd16(p + FIRST_RECORD + 1) != START_LEN) {
        printf("not a journal\n");
        return 1;
    }
    if (!begin(p + FIRST_RECORD + 3)) {
        printf("the war cannot begin\n");
        return 1;
    }
    sum();
    at = (nox_u16)(FIRST_RECORD + 3 + START_LEN);
    while (at < n) {
        if (p[at] == 2) {                       /* bundle: seat, length, body */
            seat = p[at + 1];
            len = rd16(p + at + 2);
            step = rd32(p + at + 4);
            if (step >= PLAY_STEPS) {
                break;
            }
            run_to(step);
            flags = p[at + 8];
            k = (nox_u8)(flags & 2 ? 13 : 5);   /* the orders' length comes after the step, the flags and the checksum when flagged */
            {
                nox_u16 q = (nox_u16)(at + 4 + k + 2), end = (nox_u16)(at + 4 + k + 2 + rd16(p + at + 4 + k));
                while (q < end) {
                    nox_u8 used = link_read(p + q, (nox_u16)(end - q), &o);
                    if (!used) {
                        printf("a bundle cannot be read\n");
                        return 1;
                    }
                    if (o.code < LINK_PAUSE) {
                        link_do(seat, &o);
                    }
                    q = (nox_u16)(q + used);
                }
            }
            at = (nox_u16)(at + 4 + len);
        } else if (p[at] == 3) {                /* progress: count, then one step a seat */
            at = (nox_u16)(at + 2 + 4 * p[at + 1]);
        } else if (p[at] == 5) {                /* a 32-bit sum (the PC checks it; here it is only passed) */
            at = (nox_u16)(at + 10);
        } else if (p[at] == 6) {                /* closed */
            at = (nox_u16)(at + 6);
        } else {
            break;                              /* end */
        }
    }
    run_to(PLAY_STEPS);
    return 0;
}
