/* The menus and the frame of the game on the Amiga (ui.h). Plain C89. The colours are the story's: 15 light grey for the rows,
   1 white for the chosen one, 11 dark grey for one that cannot be chosen, 3 cyan for the heads. */
#include "../bench/tell.h"
#include "input.h"
#include "screen.h"
#include "text.h"
#include "ui.h"

#define ROW_H 16
#define ROW_X 48
#define ROW_CHARS 34                 /* glyphs a row shows: (320 - 48) / 8 */
#define MENU_X0 24
#define MENU_X1 296
#define C_NORMAL 15
#define C_BRIGHT 1
#define C_DIM 11
#define G_MARK 30                    /* '>' */
#define PAGE_CHARS 36
#define PAGE_LINE 12
#define PAGE_KEY_Y (SCR_H - 8)        /* the line that says how to go on: under the last of the 8 lines, as in the story */

void ui_frame(void)
{
    scr_frame();
    in_frame();
}

void ui_clear_text(void)
{
    scr_fill(0, SCR_TEXT_Y, SCR_W, SCR_H - SCR_TEXT_Y, 0);
}

void ui_centre(int y, int colour, const nox_u8 *s, int n)
{
    int x = (SCR_W - CHAR_W * n) / 2;
    if (x < 0)
        x = 0;
    txt_draw(x, y, colour, s, n);
}

static void draw_rows(const struct ui_row *rows, int count, int at, int y)
{
    static const nox_u8 mark[1] = {G_MARK};
    int i;
    scr_fill(0, y, SCR_W, ROW_H * count, 0);
    for (i = 0; i < count; i++) {
        int yi = y + ROW_H * i + 4, colour = !rows[i].ok ? C_DIM : i == at ? C_BRIGHT : C_NORMAL;
        int n = rows[i].n > ROW_CHARS ? ROW_CHARS : rows[i].n;
        if (i == at)
            txt_draw(ROW_X - 2 * CHAR_W, yi, C_BRIGHT, mark, 1);
        txt_draw(ROW_X, yi, colour, rows[i].s, n);
    }
}

/* The row under the pointer, or -1. */
static int row_at_pointer(int count, int y)
{
    int py = in_y(), px = in_x();
    if (px < MENU_X0 || px > MENU_X1 || py < y)
        return -1;
    if ((py - y) / ROW_H >= count)
        return -1;
    return (py - y) / ROW_H;
}

static int step_to(const struct ui_row *rows, int count, int at, int dir)
{
    int i = at;
    for (;;) {
        i += dir;
        if (i < 0 || i >= count)
            return at;
        if (rows[i].ok)
            return i;
    }
}

int ui_menu_after(const struct ui_row *rows, int count, int *at, int y, int state, int (*after)(void))
{
    static int last_x = -1, last_y = -1;
    int dirty = 0;

    if (count <= 0)
        return UI_BACK;
    if (*at < 0 || *at >= count || !rows[*at].ok) {
        *at = 0;
        while (*at < count && !rows[*at].ok)
            (*at)++;
        if (*at >= count)
            *at = 0;
    }
    draw_rows(rows, count, *at, y);
    in_flush();
    if (state) {
        told[TELL_MENU_AT] = (nox_u16)*at;
        told[TELL_STATE] = (nox_u16)state;
    }
    /* once, with the rows on the screen: a call that may read the disk. The keys and clicks it meets are kept (the disk's
       reads poll the mouse and the keyboard), and the rows are drawn again when it changed them (it returns 1). */
    if (after && after())
        draw_rows(rows, count, *at, y);
    for (;;) {
        int k, hit, moved = 0;
        ui_frame();
        if (in_x() != last_x || in_y() != last_y) {
            moved = 1;
            last_x = in_x();
            last_y = in_y();
        }
        if (moved) {
            hit = row_at_pointer(count, y);
            if (hit >= 0 && rows[hit].ok && hit != *at) {
                *at = hit;
                dirty = 1;
            }
        }
        if (in_left_press()) {
            hit = row_at_pointer(count, y);
            if (hit >= 0 && rows[hit].ok) {
                *at = hit;
                if (state)
                    told[TELL_STATE] = 0;
                return UI_CHOSEN;
            }
        }
        while ((k = in_key()) >= 0) {
            if (k == KEY_UP || k == KEY_DOWN) {
                int to = step_to(rows, count, *at, k == KEY_UP ? -1 : 1);
                if (to != *at) {
                    *at = to;
                    dirty = 1;
                }
            } else if (k == KEY_RETURN || k == KEY_SPACE) {
                if (state)
                    told[TELL_STATE] = 0;
                return UI_CHOSEN;
            } else if (k == KEY_ESC) {
                return UI_BACK;
            } else if (k == KEY_LEFT) {
                return UI_LEFT;
            } else if (k == KEY_RIGHT) {
                return UI_RIGHT;
            }
        }
        if (dirty) {
            draw_rows(rows, count, *at, y);
            if (state)
                told[TELL_MENU_AT] = (nox_u16)*at;
            dirty = 0;
        }
    }
}

