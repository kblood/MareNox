/* The screen of the game (screen.h): the planes, the copper list with the colours and the night band, the story's pictures
   expanded to two points a dot, the logo, the glyphs and the boxes. Plain C89, no operating system.

   The copper list reloads the plane and sprite pointers every field, then sets the day colours above and below the night
   band. Writing the colours changes the next picture. */
#include "screen.h"

#ifndef REG                           /* the copper's test on the PC (amiga/test-copper) has its own registers */
#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define CIA_TOD_LO (*(volatile nox_u8 *)0xBFE801UL)
#define CIA_TOD_MID (*(volatile nox_u8 *)0xBFE901UL)
#define CIA_TOD_HI (*(volatile nox_u8 *)0xBFEA01UL)
#endif
#define VPOSR 0x004
#define VHPOSR 0x006
#define DMACONR 0x002
#define COP1LCH 0x080
#define COP1LCL 0x082
#define DMACON 0x096
#define BPLCON0 0x100
#define BPLCON1 0x102
#define BPLCON2 0x104
#define SPRITES_FRONT 0x24             /* BPLCON2: the pointer (sprite 0) before the picture; with 0 it shows only where that is black */
#define BPL1MOD 0x108
#define BPL2MOD 0x10A
#define BPL1PTH 0x0E0
#define SPR0PTH 0x120
#define COLOR00 0x180
#define DIWSTRT 0x08E
#define DIWSTOP 0x090
#define DDFSTRT 0x092
#define DDFSTOP 0x094

#define SCR_FIRST_LINE 44             /* the first line of the screen (DIWSTRT $2C81): screen line y is display line 44 + y */
#define DISPLAY_WRAP 256              /* the copper's wait takes 8 bits of the line: the lines past 255 need the wait below */
#define DAY_WORD (4 * (SCR_PLANES + 8))
#define SLOT_WORD (DAY_WORD + 64)     /* a copper word pair before each wait: a no-op, or the wait for the end of line 255 */
#define TOP_WAIT (SLOT_WORD + 2)
#define NIGHT_WORD (TOP_WAIT + 2)
#define BOTTOM_SLOT (NIGHT_WORD + 64)
#define BOTTOM_WAIT (BOTTOM_SLOT + 2)
#define LOWER_DAY_WORD (BOTTOM_WAIT + 2)
#define END_WAIT (LOWER_DAY_WORD + 64)
#define COPPER_WORDS (END_WAIT + 2)
#define SCREEN_DMA 0x83E0             /* DMA on, bitplanes, copper, blitter, sprites */
#define PIC_W 160
#define PIC_BYTES 20                  /* a row of a plane of a picture: 160 dots */

nox_u16 scr_bits[SCR_PLANES][SCR_ROW_WORDS * SCR_H];
volatile nox_u16 pointer_data[2 + 2 * SCR_POINTER_H + 2];
static nox_u16 copper[COPPER_WORDS];
static nox_u16 blank_sprite[2];
static nox_u16 dbl[256];              /* a byte of dots to the word of the two points each dot takes (first dot in the top bit) */
static unsigned long frames;

static nox_u8 *bytes_of(int plane)
{
    return (nox_u8 *)scr_bits[plane];
}

/* The processor writes the screen itself here. The war's last blits may still be running (the window covers the whole
   screen), so the blitter is waited for first: a blit that finished after a processor write would undo it. */
static void blit_idle(void)
{
    while (REG(DMACONR) & 0x4000)  /* BBUSY, bit 14 of DMACONR */
        ;
}

static nox_u16 vpos(void)
{
    return (nox_u16)(((REG(VPOSR) & 1) << 8) | ((REG(VHPOSR) >> 8) & 0xFF));
}

/* The pair before a wait. A display line past 255 is not in the copper's 8 bits, and a wait is over as soon as the beam's low
   byte is the wait's or more: at line 188 a wait for line 288 (its low byte is 32) is over at once. So the pair waits for the
   end of line 255 first (the well-known $FFDF,$FFFE) when past is true. Otherwise it is a MOVE of BPLCON2 to the value it has:
   nothing changes. */
