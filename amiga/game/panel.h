/* The panel of the war on the Amiga (panel.c): the side panel of 80 x 224 dots at the right of the screen, the top line of
   16 dots (sand, power, time left), the message line of 16 dots at the bottom, and the choice and the orders that go with
   them. The rules are the core's (core/nox.h): the panel asks the core, shows what it answers and keeps the player's choice.
   The PC's hand (pc/hand.c) is the model for the look, the words and the keys; its code is not used.

   Screen layout (320 x 256, lowres, as screen.h says):
     lines 0..15      top line: sand, power, time left, speed (full width)
     x 0..239, y 16..239   the map window, 15 x 14 tiles of 16 dots (drawn by the picture, not here)
     x 240..319, y 16..239 the panel (80 x 224): the small map (0,0)-(63,63), the chosen thing, three tabs, the cells
     lines 240..255   message line: two lines of 40 letters (full width)

   Plain C89, whole numbers. The drawing goes into a canvas of 5 planes (the screen's bits, or a test's buffer): every call
   writes the words it touches, and cv->writes counts them, so the cost of a change can be told in words. Nothing here
   touches the hardware. */
#ifndef AMIGA_GAME_PANEL_H
#define AMIGA_GAME_PANEL_H

#include "../../core/nox.h"

/* ---- the screen ---- */
#define PNL_SCR_W 320
#define PNL_SCR_H 256
#define PNL_PLANES 5
#define PNL_ROW_WORDS 20              /* a line of one plane, in words */
#define PNL_X 240                     /* the panel's corner on the screen */
#define PNL_Y 16
#define PNL_W 80
#define PNL_H 224
#define PNL_MSG_Y 240                 /* the message line: two lines, 240 and 248 */
#define PNL_MSG_LINES 2
#define PNL_MSG_CHARS 40
#define PNL_TOP_H 16

/* the map window the panel's clicks are in: tiles of 16 dots, 15 x 14 of them at (0, 16) */
#define PNL_TILE 16
#define PNL_WIN_W 15
#define PNL_WIN_H 14
#define PNL_WIN_X 0
#define PNL_WIN_Y 16

/* the screen's 32 colours (the order of art/palette.json) */
#define PC_BLACK 0
#define PC_NIGHT 2
#define PC_STEEL1 4
#define PC_STEEL3 6
#define PC_WHITE 7
#define PC_DUST0 8
#define PC_DUST1 9
#define PC_DUST2 10
#define PC_DUST4 12
#define PC_CYAN0 13
#define PC_CYAN1 14
#define PC_CYAN2 15
#define PC_AMBER1 17
#define PC_AMBER2 18
#define PC_RED0 19
#define PC_RED1 20
#define PC_RUST1 22
#define PC_RUST2 23
#define PC_GREEN1 25
#define PC_HELIUM1 27

/* a canvas: the five planes of the screen (or a buffer of the same shape). Word w of line y is bits[p][y * row + w]; bit 15
   of a word is its left dot. writes counts the words stored (every plane of every word touched counts once). */
typedef struct pnl_canvas {
    nox_u16 *bits[PNL_PLANES];
    int row;                          /* words in a line */
    unsigned long writes;
    void (*poll)(void);                /* optional input sample between draw regions */
} pnl_canvas;

/* Drawing: x, y are screen dots. A fill of a colour (bit p of colour is plane p); a glyph of the font (8 rows, bit 7 the left
   dot) in a colour: the dots off the glyph are left. */
void pnl_fill(pnl_canvas *cv, int x, int y, int w, int h, int colour);
void pnl_glyph(pnl_canvas *cv, int x, int y, int g, int colour);
int pnl_text(pnl_canvas *cv, int x, int y, const nox_u8 *s, int n, int colour);   /* returns the x after the text */

/* ---- the files the panel reads (the disk's, or a test's: the same bytes) ---- */
/* The words: the disk's words file (text.c: txt_word). The panel asks by id (words_ids.h, AW_*) and language (0 English,
   1 Danish); it returns the glyphs and sets *n. */
typedef const nox_u8 *(*pnl_word_fn)(int id, int lang, int *n);

struct pnl_setup {
    const nox_u8 *font;               /* 101 glyphs of 8 rows (the story's font, the disk's `font`) */
    pnl_word_fn word;
    const nox_u8 *side;               /* the side's pictures and names: panel-<side>.bin, see convert.py */
    unsigned long side_n;
    int slot;                         /* whose the panel is: 0 or 1 (the core's slot) */
    int lang;                         /* 0 English, 1 Danish */
};

/* Loads the side's file and sets the state: nothing chosen, the BUILD tab, speed 1. 0 when all is well, 1 when the file is
   broken (a record past its end, a kind out of range), 2 when the font is missing. Call after nox_start. */
int pnl_start(const struct pnl_setup *s);

/* The side's picture of a kind (NOX_U_ 0..17, or 18 + NOX_B_): its width and height, and its dots (255 transparent); NULL
   when the side has none of it. */
const nox_u8 *pnl_picture(int kind, int *w, int *h);

/* ---- what the panel shows ---- */
#define PNL_TAB_BUILD 0
#define PNL_TAB_MAKE 1
#define PNL_TAB_ORDERS 2

