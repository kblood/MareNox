/* The C64 story program, step 1: the pictures of a scene, one after the other, with cuts between them (pack.py writes the
   pictures and the schedule). The VIC is in bank 0 ($0000-$3FFF): bitmap at $2000, screen at $0400.

   A raster interrupt runs 50 times a second. It counts the frames (STATE_FRAMES) and makes the split between the
   multicolour picture (lines 51 to 202) and the hires text rows (lines 203 to 250). The schedule says at which frame each
   picture comes. A cut: the screen goes off LEAD frames before, the next picture is copied in with cart_copy, and the
   screen goes on at its frame. STATE_* at fixed RAM addresses let test.py read where the program is. */
#include "run.h"

#define BANK_SCHED 3                 /* the schedule lies in bank 3, at offset $2800 */
#define SCHED_IN_BANK 0xA800         /* its window address ($8000 on) */
#define SCHED_RAM ((u8 *)0x0340)     /* a copy in RAM: 16 entries of 4 bytes */
#define SCHED_MAX 16
#define SCHED_END 0xFFFF
#define LEAD 10                      /* frames the screen is off before a cut: the copy of 10000 bytes takes about 7 */

/* For test.py: the frame counter (u16), the frame at which the scene starts (u16), the picture shown (u8, $FF before). */
#define STATE_FRAMES ((volatile u16 *)0x0334)
#define STATE_T0 ((volatile u16 *)0x0336)
#define STATE_SHOWN ((volatile u8 *)0x0338)

#define BITMAP_AT 0x2000
#define SCREEN_AT 0x0400
#define COLOUR_AT 0xD800
#define BITMAP_LEN 8000
#define SCREEN_LEN 1000
#define COLOUR_LEN 1000

#define VIC_CTRL1 0xD011
#define VIC_RASTER 0xD012
#define VIC_CTRL2 0xD016
#define VIC_MEMORY 0xD018
#define VIC_IRQ_STATUS 0xD019
#define VIC_IRQ_ENABLE 0xD01A
#define CIA1_IRQ 0xDC0D
#define CIA2_IRQ 0xDD0D
#define CIA2_PORT_A 0xDD00
#define CIA2_DDR_A 0xDD02

#define CTRL1_BITMAP 0x20
#define CTRL1_ON 0x10
#define CTRL1_25ROWS 0x08
#define CTRL2_MULTI 0x10
#define CTRL2_40COLS 0x08

#define LINE_TOP 0
#define LINE_MULTI 51                /* row 0 of the picture */
#define LINE_HIRES 203               /* row 19: the text rows */

#define CTRL1_SHOWN (CTRL1_BITMAP | CTRL1_ON | CTRL1_25ROWS | 3)
#define CTRL1_HIDDEN (CTRL1_BITMAP | CTRL1_25ROWS | 3)

volatile u8 bank_now IN_ZP;
static volatile u8 next_line;

/* Counts the frames; switches the mode at the two lines of the split. */
static void __attribute__((interrupt)) on_raster(void) {
    REG(VIC_IRQ_STATUS) = 1;
    if (next_line == LINE_MULTI) {
        REG(VIC_CTRL2) = CTRL2_MULTI | CTRL2_40COLS;
        next_line = LINE_HIRES;
    } else if (next_line == LINE_HIRES) {
        REG(VIC_CTRL2) = CTRL2_40COLS;
        next_line = LINE_TOP;
    } else {
        *STATE_FRAMES = *STATE_FRAMES + 1;
        next_line = LINE_MULTI;
    }
    REG(VIC_RASTER) = next_line;
}

static void screen_on(void) { REG(VIC_CTRL1) = CTRL1_SHOWN; }
static void screen_off(void) { REG(VIC_CTRL1) = CTRL1_HIDDEN; }

/* Waits until the frame counter is at `at` or later (signed, so the counter may wrap). */
static void wait_until(u16 at) {
    while ((i16)(*STATE_FRAMES - at) < 0) ;
}

/* The picture of a bank, copied to the bitmap, screen and colour RAM. The screen must be off. */
static void picture_load(u8 bank) {
    REG(0x01) = 0x35;                        /* I/O at $D000, RAM under the KERNAL: the interrupt vector is RAM */
    cart_copy((void *)BITMAP_AT, bank, 0x8000, BITMAP_LEN);
    cart_copy((void *)SCREEN_AT, bank, 0x8000 + BITMAP_LEN, SCREEN_LEN);
    cart_copy((void *)COLOUR_AT, bank, 0x8000 + BITMAP_LEN + SCREEN_LEN, COLOUR_LEN);
}

static void interrupts_setup(void) {
    u16 vector = (u16)(uintptr_t)on_raster;
    REG(CIA1_IRQ) = 0x7F;                    /* no CIA interrupts: the frame is the raster's */
    REG(CIA2_IRQ) = 0x7F;
    (void)REG(CIA1_IRQ);
    (void)REG(CIA2_IRQ);
    REG(0xFFFE) = (u8)(vector & 0xFF);
    REG(0xFFFF) = (u8)(vector >> 8);
    next_line = LINE_MULTI;
    REG(VIC_RASTER) = LINE_MULTI;
    REG(VIC_IRQ_STATUS) = 0x0F;
    REG(VIC_IRQ_ENABLE) = 1;
}

static void video_setup(void) {
    /* Bank 0 for the VIC: the two bits of port A are outputs; %11 on them is bank 0 (the bits are inverted). */
    REG(CIA2_DDR_A) |= 3;
    REG(CIA2_PORT_A) = (REG(CIA2_PORT_A) & 0xFC) | 3;
    REG(VIC_MEMORY) = 0x18;                  /* screen at $0400, bitmap at $2000 */
    REG(0xD020) = 0;
    REG(0xD021) = 0;
    REG(VIC_CTRL2) = CTRL2_MULTI | CTRL2_40COLS;
}

int main(void) {
    u8 count = 0, k;
    REG(0x01) = 0x35;
    screen_off();
    video_setup();
    *STATE_FRAMES = 0;
    *STATE_SHOWN = 0xFF;
    cart_copy(SCHED_RAM, BANK_SCHED, SCHED_IN_BANK, SCHED_MAX * 4);
    while (count < SCHED_MAX && (u16)(SCHED_RAM[count * 4] | (SCHED_RAM[count * 4 + 1] << 8)) != SCHED_END) count++;
    interrupts_setup();
    __asm__ volatile("cli");

    /* The first picture comes at once: the scene starts now. */
    picture_load(SCHED_RAM[2]);
    *STATE_T0 = *STATE_FRAMES;
    screen_on();
    *STATE_SHOWN = 0;

    for (k = 1; k < count; k++) {
        u8 *e = SCHED_RAM + k * 4;
        u16 target = *STATE_T0 + (u16)(e[0] | (e[1] << 8));
        wait_until(target - LEAD);
        screen_off();
        picture_load(e[2]);
        wait_until(target);
        screen_on();
        *STATE_SHOWN = k;
    }
    for (;;) ;
    return 0;
}
