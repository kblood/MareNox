/* Test driver for the rules core, on the PC and on the simulated 6502. Three parts:
 *   R  the rules, one by one (damage, reload, range, needs, time, power, solar,
 *      signal, crew, turret, collecting). Expected values come from the roster.
 *   S  stress: 40 units and 24 buildings a side on each map (80 units, 48 buildings),
 *      cycles by part.
 *   G  a game: computer against computer on each map, until one side has no
 *      building left (or the tick limit). On the 6502 the game is shorter.
 * Output lines (run.py reads T, P, W and END):
 *   R <name> ok|FAIL                  rule result
 *   E <what> <tick>                   invariant error
 *   T <phase>-<map> <tick> <ck> <cy>  checksum after the tick; cycles of the tick (sim)
 *   P <phase>-<map> <part> <mean> <worst>   cycles a tick by part (sim only)
 *   C <phase>-<map> <tick> ...        counts every 500 ticks
 *   W <phase>-<map> <tick> <winner>   end of a game
 *   END <errors> <fails>
 */
#include <stdio.h>
#include "../nox_int.h"
#include "../maps/maps_gen.h"

#ifdef __mos__
#define GAME_TICKS 1500
#else
#define GAME_TICKS 6000
#endif
#define STRESS_TICKS 600
#define PER_SIDE 40
#define TOL 2

#ifdef __mos__
#define SIM_CYCLES ((volatile unsigned char *)0xFFF0)
static unsigned long cycles_now(void)
{
    unsigned long v;
    v = (unsigned long)SIM_CYCLES[0];
    v |= (unsigned long)SIM_CYCLES[1] << 8;
    v |= (unsigned long)SIM_CYCLES[2] << 16;
    v |= (unsigned long)SIM_CYCLES[3] << 24;
    return v;
}
static void cycles_reset(void)
{
    SIM_CYCLES[0] = 0;
    SIM_CYCLES[1] = 0;
    SIM_CYCLES[2] = 0;
    SIM_CYCLES[3] = 0;
}
#else
static unsigned long cycles_now(void)
{
    return 0;
}
static void cycles_reset(void)
{
}
#endif

/* ---- cycles by part: the nox_mark hook closes the part before it ---- */
#define NP 6
static const char *part_name[NP] = {"power", "buildings", "fight", "move", "sight", "ai"};
static unsigned long pt_now[NP];
static unsigned long pt_sum[NP], pt_max[NP];
static unsigned long tot_sum, tot_max, n_ticks;
static int measuring;
static int cur_part;
static unsigned long last_c;

static void on_mark(int part)
{
    unsigned long now = cycles_now();
    if (measuring && cur_part >= 0 && cur_part < NP) {
        pt_now[cur_part] += now - last_c;
    }
    cur_part = part;
    last_c = now;
}

static void tick_begin(void)
{
    int i;
    for (i = 0; i < NP; i++) {
        pt_now[i] = 0;
    }
    cycles_reset();
    last_c = 0;
    cur_part = -1;
    measuring = 1;
}

/* closes the tick: the part before NOX_PART_END is the last one counted */
static unsigned long tick_end(void)
{
    int i;
    unsigned long tot = 0;
    measuring = 0;
    for (i = 0; i < NP; i++) {
        pt_sum[i] += pt_now[i];
        if (pt_now[i] > pt_max[i]) {
            pt_max[i] = pt_now[i];
        }
        tot += pt_now[i];
    }
    tot_sum += tot;
    if (tot > tot_max) {
        tot_max = tot;
    }
    n_ticks++;
    return tot;
}

static void phase_reset(void)
{
    int i;
    for (i = 0; i < NP; i++) {
        pt_sum[i] = 0;
        pt_max[i] = 0;
    }
    tot_sum = 0;
    tot_max = 0;
    n_ticks = 0;
}

static void phase_print(const char *tag)
{
    int i;
    unsigned long d = n_ticks ? n_ticks : 1;
    for (i = 0; i < NP; i++) {
        printf("P %s %s %lu %lu\n", tag, part_name[i], pt_sum[i] / d, pt_max[i]);
    }
    printf("P %s total %lu %lu\n", tag, tot_sum / d, tot_max);
}

/* ---- random numbers, errors, rules ---- */
static unsigned long lcg;
static int errors;
static int fails;
static int shown;

