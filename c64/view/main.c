/* The C64 view: the raster interrupt (THE SHADOW), the cursor, the joystick in port 2, and the frame loop.
   The interrupt is the vector at $FFFE: the KERNAL is switched off ($01 = $35), so no KERNAL code runs. */
#include "view.h"

#define REG(at) (*(volatile u8 *)(at))
#define VIC_RASTER 0xD012
#define VIC_IRQ_ACK 0xD019
#define VIC_IRQ_ENABLE 0xD01A
#define CIA1_IRQ 0xDC0D
#define CIA2_IRQ 0xDD0D
#define JOY2 0xDC00

/* The shadow: a band of 410 map dots, 1434 dots in a repeat, moving north one dot every 25 frames. */
#define SHADOW_BAND 410
#define SHADOW_PERIOD 1434
#define SHADOW_STEP 25
#define MAP_DOTS 1024
#define SHADOW_BG 6                          /* dark blue in the band, grey outside */
#define SHADOW_MC3 12
#define NORMAL_BG 12
#define NORMAL_MC3 15

/* One picture's raster events: at each line, $D021 and $D023 change. Line 0 comes first. */
typedef struct {
    u8 n;
    u8 line[8];
    u8 bg[8];
    u8 mc3[8];
} Events;

static volatile Events cur, nxt;
static Events fresh;
static volatile u8 pending;
static volatile u8 ev_idx;
static volatile u8 frame_flag;

static u8 cx, cy;                            /* the cursor: a block of 2 x 2 letters at (cx, cy) on the screen */

static __attribute__((interrupt)) void irq(void) {
    u8 e = ev_idx;
    if (e == 0 && pending) {
        cur = nxt;
        pending = 0;
    }
    REG(0xD021) = cur.bg[e];
    REG(0xD023) = cur.mc3[e];
    if (e == 0) frame_flag = 1;
    e++;
    if (e >= cur.n) e = 0;
    ev_idx = e;
    REG(VIC_RASTER) = cur.line[e];
    REG(VIC_IRQ_ACK) = 1;
}

static __attribute__((interrupt)) void nmi(void) {
}

static void add_event(Events *ev, u8 line, u8 bg, u8 mc3) {
    u8 i = ev->n++;
    while (i > 0 && ev->line[i - 1] > line) {    /* keep the lines in order */
        ev->line[i] = ev->line[i - 1];
        ev->bg[i] = ev->bg[i - 1];
        ev->mc3[i] = ev->mc3[i - 1];
        i--;
    }
    ev->line[i] = line;
    ev->bg[i] = bg;
    ev->mc3[i] = mc3;
}

/* The shadow for frame t: the band's copies that reach the map on the screen, as raster lines. */
static void shadow_events(u16 t, Events *ev) {
    i16 k = (i16)((t / SHADOW_STEP) % SHADOW_PERIOD);
    i16 top = (i16)vy * 8;                   /* the first map dot on the screen */
    i16 bottom = top + MAP_ROWS * 8;        /* 20 letter rows of 8 dots: 160 dots */
    i16 starts[2];
    u8 j;
    ev->n = 0;
    add_event(ev, 0, NORMAL_BG, NORMAL_MC3);
    starts[0] = -k;
    starts[1] = SHADOW_PERIOD - k;
    for (j = 0; j < 2; j++) {
        i16 a = starts[j], b = starts[j] + SHADOW_BAND;
        i16 lo = a > top ? a : top;
        i16 hi = b < bottom ? b : bottom;
        if (lo < hi) {
            add_event(ev, (u8)(MAP_TOP_LINE + lo - top), SHADOW_BG, SHADOW_MC3);
            add_event(ev, (u8)(MAP_TOP_LINE + hi - top), NORMAL_BG, NORMAL_MC3);
        }
    }
}

static void sprite_place(void) {
    u16 x = 20 + 8 * (u16)cx;               /* the cursor's 24 x 21 frame, around the 2 x 2 letters */
    u8 y = (u8)(48 + 8 * cy);
    REG(0xD000) = (u8)x;
    REG(0xD001) = y;
    if (x > 255) REG(0xD010) |= 1;
    else REG(0xD010) &= 0xFE;
}

