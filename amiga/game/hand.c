/* The hand on the Amiga: the mouse, the pointer as the hardware sprite 0, the choice of units and the orders (step 2 of
   docs/AMIGA.md). Once at the start, then once a picture, in the vertical blank: it only reads the mouse and the buttons,
   sets the pointer's place and the sprite's data, and gives the core its orders between two ticks.

   The mouse is read from the counters of port 1 (JOY0DAT: the low byte moves across, the high byte down); the left
   button is the CIA-A's line 6, the right one is POT bit 10. A left click chooses one of ours under the pointer (or
   nothing, on ground); a left drag over ground chooses the units of ours in the box. A right click sends the chosen
   units to the tile under the pointer, or, on one of theirs, makes them fire at it (nox_hit). Near the edge of the
   picture the window moves on by a tile, at most every EDGE_STEP pictures.

   The pointer's colours are the sprite palette of registers 17 to 19 (OCS: sprite 0 has no other), which the picture
   also uses; so the pointer is outlined in red and filled in amber, the colours those registers have in the palette. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "war.h"

#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define JOY0DAT 0x00A
#define POTINP 0x016
#define SPR0PTH 0x120
#define SPR0PTL 0x122
#define CIA_PRA (*(volatile unsigned char *)0xBFE001)

#define EDGE 6                       /* dots from the edge of the picture where the window moves on */
#define EDGE_STEP 4                  /* pictures between two steps of the window at the edge */
#define SPRITE_TOP 44                /* the first line of the screen: a sprite's line is this plus the screen's */
#define SPRITE_LEFT 129              /* the first dot of the screen in the horizontal count */
#define SCREEN_W 320
#define SCREEN_H 256

