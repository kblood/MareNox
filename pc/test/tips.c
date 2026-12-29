/* with: view.c quiet */
/* The tips of a first free war (pc/hand.c, tip_*), checked without a window: a tip that must come comes at its time, one that
 * must not does not, no two start within 20 s, none starts over an alarm, the Advice switch stops them all, and every line
 * of the tips is no wider than the map's bottom line. Prints what each war showed and a sum; exit 1 when a check fails.
 * Needs pc/built/MARENOX.DAT (the font) and no device. */
#include <stdio.h>
#include <string.h>
#include "pc.h"
#include "../../core/maps/maps.h"
#include "../hand.c"              /* the part itself: its static tests are made here */

static int bad, checks;
static int began_tick[64], began_kind[64], n_began;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        bad++;
        printf("FAILED: %s\n", what);
    }
}

/* a free war as game.c starts it: slot 0 is ours, the side b is the enemy; the advice is on as in a first free war.
 * The main building only (game.c's MAIN): the hive, the refinery and the units of a test are placed by the test */
static void war_start(int a, int b, int seed)
{
    nox_start(map_open, (nox_u8)a, (nox_u8)b, (nox_u8)(seed % NOX_SUN_LOOP), (nox_u16)seed);
    nox_put_bld(a == NOX_SIDE_QUORUM ? NOX_B_CORE : a == NOX_SIDE_MANDATE ? NOX_B_LANDING : NOX_B_MINEHEAD, 3, 3);
    nox_put_bld(b == NOX_SIDE_QUORUM ? NOX_B_CORE : b == NOX_SIDE_MANDATE ? NOX_B_LANDING : NOX_B_MINEHEAD, 26, 27);
    hand_start();
    hand_advice(1);
    n_began = 0;
}

/* a building of ours, placed on the first free spot found from x0, y0 (a row at a time) */
static int put_ours(int kind, int x0, int y0)
{
    int x, y, k;
    for (y = y0; y < NOX_W - 3; y++) {
        for (x = x0; x < NOX_W - 3; x++) {
            k = (int)nox_put_bld((nox_u8)kind, (nox_u8)x, (nox_u8)y);
            if (k != NOX_NONE) return k;
        }
    }
    return -1;
}

static int put_unit(int kind, int x0, int y0)
{
    int x, y, k;
    for (y = y0; y < NOX_W - 1; y++) {
        for (x = x0; x < NOX_W - 1; x++) {
            k = (int)nox_put_unit((nox_u8)kind, (nox_u8)x, (nox_u8)y);
            if (k != NOX_NONE) return k;
        }
    }
    return -1;
}

/* plays ticks of the war as the game does, and writes down the tip each time one begins */
static void play(int ticks)
{
    int t, prev = tip_now;
    for (t = 0; t < ticks; t++) {
        nox_tick();
        view_events();
        hand_tick();
        if (tip_now != prev && tip_now >= 0 && n_began < 64) {
            began_tick[n_began] = (int)(nox_ticks() - war_t0);
            began_kind[n_began] = tip_now;
            n_began++;
        }
        prev = tip_now;
    }
}

static int began(int k)
{
    int i;
    for (i = 0; i < n_began; i++) if (began_kind[i] == k) return began_tick[i];
    return -1;
}

static int count(int k)
{
    int i, n = 0;
    for (i = 0; i < n_began; i++) if (began_kind[i] == k) n++;
    return n;
}

static void print_war(const char *name)
{
    int i;
    printf("%s:", name);
    for (i = 0; i < n_began; i++) printf(" %d@%d", began_kind[i], began_tick[i]);
    printf("\n");
}

static int own_host(int kind)
{
    int b;
    for (b = 0; b < NOX_BPS; b++) if (b_kind[b] == kind && !b_left[b]) return b;
    return -1;
}

