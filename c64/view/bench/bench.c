/* Cycle bench for the C64 view, run in mos-sim with RAM everywhere. Reads the simulator's cycle counter
   ($FFF0, 32 bits) before and after each hot part, and prints the numbers through the output port ($FFF9).
   Build and run: python c64/view/bench/run.py */
#include "view.h"
#include <stdint.h>

#define SIM_CYCLES (*(volatile uint32_t *)0xFFF0)
#define SIM_OUT (*(volatile uint8_t *)0xFFF9)
#define SIM_EXIT (*(volatile uint8_t *)0xFFF8)

static void put(const char *s) { while (*s) SIM_OUT = *s++; }

static void put_num(uint32_t n) {
    char buf[12];
    int i = 0;
    do {
        buf[i++] = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    while (i) SIM_OUT = buf[--i];
}

static void line(const char *name, uint32_t value) {
    put(name);
    put_num(value);
    SIM_OUT = '\n';
}

static uint32_t worst;
static uint32_t total;

int main(void) {
    uint16_t t, i;
    uint32_t t0, d;
    vx = 40;
    vy = 40;
    world_init();
    panel_init();
    draw_init();
    draw_units(1);

    /* A usual tick: the world moves, and the units that moved are drawn again. 100 ticks. */
    worst = 0;
    total = 0;
    for (t = 0; t < 100; t++) {
        world_tick();
        t0 = SIM_CYCLES;
        draw_units(0);
        d = SIM_CYCLES - t0;
        total += d;
        if (d > worst) worst = d;
    }
    line("tick draw avg ", total / 100);
    line("tick draw max ", worst);

    /* The same pass with nothing moved: the scan of the units alone. */
    t0 = SIM_CYCLES;
    draw_units(0);
    line("idle scan     ", SIM_CYCLES - t0);

    /* The whole screen from nothing (the first picture after a start). */
    t0 = SIM_CYCLES;
    draw_init();
    line("draw_init     ", SIM_CYCLES - t0);

    /* A scroll step: each picture of the three, sideways and down, and its worst. */
    {
        i8 dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (i = 0; i < 4; i++) {
            worst = 0;
            total = 0;
            draw_scroll_begin(dirs[i][0], dirs[i][1]);
            for (t = 0; t < 3; t++) {
                t0 = SIM_CYCLES;
                draw_scroll_step();
                d = SIM_CYCLES - t0;
                total += d;
                if (d > worst) worst = d;
            }
            put("scroll dir "); put_num(i); put(" picture max ");
            put_num(worst); put(" total "); put_num(total); SIM_OUT = '\n';
            draw_units(1);
        }
    }

    /* The panel: one minimap row and a line of text. */
    t0 = SIM_CYCLES;
    panel_minimap_row(2);
    line("minimap row   ", SIM_CYCLES - t0);
    t0 = SIM_CYCLES;
    panel_text(0, 0, "MARE NOX", 1);
    line("panel text 8  ", SIM_CYCLES - t0);

    SIM_EXIT = 0;
    return 0;
}
