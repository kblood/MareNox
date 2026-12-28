/* with: view.c quiet */
/* A war of two computers on a map, drawn by view.c. Plays a script (pc/head.c) and draws every picture. The environment:
 *   NOX_TEST_MAP 0..7 (open, crater, strait, islands, rims, plain, boulders, poor)   NOX_TEST_SEED 1
 *   NOX_TEST_FRONT 0..43: the night's front; 0 is sun at the start, 16 puts the night over the middle of the map
 *   NOX_TEST_TICKS 4000: the ticks the war plays (10 a second on the script's clock)
 *   NOX_TEST_LOOK "x y": the camera's middle tile (default: the Quorum's main building)
 *   NOX_TEST_SEL 1: units 0..2 and the main building chosen; NOX_TEST_PLACE kind: a building to place at the pointer
 *   NOX_TEST_BENCH 1: 80 units on the screen, forty a side; prints the microseconds and the bytes of view_draw, then ends.
 * The stand-ins for hand.c (sel, placing, aiming, the box) and snd.c (quiet.c) are below. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "pc.h"
#include "../../core/maps/maps.h"

extern u32 view_bytes;                     /* view.c: bytes written to scr */

/* stand-ins for hand.c's choice and pointer */
u8 sel[NOX_UNITS];
int sel_bld = -1, placing = -1, aiming = -1;
int drag_on, drag_x0, drag_y0, drag_x1, drag_y1;
int want_end;
int speed = 1;

static const nox_u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

static int env_int(const char *name, int dflt)
{
    const char *s = getenv(name);
    return s ? atoi(s) : dflt;
}

/* forty units a side on the middle of the map, for the timing: their fog is set to seen now (a test only: no tick follows) */
static void bench_setup(int x0, int y0)
{
    int n0 = 0, n1 = 0, x, y, u, cell;
    for (y = y0; y < y0 + 10; y++) {
        for (x = x0; x < x0 + 14; x++) {
            if ((x + y) & 1) {
                if (n0 < NOX_UPS) {
                    u = nox_put_unit((nox_u8)(n0 % 6), (nox_u8)x, (nox_u8)y);
                    if (u != NOX_NONE) n0++;
                }
            } else if (n1 < NOX_UPS) {
                u = nox_put_unit((nox_u8)(6 + n1 % 6), (nox_u8)x, (nox_u8)y);
                if (u != NOX_NONE) n1++;
            }
        }
    }
    for (cell = 0; cell < 256; cell++) s_fog[0][cell] = 2;
    printf("bench: %d units of slot 0, %d of slot 1, on the window at tile %d,%d\n", n0, n1, x0, y0);
}

int main(int argc, char **argv)
{
    int a = 0, b = 1, i, map_n, seed, front, ticks_max, tick_n = 0, alpha, lx, ly, bench, count = 0;
    u32 last, n_draws = 2000, b0, b1;
    clock_t t0, t1;
    const char *look;
    if (plat_start(argc, argv)) return 1;
    if (pak_start()) {
        printf("no MARENOX.DAT: python pc/pack.py\n");
        return 1;
    }
    base_palette();
    map_n = env_int("NOX_TEST_MAP", 0) & 7;
    seed = env_int("NOX_TEST_SEED", 1);
    front = env_int("NOX_TEST_FRONT", 0) % NOX_SUN_LOOP;
    ticks_max = env_int("NOX_TEST_TICKS", 4000);
    bench = env_int("NOX_TEST_BENCH", 0);
    nox_start(MAPS[map_n], (nox_u8)a, (nox_u8)b, (nox_u8)front, (nox_u16)seed);
    nox_put_bld(MAIN[a], 3, 3);
    nox_put_bld(MAIN[b], 26, 27);
    nox_computer(0);
    nox_computer(1);
    me = 0;
    view_start();
    lx = 4, ly = 4;
    look = getenv("NOX_TEST_LOOK");
    if (look) sscanf(look, "%d %d", &lx, &ly);
    view_look(lx, ly);
    if (env_int("NOX_TEST_SEL", 0)) {
        for (i = 0; i < 3; i++) sel[i] = 1;
        sel_bld = 0;
    }
    if (env_int("NOX_TEST_PLACE", -1) >= 0) placing = env_int("NOX_TEST_PLACE", -1) % NOX_NBLDS;
    if (bench) {
        int on = 0, tx, ty, t0x, t0y;
        view_look(16, 16);
        t0x = cam_x / TILE, t0y = cam_y / TILE;
        bench_setup(t0x, t0y);
        nox_tick();
        view_events();
        view_look(16, 16);
        for (i = 0; i < NOX_UNITS; i++) {
            if (u_kind[i] == NOX_NONE) continue;
            count++;
            tx = u_x[i] * TILE, ty = u_y[i] * TILE;
            if (tx >= cam_x && tx < cam_x + MAP_WW && ty >= cam_y && ty < cam_y + MAP_HH) on++;
        }
        for (i = 0; i < 10; i++) view_draw(128);
        t0 = clock();
        b0 = view_bytes;
        for (i = 0; i < (int)n_draws; i++) view_draw(i & 255);
        b1 = view_bytes;
        t1 = clock();
        printf("view_draw: %d units on the game, %d on the window: %ld ms for %d pictures, %lu bytes a picture\n",
               count, on, (long)((t1 - t0) * 1000 / CLOCKS_PER_SEC), (int)n_draws,
               (unsigned long)((b1 - b0) / n_draws));
        b0 = view_bytes;
        view_small();
        printf("view_small: %lu bytes a picture\n", (unsigned long)(view_bytes - b0));
        return 0;
    }
    last = plat_ms();
    while (!in.quit) {
        if (plat_ms() - last >= 100) {
            last += 100;
            if (tick_n < ticks_max) {
                nox_tick();
                view_events();
                tick_n++;
            }
        }
        alpha = (int)((plat_ms() - last) * 256 / 100);
        alpha = alpha < 0 ? 0 : alpha > 255 ? 255 : alpha;
        box(0, 0, SCR_W, SCR_H, 0);
        view_draw(alpha);
        view_small();
        plat_frame();
    }
    plat_end();
    return 0;
}
