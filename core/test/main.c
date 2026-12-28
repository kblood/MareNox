/* Test driver for the rules core: 600 ticks on each test map, 40 units a side,
 * orders, stops and new orders, checks of the invariants after every tick.
 * Prints one line per tick: "T <map> <tick> <checksum hex> <cycles>".
 * Cycles are read from the mos-sim counter at $FFF0 (0 on the PC).
 * Errors: "E ..." lines. The last line is "END <errors>". */
#include <stdio.h>
#include "../nox.h"
#include "../maps/maps_gen.h"

#define TICKS 600
#define PER_SIDE 40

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

static unsigned long lcg;

static unsigned int rnd(unsigned int n)
{
    lcg = (lcg * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
    return (unsigned int)((lcg >> 8) % n);
}

static int errors;
static nox_u8 tgt_x[NOX_MAX_UNITS], tgt_y[NOX_MAX_UNITS];
static int last_move[NOX_MAX_UNITS];

static void err(const char *map, int tick, const char *what)
{
    printf("E %s %d %s\n", map, tick, what);
    errors++;
}

/* invariants: every unit stands where the map says, on open ground for its class */
static void check(const char *map, int tick)
{
    int u, t, x, y, occ_count = 0;
    nox_u8 kind, mv, g, occ;
    nox_u8 ux, uy, fx, fy, left;

    for (u = 0; u < NOX_MAX_UNITS; u++) {
        kind = nox_unit_kind((nox_u8)u);
        if (kind == NOX_NONE) {
            continue;
        }
        if (!nox_unit_pos((nox_u8)u, &ux, &uy, &fx, &fy, &left)) {
            err(map, tick, "unit pos");
            continue;
        }
        occ = nox_occupant(ux, uy);
        if (occ != u + 1) {
            err(map, tick, "occupant mismatch");
        }
        mv = nox_u_move[kind];
        g = nox_ground(ux, uy);
        if (g == NOX_G_BOULDER) {
            err(map, tick, "unit on boulder");
        }
        if (g == NOX_G_RIM && (mv == NOX_MOVE_LEGS || mv == NOX_MOVE_WHEELS)) {
            err(map, tick, "walker on rim");
        }
    }
    for (y = 0; y < NOX_H; y++) {
        for (x = 0; x < NOX_W; x++) {
            occ = nox_occupant((nox_u8)x, (nox_u8)y);
            if (occ != 0 && occ < 0x80) {
                occ_count++;
            }
        }
    }
    t = 0;
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (nox_unit_kind((nox_u8)u) != NOX_NONE) {
            t++;
        }
    }
    if (t != occ_count) {
        err(map, tick, "units and occupied tiles differ");
    }
}

static int spawn_side(nox_u8 first_kind, int nkinds, int x0, int x1, int slot_count)
{
    int i, tries, placed = 0;
    nox_u8 k, x, y, id;

    for (i = 0; i < slot_count; i++) {
        k = (nox_u8)(first_kind + (i % nkinds));
        for (tries = 0; tries < 4000; tries++) {
            x = (nox_u8)(x0 + rnd((unsigned int)(x1 - x0)));
            y = (nox_u8)rnd(NOX_H);
            id = nox_spawn(k, x, y);
            if (id != NOX_NONE) {
                placed++;
                break;
            }
        }
    }
    return placed;
}

static void order_side(nox_u8 side, int x0, int x1, int from, int to)
{
    int u;
    nox_u8 x, y, slot = (side == NOX_SIDE_QUORUM) ? 0 : 1;

    for (u = from; u < to; u++) {
        if (nox_unit_kind((nox_u8)u) == NOX_NONE || nox_unit_slot((nox_u8)u) != slot) {
            continue;
        }
        x = (nox_u8)(x0 + rnd((unsigned int)(x1 - x0)));
        y = (nox_u8)rnd(NOX_H);
        nox_order(side, NOX_ORDER_MOVE, (nox_u8)u, x, y);
        tgt_x[u] = x;
        tgt_y[u] = y;
    }
}

