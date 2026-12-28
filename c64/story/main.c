/* The C64 story program, step 1: the pictures of a scene, one after the other, with cuts between them (pack.py writes the
   pictures and the schedule). The VIC is in bank 0 ($0000-$3FFF): bitmap at $2000, screen at $0400.

   No interrupts: the boot code's vectors all point at its reset, so an interrupt while the cartridge is in sight would
   restart the program. Instead every frame is one call of frame(): it splits the screen (multicolour on at line 51, hires
   for the text rows at line 203), and returns at line 0 of the next frame, counting the frame. The copy of a picture (about
   15 frames with the screen off) is split into pieces of 768 bytes, one piece a frame, so a frame is never overrun.

   The schedule says at which frame each picture comes (pack.py). A cut: the screen goes off LEAD frames before, the
   picture is copied, and the screen goes on at its frame. STATE_* at fixed RAM addresses let test.py read where the
   program is. */
#include "run.h"

#define BANK_SCHED 3                 /* the schedule lies in bank 3, at offset $2800 */
#define SCHED_IN_BANK 0xA800         /* its window address ($8000 on) */
#define SCHED_RAM ((u8 *)0x0340)     /* a copy in RAM: 16 entries of 4 bytes */
#define SCHED_MAX 16
#define SCHED_END 0xFFFF
#define LEAD 17                      /* frames the screen is off before a cut: the copy takes 15 frames */
#define PIECE 768                    /* bytes copied in one frame: about 11 000 cycles of the 19 656 a frame has */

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
#define CIA2_PORT_A 0xDD00
#define CIA2_DDR_A 0xDD02
#define CIA1_IRQ 0xDC0D
#define CIA2_IRQ 0xDD0D

#define CTRL1_BITMAP 0x20
#define CTRL1_ON 0x10
#define CTRL1_25ROWS 0x08
#define CTRL2_MULTI 0x10
#define CTRL2_40COLS 0x08

#define LINE_MULTI 51                /* row 0 of the picture */
#define LINE_HIRES 203               /* row 19: the text rows */

/* Vertical scroll 0: the picture's line 0 is line 51 (a scroll of 3 would shift every cell). */
#define CTRL1_SHOWN (CTRL1_BITMAP | CTRL1_ON | CTRL1_25ROWS)
#define CTRL1_HIDDEN (CTRL1_BITMAP | CTRL1_25ROWS)

volatile u8 bank_now IN_ZP;

/* The raster line, 0 to 311 (the bit 8 is in $D011). Read twice, so that a change between the reads is seen. */
static u16 raster(void) {
    u8 hi, lo, hi2;
    do {
        hi = REG(VIC_CTRL1) & 0x80;
        lo = REG(VIC_RASTER);
        hi2 = REG(VIC_CTRL1) & 0x80;
    } while (hi != hi2);
    return (hi ? 256 : 0) + lo;
}

static void wait_line(u16 line) {
    while (raster() < line) ;
}

/* One frame: from line 0 to line 0 of the next. Returns there, and counts the frame. */
static void frame(void) {
    while (raster() == 0) ;                  /* leave line 0 if we are on it */
    wait_line(LINE_MULTI);
    REG(VIC_CTRL2) = CTRL2_MULTI | CTRL2_40COLS;
    wait_line(LINE_HIRES);
    REG(VIC_CTRL2) = CTRL2_40COLS;
    while (raster() != 0) ;
    *STATE_FRAMES = *STATE_FRAMES + 1;
}

static void screen_on(void) { REG(VIC_CTRL1) = CTRL1_SHOWN; }
static void screen_off(void) { REG(VIC_CTRL1) = CTRL1_HIDDEN; }

/* Frames until the frame counter is at `at` or later (signed, so the counter may wrap). */
static void frames_until(u16 at) {
    while ((i16)(*STATE_FRAMES - at) < 0) frame();
}

/* Copies one part of the picture from its bank, a piece a frame, the screen being off. */
static void copy_part(u8 bank, u16 to, u16 at, u16 n) {
    while (n) {
        u16 piece = n < PIECE ? n : PIECE;
        cart_copy((void *)to, bank, at, piece);
        to += piece;
        at += piece;
        n -= piece;
        frame();
    }
}

/* The picture of a bank: bitmap, screen RAM and colour RAM. The screen must be off. Takes 15 frames. */
static void picture_load(u8 bank) {
    copy_part(bank, BITMAP_AT, 0x8000, BITMAP_LEN);
    copy_part(bank, SCREEN_AT, 0x8000 + BITMAP_LEN, SCREEN_LEN);
    copy_part(bank, COLOUR_AT, 0x8000 + BITMAP_LEN + SCREEN_LEN, COLOUR_LEN);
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
    REG(0x01) = 0x37;                        /* the cartridge is seen from $8000 to $BFFF; the I/O at $D000 stays */
    REG(CIA1_IRQ) = 0x7F;                    /* no interrupts from the CIAs either */
    REG(CIA2_IRQ) = 0x7F;
    (void)REG(CIA1_IRQ);
    (void)REG(CIA2_IRQ);
    screen_off();
    video_setup();
    *STATE_FRAMES = 0;
    *STATE_SHOWN = 0xFF;
    cart_copy(SCHED_RAM, BANK_SCHED, SCHED_IN_BANK, SCHED_MAX * 4);
    while (count < SCHED_MAX && (u16)(SCHED_RAM[count * 4] | (SCHED_RAM[count * 4 + 1] << 8)) != SCHED_END) count++;

    /* The first picture comes at once: the scene starts when its copy is done. */
    picture_load(SCHED_RAM[2]);
    *STATE_T0 = *STATE_FRAMES;
    screen_on();
    *STATE_SHOWN = 0;

    for (k = 1; k < count; k++) {
        u8 *e = SCHED_RAM + k * 4;
        u16 target = *STATE_T0 + (u16)(e[0] | (e[1] << 8));
        frames_until(target - LEAD);
        screen_off();
        picture_load(e[2]);
        frames_until(target);
        screen_on();
        *STATE_SHOWN = k;
    }
    for (;;) frame();
    return 0;
}