int main(int argc, char **argv)
{
    int i, b, x, y, t;
    char line[64];
    if (plat_start(argc, argv)) return 1;
    if (pak_start()) {
        printf("no MARENOX.DAT: python pc/pack.py\n");
        return 1;
    }
    base_palette();
    lang = 1;

    /* a free war at the start: the goal at 5 s; the Quorum has no hive yet, so no mote: the collector tip comes (the gap
     * after the goal makes it 25 s), then the fighter at 100 s and the scout at 5 min */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 1);
    play(3600);
    print_war("quorum seed 1, 6 min, no hive");
    check(n_began >= 1 && began_kind[0] == TIP_GOAL && began_tick[0] == HAND_TIP_GOAL, "the goal comes at 5 s");
    for (i = 1; i < n_began; i++) check(began_tick[i] - began_tick[i - 1] >= HAND_TIP_GAP, "two tips start at least 20 s apart");
    for (i = 0; i < TIP_N; i++) check(count(i) <= 1, "a tip is shown once in a war");
    check(began(TIP_COLLECT) == HAND_TIP_GOAL + HAND_TIP_GAP, "the collector tip comes at 25 s when there is no collector");
    check(began(TIP_FIELD) < 0, "no field tip without a collector");
    check(began(TIP_FIGHT) >= HAND_TIP_FIGHT, "the fighter tip comes at 100 s when there is no fighter");
    check(began(TIP_SCOUT) >= HAND_TIP_SCOUT, "the scout tip comes at 5 min when no enemy building has been seen");

    /* the Quorum with its hive and two motes: no collector tip; the field tip comes (no field set yet) */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 2);
    b = put_ours(NOX_B_HIVE, 6, 6);
    check(b >= 0, "a hive can be put on the open map");
    check(put_unit(NOX_U_MOTE, 6, 9) >= 0 && put_unit(NOX_U_MOTE, 7, 9) >= 0, "two motes can be put beside the hive");
    play(300);
    print_war("quorum seed 2, hive and motes, 30 s");
    check(count(TIP_COLLECT) == 0, "no collector tip with the motes out");
    check(began(TIP_FIELD) == HAND_TIP_GOAL + HAND_TIP_GAP || began(TIP_FIELD) == HAND_TIP_GOAL + 2 * HAND_TIP_GAP,
          "the field tip comes with the motes out and no field set");
    b = own_host(NOX_B_HIVE);
    field_x[b] = (int)b_x[b] + 1, field_y[b] = (int)b_y[b];
    check(tip_fact(TIP_FIELD) == 0, "field tip: not once the field is set");
    field_x[b] = -1, field_y[b] = -1;
    check(tip_fact(TIP_FIELD) == 1, "field tip: the field is not set again by the test's clear");

    /* the Remnant has no borer at the start: the collector tip comes at 25 s */
    war_start(NOX_SIDE_REMNANT, NOX_SIDE_QUORUM, 3);
    play(300);
    print_war("remnant seed 3, 30 s");
    check(began(TIP_COLLECT) == HAND_TIP_GOAL + HAND_TIP_GAP, "the collector tip comes for the Remnant at 25 s");
    check(tip_text(TIP_COLLECT) == word(W_TIP_COL_R), "the Remnant's collector tip is the minehead's line");

    /* the Mandate with its refinery and hauler: no collector tip */
    war_start(NOX_SIDE_MANDATE, NOX_SIDE_QUORUM, 4);
    b = put_ours(NOX_B_REFINERY, 6, 6);
    check(b >= 0, "a refinery can be put on the open map");
    check(put_unit(NOX_U_HAULER, 6, 9) >= 0, "a hauler can be put beside the refinery");
    play(400);
    print_war("mandate seed 4, refinery and hauler, 40 s");
    check(count(TIP_COLLECT) == 0, "no collector tip for the Mandate with its hauler");

    /* the field, by the test's facts */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 5);
    b = put_ours(NOX_B_HIVE, 6, 6);
    check(b >= 0, "the Quorum's hive stands for the field facts");
    check(put_unit(NOX_U_MOTE, 6, 9) >= 0, "a mote for the field facts");
    b = own_host(NOX_B_HIVE);
    check(tip_fact(TIP_FIELD) == 1, "field tip: a mote out and no field set");
    field_x[b] = (int)b_x[b] + 1, field_y[b] = (int)b_y[b];
    check(tip_fact(TIP_FIELD) == 0, "field tip: not when the field is set");
    field_x[b] = -1, field_y[b] = -1;

    /* the power: used within 4 of made, and not */
    g_made[0] = 20;
    g_used[0] = 17;
    check(tip_fact(TIP_POWER) == 1, "power tip: used 17 of 20 made");
    g_used[0] = 10;
    check(tip_fact(TIP_POWER) == 0, "power tip: not with 10 of 20 used");

    /* the sand: over 400 and nothing made or built for 30 s, and not at 400 */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 6);
    play(1);
    g_sand[0] = 450;
    sand_idle_t = (nox_u16)(nox_ticks() - HAND_SAND_IDLE);
    check(tip_fact(TIP_SAND) == 1, "sand tip: 450 banked and quiet for 30 s");
    g_sand[0] = 400;
    check(tip_fact(TIP_SAND) == 0, "sand tip: not at 400");
    g_sand[0] = 450;
    sand_idle_t = nox_ticks();
    check(tip_fact(TIP_SAND) == 0, "sand tip: not before 30 s of quiet");

    /* the dark sand: the hive stands and no dark sand near its field (must come); dark sand beside it (must not) */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 7);
    b = put_ours(NOX_B_HIVE, 6, 6);
    b = own_host(NOX_B_HIVE);
    for (t = 0; t < NOX_TILES; t++) if ((m_ground[t] & 7) == NOX_G_DARK) m_ground[t] = (u8)((m_ground[t] & 0xF8) | NOX_G_DUST);
    check(tip_fact(TIP_DARK) == 1, "dark tip: the hive stands and no dark sand is near it");
    x = b_x[b] + 1, y = b_y[b];
    m_ground[NOX_TILE(x, y)] = (u8)((m_ground[NOX_TILE(x, y)] & 0xF8) | NOX_G_DARK);
    m_amt[NOX_TILE(x, y)] = 20;
    check(tip_fact(TIP_DARK) == 0, "dark tip: not with dark sand beside the hive");
    m_amt[NOX_TILE(x, y)] = 0;
    m_ground[NOX_TILE(x, y)] = (u8)((m_ground[NOX_TILE(x, y)] & 0xF8) | NOX_G_DUST);

    /* the fighter: no fighter of ours, the tip's fact holds; a spark of ours, it does not */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 8);
    play(1);
    check(tip_fact(TIP_FIGHT) == 1, "fighter tip: no fighter of ours");
    check(put_unit(NOX_U_SPARK, 6, 9) >= 0, "a spark can be put on the map");
    check(tip_fact(TIP_FIGHT) == 0, "fighter tip: not with a fighter of ours");

    /* the scout: no enemy building seen comes; one seen does not */
    enemy_seen = 0;
    check(tip_fact(TIP_SCOUT) == 1, "scout tip: no enemy building seen");
    enemy_seen = 1;
    check(tip_fact(TIP_SCOUT) == 0, "scout tip: not once one is seen");

    /* an alarm line is up: no tip starts over it (the goal waits until the alarm line is gone, 6 s) */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 9);
    attack_t = 0;
    play(70);
    check(began(TIP_GOAL) == HAND_MSG_TICKS, "the goal waits until the alarm line is gone (6 s)");

    /* the Advice switch: off, no tip at all */
    war_start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 10);
    hand_advice(0);
    play(1200);
    check(n_began == 0, "Advice off: no tip");

    /* every line fits the map's bottom line (a line starts at the edge: its advance, 240 dots at most, ends inside the map), both languages */
    for (i = 0; i < 2; i++) {
        int w;
        lang = (u8)i;
        for (w = W_TIP_GOAL; w <= W_TIP_SCOUT; w++) {
            if (txt_w(word(w)) > MAP_WW) printf("too wide (%d dots) W_%d: %s\n", txt_w(word(w)), w, word(w));
            check(txt_w(word(w)) <= MAP_WW, "a tip line fits the map's bottom line");
        }
        check(txt_w(word(W_ADV_POWER)) <= MAP_WW, "the power tip fits the map's bottom line");
        check(txt_w(word(W_R_SIGNAL)) <= MAP_WW, "the signal line fits the map's bottom line");
        sprintf(line, word(W_SPEED), 4);
        check(txt_w(line) <= 76, "Game speed fits the panel");
        sprintf(line, word(W_POWER_MADE), 20, 8);
        printf("%s: power line %d dots, signal line %d dots (the map's bottom line is %d dots)\n", i ? "da" : "en",
               txt_w(line), txt_w(word(W_R_SIGNAL)), MAP_WW);
    }
    lang = 1;

    printf("tips: %d checks, %d failed\n", checks, bad);
    plat_end();
    return bad ? 1 : 0;
}