/* Draws what changed since the last call: the top line, the chosen thing, the tabs, the cells, the message line. The map
   (its window and the green and red squares of a placing) and the minimap are the caller's to draw (minimap.c). */
void pnl_draw(pnl_canvas *cv);

/* What a cell of the list offers now (after pnl_key UP and DOWN moved the list): 1 and its act (PNL_ACT_ below), kind and reason
   when there is one; 0 when the cell is empty. The test and a view use it to find a cell. */
#define PNL_ACT_PLACE 0               /* a building to place: kind = NOX_B_ */
#define PNL_ACT_MAKE 1                /* a unit to make: kind = NOX_U_ */
#define PNL_ACT_AIM 2                 /* a big weapon's aim: kind = NOX_B_ */
#define PNL_ACT_ORDER 3               /* an order button: kind = PNL_ORD_ */
#define PNL_ORD_STOP 0
#define PNL_ORD_ATTACK 1
#define PNL_ORD_FIGHTERS 2
#define PNL_ORD_MINE 3
#define PNL_ORD_SHAFT 4
#define PNL_ORD_AIM 5
#define PNL_ORD_FIELD 6
int pnl_cell_item(int cell, int *act, int *kind, int *reason);

/* The pointer's place: the hover line and the frame of the cell it is on (x < 0: none). Call before pnl_draw. */
void pnl_point(int x, int y);

/* What is at a screen dot: a code below. PNL_HIT_CELL + i is the i-th cell on the panel (pnl_cell_xy gives its place). */
#define PNL_HIT_NONE 0
#define PNL_HIT_MAP 1                 /* the map window: pnl_do turns it into a tile */
#define PNL_HIT_MINI 2                /* the small map */
#define PNL_HIT_TOP 3
#define PNL_HIT_MSG 4
#define PNL_HIT_CHOSEN 5
#define PNL_HIT_TAB_BUILD 6
#define PNL_HIT_TAB_MAKE 7
#define PNL_HIT_TAB_ORDERS 8
#define PNL_HIT_CELL 16               /* + i: a cell of the list, i = 0 .. PNL_CELLS - 1 (top left first, then the next column) */
#define PNL_CELLS 6
int pnl_hit(int x, int y);
/* The centre of a hit's place on the screen (a cell, a tab, the minimap, the chosen block). 0 when the code has no place. */
int pnl_cell_xy(int code, int *x, int *y);

/* The buttons of pnl_do. PNL_DBL: a second click on the same place in time (the caller's clock). */
#define PNL_LEFT 1
#define PNL_RIGHT 2
#define PNL_SHIFT 4
#define PNL_DBL 8

/* A click (or a press that is a click) at a screen dot: a cell, a tab, a tile of the map, the minimap. Turns it into the
   core's call (nox_build, nox_make, nox_order, nox_hit, nox_field, nox_fire) or into a choice: a building placing, an aim.
   The messages of what happened go to the message line. */
void pnl_do(int x, int y, int buttons);
/* A box of the map (screen dots): the units of ours in it are chosen (shift adds to the choice). */
void pnl_box(int x0, int y0, int x1, int y1, int add);
/* A key of the PC's (hand.c): c is the letter (lower case) or a PNL_KEY_ code; ctrl: the control key is held. 1 when used. */
#define PNL_KEY_UP 0x101
#define PNL_KEY_DOWN 0x102
#define PNL_KEY_ESC 27
int pnl_key(int c, int ctrl);

/* The window's place on the map, in tiles (kept on the map by pnl_set_cam; the caller draws the window from it). */
void pnl_set_cam(int x, int y);
void pnl_cam(int *x, int *y);

/* The placing of a building and its square: the core's rule (pnl_place_ok: 1 green, 0 red), the size in tiles. */
int pnl_placing(void);                /* the kind being placed, or -1 */
int pnl_place_ok(int x, int y);
void pnl_place_size(int *w, int *h);

/* The game's speed and pause: 1, 2 or 4 times the normal tick rate (1x, 2x, 4x; war.c paces the ticks). 0: paused, no ticks. */
int pnl_speed(void);
#ifdef NOX_SAVE
int pnl_running_speed(void);
void pnl_restore_speed(int running, int paused);
#endif
/* The time left in the mission, in ticks (-1: none, nothing shown). The caller sets it each tick. */
void pnl_time_left(long ticks);

/* A message for the line: a word of the words file, or a text of glyphs (n glyphs). Newest at the bottom; a line stays for
   60 ticks (the core's ticks). */
void pnl_msg_word(int id);
void pnl_msg(const nox_u8 *s, int n);
/* The goal of the mission: kept on the top line of the message area (40 letters at most; n 0 for none). */
void pnl_goal(const nox_u8 *s, int n);

/* A free war's tips (the first free war only, for its first two minutes): pnl_tip(1) starts them, pnl_tip_tick is called on
   each tick of the war. */
void pnl_tip(int on);
void pnl_tip_tick(void);

/* Chosen things, for the test and the view. */
int pnl_chosen_count(void);
int pnl_has_choice(void);             /* 1 when Esc would cancel something: units or a building chosen, a placing, an aim, attack */
int pnl_chosen_building(void);        /* a building of ours, or -1 */
nox_u8 pnl_chosen_unit(int u);        /* 1 when unit u is chosen (and ours) */

#endif