static unsigned int rnd(unsigned int n)
{
    lcg = (lcg * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
    return (unsigned int)((lcg >> 8) % n);
}

static void err(const char *what, int tick)
{
    if (shown < 12) {
        printf("E %s %d\n", what, tick);
        shown++;
    }
    errors++;
}

static void rule(const char *name, int ok)
{
    printf("R %s %s\n", name, ok ? "ok" : "FAIL");
    if (!ok) {
        fails++;
    }
}

/* invariants: every unit stands on its own occupancy; walkers are not on rims;
 * no unit on a boulder; every building owns its footprint; counts agree */
static void check(int tick)
{
    int u, b, t, i, j, x, y, units = 0, occupied = 0;
    nox_u8 g, mv;

    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE) {
            continue;
        }
        units++;
        if (m_occ[TILE(u_x[u], u_y[u])] != u + 1) {
            err("unit occupant", tick);
        }
        g = ground_at(TILE(u_x[u], u_y[u]));
        mv = nox_u_move[u_kind[u]];
        if (g == NOX_G_BOULDER) {
            err("unit on boulder", tick);
        }
        if (g == NOX_G_RIM && (mv == NOX_MOVE_LEGS || mv == NOX_MOVE_WHEELS)) {
            err("walker on rim", tick);
        }
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) {
            continue;
        }
        for (j = 0; j < nox_b_h[b_kind[b]]; j++) {
            for (i = 0; i < nox_b_w[b_kind[b]]; i++) {
                x = b_x[b] + i;
                y = b_y[b] + j;
                if (m_occ[TILE(x, y)] != (nox_u8)(0x80 | b)) {
                    err("footprint", tick);
                }
            }
        }
    }
    for (t = 0; t < NOX_TILES; t++) {
        if (m_occ[t] != 0 && m_occ[t] < 0x80) {
            occupied++;
        }
    }
    if (occupied != units) {
        err("units and occupied tiles differ", tick);
    }
}

/* ---- placing things ---- */
static void start_map(const unsigned char *blob, unsigned long seed)
{
    lcg = seed;
    if (nox_start(blob, NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, (nox_u16)seed) != 0) {
        err("start", 0);
    }
}

/* the first free tile for the kind, scanning on from x0, y0 */
static nox_u8 spawn_free(nox_u8 kind, int x0, int y0)
{
    int i;
    nox_u16 t, start = TILE(x0, y0);
    nox_u8 u;

    for (i = 0; i < NOX_TILES; i++) {
        t = (nox_u16)((start + i) & (NOX_TILES - 1));
        u = nox_spawn(kind, (nox_u8)(t & (NOX_W - 1)), (nox_u8)(t >> NOX_WS));
        if (u != NOX_NONE) {
            return u;
        }
    }
    return NOX_NONE;
}

/* a unit at Chebyshev distance d from (ax, ay), the first free tile found */
static nox_u8 spawn_dist(nox_u8 kind, int ax, int ay, int d)
{
    int k, x, y;
    nox_u8 u;

    for (k = -d; k <= d; k++) {
        x = ax + d;
        y = ay + k;
        if (x >= 0 && x < NOX_W && y >= 0 && y < NOX_H) {
            u = nox_spawn(kind, (nox_u8)x, (nox_u8)y);
            if (u != NOX_NONE) {
                return u;
            }
        }
        x = ax - d;
        if (x >= 0 && x < NOX_W && y >= 0 && y < NOX_H) {
            u = nox_spawn(kind, (nox_u8)x, (nox_u8)y);
            if (u != NOX_NONE) {
                return u;
            }
        }
        x = ax + k;
        y = ay + d;
        if (x >= 0 && x < NOX_W && y >= 0 && y < NOX_H) {
            u = nox_spawn(kind, (nox_u8)x, (nox_u8)y);
            if (u != NOX_NONE) {
                return u;
            }
        }
        y = ay - d;
        if (x >= 0 && x < NOX_W && y >= 0 && y < NOX_H) {
            u = nox_spawn(kind, (nox_u8)x, (nox_u8)y);
            if (u != NOX_NONE) {
                return u;
            }
        }
    }
    return NOX_NONE;
}

