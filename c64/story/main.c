/* The C64 story program: shows one frame of a scene (picture and text), then waits. First step: no sound, no typing yet.
   The picture is in cartridge bank 3 (pack.py writes it): bitmap, screen RAM, colour RAM. The VIC is in bank 0 ($0000-$3FFF):
   bitmap at $2000, screen at $0400. Lines 51 to 202 are multicolour (19 rows of the picture); lines 203 to 250 are hires
   (6 rows of text, row 19 black). The switch between the two is done by polling $D012: no interrupts. */
#include "run.h"

#define BANK_PIC 3
#define PIC_BITMAP_AT 0x2000
#define PIC_SCREEN_AT 0x0400
#define PIC_COLOUR_AT 0xD800
#define PIC_BITMAP_LEN 8000
#define PIC_SCREEN_LEN 1000
#define PIC_COLOUR_LEN 1000
/* Where the three parts lie in the window ($8000 on), in bank 3. */
#define PIC_IN_BANK 0x8000
#define PIC_SCREEN_IN_BANK (PIC_IN_BANK + PIC_BITMAP_LEN)
#define PIC_COLOUR_IN_BANK (PIC_SCREEN_IN_BANK + PIC_SCREEN_LEN)

#define VIC_RASTER 0xD012
#define VIC_CTRL1 0xD011
#define VIC_CTRL2 0xD016
#define VIC_MEMORY 0xD018
#define CIA2_PORT_A 0xDD00
#define CIA2_DDR_A 0xDD02

/* Line 51 is the first line of row 0 (the screen is 25 rows, 8 lines each, from line 51). */
#define LINE_HIRES 203   /* row 19: the text rows start here */
#define LINE_MULTI 47    /* a few lines before row 0 */

#define CTRL1_BITMAP 0x20
#define CTRL1_ON 0x10
#define CTRL1_25ROWS 0x08
#define CTRL2_MULTI 0x10
#define CTRL2_40COLS 0x08

/* The copier of copy.s: the bank that is seen from $8000 on (sound.s or the game sets it in the real program). */
volatile u8 bank_now IN_ZP;

static void video_on(void) {
    /* Bank 0 for the VIC: the two bits of port A are outputs; %11 on them is bank 0 (the bits are inverted). */
    REG(CIA2_DDR_A) |= 3;
    REG(CIA2_PORT_A) = (REG(CIA2_PORT_A) & 0xFC) | 3;
    REG(VIC_MEMORY) = 0x18;                  /* screen at $0400 (index 1), bitmap at $2000 (index 1 in bit 3) */
    REG(0xD020) = 0;
    REG(0xD021) = 0;
    REG(VIC_CTRL1) = CTRL1_BITMAP | CTRL1_ON | CTRL1_25ROWS | 3;
}

static void picture_load(void) {
    REG(0x01) = 0x37;                        /* the cartridge is seen from $8000 to $BFFF; the I/O at $D000 stays */
    cart_copy((void *)PIC_BITMAP_AT, BANK_PIC, PIC_IN_BANK, PIC_BITMAP_LEN);
    cart_copy((void *)PIC_SCREEN_AT, BANK_PIC, PIC_SCREEN_IN_BANK, PIC_SCREEN_LEN);
    cart_copy((void *)PIC_COLOUR_AT, BANK_PIC, PIC_COLOUR_IN_BANK, PIC_COLOUR_LEN);
    REG(0x01) = 0x35;                        /* RAM under the KERNAL, I/O at $D000: what the program uses from now on */
}

/* The raster split: multicolour rows while the picture is seen, hires rows for the text. The loop never ends. */
static void split_forever(void) {
    for (;;) {
        while (REG(VIC_RASTER) != LINE_HIRES) ;
        REG(VIC_CTRL2) = CTRL2_40COLS;       /* MCM off: hires */
        while (REG(VIC_RASTER) != LINE_MULTI) ;
        REG(VIC_CTRL2) = CTRL2_MULTI | CTRL2_40COLS;
    }
}

int main(void) {
    REG(VIC_CTRL1) = 0x0B;                   /* screen off while the picture is copied */
    picture_load();
    video_on();
    REG(VIC_CTRL2) = CTRL2_MULTI | CTRL2_40COLS;
    split_forever();
    return 0;
}
