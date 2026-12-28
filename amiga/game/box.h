/* The boxes over the map of the war (box.c): the question when a war is left, the end of a war, and the mission's say. The
   boxes are drawn in the screen's bits over the map window (x 0..239, y 16..239), where the rest of the screen is not
   touched. Plain C89. */
#ifndef AMIGA_GAME_BOX_H
#define AMIGA_GAME_BOX_H

#include "../../core/nox_types.h"

/* A line of text in a box (glyphs, and a colour of panel.h's PC_ colours); a line longer than a row is wrapped. */
struct box_text {
    const nox_u8 *s;
    int n;
    int colour;
};

/* A choice in a box: its text, and whether it can be chosen (0: it is shown dim and the cursor skips it). */
struct box_row {
    const nox_u8 *s;
    int n;
    int ok;
};

/* A frame of colour frame round a box of black: x, y, w, h in screen dots. */
void box_paint(int x, int y, int w, int h, int frame);

/* A box over the map, centred on the map window: the text lines, then the choices (nr at most 4, text lines at most 16 after
   the wrapping). The choice at is highlighted at first. It waits (a picture at a time) until a choice is chosen (Return, Space,
   or a click on it) and returns its index; Esc gives -1. The keys Up and Down move the highlight; the pointer on a choice
   moves it too. The caller draws nothing else over the box, and redraws the map after it (war_redraw). */
int box_show(const struct box_text *lines, int nl, const struct box_row *rows, int nr, int at);

#endif