/* a finished building at the first free place on row y */
static nox_u8 spawn_row(nox_u8 kind, int y)
{
    int x;
    nox_u8 b;

    for (x = 0; x < NOX_W; x++) {
        b = nox_spawn_building(kind, (nox_u8)x, (nox_u8)y);
        if (b != NOX_NONE) {
            return b;
        }
    }
    return NOX_NONE;
}

/* a main building at a random free place */
static nox_u8 place_main(nox_u8 kind)
{
    int tries;
    nox_u8 b;

    for (tries = 0; tries < 4000; tries++) {
        b = nox_spawn_building(kind, (nox_u8)(2 + rnd(NOX_W - 12)), (nox_u8)(2 + rnd(NOX_H - 12)));
        if (b != NOX_NONE) {
            return b;
        }
    }
    return NOX_NONE;
}

/* ticks until the target's hp drops (the drop is set in dmg); 0 when it never drops */
static int first_hit(nox_u8 target, int max_ticks, int *dmg)
{
    int t;
    int hp0 = u_hp[target];
    for (t = 1; t <= max_ticks; t++) {
        nox_tick();
        if (u_hp[target] < hp0) {
            *dmg = hp0 - u_hp[target];
            return t;
        }
    }
    *dmg = 0;
    return 0;
}

/* hits on the target in the next ticks: each hp drop counts once */
static int count_hits(nox_u8 target, int ticks)
{
    int t, n = 0;
    int hp = u_hp[target];
    for (t = 0; t < ticks; t++) {
        nox_tick();
        if (u_hp[target] < hp) {
            n++;
        }
        hp = u_hp[target];
    }
    return n;
}

static void run_ticks(int ticks)
{
    int t;
    for (t = 0; t < ticks; t++) {
        nox_tick();
    }
}

