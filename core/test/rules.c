/* The rules, one by one. Prints "ok name" or "FAIL name"; the exit code counts the failures.
 * With -DPART=1 and -DPART=2 it is two programs with half the rules each: all of them no longer fit the 6502's memory at once. */
#include <stdio.h>
#ifndef PART
#define PART 0
#endif
#include "../nox_int.h"
#include "../maps/maps.h"

static int bad;
static void rule(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok) bad++;
}
static unsigned char flat[256];
static void fresh(u8 a, u8 b, u8 front)
{
    int i;
    for (i = 0; i < 256; i++) flat[i] = '.';
    nox_start(flat, a, b, front, 9);
}
static void run(int n) { while (n--) nox_tick(); }

/* what stands where, counted and compared */
static int sound(void)
{
    u16 t, n = 0, m = 0;
    u8 u, b, i, j;
    for (t = 0; t < NOX_TILES; t++) if (m_occ[t]) n++;
    for (u = 0; u < NOX_UNITS; u++) if (u_kind[u] != NOX_NONE && u_mode[u] < NOX_UNDER) {
        m++;
        t = NOX_TILE(u_x[u], u_y[u]);
        if (m_occ[t] != u + 1) return 0;
        if (m_ground[t] & (nox_u_move[u_kind[u]] == NOX_MOVE_HOVER ? SHUT_AIR : SHUT_WALK)) return 0;
        if (u_cell[u] != NOX_CELL(u_x[u], u_y[u])) return 0;
    }
    for (b = 0; b < NOX_BLDS; b++) if (b_kind[b] != NOX_NONE)
        for (j = 0; j < nox_b_h[b_kind[b]]; j++) for (i = 0; i < nox_b_w[b_kind[b]]; i++) {
            m++;
            if (m_occ[NOX_TILE(b_x[b] + i, b_y[b] + j)] != (b | NOX_BLD)) return 0;
        }
    return n == m;
}

static void fights(void)
{
    u8 a, b, hp, i, n;
    int shots, t;
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    a = nox_put_unit(NOX_U_SPARK, 8, 6);
    b = nox_put_unit(NOX_U_HAULER, 9, 6);
    hp = u_hp[b];
    for (t = 0; t < 40 && u_hp[b] == hp; t++) nox_tick();
    rule("a spark hits for the roster's damage", hp - u_hp[b] == nox_dmg[NOX_U_SPARK * 6 + NOX_ROLE_COLLECTOR]);
    hp = u_hp[b];
    run(3 * nox_u_reload[NOX_U_SPARK]);
    rule("and again every reload", hp - u_hp[b] == 3 * nox_dmg[NOX_U_SPARK * 6 + NOX_ROLE_COLLECTOR]);
    fresh(0, 1, 0);
    a = nox_put_unit(NOX_U_LANCE, 8, 6);
    (void)a;
    b = nox_put_unit(NOX_U_HAULER, 9, 6);
    run(60);
    rule("a lance cannot hit beside itself", u_hp[b] == nox_u_hp[NOX_U_HAULER]);
    fresh(0, 1, 0);
    a = nox_put_unit(NOX_U_LANCE, 8, 6);
    b = nox_put_unit(NOX_U_HAULER, 10, 6);
    run(60);
    rule("but two tiles away", u_hp[b] < nox_u_hp[NOX_U_HAULER]);
    fresh(0, 1, 0);
    a = nox_put_unit(NOX_U_LANCE, 9, 6);
    b = nox_put_unit(NOX_U_HAULER, 16, 6);
    run(60);
    rule("not at seven what it does not see", u_hp[b] == nox_u_hp[NOX_U_HAULER]);
    nox_put_unit(NOX_U_WATCHER, 12, 8);
    run(60);
    rule("a watcher lends it eyes", u_hp[b] < nox_u_hp[NOX_U_HAULER]);
    fresh(0, 1, 0);
    a = nox_put_unit(NOX_U_STILT, 8, 6);
    nox_put_bld(NOX_B_LANDING, 11, 6);
    run(30);
    rule("a building is hit too", b_hp[NOX_BPS] < nox_b_hp[NOX_B_LANDING]);
    fresh(0, 1, 0);
    nox_put_unit(NOX_U_HAULER, 9, 9);
    b = NOX_UPS;
    u_hp[b] = 1;
    nox_put_unit(NOX_U_SPARK, 9, 10);
    for (t = 0, n = 0; t < 30 && !n; t++) {
        nox_tick();
        for (i = 0; i < g_nev; i++) if (g_ev[i][0] == NOX_EV_DIE) n = 1;
    }
    rule("the crew gets out of a hauler with 15 hp and 75 sand",
         n && u_kind[b] == NOX_U_TROOPER && u_hp[b] <= 15 && u_load[b] == 75 && sound());
    /* a turret */
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_PETALS, 3, 8);
    nox_put_bld(NOX_B_THORN, 9, 9);
    b = nox_put_unit(NOX_U_BULWARK, 14, 9);
    hp = u_hp[b];
    run(20);
    shots = u_hp[b];
    rule("a thorn shoots at five tiles", shots < hp);
}

