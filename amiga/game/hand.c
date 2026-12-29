/* The hand on the Amiga: the mouse, the pointer as the hardware sprite 0, and the panel's clicks and keys (panel.c does what
   they mean; the core gets the orders). Once at the start, then once a picture: it sets the pointer's place and the sprite's
   data, and gives the panel its clicks and keys between two ticks.

   The mouse and the buttons are read by input.c once a picture (in_frame); the hand takes the pointer and the edges from it.
   A left click (press and release on about the same dot) is pnl_do at the release; a left drag from the map is a box
   (pnl_box). A right click is pnl_do with PNL_RIGHT (the map's orders, a cancel on the panel). A second left click on the
   same dot within half a second is a double click (PNL_DBL). Keys of the PC's (hand.c there) go to the panel; the others,
   and Esc when the panel has nothing to cancel, go to the caller (war_keep_key). Near the edge of the window the window moves
   on by a tile, at most every EDGE_STEP pictures. The arrow keys move the map too: a tile a press, and on while held (arrows).

   The pointer's colours are the sprite palette of registers 17 to 19 (OCS: sprite 0 has no other), which the picture also
   uses; so the pointer is outlined in red and filled in amber, the colours those registers have in the palette. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "input.h"
#include "panel.h"
#include "screen.h"
#include "war.h"

#define EDGE 6                       /* dots from the edge of the window where it moves on */
#define EDGE_STEP 4                  /* pictures between two steps of the window at the edge */
#define ARROW_FIRST 12               /* pictures a held arrow key waits before the map moves on (after its press step) */
#define ARROW_STEP 4                 /* pictures between two steps of a held arrow key */
#define DRAG 4                       /* dots the pointer may move between press and release: a click, not a box */
#define DBL_FRAMES 25                /* pictures in which a second click on the same dot is a double click */
#define SPRITE_TOP 44                /* the first line of the screen: a sprite's line is this plus the screen's */
#define SPRITE_LEFT 129              /* the first dot of the screen in the horizontal count */
#define WIN_RIGHT (PNL_WIN_X + PNL_WIN_W * PNL_TILE)      /* 240: the window's right edge (dots, not included) */
#define WIN_BOTTOM (PNL_WIN_Y + PNL_WIN_H * PNL_TILE)     /* 240: the window's bottom edge */

/* The pointer, 16 x 16: '#' the outline (value 3: both planes), 'o' the fill (value 2: plane 1), '.' transparent. */
static const char *const POINTER[SCR_POINTER_H] = {
    "#...............",
    "##..............",
    "#o#.............",
    "#oo#............",
    "#ooo#...........",
    "#oooo#..........",
    "#ooooo#.........",
    "#oooooo#........",
    "#ooooooo#.......",
    "#oooooooo#......",
    "#ooooo#####.....",
    "#oo#oo#.........",
    "#o#.#oo#........",
    "##...#oo#.......",
    "#.....#oo#......",
    "......##........"
};

static int mx, my;                    /* the pointer, in dots of the screen (input.c) */
static int press_on, press_x, press_y;
static int last_x = -1000, last_y = -1000;
static unsigned long last_click;
static int edge_wait;
static int press_dx, press_dy;        /* the arrow keys pressed in this picture (arrow_press), one tile an axis */
static int arrow_wait;                /* pictures until a held arrow key moves the map again */

/* The Amiga's key codes of the letters (raw, as the keyboard sends them), in the order of the alphabet. */
static const nox_u8 LETTER_RAW[26] = {
    0x20, 0x35, 0x33, 0x22, 0x12, 0x23, 0x24, 0x25, 0x17, 0x26, 0x27, 0x28, 0x37,
    0x36, 0x18, 0x19, 0x10, 0x13, 0x21, 0x14, 0x16, 0x34, 0x11, 0x32, 0x15, 0x31
};

void hand_start(void)
{
    int line;

    for (line = 0; line < SCR_POINTER_H; line++) {
        nox_u16 a = 0, b = 0;
        const char *row = POINTER[line];
        int x;
        for (x = 0; x < 16; x++) {
            char c = row[x];
            int v = c == '#' ? 3 : c == 'o' ? 2 : 0;
            if (v & 1)
                a |= (nox_u16)(1u << (15 - x));
            if (v & 2)
                b |= (nox_u16)(1u << (15 - x));
        }
        pointer_data[2 + 2 * line] = a;
        pointer_data[3 + 2 * line] = b;
    }
    mx = in_x();
    my = in_y();
    press_on = 0;
    last_x = last_y = -1000;
    last_click = 0;
    edge_wait = 0;
    arrow_wait = 0;
    press_dx = press_dy = 0;
    in_flush_edges();
    war_pointer(-1, -1);
    pnl_point(mx, my);
}

