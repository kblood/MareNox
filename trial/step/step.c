/* step: one process of the lockstep measurement (trial/step). C89, no library beyond stdio, stdlib, string, time.
 *
 * Modes (argv[1]):
 *   peer   slot map side_a side_b seed D T view save_at savefile
 *          Plays slot `slot` of a free war. Each tick t it makes its own orders for tick t+D, prints them as a line "B slot t n ...",
 *          then waits for the other slot's orders for tick t (one line on stdin), applies slot 0's then slot 1's orders, ticks,
 *          prints "C t checksum". With save_at >= 0 it saves the state before tick save_at into savefile (slot 0 only).
 *          view: 0 none, 1 calls nox_can_build for every in-range kind and place each tick, and nox_goal; 2 also calls
 *          nox_can_build with kinds past NOX_NBLDS (fault probe). Only the process given view does it.
 *   replay savefile S T logfile
 *          A third process: loads a saved state at tick S, then applies the logged orders of both slots for S..T-1 and prints "C t sum".
 *   bench  map side_a side_b seed T
 *          Both slots in one process, no exchange: prints "BENCH ticks seconds ticks_per_second orders".
 *
 * The orders of a tick are drawn by a generator that looks only at the own slot's units and buildings (it reads u_kind and b_kind of
 * its own indices) and otherwise draws nonsense: dead units, the other side's units, hidden ones, places off the map.
 * Its numbers come from a seed made of (seed, slot, tick): the same on every run, so a replay can redo them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../../core/nox.h"
#include "../../core/save.h"
#include "../../core/maps/maps.h"

#define MAXO 6                       /* most orders a slot makes in a tick */
#define MAXT 1200                    /* most ticks of a run */
#define OT_ORDER 0
#define OT_HIT 1
#define OT_BUILD 2
#define OT_MAKE 3
#define OT_FIELD 4
#define OT_FIRE 5

typedef struct { int t; int a, b, c, d; } Ord;
typedef struct { int n; Ord o[MAXO]; } Batch;

/* A place for an order: any tile (EDGE_XY: the wall ring too, which the rules say nothing stands on), else inside the ring. */
#ifdef EDGE_XY
#define PLACE() rn(NOX_W)
#else
#define PLACE() (1 + rn(NOX_W - 2))
#endif

static Batch bt[2][MAXT];
static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

static unsigned long rs;             /* generator state, 32 bits */
static unsigned long seed_g;         /* the run's seed */
static unsigned long view_sum;       /* sink for view results: never read by the core */

static unsigned long rnd(void)
{
    rs ^= (rs << 13) & 0xffffffffUL;
    rs ^= rs >> 17;
    rs ^= (rs << 5) & 0xffffffffUL;
    return rs;
}

static int rn(int n)
{
    return (int)(rnd() % (unsigned long)n);
}

static void seed_for(int slot, int tick)
{
    unsigned long h = (seed_g * 2654435761UL) ^ ((unsigned long)(slot + 1) * 40503UL + 0x9e37UL) ^ ((unsigned long)(tick + 1) * 2246822519UL);
    int i;
    h &= 0xffffffffUL;
    if (!h) h = 1;
    for (i = 0; i < 4; i++) {
        h ^= (h << 13) & 0xffffffffUL;
        h ^= h >> 17;
        h ^= (h << 5) & 0xffffffffUL;
    }
    rs = h;
}

/* Own orders for one tick. Reads only the own slot's units and buildings. */
static void gen(int slot, int tick, Batch *bt_out)
{
    int i, k, u, j, c, bld, x, y;
    Ord *o;
    seed_for(slot, tick);
    bt_out->n = rn(MAXO + 1);
    for (i = 0; i < bt_out->n; i++) {
        o = &bt_out->o[i];
        k = rn(16);
        u = slot * NOX_UPS + rn(NOX_UPS);
        if (rn(3) == 0) {
            for (j = 0; j < 4; j++) {
                c = slot * NOX_UPS + rn(NOX_UPS);
                if (u_kind[c] != NOX_NONE) { u = c; break; }
            }
        }
        if (rn(12) == 0) u = rn(NOX_UNITS);            /* any unit: the enemy's, dead, hidden */
        x = rn(10) == 0 ? 200 + rn(55) : PLACE();       /* sometimes off the map */
        y = rn(10) == 0 ? 200 + rn(55) : PLACE();
        bld = slot * NOX_BPS + rn(NOX_BPS);
        if (k < 6) {
            o->t = OT_ORDER; o->a = u; o->b = rn(3); o->c = x; o->d = y;
        } else if (k < 8) {
            o->t = OT_HIT; o->a = u; o->c = 0; o->d = 0;
#ifdef RAW_HIT
            o->b = rn(256);                              /* any byte: the core does not check it (fault probe) */
#else
            o->b = rn(2) ? rn(NOX_UNITS) : (0x80 | rn(NOX_BLDS));   /* a valid unit or building place */
#endif
        } else if (k < 10) {
            o->t = OT_BUILD; o->a = rn(10) == 0 ? rn(256) : rn(NOX_NBLDS); o->b = rn(NOX_W); o->c = rn(NOX_W); o->d = 0;
        } else if (k < 11) {
            o->t = OT_MAKE; o->a = rn(NOX_BLDS); o->b = rn(NOX_NUNITS + 3); o->c = 0; o->d = 0;
        } else if (k < 12) {
            o->t = OT_FIELD; o->a = bld; o->b = x; o->c = y; o->d = 0;
        } else if (k < 13) {
            o->t = OT_FIRE; o->a = rn(NOX_BLDS); o->b = PLACE(); o->c = PLACE(); o->d = 0;
        } else {
            o->t = OT_ORDER; o->a = u; o->b = NOX_STOP; o->c = 0; o->d = 0;
        }
    }
}