static void set_slot(int at, int past)
{
    copper[at] = past ? 0xFFDF : BPLCON2;
    copper[at + 1] = past ? 0xFFFE : SPRITES_FRONT;
}

/* The band's top and bottom at these screen lines. The end of line 255 comes once a picture: the top's pair waits for it, or
   the bottom's, or neither. */
static void set_band(int top, int bottom)
{
    top += SCR_FIRST_LINE;
    bottom += SCR_FIRST_LINE;
    set_slot(BOTTOM_SLOT, top < DISPLAY_WRAP && bottom >= DISPLAY_WRAP);
    copper[BOTTOM_WAIT] = (nox_u16)((bottom % DISPLAY_WRAP) << 8 | 1);
    copper[BOTTOM_WAIT + 1] = 0xFFFE;
    set_slot(SLOT_WORD, top >= DISPLAY_WRAP);
    copper[TOP_WAIT] = (nox_u16)((top % DISPLAY_WRAP) << 8 | 1);
    copper[TOP_WAIT + 1] = 0xFFFE;
}

void scr_start(void)
{
    int p, i, c = 0;
    unsigned long a;

    CIA_TOD_HI = 0;
    CIA_TOD_MID = 0;
    CIA_TOD_LO = 0;
    blit_idle();
    for (i = 0; i < 256; i++) {
        int b, bit, v = 0;
        for (b = 0; b < 8; b++) {
            bit = (i >> (7 - b)) & 1;
            v |= bit << (15 - 2 * b) | bit << (14 - 2 * b);
        }
        dbl[i] = (nox_u16)v;
    }
    for (p = 0; p < SCR_PLANES; p++) {
        a = (unsigned long)scr_bits[p];
        copper[c++] = (nox_u16)(BPL1PTH + 4 * p);
        copper[c++] = (nox_u16)(a >> 16);
        copper[c++] = (nox_u16)(BPL1PTH + 4 * p + 2);
        copper[c++] = (nox_u16)(a & 0xFFFF);
    }
    for (i = 0; i < 8; i++) {
        a = (unsigned long)(i ? blank_sprite : pointer_data);
        copper[c++] = (nox_u16)(SPR0PTH + 4 * i);
        copper[c++] = (nox_u16)(a >> 16);
        copper[c++] = (nox_u16)(SPR0PTH + 4 * i + 2);
        copper[c++] = (nox_u16)a;
    }
    for (i = 0; i < 32; i++) {
        copper[DAY_WORD + 2 * i] = (nox_u16)(COLOR00 + 2 * i);
        copper[NIGHT_WORD + 2 * i] = (nox_u16)(COLOR00 + 2 * i);
        copper[LOWER_DAY_WORD + 2 * i] = (nox_u16)(COLOR00 + 2 * i);
        copper[DAY_WORD + 2 * i + 1] = 0;
        copper[NIGHT_WORD + 2 * i + 1] = 0;
        copper[LOWER_DAY_WORD + 2 * i + 1] = 0;
    }
    scr_night(0, 0);
    copper[END_WAIT] = 0xFFFF;
    copper[END_WAIT + 1] = 0xFFFE;
    REG(BPLCON0) = 0x5200;            /* five planes, colour */
    REG(BPLCON1) = 0;
    REG(BPLCON2) = SPRITES_FRONT;
    REG(BPL1MOD) = 0;
    REG(BPL2MOD) = 0;
    REG(DIWSTRT) = 0x2C81;
    REG(DIWSTOP) = 0x2CC1;
    REG(DDFSTRT) = 0x0038;
    REG(DDFSTOP) = 0x00D0;
    a = (unsigned long)copper;
    REG(COP1LCH) = (nox_u16)(a >> 16);
    REG(COP1LCL) = (nox_u16)(a & 0xFFFF);
    scr_fill(0, 0, SCR_W, SCR_H, 0);
}

