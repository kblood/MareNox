/* The menus and the frame loop of the game on the Amiga (ui.c): a menu of rows in the text area, chosen with the mouse or the
   keys; the frame that every waiting loop calls. */
#ifndef AMIGA_GAME_UI_H
#define AMIGA_GAME_UI_H

#include "../../core/nox_types.h"

/* One row of a menu: its text (glyphs), and whether it can be chosen (0: it is shown dim, and the cursor skips it). */
struct ui_row {
    const nox_u8 *s;
    int n;
    int ok;
};

#define UI_CHOSEN 0                  /* Return, Space or a click: *at is the row */
#define UI_BACK 1                    /* Esc */
#define UI_LEFT 2                    /* Left on the row *at (a choice of values) */
#define UI_RIGHT 3                   /* Right on the row *at */

/* Waits one picture: the screen, the mouse and the keyboard are read; the sound is called. */
void ui_frame(void);

/* The menu: rows from line y down (16 lines a row), the one at *at highlighted. It is drawn when it starts and when the
   cursor moves; the lines it uses are cleared first. It waits (a frame at a time) until a row is chosen, Esc is pressed, or
   Left or Right is pressed on a row; *at is the row then. Returns one of the UI_ codes. */
int ui_menu(const struct ui_row *rows, int count, int *at, int y, int state);

/* ui_menu, and after it has drawn the rows (before it waits) once: after() (0: none) may read the disk meanwhile. Keys and
   clicks that come meanwhile are kept. When after() returns 1 it has changed the rows, and they are drawn again. */
int ui_menu_after(const struct ui_row *rows, int count, int *at, int y, int state, int (*after)(void));

/* Waits until a key or a click, for at least frames pictures (0: no minimum). Returns 1 when one came. */
int ui_wait(unsigned long frames);

/* The text of a page (glyphs, wrapped to 36 characters) in the text area, for How to play and the like: Next (Return,
   Space, a click) or Back (Esc) ends it. go is the line at the bottom that says so; it comes when ui_meanwhile is done.
   Returns 1 for Back, 0 for Next. */
int ui_page(const nox_u8 *s, int n, const nox_u8 *go, int ngo, int state);
/* What ui_page does once when its text is on the screen (reading the war's pictures), or 0. Keys pressed meanwhile are kept. */
/* Return 1 to repaint after a disk prompt, or -1 to leave the page. */
extern int (*ui_meanwhile)(void);

/* A page of How to play on the whole screen: the title (the first paragraph, centred), the text wrapped to 36 glyphs with a gap
   at each paragraph, the keys at the foot (two lines at most) and a mark for each of the pages (the page bright). Returns 1 for
   the next page (Enter, Space, Right, a click), -1 for the one before (Left) and 0 to leave (Esc). */
int ui_help(const nox_u8 *s, int n, int page, int pages, const nox_u8 *keys, int nkeys, int state);

/* Draws a line of centred text in the text area (lines 152 to 255), at line y. */
void ui_centre(int y, int colour, const nox_u8 *s, int n);

/* The whole text area is cleared (the picture above stays). */
void ui_clear_text(void);

#endif
