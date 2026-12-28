/* The panel: screen rows 20 to 24. A small map on the left, text on the right. The letters are a 3 x 5 alphabet
   that is made here, in slots 216 to 255. Ink is pattern 11 (the cell's colour); paper is pattern 00. */
#include "view.h"
#include "texts.h"

#define PANEL_ROW 20
#define MINI_COLS 16                         /* a minimap cell is 4 tiles wide */
#define MINI_ROWS 5                          /* and 13 tiles tall: 64 tiles in five rows */
#define MINI_TILES_W 4
#define MINI_TILES_H 13

/* 3 x 5 glyphs: one byte per row, the three bits from the left. */
static const u8 glyphs[40][5] = {
    {0x2, 0x5, 0x7, 0x5, 0x5}, {0x6, 0x5, 0x6, 0x5, 0x6}, {0x3, 0x4, 0x4, 0x4, 0x3}, /* A B C */
    {0x6, 0x5, 0x5, 0x5, 0x6}, {0x7, 0x4, 0x6, 0x4, 0x7}, {0x7, 0x4, 0x6, 0x4, 0x4}, /* D E F */
    {0x3, 0x4, 0x5, 0x5, 0x3}, {0x5, 0x5, 0x7, 0x5, 0x5}, {0x7, 0x2, 0x2, 0x2, 0x7}, /* G H I */
    {0x1, 0x1, 0x1, 0x5, 0x2}, {0x5, 0x5, 0x6, 0x5, 0x5}, {0x4, 0x4, 0x4, 0x4, 0x7}, /* J K L */
    {0x5, 0x7, 0x7, 0x5, 0x5}, {0x5, 0x7, 0x7, 0x7, 0x5}, {0x2, 0x5, 0x5, 0x5, 0x2}, /* M N O */
    {0x6, 0x5, 0x6, 0x4, 0x4}, {0x2, 0x5, 0x5, 0x7, 0x3}, {0x6, 0x5, 0x6, 0x5, 0x5}, /* P Q R */
    {0x3, 0x4, 0x2, 0x1, 0x6}, {0x7, 0x2, 0x2, 0x2, 0x2}, {0x5, 0x5, 0x5, 0x5, 0x7}, /* S T U */
    {0x5, 0x5, 0x5, 0x5, 0x2}, {0x5, 0x5, 0x7, 0x7, 0x5}, {0x5, 0x5, 0x2, 0x5, 0x5}, /* V W X */
    {0x5, 0x5, 0x2, 0x2, 0x2}, {0x7, 0x1, 0x2, 0x4, 0x7},                             /* Y Z */
    {0x7, 0x5, 0x5, 0x5, 0x7}, {0x2, 0x6, 0x2, 0x2, 0x7}, {0x6, 0x1, 0x2, 0x4, 0x7},  /* 0 1 2 */
    {0x6, 0x1, 0x2, 0x1, 0x6}, {0x5, 0x5, 0x7, 0x1, 0x1}, {0x7, 0x4, 0x6, 0x1, 0x6},  /* 3 4 5 */
    {0x3, 0x4, 0x6, 0x5, 0x2}, {0x7, 0x1, 0x2, 0x2, 0x2}, {0x2, 0x5, 0x2, 0x5, 0x2},  /* 6 7 8 */
    {0x2, 0x5, 0x3, 0x1, 0x6},                                                         /* 9 */
    {0x0, 0x0, 0x0, 0x0, 0x2}, {0x0, 0x0, 0x7, 0x0, 0x0},                             /* . - */
};

static void make_glyph(u8 slot, const u8 *rows) {
    u8 r, p, b, byte;
    u8 *to = CHARSET + (u16)slot * 8;
    for (r = 0; r < 8; r++) {
        byte = 0;
        if (r >= 1 && r <= 5) {
            b = rows[r - 1];
            for (p = 0; p < 3; p++)
                if (b & (4 >> p)) byte |= 3 << (6 - 2 * p);
        }
        to[r] = byte;
    }
}