void scr_palette(const nox_u16 *day, const nox_u16 *night)
{
    int i;
    for (i = 0; i < 32; i++) {
        copper[DAY_WORD + 2 * i + 1] = day[i];
        copper[LOWER_DAY_WORD + 2 * i + 1] = day[i];
        copper[NIGHT_WORD + 2 * i + 1] = night ? night[i] : day[i];
        REG(COLOR00 + 2 * i) = day[i];
    }
}

void scr_night(int top, int bottom)
{
    if (top < 0)
        top = 0;
    if (top > SCR_BAND_MAX)
        top = SCR_BAND_MAX;
    if (bottom > SCR_BAND_MAX)
        bottom = SCR_BAND_MAX;
    if (bottom <= top) {                /* no band: the list ends here. Two waits for one line would show the night's colours */
        copper[TOP_WAIT] = 0xFFFF;      /* for a line, the time the copper takes to write them and the day's again */
        copper[TOP_WAIT + 1] = 0xFFFE;
        return;
    }
    set_band(top, bottom);
}

void scr_hide_pointer(void)
{
    pointer_data[0] = pointer_data[1] = 0;
}

void scr_on(void)
{
    REG(DMACON) = SCREEN_DMA;
}

/* n bytes from m get the value's bits (all of them 0, or all 1): by longs, as a byte takes a 68000 as long as a long. */
static void fill_bytes(nox_u8 *m, int n, unsigned long value)
{
    unsigned long *l;

    if (n > 0 && ((unsigned long)m & 1)) {
        *m++ = (nox_u8)value;
        n--;
    }
    for (l = (unsigned long *)m; n >= 16; n -= 16) {
        *l++ = value;
        *l++ = value;
        *l++ = value;
        *l++ = value;
    }
    for (; n >= 4; n -= 4)
        *l++ = value;
    for (m = (nox_u8 *)l; n > 0; n--)
        *m++ = (nox_u8)value;
}

void scr_fill(int x, int y, int w, int h, int colour)
{
    int p, line, xb0, xb1, x1 = x + w - 1, y1 = y + h - 1;
    nox_u8 first, last;

    blit_idle();
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x1 > SCR_W - 1)
        x1 = SCR_W - 1;
    if (y1 > SCR_H - 1)
        y1 = SCR_H - 1;
    if (x > x1 || y > y1)
        return;
    xb0 = x >> 3;
    xb1 = x1 >> 3;
    first = (nox_u8)(0xFF >> (x & 7));               /* the dots of the first and the last byte that are filled */
    last = (nox_u8)(0xFF << (7 - (x1 & 7)));
    if (xb0 == xb1)
        first = last = (nox_u8)(first & last);
    for (p = 0; p < SCR_PLANES; p++) {
        nox_u8 *row = bytes_of(p) + y * 2 * SCR_ROW_WORDS;
        nox_u8 on = (nox_u8)((colour >> p) & 1 ? 0xFF : 0);
        unsigned long value = on ? 0xFFFFFFFFUL : 0;
        for (line = y; line <= y1; line++, row += 2 * SCR_ROW_WORDS) {
            row[xb0] = (nox_u8)((row[xb0] & (nox_u8)~first) | (on & first));
            row[xb1] = (nox_u8)((row[xb1] & (nox_u8)~last) | (on & last));
            fill_bytes(row + xb0 + 1, xb1 - xb0 - 1, value);
        }
    }
}

void scr_picture(const nox_u8 *file)
{
    int p, y, k, w = (file[0] << 8) | file[1], h = (file[2] << 8) | file[3];
    const nox_u8 *planes = file + 4;

    if (w != PIC_W || h != SCR_PIC_H)
        return;
    blit_idle();
    for (y = 0; y < SCR_PIC_H; y++) {
        for (p = 0; p < 4; p++) {
            const nox_u8 *src = planes + p * PIC_BYTES * h + y * PIC_BYTES;
            nox_u16 *dst = scr_bits[p] + y * SCR_ROW_WORDS;
            for (k = 0; k < PIC_BYTES; k++)
                dst[k] = dbl[src[k]];
        }
        for (k = 0; k < SCR_ROW_WORDS; k++)
            scr_bits[4][y * SCR_ROW_WORDS + k] = 0;
    }
    scr_fill(0, SCR_TEXT_Y, SCR_W, SCR_H - SCR_TEXT_Y, 0);
}