static void ways(void)
{
    u8 u, i, x, y, far_off = 0;
    int t;
    /* a wall of buildings with one gap, and a unit behind it */
    fresh(0, 1, 0);
    for (y = 1; y < 29; y += 2) nox_put_bld(NOX_B_PETALS, 15, y);
    u = nox_put_unit(NOX_U_STILT, 10, 5);
    nox_order(u, NOX_MOVE, 20, 5);
    for (t = 0; t < 1200 && u_mode[u] != NOX_STOP; t++) nox_tick();
    rule("round a wall 28 tiles long", u_x[u] == 20 && u_y[u] == 5);
    printf("     %d ticks for a way of 58 tiles, %d a tile\n", t, nox_u_pace[NOX_U_STILT * 4]);
    /* no way at all */
    for (y = 29; y < 31; y++) nox_put_bld(NOX_B_THORN, 15, y);
    nox_order(u, NOX_MOVE, 10, 5);
    for (t = 0; t < 600 && u_mode[u] != NOX_STOP; t++) nox_tick();
    rule("gives up when there is no way", u_mode[u] == NOX_STOP && sound());
    /* thirty to one place */
    fresh(1, 2, 0);
    for (i = 0; i < 30; i++) nox_put_unit(NOX_U_TROOPER, (u8)(3 + i % 6), (u8)(3 + i / 6));
    for (i = 0; i < 30; i++) nox_order(i, NOX_MOVE, 22, 22);
    run(400);
    for (i = 0; i < 30; i++) {
        x = u_x[i] > 22 ? u_x[i] - 22 : 22 - u_x[i];
        y = u_y[i] > 22 ? u_y[i] - 22 : 22 - u_y[i];
        if (x > 5 || y > 5 || u_mode[i] != NOX_STOP) far_off++;
    }
    for (i = 0; i < 30; i++) if (u_mode[i] != NOX_STOP) printf("     %d at %d,%d mode %d\n", i, u_x[i], u_y[i], u_mode[i]);
    printf("     %d of 30 not there\n", far_off);
    rule("thirty troopers gather at one place and rest", far_off == 0 && sound());
    /* two crowds through each other in a street three wide */
    fresh(1, 2, 0);
    for (x = 8; x < 24; x += 2) {
        nox_put_bld(NOX_B_PANELS, x, 12);
        nox_put_bld(NOX_B_PANELS, x, 17);
    }
    for (i = 0; i < 12; i++) nox_put_unit(NOX_U_TROOPER, (u8)(3 + i % 3), (u8)(13 + i / 3));
    for (i = 0; i < 12; i++) nox_put_unit(NOX_U_TROOPER, (u8)(26 + i % 3), (u8)(13 + i / 3));
    for (i = 0; i < 24; i++) nox_order(i, NOX_MOVE, i < 12 ? 27 : 4, 15);
    run(600);
    for (i = 0, far_off = 0; i < 24; i++) if ((u_x[i] > 16) != (i < 12)) far_off++;
    printf("     %d of 24 did not get through\n", far_off);
    rule("two crowds pass each other in a street", far_off == 0 && sound());
}

static int income(u8 side, u8 kind, u8 workers, u8 letter)
{
    u8 i, b;
    int s0;
    for (i = 0; i < 255; i++) flat[i] = '.';
    flat[255] = '.';
    for (i = 0; i < 5; i++) flat[5 * 16 + 6 + i] = flat[6 * 16 + 6 + i] = letter;
    nox_start(flat, side, (u8)((side + 1) % 3), 0, 3);
    b = nox_put_bld(side == 0 ? NOX_B_CORE : NOX_B_LANDING, 3, 3);
    b = nox_put_bld(kind, 12, 5);
    for (i = side == 0 ? 2 : 1; i < workers; i++) nox_put_unit(side == 0 ? NOX_U_MOTE : NOX_U_HAULER, (u8)(10 + i), 9);
    run(300);
    s0 = g_sand[0];
    run(600);
    (void)b;
    return g_sand[0] - s0;
}