/* The Copper reloads the sprite address each field. The DMA reads these control words before drawing it. */
static void place_pointer(void)
{
    int top = SPRITE_TOP + my, bottom = top + SCR_POINTER_H, left = SPRITE_LEFT + mx;

    pointer_data[0] = (nox_u16)(((top & 0xFF) << 8) | ((left >> 1) & 0xFF));
    pointer_data[1] = (nox_u16)(((bottom & 0xFF) << 8)
                                | ((top >> 8) & 1) << 2 | ((bottom >> 8) & 1) << 1 | (left & 1));
}

static int on_window(int x, int y)
{
    return x >= PNL_WIN_X && x < WIN_RIGHT && y >= PNL_WIN_Y && y < WIN_BOTTOM;
}

/* A click at a dot: a double click when the last one was at about the same dot, in time. */
static void click(int x, int y)
{
    int buttons = PNL_LEFT, dx = x - last_x, dy = y - last_y;
    unsigned long now = scr_frames();
    int placing = pnl_placing(), cx, cy;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (now - last_click <= DBL_FRAMES && dx <= DRAG && dy <= DRAG)
        buttons |= PNL_DBL;
    last_click = now;
    last_x = x;
    last_y = y;
    told[TELL_CLICK] = told[TELL_CLICK] + 1;
    if (on_window(x, y))
        told[TELL_CHOICE] = told[TELL_CHOICE] + 1;
    /* what the rules say of a square before the click, then the placing after it (the test reads both) */
    told[TELL_PLACE_OK] = 0;
    if (placing >= 0 && on_window(x, y)) {
        pnl_cam(&cx, &cy);
        told[TELL_PLACE_OK] = pnl_place_ok(cx + (x - PNL_WIN_X) / PNL_TILE, cy + (y - PNL_WIN_Y) / PNL_TILE) ? 1 : 2;
    }
    pnl_do(x, y, buttons);
    told[TELL_PLACING] = (nox_u16)(pnl_placing() + 1);
    picture_changed();
}

/* A right click: on the map it gives the chosen units their orders (the test counts one order a unit chosen). */
static void right_click(int x, int y)
{
    if (on_window(x, y)) {
        int n = pnl_chosen_count(), i;
        for (i = 0; i < n; i++)
            told[TELL_ORDERS] = told[TELL_ORDERS] + 1;
    }
    pnl_do(x, y, PNL_RIGHT);
    picture_changed();
}

/* The left button went up: a click, or a box when it was dragged from the map. */
static void left_up(int x, int y)
{
    int dx = x - press_x, dy = y - press_y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx > DRAG || dy > DRAG) {
        told[TELL_BOX] = told[TELL_BOX] + 1;
        if (on_window(press_x, press_y))
            pnl_box(press_x, press_y, x, y, 0);
        picture_changed();
        return;
    }
    click(x, y);
}

/* A key of the Amiga: the panel's code, or 0 when it is not the panel's (then the caller has it). */
static int panel_code(int raw)
{
    int i;
    if (raw == KEY_UP) return PNL_KEY_UP;
    if (raw == KEY_DOWN) return PNL_KEY_DOWN;
    if (raw == KEY_ESC) return PNL_KEY_ESC;
    for (i = 0; i < 26; i++)
        if (LETTER_RAW[i] == raw) return 'a' + i;
    if (raw >= 0x01 && raw <= 0x09) return '1' + (raw - 0x01);
    if (raw == 0x0B) return '-';
    if (raw == 0x0C) return '=';
    return 0;
}

/* An arrow key of the war moves the map a tile in this picture (arrows). Up and Down go to the panel's list instead while the
   pointer is off the map: the list has no other keys. The play test keeps the keys as they were (its replay does not move
   the camera for them). Returns 1 when the key was taken. */
static int arrow_press(int k)
{
#ifdef PLAY_TEST
    (void)k;
    return 0;
#else
    if (k == KEY_LEFT) press_dx = -1;
    else if (k == KEY_RIGHT) press_dx = 1;
    else if (k == KEY_UP && on_window(mx, my)) press_dy = -1;
    else if (k == KEY_DOWN && on_window(mx, my)) press_dy = 1;
    else return 0;
    return 1;
#endif
}

