/* The screen of the game on the Amiga: 320 x 256, lowres, 5 bitplanes (32 colours, OCS). One screen serves the title, the
   menus, the story's pictures and the war; the copper list is made here. Plain C89.

   A line of one plane is 40 bytes (20 words), the planes one after the other. The picture of a story is 160 x 152 dots, each
   dot two points wide (as the PC draws it), so it fills lines 0 to 151; the text is in the lines below (152 to 255). */
#ifndef AMIGA_GAME_SCREEN_H
#define AMIGA_GAME_SCREEN_H

#include "../../core/nox_types.h"

#define SCR_W 320
#define SCR_H 256
#define SCR_PLANES 5
#define SCR_ROW_WORDS 20              /* a line of one plane, in words */
#define SCR_PIC_H 152                 /* the picture's lines, at the top */
#define SCR_TEXT_Y 152                /* the text area: lines 152 to 255 */
#define SCR_COLOURS 32
#define SCR_POINTER_H 16
#define SCR_BAND_MAX (SCR_H - 1)      /* the night band may reach the last line (display line 299, past the copper's 255) */

/* The screen's bits: plane p, word w of the screen (line y is words y * 20 .. y * 20 + 19). The war draws into it too. */
extern nox_u16 scr_bits[SCR_PLANES][SCR_ROW_WORDS * SCR_H];

/* Sprite 0: two control words, two words per line, then two zero words. */
extern volatile nox_u16 pointer_data[2 + 2 * SCR_POINTER_H + 2];
void scr_hide_pointer(void);

/* Sets the copper list and the display registers, with the colours of the first picture. Call once, before anything is drawn. */
void scr_start(void);

/* The colours: day and night, 32 OCS words each ($0RGB); night may be 0 (then the day colours are used at night too). */
void scr_palette(const nox_u16 *day, const nox_u16 *night);

/* The night band: copper lines from top to bottom (screen lines 0 to SCR_BAND_MAX); 0 and 0 for none. */
void scr_night(int top, int bottom);

/* DMA on (bitplanes, copper, blitter, sprite: the pointer). Call after scr_start, and again after the system is off. */
void scr_on(void);

/* A box of the screen filled with a colour (its bits: plane p gets bit p of the colour). */
void scr_fill(int x, int y, int w, int h, int colour);

/* The picture file (text: width and height as two words, then the four planes of the dots): drawn at the top, its colours 0 to 15;
   the text area is cleared. */
void scr_picture(const nox_u8 *file);

/* The logo file (width, height, then a byte a dot: 0 transparent, else colour 15 + the byte) drawn at x, y. */
void scr_logo(const nox_u8 *file, int x, int y);

/* One glyph (8 x 8 dots of the font's rows), in a colour; the dots of colour 0 are left as they are. */
void scr_glyph(int x, int y, const nox_u8 *rows, int colour);

/* Waits for the next picture (the beam passes line 1 of the display), and returns. */
void scr_frame(void);

/* Pictures counted since the start; the game's clock is these. */
unsigned long scr_frames(void);

/* Physical video fields, including those missed by the renderer. Wraps at 24 bits. */
unsigned long scr_fields(void);

#endif