static void apply(const Batch *b)
{
    int i;
    const Ord *o;
    for (i = 0; i < b->n; i++) {
        o = &b->o[i];
        switch (o->t) {
        case OT_ORDER: nox_order((nox_u8)o->a, (nox_u8)o->b, (nox_u8)o->c, (nox_u8)o->d); break;
        case OT_HIT: nox_hit((nox_u8)o->a, (nox_u8)o->b); break;
        case OT_BUILD: nox_build((nox_u8)o->a, (nox_u8)o->b, (nox_u8)o->c); break;
        case OT_MAKE: nox_make((nox_u8)o->a, (nox_u8)o->b); break;
        case OT_FIELD: nox_field((nox_u8)o->a, (nox_u8)o->b, (nox_u8)o->c); break;
        case OT_FIRE: nox_fire((nox_u8)o->a, (nox_u8)o->b, (nox_u8)o->c); break;
        default: break;
        }
    }
}

static void emit(int slot, int tick, const Batch *b)
{
    int i;
    printf("B %d %d %d", slot, tick, b->n);
    for (i = 0; i < b->n; i++) {
        printf(" %d %d %d %d %d", b->o[i].t, b->o[i].a, b->o[i].b, b->o[i].c, b->o[i].d);
    }
    printf("\n");
    fflush(stdout);
}

/* Reads "B slot tick n ..." into bt[slot][tick]; returns 0 when the line is not that. */
static int parse(const char *p, int want_tick, int *slot_out)
{
    long v[3 + 5 * MAXO];
    int n = 0, i;
    char *e;
    Batch *b;
    if (p[0] != 'B') return 0;
    p++;
    for (;;) {
        v[n] = strtol(p, &e, 10);
        if (e == p) break;
        p = e;
        n++;
        if (n >= 3 + 5 * MAXO) break;
    }
    /* "B slot tick count" then count times "kind a b c d" */
    if (n < 3 || v[1] != want_tick || v[2] < 0 || v[2] > MAXO || n != 3 + 5 * (int)v[2]) return 0;
    *slot_out = (int)v[0];
    if (*slot_out < 0 || *slot_out > 1) return 0;
    b = &bt[*slot_out][want_tick];
    b->n = (int)v[2];
    for (i = 0; i < b->n; i++) {
        b->o[i].t = (int)v[3 + 5 * i];
        b->o[i].a = (int)v[4 + 5 * i];
        b->o[i].b = (int)v[5 + 5 * i];
        b->o[i].c = (int)v[6 + 5 * i];
        b->o[i].d = (int)v[7 + 5 * i];
    }
    return 1;
}

static void view(int level)
{
    int k, x, y;
    nox_u8 gx = 0, gy = 0;
    for (k = 0; k < NOX_NBLDS; k++) {
        for (y = 0; y < NOX_W; y++) {
            for (x = 0; x < NOX_W; x++) {
                view_sum += nox_can_build((nox_u8)k, (nox_u8)x, (nox_u8)y);
            }
        }
    }
    if (level >= 2) {
        for (k = NOX_NBLDS; k < 256; k++) {
            view_sum += nox_can_build((nox_u8)k, 5, 5);
        }
    }
    view_sum += nox_goal(&gx, &gy);
}

static void start_war(int side_a, int side_b, int map, int seed)
{
    nox_start(MAPS[map & 7], (nox_u8)side_a, (nox_u8)side_b, (nox_u8)(seed * 7 % NOX_SUN_LOOP), (nox_u16)(seed * 7919 + 1));
    nox_put_bld(MAIN[side_a], 3, 3);
    nox_put_bld(MAIN[side_b], 26, 27);
}

static FILE *savef;
static void put_bytes(const void *bytes, nox_u16 n)
{
    fwrite(bytes, 1, n, savef);
}

static nox_u16 get_bytes(void *bytes, nox_u16 n)
{
    return (nox_u16)fread(bytes, 1, n, savef);
}