static int run_map(const char *name, const unsigned char *blob, unsigned long seed)
{
    int t_end, t, u, placed_a, placed_b, moved = 0, maxchg = 0;
    unsigned long c0, c1, dt;
    nox_u16 ck;
    nox_u8 x, y, fx, fy, left, oldx[NOX_MAX_UNITS], oldy[NOX_MAX_UNITS];

    lcg = seed;
    for (t = 0; t < NOX_MAX_UNITS; t++) {
        last_move[t] = 0;
    }
    if (nox_start(blob, NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, (nox_u16)seed) != 0) {
        err(name, 0, "start");
        return 1;
    }
    /* quorum (side 0, slot 0) west, mandate (slot 1) east; 40 units each */
    placed_a = spawn_side(NOX_U_MOTE, 6, 2, 16, PER_SIDE);
    placed_b = spawn_side(NOX_U_HAULER, 6, 46, 62, PER_SIDE);
    printf("S %s placed %d %d\n", name, placed_a, placed_b);
    if (placed_a != PER_SIDE || placed_b != PER_SIDE) {
        err(name, 0, "not all units placed");
    }
    check(name, 0);
    order_side(NOX_SIDE_QUORUM, 46, 62, 0, NOX_MAX_UNITS);
    order_side(NOX_SIDE_MANDATE, 2, 18, 0, NOX_MAX_UNITS);

    for (t = 1; t <= TICKS; t++) {
        if (t == 250) {
            for (u = 0; u < NOX_MAX_UNITS; u += 2) {
                if (nox_unit_kind((nox_u8)u) != NOX_NONE && nox_unit_slot((nox_u8)u) == 0) {
                    nox_order(NOX_SIDE_QUORUM, NOX_ORDER_STOP, (nox_u8)u, 0, 0);
                }
            }
        }
        if (t == 300) {
            order_side(NOX_SIDE_QUORUM, 20, 44, 0, NOX_MAX_UNITS);
            order_side(NOX_SIDE_MANDATE, 20, 44, 0, NOX_MAX_UNITS);
        }
        for (u = 0; u < NOX_MAX_UNITS; u++) {
            if (nox_unit_pos((nox_u8)u, &x, &y, &fx, &fy, &left)) {
                oldx[u] = x;
                oldy[u] = y;
            }
        }
        cycles_reset();
        c0 = cycles_now();
        nox_tick();
        c1 = cycles_now();
        dt = c1 - c0;
        ck = nox_checksum();
        printf("T %s %d %04x %lu\n", name, t, (unsigned int)ck, dt);
        {
            int chg = nox_changed_count();
            if (chg > maxchg) {
                maxchg = chg;
            }
        }
        for (u = 0; u < NOX_MAX_UNITS; u++) {
            if (nox_unit_pos((nox_u8)u, &x, &y, &fx, &fy, &left) &&
                (x != oldx[u] || y != oldy[u])) {
                moved++;
                last_move[u] = t;
            }
        }
        check(name, t);
    }
    printf("M %s moved %d steps, most changed tiles %d\n", name, moved, maxchg);
    t_end = TICKS;
    {
        int arrived = 0, alive = 0, sh_top = 0, sh_rows = 0, in_sh = 0, yy, stuck = 0;
        nox_u8 ax, ay, afx, afy, aleft;
        for (u = 0; u < NOX_MAX_UNITS; u++) {
            if (nox_unit_pos((nox_u8)u, &ax, &ay, &afx, &afy, &aleft)) {
                alive++;
                if (ax == tgt_x[u] && ay == tgt_y[u]) {
                    arrived++;
                } else if (t_end - last_move[u] > 100) {
                    stuck++;
                }
            }
        }
        nox_shadow((nox_u8 *)&sh_top, (nox_u8 *)&sh_rows);
        for (yy = 0; yy < NOX_H; yy++) {
            in_sh += nox_in_shadow((nox_u8)yy);
        }
        printf("A %s last orders: %d of %d units on their target tile, %d stood still 100 ticks off it; shadow top %d, rows %d (%d)\n",
               name, arrived, alive, stuck, sh_top, sh_rows, in_sh);
    }
    /* sight: how much the sides see now */
    {
        int vis = 0, seen = 0, xx, yy;
        for (yy = 0; yy < NOX_H; yy++) {
            for (xx = 0; xx < NOX_W; xx++) {
                vis += nox_visible(NOX_SIDE_QUORUM, (nox_u8)xx, (nox_u8)yy);
                seen += nox_explored(NOX_SIDE_MANDATE, (nox_u8)xx, (nox_u8)yy);
            }
        }
        printf("V %s quorum sees %d tiles, mandate has explored %d\n", name, vis, seen);
    }
    return 0;
}

int main(void)
{
    run_map("open", nox_map_open, 2061UL);
    run_map("crater", nox_map_crater, 1961UL);
    printf("END %d\n", errors);
    return errors != 0;
}
