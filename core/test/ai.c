/* The computer's choices in small wars. Each army look starts at tick 16. */
#include <stdio.h>
#include <string.h>
#include "../nox_int.h"

static int fails;
static u8 open_map[NOX_TILES / 4];

static void check(int good, const char *what)
{
    printf("%s %s\n", good ? "ok  " : "FAIL", what);
    fails += !good;
}

static void start(u8 side, u8 enemy, u8 level)
{
    nox_start(open_map, side, enemy, 0, 7);
    nox_computer(0);
    nox_computer(1);
    nox_level(0, level);
    g_tick = g_now = 16;
}

static void seen(u8 x, u8 y, u8 v)
{
    s_fog[0][NOX_CELL(x, y)] = v;
}

static void weapons(void)
{
    static const u8 kind[] = {NOX_B_GLASS, NOX_B_DRIVER, NOX_B_HAMMER};
    static const u8 charge[] = {GLASS_CHG, DRIVER_CHG, HAMMER_CHG};
    u8 side, b, foe;
    int saved = 1, fired = 1;
    for (side = 0; side < 3; side++) {
        start(side, side ? NOX_SIDE_QUORUM : NOX_SIDE_MANDATE, side);
        b = nox_put_bld(kind[side], 3, 3);
        foe = nox_put_bld(side ? NOX_B_CORE : NOX_B_LANDING, 13, 8);
        if (side == NOX_SIDE_REMNANT) {
            nox_put_bld(NOX_B_SHAFT, 7, 8);
        }
        b_chg[b] = charge[side];
        seen(13, 8, 0);
        ai_tick(0);
        saved &= b_chg[b] == charge[side];
        seen(13, 8, 1);
        ai_tick(0);
        saved &= b_chg[b] == charge[side];
        seen(13, 8, 2);
        ai_tick(0);
        fired &= !b_chg[b] && (side ? b_hp[foe] < nox_b_hp[b_kind[foe]] : b_aim[b] != 0);
    }
    check(saved, "all three weapons hold fire for unseen buildings and buildings in fog");
    check(fired, "the Glass, Mass Driver and Deep Hammer fire on visible targets in reach");
}

static void quorum(void)
{
    u8 i, u, relay;
    start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 2);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 16, 16);
    nox_put_bld(NOX_B_REFINERY, 23, 18);
    b_hp[NOX_BPS + 1] = 15;
    seen(16, 16, 2);
    seen(23, 18, 2);
    for (i = 0; i < 3; i++) {
        nox_put_unit(NOX_U_SPARK, 5, (u8)(8 + i));
    }
    relay = nox_put_unit(NOX_U_RELAY, 5, 11);
    ai_tick(0);
    for (u = 0; u < 3; u++) {
        if (u_mode[u] != NOX_ATTACK || u_tx[u] != 23 || u_ty[u] != 18) {
            break;
        }
    }
    check(u == 3, "hard Quorum sends its swarm at the weaker economy building");
    check(u_mode[relay] == NOX_MOVE && u_tx[relay] == 20 && u_ty[relay] == 15, "the relay moves in behind the wave");
}

static void mandate(void)
{
    u8 h, u, p;
    u16 t = NOX_TILE(5, 11);
    start(NOX_SIDE_MANDATE, NOX_SIDE_QUORUM, 2);
    nox_put_bld(NOX_B_CORE, 22, 12);
    seen(22, 12, 2);                        /* hard marches only at what it has seen */
    u = nox_put_unit(NOX_U_TROOPER, 4, 10);
    h = nox_put_unit(NOX_U_HOPPER, 8, 12);
    p = nox_put_unit(NOX_U_TROOPER, 8, 13);
    m_ground[t] = NOX_G_BOULDER | SHUT_WALK | SHUT_AIR;
    ai_tick(0);
    check(u_mode[u] == NOX_ATTACK && u_tx[u] == 5 && u_ty[u] == 11, "a trooper is ordered to clear a boulder on the route");
    g_ai[0] = g_ai[1] = 0;
    while (g_tick < 24) {
        nox_tick();
    }
    check(u_mode[h] == NOX_FLY && u_mode[p] == NOX_UNDER && u_job[p] == JOB_RIDE && u_home[p] == h,
          "a hopper takes off with its trooper aboard");
    while (g_tick < 80) {
        nox_tick();
    }
    check(GROUND(t) == NOX_G_SAND && m_amt[t] == 30, "the trooper breaks the boulder and leaves a sand deposit");
}