/* ---- R: the rules ---- */
static void rules(void)
{
    nox_u8 spark = NOX_NONE, hauler = NOX_NONE, lance = NOX_NONE, u = NOX_NONE, mote = NOX_NONE;
    nox_u8 core = NOX_NONE, fdy = NOX_NONE, hive = NOX_NONE, bld = NOX_NONE;
    nox_u8 cx8 = 0, cy8 = 0;
    int dmg = 0, dmg_exp, rel, t, i, hits, cx = 0, cy = 0, ok = 0, found = 0, x, y, tries, n, t_out, c0, want;
    int pc, ps;
    nox_u16 made = 0, used = 0;

    /* damage: a spark hits a hauler for the roster value (no swarm: one spark) */
    start_map(nox_map_open, 21);
    spark = spawn_free(NOX_U_SPARK, 10, 10);
    if (spark != NOX_NONE) {
        hauler = spawn_dist(NOX_U_HAULER, u_x[spark], u_y[spark], 2);
    }
    dmg_exp = nox_dmg[NOX_U_SPARK * NOX_NROLES + nox_u_role[NOX_U_HAULER]];
    rule("setup: spark and hauler placed", spark != NOX_NONE && hauler != NOX_NONE);
    t = first_hit(hauler, 30, &dmg);
    rule("damage: a spark hits a hauler for the roster value", t > 0 && dmg == dmg_exp && dmg > 0);

    /* reload: after the first hit, one shot every reload ticks: 3 in 3 reloads */
    rel = nox_u_reload[NOX_U_SPARK];
    hits = count_hits(hauler, 3 * rel);
    printf("D spark reload %d, hits in 3 reloads %d (first hit at tick %d, damage %d)\n", rel, hits, t, dmg);
    rule("reload: a spark fires once every reload ticks", hits == 3);

    /* range: a lance (long range) does not hit at one tile, hits at two */
    start_map(nox_map_open, 22);
    lance = spawn_free(NOX_U_LANCE, 20, 20);
    if (lance != NOX_NONE) {
        hauler = spawn_dist(NOX_U_HAULER, u_x[lance], u_y[lance], 1);
    }
    hits = (hauler != NOX_NONE) ? count_hits(hauler, 40) : -1;
    rule("range: a lance does not hit at one tile", lance != NOX_NONE && hauler != NOX_NONE && hits == 0);
    start_map(nox_map_open, 23);
    lance = spawn_free(NOX_U_LANCE, 20, 20);
    if (lance != NOX_NONE) {
        hauler = spawn_dist(NOX_U_HAULER, u_x[lance], u_y[lance], 2);
    }
    t = (hauler != NOX_NONE) ? first_hit(hauler, 80, &dmg) : 0;
    printf("D lance at %d,%d, hauler at %d,%d: first hit tick %d\n", lance != NOX_NONE ? u_x[lance] : -1, lance != NOX_NONE ? u_y[lance] : -1, hauler != NOX_NONE ? u_x[hauler] : -1, hauler != NOX_NONE ? u_y[hauler] : -1, t);
    rule("range: a lance hits at two tiles", t > 0);

    /* turret: a thorn hits a hauler at 3 tiles, once every reload of the thorn */
    start_map(nox_map_open, 24);
    core = place_main(NOX_B_CORE);
    bld = spawn_row(NOX_B_THORN, 30);
    if (bld != NOX_NONE) {
        hauler = spawn_dist(NOX_U_HAULER, b_x[bld], b_y[bld], 3);
    }
    rule("setup: core, thorn and hauler placed", core != NOX_NONE && bld != NOX_NONE && hauler != NOX_NONE);
    if (hauler != NOX_NONE) {
        t = first_hit(hauler, 40, &dmg);
        hits = count_hits(hauler, 3 * nox_b_reload[NOX_B_THORN]);
        rule("turret: a thorn hits and fires once every reload", t > 0 && hits == 3);
    }

    /* needs: a core makes no sparks; a foundry is refused before a hive stands */
    start_map(nox_map_open, 25);
    core = place_main(NOX_B_CORE);
    if (core != NOX_NONE) {
        nox_bld_pos(core, &cx8, &cy8);
        cx = cx8;
        cy = cy8;
    }
    rule("needs: a core does not make sparks", core != NOX_NONE && nox_make(NOX_SIDE_QUORUM, core, NOX_U_SPARK) == 0);
    rule("needs: a foundry is refused without a hive", nox_build(NOX_SIDE_QUORUM, NOX_B_FOUNDRY,
         (nox_u8)(cx + 3), (nox_u8)cy) == NOX_NONE);

    /* build: a hive in the signal, under construction, then done with 2 motes */
    for (tries = 3; tries < 9 && hive == NOX_NONE; tries++) {
        for (i = -tries; i <= tries && hive == NOX_NONE; i++) {
            hive = nox_build(NOX_SIDE_QUORUM, NOX_B_HIVE, (nox_u8)(cx + tries), (nox_u8)(cy + i));
        }
    }
    rule("build: a hive placed in the signal, under construction", hive != NOX_NONE && nox_bld_done(hive) == 0);
    run_ticks(nox_b_seconds[NOX_B_HIVE] * 10 + 2);
    rule("build: the hive is done after its seconds, with 2 motes", hive != NOX_NONE &&
         nox_bld_done(hive) == 1 && nox_count_units(NOX_SIDE_QUORUM) == 2);

    /* motes: a hive keeps at most 4 motes, units and packs in the queue */
    n = 0;
    for (tries = 0; tries < 6; tries++) {
        if (nox_make(NOX_SIDE_QUORUM, hive, NOX_U_MOTE) == 1) {
            n++;
        }
    }
    i = nox_count_units(NOX_SIDE_QUORUM) + nox_bld_queue(hive) * nox_u_pack[NOX_U_MOTE];
    rule("needs: a hive keeps at most 4 motes (units and queued)", n > 0 && i <= NOX_HIVE_MOTES &&
         i > NOX_HIVE_MOTES - nox_u_pack[NOX_U_MOTE]);

    /* time: a spark pack from a foundry comes out after its seconds (power enough) */
    start_map(nox_map_open, 26);
    core = place_main(NOX_B_CORE);
    fdy = spawn_row(NOX_B_FOUNDRY, 40);
    c0 = nox_count_units(NOX_SIDE_QUORUM);
    ok = nox_make(NOX_SIDE_QUORUM, fdy, NOX_U_SPARK);
    want = nox_u_seconds[NOX_U_SPARK] * 10;
    found = 0;
    for (t_out = 1; t_out <= want + 20 && !found; t_out++) {
        nox_tick();
        if (nox_count_units(NOX_SIDE_QUORUM) > c0) {
            found = t_out;
        }
    }
    rule("time: a spark pack comes out after its seconds", ok == 1 && found >= want - TOL && found <= want + TOL);

    /* power: a core makes and a foundry uses what the roster says */
    start_map(nox_map_open, 27);
    core = place_main(NOX_B_CORE);
    fdy = spawn_row(NOX_B_FOUNDRY, 40);
    run_ticks(1);
    pc = nox_b_power[NOX_B_CORE];
    ps = nox_b_power[NOX_B_FOUNDRY];
    ok = nox_power(NOX_SIDE_QUORUM, &made, &used);
    rule("power: core makes and foundry uses the roster power", core != NOX_NONE && fdy != NOX_NONE &&
         (int)made == pc && (int)used == -ps && ok == 0);
    spawn_row(NOX_B_LATTICE, 42);
    spawn_row(NOX_B_LATTICE, 44);
    spawn_row(NOX_B_LATTICE, 46);
    run_ticks(1);
    ok = nox_power(NOX_SIDE_QUORUM, &made, &used);
    rule("power: three lattices short the power (lack set, used above made)", used > made && ok == 1);

    /* solar: petals give nothing in the shadow band, the roster value outside it */
    start_map(nox_map_open, 28);
    core = place_main(NOX_B_CORE);
    run_ticks(1);
    nox_power(NOX_SIDE_QUORUM, &made, &used);
    pc = made;
    ps = nox_b_power[NOX_B_PETALS];
    found = -1;
    for (y = 0; y < NOX_H - 1 && found < 0; y++) {
        if (nox_in_shadow((nox_u8)y) && nox_in_shadow((nox_u8)(y + 1))) {
            found = y;
        }
    }
    if (found >= 0) {
        spawn_row(NOX_B_PETALS, found);
    }
    run_ticks(1);
    nox_power(NOX_SIDE_QUORUM, &made, &used);
    rule("solar: petals in the shadow give nothing", found >= 0 && (int)made == pc);
    found = -1;
    for (y = 0; y < NOX_H - 1 && found < 0; y++) {
        if (!nox_in_shadow((nox_u8)y) && !nox_in_shadow((nox_u8)(y + 1))) {
            found = y;
        }
    }
    if (found >= 0) {
        spawn_row(NOX_B_PETALS, found);
    }
    run_ticks(1);
    nox_power(NOX_SIDE_QUORUM, &made, &used);
    printf("D solar: petals at row %d, made %d, expected %d (base %d + solar %d)\n", found, (int)made, pc + ps, pc, ps);
    rule("solar: petals outside the shadow give the roster value", found >= 0 && (int)made == pc + ps);

    /* half pace: a spark pack in shortage takes twice its seconds */
    start_map(nox_map_open, 29);
    core = place_main(NOX_B_CORE);
    fdy = spawn_row(NOX_B_FOUNDRY, 40);
    spawn_row(NOX_B_LATTICE, 42);
    spawn_row(NOX_B_LATTICE, 44);
    spawn_row(NOX_B_LATTICE, 46);
    c0 = nox_count_units(NOX_SIDE_QUORUM);
    ok = nox_make(NOX_SIDE_QUORUM, fdy, NOX_U_SPARK);
    want = nox_u_seconds[NOX_U_SPARK] * 20;
    found = 0;
    for (t_out = 1; t_out <= want + 20 && !found; t_out++) {
        nox_tick();
        if (nox_count_units(NOX_SIDE_QUORUM) > c0) {
            found = t_out;
        }
    }
    rule("power: half pace in shortage (a spark pack takes twice its seconds)", ok == 1 &&
         found >= want - TOL && found <= want + TOL);

    /* signal: a mote outside the signal does not move; a mote inside moves */
    start_map(nox_map_open, 30);
    core = place_main(NOX_B_CORE);
    found = 0;
    for (y = 0; y < NOX_H && !found; y++) {
        for (x = 0; x < NOX_W && !found; x++) {
            if (!nox_in_signal(NOX_SIDE_QUORUM, (nox_u8)x, (nox_u8)y) && ground_at(TILE(x, y)) != NOX_G_BOULDER) {
                mote = nox_spawn(NOX_U_MOTE, (nox_u8)x, (nox_u8)y);
                if (mote != NOX_NONE) {
                    nox_order(NOX_SIDE_QUORUM, NOX_ORDER_MOVE, mote, (nox_u8)(x > 1 ? x - 2 : x + 2), (nox_u8)y);
                    found = 1;
                }
            }
        }
    }
    x = (mote != NOX_NONE) ? u_x[mote] : 0;
    y = (mote != NOX_NONE) ? u_y[mote] : 0;
    run_ticks(30);
    rule("signal: a mote outside the signal does not move", found && u_x[mote] == x && u_y[mote] == y);
    u = NOX_NONE;
    found = 0;
    for (y = 0; y < NOX_H && !found; y++) {
        for (x = 0; x < NOX_W && !found; x++) {
            if (nox_in_signal(NOX_SIDE_QUORUM, (nox_u8)x, (nox_u8)y) && ground_at(TILE(x, y)) != NOX_G_BOULDER) {
                u = nox_spawn(NOX_U_MOTE, (nox_u8)x, (nox_u8)y);
                if (u != NOX_NONE) {
                    nox_order(NOX_SIDE_QUORUM, NOX_ORDER_MOVE, u, (nox_u8)(x > 1 ? x - 2 : x + 2), (nox_u8)y);
                    found = 1;
                }
            }
        }
    }
    x = (u != NOX_NONE) ? u_x[u] : 0;
    y = (u != NOX_NONE) ? u_y[u] : 0;
    run_ticks(30);
    rule("signal: a mote inside the signal moves", found && (u_x[u] != x || u_y[u] != y));

    /* crew: a dead hauler leaves a trooper with a third of its hp and half its sand */
    start_map(nox_map_open, 31);
    spark = spawn_free(NOX_U_SPARK, 20, 20);
    hauler = NOX_NONE;
    if (spark != NOX_NONE) {
        hauler = spawn_dist(NOX_U_HAULER, u_x[spark], u_y[spark], 2);
    }
    if (hauler != NOX_NONE) {
        kill_unit(hauler, spark);
    }
    u = NOX_NONE;
    for (i = 0; i < NOX_MAX_UNITS; i++) {
        if (u_kind[i] == NOX_U_TROOPER) {
            u = (nox_u8)i;
        }
    }
    rule("crew: a trooper with a third of the hp and half the sand", u != NOX_NONE &&
         u_hp[u] == nox_u_hp[NOX_U_TROOPER] / 3 && u_carry[u] == nox_u_sand[NOX_U_HAULER] / 2);

    /* collecting: a hive on dark sand inside the signal brings helium in */
    start_map(nox_map_open, 32);
    core = place_main(NOX_B_CORE);
    hive = NOX_NONE;
    found = 0;
    for (y = 0; y < NOX_H && !found; y++) {
        for (x = 0; x < NOX_W && !found; x++) {
            if (ground_at(TILE(x, y)) == NOX_G_DARK && nox_amount(x, y) > 0 &&
                nox_in_signal(NOX_SIDE_QUORUM, (nox_u8)x, (nox_u8)y)) {
                hive = nox_spawn_building(NOX_B_HIVE, (nox_u8)(x > 4 ? x - 3 : x + 3), (nox_u8)y);
                if (hive != NOX_NONE) {
                    nox_field(NOX_SIDE_QUORUM, hive, (nox_u8)x, (nox_u8)y);
                    found = 1;
                }
            }
        }
    }
    run_ticks(400);
    rule("collect: a hive on dark sand brings helium in", found && nox_helium(NOX_SIDE_QUORUM) > 0);
}