/* The pointer, 16 x 16: '#' the outline (value 3: both planes), 'o' the fill (value 2: plane 1), '.' transparent. */
static const char *const POINTER[16] = {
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

/* The sprite's data as the DMA reads it: POS and CTL (the CPU writes them each picture), then for each line the words of
   the two planes, then two zero words that end the sprite. */
static nox_u16 pointer_data[2 + 2 * 16 + 2];

static int mx, my;                    /* the pointer, in dots of the screen */
static nox_u8 prev_joy_x, prev_joy_y;
static int left_down, right_down;     /* held now */
static int press_tx, press_ty;        /* the tile where the left button went down */
static int edge_wait;

void hand_start(void)
{
    int line;
    nox_u16 joy = REG(JOY0DAT);

    for (line = 0; line < 16; line++) {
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
    prev_joy_x = (nox_u8)(joy & 0xFF);
    prev_joy_y = (nox_u8)(joy >> 8);
    mx = SCREEN_W / 2;
    my = SCREEN_H / 2;
    left_down = right_down = 0;
    edge_wait = 0;
    for (line = 0; line < NOX_UPS; line++)
        sel[line] = 0;
}

/* The mouse: the change of the two counters since the last picture, as signed bytes. */
static void read_mouse(void)
{
    nox_u16 joy = REG(JOY0DAT);
    nox_u8 jx = (nox_u8)(joy & 0xFF), jy = (nox_u8)(joy >> 8);
    int dx = (nox_u8)(jx - prev_joy_x), dy = (nox_u8)(jy - prev_joy_y);

    if (dx > 127)
        dx -= 256;
    if (dy > 127)
        dy -= 256;

    prev_joy_x = jx;
    prev_joy_y = jy;
    mx += dx;
    my += dy;
    if (mx < 0)
        mx = 0;
    if (mx > SCREEN_W - 1)
        mx = SCREEN_W - 1;
    if (my < 0)
        my = 0;
    if (my > SCREEN_H - 1)
        my = SCREEN_H - 1;
}

/* The sprite: its place this picture (its control words are in its data: the DMA reads them at the top of the sprite), and
   its data pointer, which the DMA reads from the start each picture. */
static void place_pointer(void)
{
    int top = SPRITE_TOP + my, bottom = top + 16, left = SPRITE_LEFT + mx;
    unsigned long a = (unsigned long)pointer_data;

    pointer_data[0] = (nox_u16)(((top & 0xFF) << 8) | ((left >> 1) & 0xFF));
    pointer_data[1] = (nox_u16)(((bottom & 0xFF) << 8)
                                | ((top >> 8) & 1) << 2 | ((bottom >> 8) & 1) << 1 | (left & 1));
    REG(SPR0PTH) = (nox_u16)(a >> 16);
    REG(SPR0PTL) = (nox_u16)(a & 0xFFFF);
}

static int tile_x(void) { return cam_x + mx / TILE; }
static int tile_y(void) { return cam_y + my / TILE; }

/* One of ours in a tile, or -1. */
static int our_unit_at(int x, int y)
{
    nox_u8 occ = m_occ[NOX_TILE(x, y)];
    if (occ && !(occ & NOX_BLD) && occ - 1 < NOX_UPS)
        return occ - 1;
    return -1;
}

/* A unit of theirs in a tile, or -1 (only the ones we can see now count). */
static int their_unit_at(int x, int y)
{
    nox_u8 occ = m_occ[NOX_TILE(x, y)];
    if (occ && !(occ & NOX_BLD) && occ - 1 >= NOX_UPS && s_fog[0][NOX_CELL(x, y)] == 2)
        return occ - 1;
    return -1;
}

static void choose_none(void)
{
    int u;
    for (u = 0; u < NOX_UPS; u++)
        sel[u] = 0;
}

/* The left button went up: one tile is a click, more is a box. */
static void left_up(void)
{
    int x = tile_x(), y = tile_y(), u;

    if (x == press_tx && y == press_ty) {
        int one = our_unit_at(x, y);
        choose_none();
        if (one >= 0)
            sel[one] = 1;
    } else {
        int x0 = press_tx < x ? press_tx : x, x1 = press_tx < x ? x : press_tx;
        int y0 = press_ty < y ? press_ty : y, y1 = press_ty < y ? y : press_ty;
        choose_none();
        for (u = 0; u < NOX_UPS; u++)
            if (u_kind[u] != NOX_NONE && u_x[u] >= x0 && u_x[u] <= x1 && u_y[u] >= y0 && u_y[u] <= y1)
                sel[u] = 1;
    }
    told[TELL_CHOICE] = told[TELL_CHOICE] + 1;
    picture_changed();           /* the chosen units show on the picture */
}

/* The right button went down: the chosen units go there, or fire at what is there. */
static void right_down_order(void)
{
    int x = tile_x(), y = tile_y(), u, target = their_unit_at(x, y);

    for (u = 0; u < NOX_UPS; u++) {
        if (!sel[u] || u_kind[u] == NOX_NONE)
            continue;
        if (target >= 0)
            nox_hit((nox_u8)u, (nox_u8)target);
        else
            nox_order((nox_u8)u, NOX_MOVE, (nox_u8)x, (nox_u8)y);
        told[TELL_ORDERS] = told[TELL_ORDERS] + 1;
    }
}

/* The window at the edge: one tile in the direction of the edge, at most every EDGE_STEP pictures. */
static void edge_scroll(void)
{
    int dx = 0, dy = 0;

    if (edge_wait > 0) {
        edge_wait--;
        return;
    }
    if (mx < EDGE)
        dx = -1;
    else if (mx > SCREEN_W - 1 - EDGE)
        dx = 1;
    if (my < EDGE)
        dy = -1;
    else if (my > SCREEN_H - 1 - EDGE)
        dy = 1;
    if (dx || dy) {
        cam_move(dx, dy);
        edge_wait = EDGE_STEP;
    }
}

void hand_frame(void)
{
    int now_left = !(CIA_PRA & 0x40), now_right = !(REG(POTINP) & 0x0400);

    read_mouse();
    place_pointer();
    if (now_left && !left_down) {
        press_tx = tile_x();
        press_ty = tile_y();
    }
    if (!now_left && left_down)
        left_up();
    if (now_right && !right_down)
        right_down_order();
    left_down = now_left;
    right_down = now_right;
    edge_scroll();
}