static void work(void)
{
    u8 h, u;
    int m, t;
    m = income(0, NOX_B_HIVE, 4, 's');
    printf("     four motes: %d sand a minute, helium %d\n", m, g_he4[0] / 4);
    rule("four motes bring 150 to 500 a minute", m >= 150 && m <= 500 && g_he4[0] == 0 && sound());
    m = income(1, NOX_B_REFINERY, 1, 'd');
    printf("     one hauler: %d sand a minute, helium %d\n", m, g_he4[0] / 4);
    rule("a hauler brings 100 to 350 a minute, and helium from the dark sand", m >= 100 && m <= 350 && g_he4[0] > 0 && sound());
    /* building: price, time, need, reach */
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 5, 5);
    rule("a foundry needs a hive", nox_build(NOX_B_FOUNDRY, 9, 5) == NOX_NONE);
    rule("nothing out of the signal", nox_build(NOX_B_HIVE, 26, 26) == NOX_NONE);
    h = nox_build(NOX_B_HIVE, 9, 5);
    rule("a hive in the signal, paid", h != NOX_NONE && g_sand[0] == NOX_START_SAND - nox_b_sand[NOX_B_HIVE]);
    for (t = 0; t < 900 && b_left[h]; t++) nox_tick();
    rule("stands after its seconds", t >= nox_b_seconds[NOX_B_HIVE] * 10 - 8 && t <= nox_b_seconds[NOX_B_HIVE] * 10 + 8);
    rule("and brings two motes", c_unit[NOX_U_MOTE] == 2);
    rule("a hive makes no sparks", !nox_make(h, NOX_U_SPARK));
    rule("but a watcher", nox_make(h, NOX_U_WATCHER));
    run(nox_u_seconds[NOX_U_WATCHER] * 10 + 12);
    rule("which comes out in time", c_unit[NOX_U_WATCHER] == 1 && sound());
    /* power and the night */
    fresh(1, 0, 0);
    nox_put_bld(NOX_B_LANDING, 5, 5);
    nox_put_bld(NOX_B_PANELS, 5, 28);
    run(2);
    rule("panels give power by day", g_made[0] == nox_b_power[NOX_B_LANDING] + nox_b_power[NOX_B_PANELS]);
    run(NOX_SUN_TILE_TICKS * 5);
    rule("and none in the night", g_made[0] == nox_b_power[NOX_B_LANDING]);
    /* the borer */
    nox_start(map_open, 2, 0, 0, 5);
    nox_put_bld(NOX_B_MINEHEAD, 3, 3);
    u = nox_put_unit(NOX_U_BORER, 7, 9);
    run(300);
    m = g_sand[0];
    run(600);
    printf("     a borer: %d sand a minute\n", g_sand[0] - m);
    rule("a borer digs itself in and brings 1 every 8 ticks, the minehead 19 a minute", u_job[u] == JOB_LOAD && g_sand[0] - m >= 90 && g_sand[0] - m <= 96);
    /* the end */
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 5, 5);
    nox_put_bld(NOX_B_LANDING, 20, 20);
    run(2);
    hurt((u8)(NOX_BPS | NOX_BLD), 255, NOX_NONE);
    run(2);
    rule("who has no building left has lost", nox_winner() == NOX_SIDE_QUORUM);
}

/* ticks until the unit stands on the map again, at most n */
static int away(u8 u, int n)
{
    int t;
    for (t = 0; t < n && u_mode[u] >= NOX_UNDER; t++) nox_tick();
    return t;
}
static int goes(u8 u, int n)
{
    int t;
    for (t = 0; t < n && u_mode[u] < NOX_UNDER; t++) nox_tick();
    return u_mode[u];
}