/* ---- S: stress, 80 units and 48 buildings, cycles by part ---- */
static void stress_one(const char *name, const unsigned char *blob, unsigned long seed)
{
    int placed_b = 0, placed_u = 0, tries, t, u, k;
    nox_u8 kind;
    static const nox_u8 QK[6] = {NOX_U_MOTE, NOX_U_SPARK, NOX_U_STILT, NOX_U_LANCE, NOX_U_WATCHER, NOX_U_RELAY};
    static const nox_u8 MK[6] = {NOX_U_HAULER, NOX_U_TROOPER, NOX_U_BULWARK, NOX_U_PETREL, NOX_U_MENDER, NOX_U_HOPPER};
    static const nox_u8 QB[8] = {NOX_B_HIVE, NOX_B_FOUNDRY, NOX_B_PETALS, NOX_B_THORN, NOX_B_MAST, NOX_B_LATTICE, NOX_B_GLASS, NOX_B_PETALS};
    static const nox_u8 MB[8] = {NOX_B_REFINERY, NOX_B_BAY, NOX_B_PANELS, NOX_B_BARRACKS, NOX_B_PAD, NOX_B_GATEKEEPER, NOX_B_DRIVER, NOX_B_PANELS};
    char tag[32];

    sprintf(tag, "stress-%s", name);
    start_map(blob, seed);
    for (k = 0; k < 48; k++) {
        kind = (k & 1) ? QB[(k / 2) & 7] : MB[(k / 2) & 7];
        for (tries = 0; tries < 3000; tries++) {
            if (nox_spawn_building(kind, (nox_u8)rnd(NOX_W), (nox_u8)rnd(NOX_H)) != NOX_NONE) {
                placed_b++;
                break;
            }
        }
    }
    for (u = 0; u < PER_SIDE; u++) {
        for (tries = 0; tries < 3000; tries++) {
            if (nox_spawn(QK[u % 6], (nox_u8)rnd(NOX_W), (nox_u8)rnd(NOX_H)) != NOX_NONE) {
                placed_u++;
                break;
            }
        }
        for (tries = 0; tries < 3000; tries++) {
            if (nox_spawn(MK[u % 6], (nox_u8)rnd(NOX_W), (nox_u8)rnd(NOX_H)) != NOX_NONE) {
                placed_u++;
                break;
            }
        }
    }
    printf("S %s placed buildings %d units %d\n", tag, placed_b, placed_u);
    phase_reset();
    for (t = 1; t <= STRESS_TICKS; t++) {
        if (t % 40 == 1) {
            for (u = 0; u < NOX_MAX_UNITS; u++) {
                if (u_kind[u] != NOX_NONE && nox_u_move[u_kind[u]] != NOX_MOVE_DIG) {
                    nox_order(u_slot[u] == 0 ? NOX_SIDE_QUORUM : NOX_SIDE_MANDATE, NOX_ORDER_MOVE,
                              (nox_u8)u, (nox_u8)rnd(NOX_W), (nox_u8)rnd(NOX_H));
                }
            }
        }
        tick_begin();
        nox_tick();
        printf("T %s %d %04x %lu\n", tag, t, (unsigned int)nox_checksum(), tick_end());
        check(t);
    }
    phase_print(tag);
    printf("S %s end: units %d %d, buildings %d %d\n", tag,
           nox_count_units(NOX_SIDE_QUORUM), nox_count_units(NOX_SIDE_MANDATE),
           nox_count_blds(NOX_SIDE_QUORUM), nox_count_blds(NOX_SIDE_MANDATE));
}