static void sprite_init(void) {
    u8 i;
    for (i = 0; i < 64; i++) SPRITE0[i] = 0;
    for (i = 0; i < 3; i++) SPRITE0[i] = 0xFF;                /* row 0 */
    for (i = 1; i < 20; i++) {                                /* rows 1 to 19: the two sides */
        SPRITE0[i * 3 + 0] = 0x80;
        SPRITE0[i * 3 + 2] = 0x01;
    }
    for (i = 60; i < 63; i++) SPRITE0[i] = 0xFF;             /* row 20 */
    *SPRITE0_PTR = 0;
    REG(0xD027) = 1;                         /* white */
    REG(0xD01C) = 0;
    REG(0xD015) |= 1;
    sprite_place();
}

static void video_init(void) {
    REG(0xDD02) |= 3;                        /* the bank bits are outputs */
    REG(0xDD00) = (REG(0xDD00) & 0xFC) | 0;  /* bank 3: $C000 to $FFFF (%00) */
    REG(0xD018) = 0x12;                      /* screen $C400, charset $C800: offsets $400 and $800 in the bank */
    REG(0xD016) = 0x18;                      /* multicolour, 40 columns */
    REG(0xD011) = 0x1B;                      /* 25 rows, display on */
    REG(0xD020) = 0;
    REG(0xD021) = NORMAL_BG;
    REG(0xD022) = 0;
    REG(0xD023) = NORMAL_MC3;
}

static void irq_init(void) {
    __asm__ volatile("sei" ::: "memory");
    REG(CIA1_IRQ) = 0x7F;
    REG(CIA2_IRQ) = 0x7F;
    (void)REG(CIA1_IRQ);
    (void)REG(CIA2_IRQ);
    *(void (* volatile *)(void))0xFFFE = irq;
    *(void (* volatile *)(void))0xFFFA = nmi;
    REG(VIC_IRQ_ACK) = 0xFF;
    REG(VIC_IRQ_ENABLE) = 1;
    REG(VIC_RASTER) = 0;
    REG(0xD011) = 0x1B;
    ev_idx = 0;
    cur.n = 1;
    cur.line[0] = 0;
    cur.bg[0] = NORMAL_BG;
    cur.mc3[0] = NORMAL_MC3;
    pending = 0;
    __asm__ volatile("cli" ::: "memory");
}

static void wait_frame(void) {
    while (!frame_flag) ;
    frame_flag = 0;
}

/* Diagnostic: the stage that main has reached, at $0340 (the cassette buffer, unused here). */
#define STAGE(n) (*(volatile u8 *)0x0340 = (u8)(n))

int main(void) {
    u16 frame = 0;
    u8 joy, moved = 0;
    STAGE(1);
    REG(0x01) = 0x35;                        /* RAM under the KERNAL, I/O at $D000 */
    REG(0xDC02) = 0;                         /* joystick port 2 reads */
    vx = 40;
    vy = 40;
    cx = 19;
    cy = 9;
    STAGE(2);
    world_init();
    STAGE(3);
    video_init();
    STAGE(4);
    panel_init();
    panel_labels();
    STAGE(5);
    draw_init();
    STAGE(6);
    draw_units(1);
    sprite_init();
    shadow_events(0, &fresh);
    nxt = fresh;
    cur = nxt;
    STAGE(7);
    irq_init();
    STAGE(8);

    for (;;) {
        wait_frame();
        frame++;
        joy = REG(JOY2);
        if (!draw_scroll_busy() && ++moved >= 3) {
            i8 dx = 0, dy = 0;
            moved = 0;
            if (!(joy & 0x08)) dx = 1;
            else if (!(joy & 0x04)) dx = -1;
            if (!(joy & 0x02)) dy = 1;
            else if (!(joy & 0x01)) dy = -1;
            if (dx && dy) dy = 0;
            if (dx) {
                if (dx > 0 && cx < MAP_COLS - 2) cx++;
                else if (dx < 0 && cx > 0) cx--;
                else draw_scroll_begin(dx, 0);
            }
            if (dy) {
                if (dy > 0 && cy < MAP_ROWS - 2) cy++;
                else if (dy < 0 && cy > 0) cy--;
                else draw_scroll_begin(0, dy);
            }
            sprite_place();
        }
        draw_scroll_step();
        if (frame % 5 == 0) world_tick();
        if (!draw_scroll_busy()) draw_units(0);
        if (frame % 4 == 0) panel_minimap_row((u8)((frame / 4) % 5));
        if (frame % 25 == 0) {
            shadow_events(frame, &fresh);
            nxt = fresh;
            pending = 1;
        }
    }
    return 0;
}