static void remnant(void)
{
    u8 r, m, w, shaft, foe;
    start(NOX_SIDE_REMNANT, NOX_SIDE_MANDATE, 2);
    nox_put_bld(NOX_B_MINEHEAD, 3, 5);
    shaft = nox_put_bld(NOX_B_SHAFT, 18, 5);
    nox_put_bld(NOX_B_LANDING, 26, 5);
    seen(26, 5, 2);
    r = nox_put_unit(NOX_U_RIDER, 5, 4);
    nox_put_unit(NOX_U_RIDER, 6, 6);
    nox_put_unit(NOX_U_RIDER, 6, 7);
    m = nox_put_unit(NOX_U_MOLE, 7, 5);
    ai_tick(0);
    check(u_job[r] == JOB_SHAFT && u_home[r] == shaft, "a Remnant raider is sent via a forward shaft");
    g_ai[0] = g_ai[1] = 0;
    while (g_tick < 24) {
        nox_tick();
    }
    check(u_mode[m] == NOX_UNDER, "the mole digs towards the enemy with the wave");

    start(NOX_SIDE_REMNANT, NOX_SIDE_MANDATE, 2);
    nox_put_bld(NOX_B_LANDING, 17, 15);
    seen(17, 15, 2);
    w = nox_put_unit(NOX_U_WHISPER, 8, 12);
    r = nox_put_unit(NOX_U_RIDER, 9, 14);
    nox_put_unit(NOX_U_RIDER, 9, 15);
    nox_put_unit(NOX_U_RIDER, 9, 16);
    foe = nox_put_unit(NOX_U_HAULER, 13, 12);
    u_hp[foe] = 10;
    seen(13, 12, 2);
    ai_tick(0);
    check((m_ground[NOX_TILE(u_x[r], u_y[r])] & NOX_MINE) != 0, "a rider mines the route before moving on");
    check(u_mode[w] == NOX_MOVE && u_tx[w] == 12 && u_ty[w] == 11, "a whisper moves beside a damaged machine in sight");
    unit_gone(r);
    unit_gone((u8)(r + 1));
    unit_gone((u8)(r + 2));
    g_ai[0] = g_ai[1] = 0;
    while (g_tick < 250 && u_kind[foe] != NOX_NONE) {
        nox_tick();
    }
    check(u_kind[foe] == NOX_NONE && u_kind[r] == NOX_U_HAULER, "the whisper captures the machine it was sent to");
}

/* a rider whose nearest shaft is the wave's own shaft has no tunnel to take: it walks on to the wave's place */
static void one_shaft(void)
{
    u8 r;
    start(NOX_SIDE_REMNANT, NOX_SIDE_MANDATE, 2);
    nox_put_bld(NOX_B_MINEHEAD, 3, 5);
    nox_put_bld(NOX_B_SHAFT, 18, 5);
    nox_put_bld(NOX_B_LANDING, 26, 5);
    seen(26, 5, 2);
    r = nox_put_unit(NOX_U_RIDER, 14, 5);
    nox_put_unit(NOX_U_RIDER, 15, 5);
    nox_put_unit(NOX_U_RIDER, 16, 5);
    ai_tick(0);
    check(u_mode[r] == NOX_ATTACK && u_tx[r] == 26 && u_ty[r] == 5 && u_job[r] == JOB_NONE,
          "a raider with the wave's shaft as its nearest walks on to the enemy, no tunnel");
}