/* tunnels, moles, hoppers, hiding, whispers, mines, boulders, the hammer */
static void tricks(void)
{
    u8 a, b, c, d, hp, one, x, y;
    int t, n;

    fresh(2, 0, 0);
    a = nox_put_bld(NOX_B_SHAFT, 4, 4);
    b = nox_put_bld(NOX_B_SHAFT, 27, 26);
    nox_put_bld(NOX_B_CORE, 27, 4);
    c = nox_put_unit(NOX_U_OX, 6, 6);
    nox_order(c, NOX_MOVE, 27, 26);
    rule("sent to a far shaft it goes under the ground", goes(c, 60) == NOX_UNDER && sound());
    hp = u_hp[c];
    area_hit(1, 1, 30, 2, 200);
    t = away(c, 200);
    printf("     %d ticks under the ground\n", t);
    rule("and comes up beside it, quicker than on foot", steps(c, 27, 26) <= 2 && t < 100 && u_hp[c] == hp && sound());
    nox_order(c, NOX_MOVE, 4, 4);
    goes(c, 60);
    bld_gone(a);
    away(c, 200);
    rule("a shaft that falls meanwhile: out at the next one", u_mode[c] < NOX_UNDER && steps(c, 27, 26) <= 3 && sound());
    (void)b;

    fresh(2, 1, 0);
    nox_put_bld(NOX_B_SHAFT, 4, 4);
    d = nox_put_bld(NOX_B_PANELS, 20, 10);
    for (x = 1; x < 30; x++) m_ground[NOX_TILE(12, x)] = NOX_G_BOULDER | SHUT_WALK | SHUT_AIR;
    way_changed();
    a = nox_put_unit(NOX_U_MOLE, 8, 11);
    b = nox_put_unit(NOX_U_OX, 8, 12);
    c = nox_put_unit(NOX_U_THROWER, 7, 11);
    hp = b_hp[d];
    nox_order(b, NOX_MOVE, 19, 11);
    nox_order(c, NOX_MOVE, 19, 11);
    nox_order(a, NOX_MOVE, 19, 11);
    goes(a, 20);
    n = u_mode[a] == NOX_UNDER && u_mode[b] == NOX_UNDER && u_mode[c] == NOX_UNDER;
    away(a, 300);
    away(b, 40);
    away(c, 40);
    rule("a mole digs under a wall of boulders with two others",
         n && u_x[a] == 19 && u_y[a] == 11 && steps(b, 19, 11) <= 3 && steps(c, 19, 11) <= 3 && sound());
    rule("and breaks what stands beside it when it comes up", hp - b_hp[d] == MOLE_DMG);

    /* a mole under with no room within 6 tiles keeps its goal and does not walk to tile 0 */
    fresh(2, 0, 0);
    a = nox_put_unit(NOX_U_MOLE, 8, 11);
    for (y = 5; y < 18; y++) {
        for (x = 2; x < 15; x++) {
            m_occ[NOX_TILE(x, y)] = 1;
        }
    }
    u_mode[a] = NOX_UNDER;
    u_stuck[a] = 1;
    u_tx[a] = 8;
    u_ty[a] = 11;
    unit_away(a);
    rule("no room near an underground mole: its goal stays where it is", u_tx[a] == 8 && u_ty[a] == 11);

    fresh(1, 0, 0);
    nox_put_bld(NOX_B_LANDING, 4, 4);
    for (x = 1; x < 30; x++) m_ground[NOX_TILE(12, x)] = NOX_G_BOULDER | SHUT_WALK | SHUT_AIR;
    way_changed();
    a = nox_put_unit(NOX_U_HOPPER, 8, 11);
    b = nox_put_unit(NOX_U_TROOPER, 8, 12);
    nox_order(b, NOX_MOVE, 18, 11);
    nox_order(a, NOX_MOVE, 18, 11);
    rule("a hopper takes off", goes(a, 20) == NOX_FLY && sound());
    t = away(a, 200);
    away(b, 40);
    rule("over the boulders with a trooper, 3 ticks a tile",
         t <= 50 && u_x[a] == 18 && u_y[a] == 11 && steps(b, 18, 11) <= 2 && u_mode[b] < NOX_UNDER && sound());
    nox_order(a, NOX_MOVE, 24, 11);
    run(20);
    rule("then it rests, and walks", u_mode[a] != NOX_FLY && u_x[a] > 18);

    fresh(2, 1, 0);
    nox_put_bld(NOX_B_SHAFT, 4, 4);
    a = nox_put_unit(NOX_U_OX, 10, 10);
    run(60);
    b = nox_put_unit(NOX_U_BULWARK, 14, 10);
    hp = u_hp[a];
    run(40);
    rule("who stands still is not seen four tiles away", NOX_HIDDEN(a) && u_hp[a] == hp);
    fresh(2, 0, 0);
    nox_put_bld(NOX_B_SHAFT, 4, 4);
    a = nox_put_unit(NOX_U_THROWER, 10, 10);
    run(60);
    b = nox_put_unit(NOX_U_WATCHER, 14, 10);
    n = 0;
    for (t = 0; t < 12; t++) {
        nox_tick();
        nox_order(b, NOX_MOVE, 14, (u8)(10 + (t & 1)));
        if (!NOX_HIDDEN(a)) n = 1;
    }
    rule("but a watcher finds him", n);
    for (n = 0; n < 2; n++) {
        fresh(2, 1, 0);
        nox_put_bld(NOX_B_SHAFT, 4, 4);
        a = nox_put_unit(NOX_U_OX, 10, 10);
        if (n) run(60);
        b = nox_put_unit(NOX_U_HAULER, 11, 10);
        hp = u_hp[b];
        for (t = 0; t < 40 && u_hp[b] == hp; t++) nox_tick();
        if (n) d = hp - u_hp[b];
        else one = hp - u_hp[b];
    }
    rule("the first blow out of hiding is half as much again", one && d == one + (one >> 1));

    fresh(2, 1, 0);
    nox_put_bld(NOX_B_SHAFT, 4, 4);
    nox_put_bld(NOX_B_LANDING, 24, 24);
    nox_put_unit(NOX_U_WHISPER, 10, 10);
    b = nox_put_unit(NOX_U_HAULER, 12, 10);
    run(80);
    rule("a whole machine does not listen to a whisper", u_kind[b] == NOX_U_HAULER);
    u_hp[b] = (nox_u_hp[NOX_U_HAULER] >> 1) - 1;
    hp = u_hp[b];
    run(80);
    for (a = 0, n = 0; a < NOX_UPS; a++) if (u_kind[a] == NOX_U_HAULER && u_hp[a] == hp) n++;
    rule("a broken one comes over with the hp it has", u_kind[b] == NOX_NONE && n == 1 && sound());

    fresh(2, 1, 0);
    nox_put_bld(NOX_B_SHAFT, 4, 4);
    a = nox_put_unit(NOX_U_RIDER, 10, 10);
    for (x = 0; x < 3; x++) {
        nox_order(a, NOX_MOVE, (u8)(10 + x), 10);
        for (t = 0; t < 60 && u_x[a] != 10 + x; t++) nox_tick();
        run(4);
        nox_order(a, NOX_MOVE, u_x[a], u_y[a]);
    }
    for (x = 0, n = 0; x < 6; x++) if (m_ground[NOX_TILE(9 + x, 10)] & NOX_MINE) n++;
    rule("a rider lays two mines, no more", n == 2);
    nox_order(a, NOX_MOVE, 4, 20);
    run(150);
    b = nox_put_unit(NOX_U_TROOPER, 11, 13);
    nox_order(b, NOX_MOVE, 11, 10);
    hp = u_hp[b];
    for (t = 0, n = 0; t < 100 && !n; t++) {
        nox_tick();
        for (x = 0; x < g_nev; x++) if (g_ev[x][0] == NOX_EV_MINE && g_ev[x][1] == b) n = 1;
    }
    rule("who walks on one is hurt, and it is gone",
         n && (u_kind[b] == NOX_NONE || hp - u_hp[b] == MINE_DMG) && !(m_ground[NOX_TILE(11, 10)] & NOX_MINE) && sound());

    fresh(1, 0, 0);
    nox_put_bld(NOX_B_LANDING, 4, 4);
    m_ground[NOX_TILE(12, 10)] = NOX_G_BOULDER | SHUT_WALK | SHUT_AIR;
    m_amt[NOX_TILE(12, 10)] = 0;
    way_changed();
    a = nox_put_unit(NOX_U_TROOPER, 10, 10);
    nox_order(a, NOX_ATTACK, 12, 10);
    for (t = 0, n = 0; t < 200 && (m_ground[NOX_TILE(12, 10)] & 7) == NOX_G_BOULDER; t++) {
        nox_tick();
        for (x = 0; x < g_nev; x++) if (g_ev[x][0] == NOX_EV_BLOW) n++;
    }
    rule("a trooper breaks a boulder with seven blows, sand is left",
         n == 7 && m_ground[NOX_TILE(12, 10)] == NOX_G_SAND && m_amt[NOX_TILE(12, 10)] == 30);

    fresh(2, 1, 0);
    nox_put_bld(NOX_B_SHAFT, 10, 10);
    a = nox_put_bld(NOX_B_HAMMER, 5, 5);
    b = nox_put_bld(NOX_B_LANDING, 14, 10);
    c = nox_put_bld(NOX_B_PANELS, 14, 14);
    hp = b_hp[c];
    rule("a hammer without its charge does nothing", !nox_fire(a, 15, 10));
    b_chg[a] = 250;
    rule("nor off the lines of its shafts", !nox_fire(a, 14, 15) && b_chg[a] == 250);
    d = b_hp[b];
    rule("on a line it hits every house of the enemy there, once",
         nox_fire(a, 15, 10) && (b_kind[b] == NOX_NONE || d - b_hp[b] == 120) && b_hp[c] == hp && !b_chg[a] && sound());

    /* a shaft at the west and north edges: the line ends at the shaft, it does not run on past it */
    fresh(2, 1, 0);
    nox_put_bld(NOX_B_SHAFT, 4, 10);
    a = nox_put_bld(NOX_B_HAMMER, 20, 20);
    b = nox_put_bld(NOX_B_LANDING, 6, 10);
    b_chg[a] = 250;
    rule("a west line from a shaft at the edge does not reach the houses east of it",
         b != NOX_NONE && nox_fire(a, 2, 10) && b_hp[b] == nox_b_hp[NOX_B_LANDING]);
    fresh(2, 1, 0);
    nox_put_bld(NOX_B_SHAFT, 20, 4);
    a = nox_put_bld(NOX_B_HAMMER, 20, 20);
    b = nox_put_bld(NOX_B_LANDING, 20, 6);
    b_chg[a] = 250;
    rule("a north line from a shaft at the edge does not reach the houses south of it",
         b != NOX_NONE && nox_fire(a, 20, 2) && b_hp[b] == nox_b_hp[NOX_B_LANDING]);
}