int ui_menu(const struct ui_row *rows, int count, int *at, int y, int state)
{
    return ui_menu_after(rows, count, at, y, state, 0);
}

int ui_wait(unsigned long frames)
{
    unsigned long start = scr_frames(), n = 0;
    in_flush();
    for (;;) {
        ui_frame();
        n = scr_frames() - start;
        if (n >= frames && (in_left_press() || in_key() >= 0))
            return 1;
    }
}

/* The help page: 36 glyphs a line (a margin of 16 dots at each side), 10 dots a line, 6 more after a paragraph; the keys
   start at HELP_KEYS_Y. Layout_test.py checks that every page of both languages fits between HELP_TEXT_Y and HELP_KEYS_Y. */
#define HELP_CHARS 36
#define HELP_LINE 10
#define HELP_GAP 6
#define HELP_TEXT_Y 26
#define HELP_KEYS_Y 226
#define HELP_MARKS_Y 248

int ui_help(const nox_u8 *s, int n, int page, int pages, const nox_u8 *keys, int nkeys, int state)
{
    int start[40], len[40], lines, title = 0, i, y = HELP_TEXT_Y;
    int kstart[4], klen[4], klines, x0;
    lines = txt_wrap(s, n, HELP_CHARS, start, len, 40);
    title = lines;                                 /* the lines before the first paragraph break: the title */
    for (i = 1; i < lines; i++) {
        if (s[start[i] - 1] == G_BAR) {
            title = i;
            break;
        }
    }
    scr_fill(0, 0, SCR_W, SCR_H, 0);
    for (i = 0; i < lines; i++) {
        if (i > 0 && s[start[i] - 1] == G_BAR)
            y += HELP_GAP;
        if (i < title)
            txt_draw((SCR_W - CHAR_W * len[i]) / 2, y, C_BRIGHT, s + start[i], len[i]);
        else
            txt_draw(2 * CHAR_W, y, C_NORMAL, s + start[i], len[i]);
        y += HELP_LINE;
    }
    klines = txt_wrap(keys, nkeys, 32, kstart, klen, 2);   /* "Esc: close." stays on its line */
    for (i = 0; i < klines; i++)
        txt_draw((SCR_W - CHAR_W * klen[i]) / 2, HELP_KEYS_Y + HELP_LINE * i, C_NORMAL, keys + kstart[i], klen[i]);
    x0 = (SCR_W - (8 * (pages - 1) + 5)) / 2;     /* the marks: 5 x 3 dots, 8 apart, centred */
    for (i = 0; i < pages; i++)
        scr_fill(x0 + 8 * i, HELP_MARKS_Y, 5, 3, i == page ? C_BRIGHT : C_DIM);
    in_flush();
    told[TELL_STATE] = (nox_u16)state;
    for (;;) {
        int k;
        ui_frame();
        if (in_left_press())
            return 1;
        while ((k = in_key()) >= 0) {
            if (k == KEY_RETURN || k == KEY_SPACE || k == KEY_RIGHT)
                return 1;
            if (k == KEY_LEFT)
                return -1;
            if (k == KEY_ESC)
                return 0;
        }
    }
}

int (*ui_meanwhile)(void);

int ui_page(const nox_u8 *s, int n, const nox_u8 *go, int ngo, int state)
{
    int start[16], len[16], lines, i, meanwhile;
    lines = txt_wrap(s, n, PAGE_CHARS, start, len, 16);
    do {
        ui_clear_text();
        for (i = 0; i < lines && i < 8; i++)
            txt_draw(16, SCR_TEXT_Y + 4 + PAGE_LINE * i, C_NORMAL, s + start[i], len[i]);
        in_flush();
        told[TELL_STATE] = (nox_u16)state;
        meanwhile = ui_meanwhile ? ui_meanwhile() : 0;
    } while (meanwhile > 0);
    if (meanwhile < 0)
        return 1;
    ui_centre(PAGE_KEY_Y, C_NORMAL, go, ngo);      /* the disk is done: from here the page waits for the player */
    for (;;) {
        int k;
        ui_frame();
        if (in_left_press())
            return 0;
        while ((k = in_key()) >= 0) {
            if (k == KEY_RETURN || k == KEY_SPACE || k == KEY_RIGHT)
                return 0;
            if (k == KEY_ESC || k == KEY_LEFT)
                return 1;
        }
    }
}