/* peer slot map side_a side_b seed D T view save_at savefile */
static void run_peer(int argc, char **argv)
{
    int slot, map, sa, sb, D, T, vl, save_at, t, other, sl;
    char line[8192];
    unsigned long n_orders = 0;
    FILE *out = NULL;
    if (argc < 12) { fprintf(stderr, "peer: needs 10 arguments\n"); exit(2); }
    slot = atoi(argv[2]); map = atoi(argv[3]); sa = atoi(argv[4]); sb = atoi(argv[5]);
    seed_g = strtoul(argv[6], NULL, 10);
    D = atoi(argv[7]); T = atoi(argv[8]); vl = atoi(argv[9]); save_at = atoi(argv[10]);
    if (T > MAXT || D < 1 || D >= T || slot < 0 || slot > 1) { fprintf(stderr, "peer: bad D or T\n"); exit(2); }
    other = 1 - slot;
    start_war(sa, sb, map, (int)seed_g);
    for (t = 0; t < D; t++) {
        gen(slot, t, &bt[slot][t]);
        emit(slot, t, &bt[slot][t]);
    }
    for (t = 0; t < T; t++) {
        if (t + D < T) {
            gen(slot, t + D, &bt[slot][t + D]);
            emit(slot, t + D, &bt[slot][t + D]);
        }
        if (t == save_at && slot == 0) {
            out = fopen(argv[11], "wb");
            if (!out) { fprintf(stderr, "peer: cannot write %s\n", argv[11]); exit(2); }
            savef = out;
            if (nox_save(put_bytes) == 0) { fprintf(stderr, "peer: nothing saved\n"); exit(2); }
            fclose(out);
        }
        if (!fgets(line, sizeof line, stdin)) { fprintf(stderr, "peer: input ended at tick %d\n", t); exit(3); }
        if (!parse(line, t, &sl) || sl != other) { fprintf(stderr, "peer: bad line at tick %d: %s", t, line); exit(4); }
        apply(&bt[0][t]);            /* fixed order: slot 0, then slot 1 */
        apply(&bt[1][t]);
        n_orders += (unsigned long)(bt[0][t].n + bt[1][t].n);
        nox_tick();
        if (vl) view(vl);
        printf("C %d %lu\n", t, (unsigned long)nox_checksum());
        fflush(stdout);
    }
    printf("END %d orders %lu view %lu\n", T, n_orders, view_sum);
    fflush(stdout);
}

/* replay savefile S T logfile: the third process. The log has two lines per tick, "B 0 t ..." and "B 1 t ...", in any order. */
static void run_replay(int argc, char **argv)
{
    int S, T, t, sl, r, i;
    char line[8192];
    FILE *lg;
    if (argc < 6) { fprintf(stderr, "replay: needs 4 arguments\n"); exit(2); }
    S = atoi(argv[3]); T = atoi(argv[4]);
    if (T > MAXT || S < 0 || S >= T) { fprintf(stderr, "replay: bad S or T\n"); exit(2); }
    savef = fopen(argv[2], "rb");
    if (!savef) { fprintf(stderr, "replay: cannot read %s\n", argv[2]); exit(2); }
    r = nox_load(get_bytes);
    fclose(savef);
    if (r != NOX_SAVE_OK) { printf("LOAD %d\n", r); exit(5); }
    if (nox_ticks() != S) { printf("TICKS %u want %d\n", (unsigned)nox_ticks(), S); exit(6); }
    lg = fopen(argv[5], "r");
    if (!lg) { fprintf(stderr, "replay: cannot read log\n"); exit(2); }
    for (t = 0; t < T; t++) {
        for (i = 0; i < 2; i++) {
            if (!fgets(line, sizeof line, lg) || !parse(line, t, &sl)) { fprintf(stderr, "replay: bad log at tick %d\n", t); exit(7); }
        }
    }
    fclose(lg);
    for (t = S; t < T; t++) {
        apply(&bt[0][t]);
        apply(&bt[1][t]);
        nox_tick();
        printf("C %d %lu\n", t, (unsigned long)nox_checksum());
    }
    printf("END %d\n", T);
}

/* bench map side_a side_b seed T orders(0|1): both slots in one process, no exchange */
static void run_bench(int argc, char **argv)
{
    int map, sa, sb, T, with, t, slot;
    unsigned long n_orders = 0;
    clock_t c0;
    double secs;
    if (argc < 8) { fprintf(stderr, "bench: needs 5 arguments\n"); exit(2); }
    map = atoi(argv[2]); sa = atoi(argv[3]); sb = atoi(argv[4]);
    seed_g = strtoul(argv[5], NULL, 10);
    T = atoi(argv[6]); with = atoi(argv[7]);
    start_war(sa, sb, map, (int)seed_g);
    c0 = clock();
    for (t = 0; t < T; t++) {
        for (slot = 0; slot < 2 && with; slot++) {
            gen(slot, t, &bt[slot][0]);
            n_orders += (unsigned long)bt[slot][0].n;
            apply(&bt[slot][0]);
        }
        nox_tick();
    }
    secs = (double)(clock() - c0) / CLOCKS_PER_SEC;
    printf("BENCH %d %.4f %.1f %lu sum %lu\n", T, secs, secs > 0 ? T / secs : 0.0, n_orders, (unsigned long)nox_checksum());
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: step peer|replay|bench ...\n"); return 2; }
    if (!strcmp(argv[1], "peer")) run_peer(argc, argv);
    else if (!strcmp(argv[1], "replay")) run_replay(argc, argv);
    else if (!strcmp(argv[1], "bench")) run_bench(argc, argv);
    else { fprintf(stderr, "unknown mode\n"); return 2; }
    return 0;
}