void panel_init(void) {
    u8 i;
    for (i = 0; i < 40; i++) make_glyph(SLOT_FONT + i, glyphs[i]);
    for (i = 0; i < 8; i++) CHARSET[(u16)SLOT_SPACE * 8 + i] = 0;
    for (i = 0; i < 8; i++) CHARSET[(u16)SLOT_SOLID * 8 + i] = 0xFF;
}

u8 panel_slot_of(char c) {
    if (c >= 'A' && c <= 'Z') return SLOT_FONT + (c - 'A');
    if (c >= 'a' && c <= 'z') return SLOT_FONT + (c - 'a');
    if (c >= '0' && c <= '9') return SLOT_FONT + 26 + (c - '0');
    if (c == '.') return SLOT_FONT + 36;
    if (c == '-') return SLOT_FONT + 37;
    return SLOT_SPACE;
}

void panel_put_slot(u8 row, u8 col, u8 slot, u8 colour) {
    u16 i = (u16)(PANEL_ROW + row) * MAP_COLS + col;
    SCREEN[i] = slot;
    COLOUR[i] = 8 | (colour & 7);
}

void panel_text(u8 row, u8 col, const char *text, u8 colour) {
    while (*text && col < MAP_COLS) {
        panel_put_slot(row, col, panel_slot_of(*text), colour);
        text++;
        col++;
    }
}

static u8 lang = 0;                          /* 0 English, 1 Danish: texts.h */

void panel_set_language(u8 l) {
    lang = l ? 1 : 0;
}

void panel_text_id(u8 row, u8 col, u8 id, u8 colour) {
    if (id >= TX_COUNT) return;
    panel_text(row, col, lang ? texts_da[id] : texts_en[id], colour);
}

/* The labels of the right-hand part of the panel (the minimap is on the left, columns 0 to 15). Values come later. */
void panel_labels(void) {
    panel_text_id(0, 18, TX_SAND, 7);
    panel_text_id(1, 18, TX_HELIUM, 7);
    panel_text_id(2, 18, TX_POWER, 7);
    panel_text_id(3, 18, TX_CHOSEN, 7);
    panel_text_id(4, 18, TX_ORDER, 7);
    panel_text_id(3, 30, TX_HEALTH, 7);
    panel_text_id(4, 30, TX_MAP, 7);
}

/* One row of the minimap: each cell shows the view (red), a unit (white), a building (cyan) or nothing (blue). */
void panel_minimap_row(u8 row) {
    u8 mark[MINI_COLS];
    u8 i, c, tx, ty;
    Unit u;
    Building b;
    for (c = 0; c < MINI_COLS; c++) mark[c] = 0;
    for (i = 0; i < WORLD_UNITS; i++) {
        world_unit(i, &u);
        tx = (u.x >> 1) / MINI_TILES_W;
        ty = (u.y >> 1) / MINI_TILES_H;
        if (ty == row && tx < MINI_COLS) mark[tx] |= 1;
    }
    for (i = 0; i < WORLD_BUILDINGS; i++) {
        world_building(i, &b);
        tx = b.tx / MINI_TILES_W;
        ty = b.ty / MINI_TILES_H;
        if (ty == row && tx < MINI_COLS) mark[tx] |= 2;
    }
    for (c = 0; c < MINI_COLS; c++) {
        u8 colour = 6;                       /* blue: nothing */
        u8 x0 = c * MINI_TILES_W, y0 = row * MINI_TILES_H;
        /* The view: its letters are half as many tiles, from vx / 2 and vy / 2. */
        if (x0 + MINI_TILES_W > (vx >> 1) && x0 < ((vx + MAP_COLS) >> 1) &&
            y0 + MINI_TILES_H > (vy >> 1) && y0 < ((vy + MAP_ROWS) >> 1))
            colour = 2;
        else if (mark[c] & 1) colour = 1;
        else if (mark[c] & 2) colour = 3;
        panel_put_slot(row, c, SLOT_SOLID, colour);
    }
}