/* the repairs of the review: each rule fails on the core before its repair */
static void repairs(void)
{
    u8 a, b, c, h, h1, h2, i, o, p, t1, t2;
    u16 s0;
    int t, lo, full, lack, placed;

    /* a site on sand with a mine on it is not a site (the ground type is its own three bits) */
    fresh(1, 2, 0);
    nox_put_bld(NOX_B_LANDING, 11, 11);
    rule("a site on dust is open", nox_can_build(NOX_B_BARRACKS, 15, 15) == 1);
    for (i = 0; i < 4; i++) m_ground[NOX_TILE(15 + (i & 1), 15 + (i >> 1))] = NOX_G_SAND | NOX_MINE;
    rule("not on sand, even with a mine laid on it", nox_can_build(NOX_B_BARRACKS, 15, 15) == 0);
    for (i = 0; i < 4; i++) m_ground[NOX_TILE(15 + (i & 1), 15 + (i >> 1))] = NOX_G_DARK | NOX_MINE;
    rule("nor on dark sand with a mine", nox_can_build(NOX_B_BARRACKS, 15, 15) == 0);

    /* a rider whose carrier dies is taken with it, even when its number is given to a new unit that same tick */
    fresh(1, 0, 0);
    h = nox_put_unit(NOX_U_HOPPER, 5, 5);
    t1 = nox_put_unit(NOX_U_TROOPER, 4, 4);
    t2 = nox_put_unit(NOX_U_TROOPER, 5, 4);
    nox_order(h, NOX_MOVE, 20, 5);
    nox_order(t1, NOX_MOVE, 20, 5);
    nox_order(t2, NOX_MOVE, 20, 5);
    for (t = 0; t < 60 && !(u_job[t1] == JOB_RIDE && u_job[t2] == JOB_RIDE); t++) nox_tick();
    rule("two troopers ride a hopper", u_job[t1] == JOB_RIDE && u_job[t2] == JOB_RIDE && u_home[t1] == h);
    hurt(h, 255, NOX_NONE);
    run(40);
    rule("the riders die with the hopper, the new crew trooper takes its number only",
         u_kind[t1] == NOX_NONE && u_kind[t2] == NOX_NONE && u_kind[h] == NOX_U_TROOPER && sound());

    /* a hopper's rest runs down while it fights */
    fresh(1, 2, 0);
    h = nox_put_unit(NOX_U_HOPPER, 10, 10);
    o = nox_put_unit(NOX_U_OX, 13, 10);
    u_dark[h] = REST;
    nox_hit(h, o);
    run(30);
    rule("a landed hopper that fights still rests down", u_tgt[h] != NOX_NONE && u_dark[h] < REST);

    /* a whisper cannot take a machine when its side has no unit number left */
    fresh(2, 1, 0);
    a = nox_put_unit(NOX_U_WHISPER, 10, 10);
    b = nox_put_unit(NOX_U_HAULER, 11, 10);          /* the enemy's, a machine broken below half */
    u_hp[b] = 1;
    for (i = 0; i < NOX_UPS - 1; i++) unit_put(0, NOX_U_HAULER, (u8)(2 + i % 28), (u8)(26 + i / 28));
    s0 = g_sand[0];
    run(120);
    rule("a full side takes no machine, and pays nothing for it", u_kind[b] == NOX_U_HAULER && g_sand[0] == s0 && a != NOX_NONE);

    /* a pack of two with room for one: the unplaced share of the price comes back */
    fresh(0, 1, 0);                      /* no core here: its sand scraps would count in the test */
    p = nox_put_bld(NOX_B_FOUNDRY, 12, 12);
    for (i = 8; i <= 17; i++) for (t = 8; t <= 17; t++) m_ground[NOX_TILE(i, t)] |= SHUT_WALK | SHUT_AIR;
    m_ground[NOX_TILE(12, 12 + nox_b_h[NOX_B_FOUNDRY])] &= (u8)~(SHUT_WALK | SHUT_AIR);   /* the first tile of its ring */
    g_sand[0] = 1000;
    rule("a spark is paid for", nox_make(p, NOX_U_SPARK) == 1 && g_sand[0] < 1000);
    run(400);
    rule("the one spark that fits comes out; the other waits in the queue, its price paid",
         c_unit[NOX_U_SPARK] == 1 && b_qn[p] == 1 && g_sand[0] == 1000 - nox_u_sand[NOX_U_SPARK]);
    m_ground[NOX_TILE(13, 12 + nox_b_h[NOX_B_FOUNDRY])] &= (u8)~(SHUT_WALK | SHUT_AIR);   /* room for it */
    run(100);
    rule("and comes out when there is room, without a second price", c_unit[NOX_U_SPARK] == 2 && b_qn[p] == 0 &&
         g_sand[0] == 1000 - nox_u_sand[NOX_U_SPARK]);

    /* a side with every unit number in use takes no order, and no sand is paid */
    fresh(0, 1, 0);
    p = nox_put_bld(NOX_B_FOUNDRY, 12, 12);
    for (i = 0; i < NOX_UPS; i++) unit_put(0, NOX_U_HAULER, (u8)(2 + i % 28), (u8)(26 + i / 28));
    g_sand[0] = 1000;
    rule("a side with no unit number left takes no order and no sand",
         nox_make(p, NOX_U_SPARK) == 0 && g_sand[0] == 1000 && b_qn[p] == 0);

    /* a mote with no hive of its own goes to the nearest hive of its side, not to the first one in the table */
    fresh(0, 1, 0);
    h1 = nox_put_bld(NOX_B_HIVE, 8, 8);
    h2 = nox_put_bld(NOX_B_HIVE, 20, 20);
    a = nox_put_unit(NOX_U_MOTE, 17, 17);
    u_home[a] = NOX_NONE;
    job_act(a);
    rule("a mote with no hive goes to the nearest one of its side", h1 != NOX_NONE && h2 != NOX_NONE && u_home[a] == h2);

    /* no hive left: a mote goes to its core */
    fresh(0, 1, 0);
    c = nox_put_bld(NOX_B_CORE, 3, 3);
    a = nox_put_unit(NOX_U_MOTE, 10, 10);
    u_home[a] = NOX_NONE;
    job_act(a);
    rule("with no hive, a mote goes to its core", c != NOX_NONE && u_home[a] == c);

    /* the checksum sees the call for help, the alarms and the computer's flags */
    fresh(1, 0, 0);
    s0 = (u16)nox_checksum();
    g_help[0] = 9; g_hx[0] = 4; g_hy[0] = 4;
    rule("the checksum sees a call for help", nox_checksum() != s0);
    g_help[0] = 0; g_hx[0] = 0; g_hy[0] = 0;
    s0 = (u16)nox_checksum();
    g_alarm[1] = 1;
    rule("the checksum sees an alarm", nox_checksum() != s0);
    g_alarm[1] = 0;
    s0 = (u16)nox_checksum();
    g_ai[1] = 1;
    rule("and the computer's flag", nox_checksum() != s0);

    /* a short of power: a glass still charges, at half the pace of a side with power to spare (20 made, 30 used against 40 made) */
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    p = nox_put_bld(NOX_B_GLASS, 20, 20);
    run(400);
    lo = b_chg[p];
    lack = g_lack[0];
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_CORE, 9, 3);
    p = nox_put_bld(NOX_B_GLASS, 20, 20);
    run(400);
    full = b_chg[p];
    printf("     a glass in 400 ticks: %d charges short of power, %d with power\n", lo, full);
    rule("short of power, a glass charges at half the pace (not never)",
         lack && !g_lack[0] && lo > 0 && full >= 40 && full <= 60 && lo * 2 >= full - 4 && lo * 2 <= full + 4);

    /* nine burning glasses use 270 power against 20 made: a shortage, though 270 does not fit in 8 bits (the count stops at 255) */
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    placed = 0;
    for (i = 0; i < 9; i++) {
        if (nox_put_bld(NOX_B_GLASS, (u8)(6 + 4 * (i % 6)), (u8)(8 + 12 * (i / 6))) != NOX_NONE) placed++;
    }
    run(400);                      /* the power is counted when the sun moves */
    rule("a use above 255 is still a shortage, and the stored use stops at 255",
         placed == 9 && g_lack[0] && g_used[0] == 255 && g_made[0] == 20);
}