/* The arrow keys: a press moves the map a tile, and a key still held moves it on, after ARROW_FIRST pictures and then a tile
   every ARROW_STEP pictures. The held keys are read from input.c (in_held), so the map goes on while a key is down, in a war
   that is paused too (hand_frame runs in every picture). Up and Down move it only with the pointer on the map. */
#ifndef PLAY_TEST
static void arrows(void)
{
    int dx = 0, dy = 0;
    if (in_held(KEY_LEFT)) dx--;
    if (in_held(KEY_RIGHT)) dx++;
    if (on_window(mx, my)) {
        if (in_held(KEY_UP)) dy--;
        if (in_held(KEY_DOWN)) dy++;
    }
    if (press_dx || press_dy) {
        cam_move(press_dx, press_dy);
        arrow_wait = ARROW_FIRST;
    } else if (dx || dy) {
        if (arrow_wait > 0) {
            arrow_wait--;
        } else {
            cam_move(dx, dy);
            arrow_wait = ARROW_STEP;
        }
    } else {
        arrow_wait = 0;
    }
    press_dx = press_dy = 0;
}
#endif

/* The keys of this picture: the panel's take their own; the rest go to the caller. Esc is the panel's only when it has
   something to cancel (a choice, a placing, an aim); else it leaves the war, as before. */
static void keys(void)
{
    int k;
    while ((k = in_key()) >= 0) {
        int c = panel_code(k);
        if (k == KEY_SPACE && war_alarm_look()) {        /* Space: the window goes to the alarm */
            picture_changed();
            continue;
        }
        if (c == 't') {                                  /* T: the words of the mission again */
            war_say_again();
            continue;
        }
        war_say_close();                                 /* any other key takes the say box away */
        if (arrow_press(k))
            continue;
        if (k == KEY_ESC) {
            if (pnl_has_choice()) {
                pnl_key(PNL_KEY_ESC, 0);
                picture_changed();
            } else {
                war_keep_key(k);
            }
            continue;
        }
        if (c && pnl_key(c, in_held(KEY_CTRL))) {
            picture_changed();
            continue;
        }
        war_keep_key(k);
    }
}

/* The window at the edge: one tile in the direction of the edge, at most every EDGE_STEP pictures. Only when the pointer
   is on the window (the panel does not move it). */
static void edge_scroll(void)
{
    int dx = 0, dy = 0, bx, by, ax, ay;

#ifdef PLAY_TEST
    /* the play test's pointer path crosses the edges on the way to the tabs, and the host replay does not move the camera
       for them: the camera stays where the replay has it, so the test's clicks land where the host's did */
    return;
#endif
    if (edge_wait > 0) {
        edge_wait--;
        return;
    }
    if (!on_window(mx, my))
        return;
    if (mx < PNL_WIN_X + EDGE)
        dx = -1;
    else if (mx >= WIN_RIGHT - EDGE)
        dx = 1;
    if (my < PNL_WIN_Y + EDGE)
        dy = -1;
    else if (my >= WIN_BOTTOM - EDGE)
        dy = 1;
    if (dx || dy) {
        pnl_cam(&bx, &by);
        cam_move(dx, dy);
        pnl_cam(&ax, &ay);
        if (ax != bx || ay != by)
            edge_wait = EDGE_STEP;
    }
}

void hand_frame(void)
{
    int cx, cy, x, y, kind;
    mx = in_x();
    my = in_y();
    told[TELL_MOUSE_X] = (nox_u16)mx;
    told[TELL_MOUSE_Y] = (nox_u16)my;
    place_pointer();
    pnl_point(mx, my);
    /* every edge of the picture, in the order it happened: two clicks in one picture are two clicks */
    while (in_event(&kind, &x, &y)) {
        if (kind == IN_LEFT_DOWN) {
            war_say_close();                             /* a click takes the say box away */
            told[TELL_PRESS] = told[TELL_PRESS] + 1;
            press_on = 1;
            press_x = x;
            press_y = y;
        } else if (kind == IN_LEFT_UP) {
            told[TELL_RELEASE] = told[TELL_RELEASE] + 1;
            if (press_on) {
                press_on = 0;
                left_up(x, y);
            }
        } else if (kind == IN_RIGHT_DOWN) {
            war_say_close();
            right_click(x, y);
        }
    }
    keys();
#ifndef PLAY_TEST
    arrows();
#endif
    edge_scroll();
    pnl_cam(&cx, &cy);
    if (on_window(mx, my))
        war_pointer(cx + (mx - PNL_WIN_X) / PNL_TILE, cy + (my - PNL_WIN_Y) / PNL_TILE);
    else
        war_pointer(-1, -1);
}
