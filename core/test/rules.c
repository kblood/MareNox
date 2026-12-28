/* The rules, one by one. Prints "ok name" or "FAIL name"; the exit code counts the failures. */
#include <stdio.h>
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
    for (u = 0; u < NOX_UNITS; u++) if (u_kind[u] != NOX_NONE) {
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

int main(void)
{
    fights();
    ways();
    work();
    printf("%d wrong\n", bad);
    return bad;
}