/* the refusals of the review: an order or a hit that is not one, or a goal on the wall, does nothing; a draw is a draw */
static void refusals(void)
{
    u8 u, t, c, d;
    u16 s0;

    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 26, 27);
    u = nox_put_unit(NOX_U_HAULER, 10, 10);
    t = nox_put_unit(NOX_U_TROOPER, 10, 12);
    nox_order(u, NOX_MOVE, 0, 5);
    rule("a goal on the first column is refused", u_mode[u] == NOX_STOP && u_tx[u] == 10);
    nox_order(u, NOX_ATTACK, 5, 31);
    rule("on the last row too", u_mode[u] == NOX_STOP && u_tx[u] == 10);
    nox_order(u, NOX_MOVE, 31, 31);
    rule("and in the corner", u_mode[u] == NOX_STOP);
    s0 = (u16)nox_checksum();
    nox_order(u, NOX_STOP, 0, 0);
    rule("a stop needs no goal", u_mode[u] == NOX_STOP && nox_checksum() == s0);
    nox_order(u, NOX_MOVE, 1, 1);
    rule("a goal just inside the wall is taken", u_mode[u] == NOX_MOVE && u_tx[u] == 1 && u_ty[u] == 1);
    nox_field(0, 0, 5);
    rule("a rally point on the wall is refused", b_fx[0] != 0 || b_fy[0] != 5);
    nox_field(0, 7, 8);
    rule("and inside it is kept", b_fx[0] == 7 && b_fy[0] == 8);

    nox_order(u, 3, 12, 12);
    rule("an order above attack does nothing (no mode the core keeps for itself)", u_mode[u] == NOX_MOVE && u_mode[u] < NOX_UNDER);
    nox_order(u, 200, 12, 12);
    rule("nor a code of 200", u_mode[u] == NOX_MOVE);

    s0 = (u16)nox_checksum();
    nox_hit(t, (u8)(NOX_UNITS + 5));
    rule("a hit on a unit number that is not a unit is refused", nox_checksum() == s0 && u_prey[t] == NOX_NONE);
    nox_hit(t, NOX_NONE);
    rule("nor on NONE", nox_checksum() == s0);
    nox_hit(t, (u8)(NOX_BLD | 100));
    rule("nor on a building number that is not one", nox_checksum() == s0);
    c = nox_put_unit(NOX_U_TROOPER, 20, 20);
    nox_hit(t, c);
    rule("a hit on a unit that stands is taken", u_prey[t] == c);
    d = (u8)(NOX_BLD | 0);
    nox_hit(t, d);
    rule("and on a building that stands", u_prey[t] == d);

    rule("a kind that does not exist cannot be built", nox_can_build(200, 15, 15) == 0 && nox_can_build(NOX_NBLDS, 15, 15) == 0);
    nox_level(0, 9);
    rule("a level that does not exist is refused (and nothing breaks)", sound());

    /* both lose their last building in the same tick: a draw; one side only: the other wins */
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 26, 27);
    run(1);
    hurt(NOX_BLD | 0, 255, NOX_NONE);
    hurt(NOX_BLD | NOX_BPS, 255, NOX_NONE);
    run(1);
    rule("both lose their last building in one tick: a draw", nox_winner() == NOX_DRAW);
    fresh(0, 1, 0);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 26, 27);
    run(1);
    hurt(NOX_BLD | NOX_BPS, 255, NOX_NONE);
    run(1);
    rule("only the Mandate loses: the Quorum wins", nox_winner() == NOX_SIDE_QUORUM && sound());
}

int main(void)
{
#if PART != 2
    fights();
    ways();
    work();
#endif
#if PART != 1
    tricks();
    repairs();
    refusals();
#endif
    printf("%d wrong\n", bad);
    return bad;
}