/* a tile that holds a mine lays none: the look's one mine goes to the next rider in reach */
static void mines(void)
{
    u8 r, m, n;
    start(NOX_SIDE_REMNANT, NOX_SIDE_MANDATE, 2);
    nox_put_bld(NOX_B_LANDING, 26, 5);
    seen(26, 5, 2);
    r = nox_put_unit(NOX_U_RIDER, 16, 5);
    m = nox_put_unit(NOX_U_RIDER, 16, 6);
    n = nox_put_unit(NOX_U_RIDER, 16, 7);
    m_ground[NOX_TILE(16, 5)] |= NOX_MINE;
    ai_tick(0);
    check(u_load[r] == 0, "a rider standing on a mine lays no second one");
    check(u_load[m] == 1 && (m_ground[NOX_TILE(16, 6)] & NOX_MINE) != 0, "the next rider in reach mines in the same look");
    check(u_load[n] == 0, "only one new mine a look");
}

/* hard prefers the buildings it has seen: with the refinery in sight, the whole wave goes at it */
static void hard_sight(void)
{
    u8 i, u;
    start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 2);
    nox_put_bld(NOX_B_LANDING, 16, 16);
    nox_put_bld(NOX_B_REFINERY, 23, 18);
    seen(23, 18, 2);
    for (i = 0; i < 3; i++) {
        nox_put_unit(NOX_U_SPARK, 5, (u8)(8 + i));
    }
    ai_tick(0);
    for (u = 0; u < 3; u++) {
        if (u_mode[u] != NOX_ATTACK || u_tx[u] != 23 || u_ty[u] != 18) {
            break;
        }
    }
    check(u == 3, "hard marches at the refinery it has seen");
}

/* the fog exception (docs/BALANCE.md, Round 5 and 7): with no enemy building in sight, the wave takes a building of the enemy's list */
static u8 unseen_march(u8 level, u8 sparks)
{
    u8 i, u, b, good = 1;
    start(NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, level);
    nox_put_bld(NOX_B_LANDING, 16, 16);
    nox_put_bld(NOX_B_REFINERY, 23, 18);
    for (i = 0; i < sparks; i++) {
        nox_put_unit(NOX_U_SPARK, 5, (u8)(8 + i));
    }
    ai_tick(0);
    for (u = 0; u < sparks; u++) {
        good &= u_mode[u] == NOX_ATTACK && see_ever(0, NOX_CELL(u_tx[u], u_ty[u])) <= 1;
        for (b = NOX_BPS; b < g_btop[1]; b++) {
            if (b_kind[b] != NOX_NONE && b_x[b] == u_tx[u] && b_y[b] == u_ty[u]) {
                break;
            }
        }
        good &= b < g_btop[1];
    }
    return good;
}

static void defence(void)
{
    u8 guard;
    start(NOX_SIDE_MANDATE, NOX_SIDE_QUORUM, 1);
    nox_put_unit(NOX_U_HAULER, 16, 12);
    guard = nox_put_unit(NOX_U_TROOPER, 7, 12);
    g_help[0] = HELP_TICKS;
    g_hx[0] = 18;
    g_hy[0] = 12;
    ai_tick(0);
    check(u_mode[guard] == NOX_ATTACK && u_tx[guard] == 18 && u_ty[guard] == 12, "a reserve comes to help a collector under fire");
}

int main(void)
{
    memset(open_map, '.', sizeof open_map);
    weapons();
    quorum();
    mandate();
    remnant();
    one_shaft();
    mines();
    hard_sight();
    check(unseen_march(1, 5), "normal marches its wave at enemy buildings it has not seen (the fog exception)");
    check(unseen_march(2, 3), "hard, with none in sight, marches at an enemy building it has not seen (the fog exception)");
    defence();
    return fails;
}