/* ---- G: the game, computer against computer ---- */
static void game_one(const char *name, const unsigned char *blob, unsigned long seed)
{
    int t;
    char tag[32];

    sprintf(tag, "game-%s", name);
    start_map(blob, seed);
    place_main(NOX_B_CORE);
    place_main(NOX_B_LANDING);
    nox_ai_on(NOX_SIDE_QUORUM);
    nox_ai_on(NOX_SIDE_MANDATE);
    phase_reset();
    for (t = 1; t <= GAME_TICKS && !nox_over(); t++) {
        tick_begin();
        nox_tick();
        printf("T %s %d %04x %lu\n", tag, t, (unsigned int)nox_checksum(), tick_end());
        check(t);
        if (t % 500 == 0) {
            printf("C %s %d units %d %d blds %d %d\n", tag, t,
                   nox_count_units(NOX_SIDE_QUORUM), nox_count_units(NOX_SIDE_MANDATE),
                   nox_count_blds(NOX_SIDE_QUORUM), nox_count_blds(NOX_SIDE_MANDATE));
        }
    }
    printf("W %s %d %s\n", tag, t - 1, !nox_over() ? "none" :
           nox_winner() == NOX_SIDE_QUORUM ? "quorum" :
           nox_winner() == NOX_SIDE_MANDATE ? "mandate" : "draw");
    phase_print(tag);
}

int main(void)
{
    nox_mark = on_mark;
    rules();
    stress_one("open", nox_map_open, 2061UL);
    stress_one("crater", nox_map_crater, 1961UL);
    game_one("open", nox_map_open, 2061UL);
    game_one("crater", nox_map_crater, 1961UL);
    printf("END %d %d\n", errors, fails);
    return (errors != 0 || fails != 0);
}
