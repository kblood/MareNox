/* The boxes over the map of the war (box.h). A box is a frame and black inside, drawn in the screen's bits with the story's
   font; the choices wait for the keys and the mouse. Plain C89. */
#include "../../core/nox_types.h"
#include "input.h"
#include "panel.h"
#include "screen.h"
#include "text.h"
#include "box.h"

#define BOX_W 230                    /* the box's width in dots: 27 glyphs and a frame */
#define BOX_CHARS 27                 /* glyphs in a row of text */
#define BOX_LINE 9                   /* dots from a row of text to the next */
#define BOX_ROW_H 12                 /* dots a choice takes */
#define BOX_TEXT_MAX 16              /* rows of text in a box, after the wrapping */
#define BOX_ROWS_MAX 4               /* choices in a box */
#define BOX_TOP 16                   /* the map window's top and height in dots */
#define BOX_MAP_H 224
#define BOX_MAP_W 240

void box_paint(int x, int y, int w, int h, int frame)
{
    scr_fill(x, y, w, h, frame);
    if (w > 2 && h > 2)
        scr_fill(x + 1, y + 1, w - 2, h - 2, PC_BLACK);
}

/* the choice under the pointer (x, y), or -1 */
static int row_at(int x, int y, int bx, int ry0, int nr)
{
    int i;
    if (x < bx + 6 || x >= bx + BOX_W - 6 || y < ry0)
        return -1;
    i = (y - ry0) / BOX_ROW_H;
    if (i >= nr || (y - ry0) % BOX_ROW_H >= BOX_ROW_H - 1)
        return -1;
    return i;
}

/* the next choice that can be chosen from at in dir (-1 or 1); at when there is none */
static int step_to(const struct box_row *rows, int nr, int at, int dir)
{
    int i = at;
    for (;;) {
        i += dir;
        if (i < 0 || i >= nr)
            return at;
        if (rows[i].ok)
            return i;
    }
}

int box_show(const struct box_text *lines, int nl, const struct box_row *rows, int nr, int at)
{
    const nox_u8 *tp[BOX_TEXT_MAX];
    int tn[BOX_TEXT_MAX], tc[BOX_TEXT_MAX], start[BOX_TEXT_MAX], len[BOX_TEXT_MAX];
    int nt = 0, i, j, c, h, x, y, ry0, k, kind, ex, ey, pr, last_pr, dirty = 1;

    for (i = 0; i < nl && nt < BOX_TEXT_MAX; i++) {
        c = txt_wrap(lines[i].s, lines[i].n, BOX_CHARS, start, len, BOX_TEXT_MAX - nt);
        for (j = 0; j < c; j++) {
            tp[nt] = lines[i].s + start[j];
            tn[nt] = len[j];
            tc[nt] = lines[i].colour;
            nt++;
        }
    }
    if (nr > BOX_ROWS_MAX)
        nr = BOX_ROWS_MAX;
    h = 6 + nt * BOX_LINE + (nt ? 4 : 0) + nr * BOX_ROW_H + 4;
    if (h > BOX_MAP_H)
        h = BOX_MAP_H;
    x = (BOX_MAP_W - BOX_W) / 2;
    y = BOX_TOP + (BOX_MAP_H - h) / 2;
    ry0 = y + 6 + nt * BOX_LINE + (nt ? 4 : 0);
    if (at < 0 || at >= nr)
        at = 0;
    in_flush();
    last_pr = row_at(in_x(), in_y(), x, ry0, nr);   /* a pointer already over a choice does not take the highlight */
    for (;;) {
        scr_frame();
        in_frame();
        if (dirty) {
            box_paint(x, y, BOX_W, h, PC_CYAN2);
            for (i = 0; i < nt; i++)
                txt_draw(x + 7, y + 6 + i * BOX_LINE, tc[i], tp[i], tn[i]);
            for (i = 0; i < nr; i++) {
                int ry = ry0 + i * BOX_ROW_H, n = rows[i].n > BOX_CHARS ? BOX_CHARS : rows[i].n;
                int colour = !rows[i].ok ? PC_DUST1 : i == at ? PC_WHITE : PC_DUST4;
                if (i == at)
                    scr_fill(x + 6, ry, BOX_W - 12, BOX_ROW_H - 1, PC_STEEL3);
                txt_draw(x + 12, ry + 2, colour, rows[i].s, n);
            }
            dirty = 0;
        }
        /* the pointer moves the highlight when it comes to a choice */
        pr = row_at(in_x(), in_y(), x, ry0, nr);
        if (pr != last_pr) {
            last_pr = pr;
            if (pr >= 0 && rows[pr].ok && pr != at) {
                at = pr;
                dirty = 1;
            }
        }
        while ((k = in_key()) >= 0) {
            if (k == KEY_UP || k == KEY_DOWN) {
                int to = step_to(rows, nr, at, k == KEY_UP ? -1 : 1);
                if (to != at) {
                    at = to;
                    dirty = 1;
                }
            } else if (k == KEY_RETURN || k == KEY_SPACE) {
                if (at < nr && rows[at].ok)
                    return at;
            } else if (k == KEY_ESC) {
                return -1;
            }
        }
        while (in_event(&kind, &ex, &ey)) {
            if (kind == IN_LEFT_UP) {
                pr = row_at(ex, ey, x, ry0, nr);
                if (pr >= 0 && rows[pr].ok)
                    return pr;
            }
        }
    }
}