void scr_logo(const nox_u8 *file, int x0, int y0)
{
    /* the dots of value v are colour 15 + v: a byte for each of the planes 0 to 3; a dot that is not 0 is set in plane 4 */
    static const unsigned long bits[6] = {0UL, 0UL, 0x01000000UL, 0x00010000UL, 0x01010000UL, 0x00000100UL};
    int i, j, k, w = (file[0] << 8) | file[1], h = (file[2] << 8) | file[3];
    const nox_u8 *dots = file + 4;

    if ((w & 7) || (x0 & 7) || x0 < 0 || x0 + w > SCR_W || y0 < 0 || y0 + h > SCR_H)
        return;
    blit_idle();
    for (i = 0; i < h; i++) {
        unsigned long at = (unsigned long)(y0 + i) * (2 * SCR_ROW_WORDS) + (x0 >> 3);
        for (j = 0; j < w; j += 8, at++) {
            unsigned long planes = 0;
            nox_u8 mask = 0, keep;
            for (k = 0; k < 8; k++) {
                nox_u8 v = *dots++;
                planes <<= 1;
                mask <<= 1;
                if (v) {
                    planes |= bits[v];
                    mask |= 1;
                }
            }
            if (!mask)
                continue;
            keep = (nox_u8)~mask;
            bytes_of(0)[at] = (nox_u8)((bytes_of(0)[at] & keep) | (nox_u8)(planes >> 24));
            bytes_of(1)[at] = (nox_u8)((bytes_of(1)[at] & keep) | (nox_u8)(planes >> 16));
            bytes_of(2)[at] = (nox_u8)((bytes_of(2)[at] & keep) | (nox_u8)(planes >> 8));
            bytes_of(3)[at] = (nox_u8)((bytes_of(3)[at] & keep) | (nox_u8)planes);
            bytes_of(4)[at] |= mask;
        }
    }
}

void scr_glyph(int x, int y, const nox_u8 *rows, int colour)
{
    int r, p, s = x & 7;
    if (x < 0 || x > SCR_W - 8 || y < 0 || y > SCR_H - 8)
        return;
    blit_idle();
    for (r = 0; r < 8; r++) {
        nox_u8 b = rows[r];
        nox_u8 hi = (nox_u8)(b >> s), lo = (nox_u8)((b << (8 - s)) & 0xFF);
        int at = (y + r) * 2 * SCR_ROW_WORDS + (x >> 3);
        for (p = 0; p < SCR_PLANES; p++) {
            if (!((colour >> p) & 1))
                continue;
            bytes_of(p)[at] |= hi;
            bytes_of(p)[at + 1] |= lo;
        }
    }
}

void scr_frame(void)
{
    /* The beam went back to the top. The sound's interrupt holds the processor during the first lines, so no single line can be
       waited for: it would never be seen. A smaller line is read twice, since the line's bit 8 is in a register of its own. */
    nox_u16 low = vpos(), now;
    for (;;) {
        now = vpos();
        if (now >= low)
            low = now;
        else if (vpos() < low)
            break;
    }
    while (vpos() < 2)
        ;
    frames++;
}

unsigned long scr_frames(void)
{
    return frames;
}


/* The high-byte read latches the 8520 counter until the low byte is read. */
unsigned long scr_fields(void)
{
    unsigned long hi = CIA_TOD_HI;
    unsigned long mid = CIA_TOD_MID;
    return (hi << 16) | (mid << 8) | CIA_TOD_LO;
}
