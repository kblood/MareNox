/* The C64 view: the screen, the letter store and the things that draw on it. */
#ifndef VIEW_H
#define VIEW_H
#include "gen.h"
#include "world.h"

/* VIC bank 2 ($8000 to $BFFF): screen $8400, charset $8800, sprite 0 at $8000. $D018 = $12. The bank is not
   $C000: the stack of llvm-mos starts at $D000 and grows down, and would write over the letters there. */
#define SCREEN ((volatile u8 *)0x8400)
#define COLOUR ((volatile u8 *)0xD800)
#define CHARSET ((u8 *)0x8800)              /* 256 letters of 8 bytes */
#define SPRITE0 ((u8 *)0x8000)              /* the cursor: 64 bytes */
#define SPRITE0_PTR ((volatile u8 *)0x87F8)
#define MAP_COLS 40                          /* letters across the screen */
#define MAP_ROWS 20                          /* map rows: screen rows 0 to 19 */
#define MAP_LETTERS 128                      /* 64 tiles of 2 letters, across and down */
#define MAP_TOP_LINE 51                      /* the first raster line of screen row 0 */
#define PANEL_TOP_LINE 211

/* The letters: 0 to 55 the ground (14 tiles of 4 letters), 56 to 215 the store (40 groups of 4 letters),
   216 to 255 the panel's alphabet: A to Z, 0 to 9, '.', '-', space, solid. */
#define SLOT_GROUND 0
#define SLOT_STORE 56
#define SLOT_FONT 216
#define SLOT_SPACE 254
#define SLOT_SOLID 255
#define GROUPS 40
#define NONE 0xFF

/* The cursor and the view. vx, vy: the top left letter of the screen, on the map (0 to 88 and 0 to 108). */
extern u8 vx, vy;
extern u8 slot_col[256];                     /* the colour of pattern 11 for each letter */

/* From the records of the .prg: the REC_SIZE bytes of record rec. */
void fetch(u8 *to, u16 rec);

void draw_init(void);                        /* the whole screen, from nothing */
void draw_units(u8 force);                   /* after a tick: units that moved are drawn again; force: all of them */
u8 draw_scroll_begin(i8 dx, i8 dy);          /* one letter step of the view: 0 if busy; it takes three pictures */
u8 draw_scroll_busy(void);
void draw_scroll_step(void);                 /* once in each picture while busy */

/* the panel: rows 20 to 24 */
void panel_init(void);
void panel_text(u8 row, u8 col, const char *text, u8 colour);
void panel_minimap_row(u8 row);              /* one row of the small map (0 to 4) */
void panel_put_slot(u8 row, u8 col, u8 slot, u8 colour);
u8 panel_slot_of(char c);

#endif
