/* The panel: rows 20 to 24. On the left the small map, 8 x 4 letters of multicolour, a dot for each tile. On the right words
 * in letters of 8 x 8 (tools/scene.py's), drawn only when they change. What stands in the nine places of the menu is hand.c's. */
#include "game.h"
#include "banks.h"
#include "panel.h"
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)   /* room counts for more than time here */

#define FIRST_MINI 128                    /* the small map's letters */
#define ROW(r) (SCREEN + 800 + 40 * (r))
#define COL_OF(p) ((p) + (COLOUR - SCREEN))

u8 lang = 1;
u8 item_text[ITEMS], item_col[ITEMS];
u8 line_text, line_col, line_two, line_two_col;
u16 line_n1, line_n2;
u8 line_price, dot_on, dot_x, dot_y;

static u8 was_text[ITEMS], was_col[ITEMS];
static u8 was_line, was_line_col, was_two, was_two_col, side_col;
static u16 was_n1, was_n2, was_sand, was_he;
static u8 was_made, was_used;
static u8 *const rows[5] = {ROW(0), ROW(1), ROW(2), ROW(3), ROW(4)};

void say_text(u8 row, u8 col, u8 wide, u8 colour, u8 id)
{
    static u8 w[24];
    u8 i = 0, *p = rows[row] + col, *q = COL_OF(p);
    if (id != NO_TEXT) {
        cart_get(w, BANK_MISC, (lang ? 0x9000 : 0x8000) + (u16)id * 24, 24);
        while (i < wide && i < 24 && w[i] != 0xFF) {
            p[i] = w[i];
            q[i] = colour;
            i++;
        }
    }
    for (; i < wide; i++) {
        p[i] = 0;
    }
}

/* Up to four figures, from the left. */
void say_number(u8 row, u8 col, u8 wide, u8 colour, u16 n)
{
    static const u16 TENS[4] = {1000, 100, 10, 1};
    u8 i, d, any = 0, *p = rows[row] + col, *q = COL_OF(p);
    if (n > 9999) {
        n = 9999;
    }
    for (i = 0; i < 4; i++) {
        d = 0;
        while (n >= TENS[i]) {
            n -= TENS[i];
            d++;
        }
        if (d || any || i == 3) {
            any = 1;
            if (wide) {
                *p++ = (u8)(16 + d);
                *q++ = colour;
                wide--;
            }
        }
    }
    while (wide) {
        *p++ = 0;
        wide--;
    }
}

COLD void panel_side(u8 side)
{
    static const u8 COL[3] = {3, 7, 5};
    u8 r, c;
    side_col = COL[side];
    for (r = 0; r < 4; r++) {
        for (c = 0; c < 8; c++) {
            rows[r][c] = (u8)(FIRST_MINI + (r << 3) + c);
            COL_OF(rows[r])[c] = side_col | MC;
        }
    }
}

/* Everything is drawn again at the next panel_words. */
void panel_fresh(void)
{
    u8 i;
    for (i = 0; i < ITEMS; i++) {
        was_text[i] = NO_TEXT - 1;
    }
    was_line = was_two = NO_TEXT - 1;
    was_n1 = was_n2 = was_sand = was_he = 0xFFFE;
    was_made = was_used = 0xFF;
    say_text(0, 7, 4, 7, T_SAND);           /* one blank cell between the figures and the next label: 11, 16, 20, 25 */
    say_text(0, 17, 3, 7, T_HELIUM);
    say_text(0, 26, 5, 7, T_POWER);
}

COLD void panel_start(void)
{
    static u8 buf[64];
    u8 i, j, *p = rows[0];
    for (i = 0; i < 200; i++) {
        p[i] = 0;
        COL_OF(p)[i] = 1;
    }
    for (i = 0; i < 16; i++) {             /* the alphabet, then the sprites, under the chips */
        cart_get(buf, BANK_MISC, 0xA000 + ((u16)i << 6), 64);
        under_put(PANEL_LETTERS + ((u16)i << 6), buf, 64);
    }
    for (i = 0; i < 32; i++) {
        cart_get(buf, BANK_MISC, 0xB000 + ((u16)i << 6), 64);
        under_put(SPRITES + ((u16)i << 6), buf, 64);
    }
    for (j = 0; j < 64; j++) {
        buf[j] = 0;
    }
    for (i = 16; i < 32; i++) {
        under_put(PANEL_LETTERS + ((u16)i << 6), buf, 64);
    }
}

static __attribute__((noinline)) void dot(u8 *out, u8 x)
{
    static const u8 bits[4] = {0xC0, 0x30, 0x0C, 0x03};
    out[x >> 2] |= bits[x & 3];
}

/* One line of dots of the small map: 32 tiles. */
void panel_mini(void)
{
    static u8 y, blink;
    static u8 out[8];
    u8 i, k, v, o, c = (u8)((y >> 1) << 4), x = 0;
    const u8 *occ = m_occ + NOX_W * (u16)y;
    const u8 *fog = s_fog[ME] + c;
    for (i = 0; i < 8; i++) {
        v = 0;
        for (k = 0; k < 4; k++) {
            v <<= 2;
            c = all_seen ? 2 : fog[x >> 1];
            o = occ[x];
            if (!c && o && (o & NOX_BLD) && NOX_BSLOT(o & 0x7F) == ME) {
                c = 1;                     /* our own buildings show from the start, before the fog is seen */
            }
            if (c) {
                if (!o) {
                    v |= 1;
                } else if (o & NOX_BLD) {
                    v |= (u8)(o & 0x7F) < NOX_BPS ? 3 : 2;
                } else if ((u8)(o - 1) < NOX_UPS) {
                    v |= 3;
                } else {
                    v |= c > 1 && !NOX_HIDDEN(o - 1) ? 2 : 1;     /* an enemy's hidden rider is not on the map */
                }
            }
            x++;
        }
        out[i] = v;
    }
    if (!y) {                          /* a row comes round every 32 pictures: the dots blink each time they are drawn */
        blink ^= 1;
    }
    if (blink) {                       /* the attack's place, the task's place: colour 3 */
        if (dot_on && y == dot_y) {
            dot(out, dot_x);
        }
        if (goal_on && y == goal_y) {
            dot(out, goal_x);
        }
    }
    {
        u8 *to = PANEL_LETTERS + FIRST_MINI * 8 + ((u16)(y >> 3) << 6) + (y & 7);
        for (i = 0; i < 8; i++) {
            under_put(to, out + i, 1);
            to += 8;
        }
    }
    y = (u8)((y + 1) & (NOX_W - 1));
}

void panel_radio(u8 nr)
{
    u8 w[31], r, i;
    u16 at = msn_at + (lang ? 0x1200 : 0x400) + ((u16)nr << 7);
    for (r = 1; r < 5; r++) {
        cart_get(w, msn_bank, at, 31);     /* a row at a time: the picture's interrupts wait for each copy */
        at += 31;
        for (i = 0; i < 31; i++) {
            rows[r][9 + i] = w[i];
            COL_OF(rows[r])[9 + i] = side_col;
        }
    }
}

void panel_clock(u16 s)
{
    u16 q = 0, d;
    u8 m;
    for (d = 1024; d; d >>= 1) {           /* minutes by restoring division: a library call would cost bytes */
        if (s >= (u16)(60u * d)) {
            s = (u16)(s - (u16)(60u * d));
            q = (u16)(q + d);
        }
    }
    m = (u8)q;
    rows[4][1] = 0;
    say_number(4, m < 10 ? 2 : 1, m < 10 ? 1 : 2, m ? 1 : 2, m);
    rows[4][3] = 26;                       /* : */
    COL_OF(rows[4])[3] = 1;
    rows[4][4] = 16;
    COL_OF(rows[4])[4] = m ? 1 : 2;
    say_number(4, s < 10 ? 5 : 4, 2, m ? 1 : 2, s);
}

void panel_window(void)
{
    volatile u8 *vic = (volatile u8 *)0xD000;
    vic[14] = (u8)(24 + vx);
    vic[15] = (u8)(210 + (vy >> 1));
    spr_hi &= 0x7F;
    vic[0x15] |= 0x80;
    view_goal();
}

void panel_words(void)
{
    u8 i, r, c;
    if (g_sand[ME] != was_sand) {
        was_sand = g_sand[ME];
        say_number(0, 12, 4, 1, was_sand);
    }
    if (g_he4[ME] != was_he) {
        was_he = g_he4[ME];
        say_number(0, 21, 4, 1, was_he >> 2);       /* four figures (21 to 24): up to 9999; the blank at 25 sets them off from Power at 26 */
    }
    if (g_made[ME] != was_made || g_used[ME] != was_used) {
        was_made = g_made[ME];
        was_used = g_used[ME];
        c = was_made < was_used ? 2 : 1;   /* red: more is used than made */
        say_number(0, 32, 2, c, was_used > 99 ? 99 : was_used);     /* "8 of 20": used of made */
        say_text(0, 35, 2, c, T_OF);
        say_number(0, 38, 2, c, was_made > 99 ? 99 : was_made);
    }
    if (radio_time) {
        return;                            /* the mission's words lie over the rest */
    }
    c = 9;
    r = 2;
    for (i = 0; i < ITEMS; i++) {
        if (item_text[i] != was_text[i]) {
            was_text[i] = item_text[i];
            was_col[i] = item_col[i];
            was_two = 0xFF;                    /* the menu's rows may have covered the line's second row: draw it again */
            say_text(r, c, 10, item_col[i], item_text[i]);
        } else if (item_col[i] != was_col[i]) {
            u8 k, *q = COL_OF(rows[r]) + c;
            was_col[i] = item_col[i];
            for (k = 0; k < 10; k++) {
                q[k] = item_col[i];
            }
        }
        c += 10;
        if (c == 39) {
            c = 9;
            r++;
        }
    }
    /* after the menu's rows, which the end of a war clears: the words of the line are drawn last */
    if (line_text != was_line || line_col != was_line_col || line_two != was_two ||
        line_two_col != was_two_col || line_n1 != was_n1 || line_n2 != was_n2) {
        u8 live = !demo && nox_winner() == NOX_NONE, ended = !demo && !live;
        was_line = line_text;
        was_line_col = line_col;
        was_two = line_two;
        was_two_col = line_two_col;
        was_n1 = line_n1;
        was_n2 = line_n2;
        say_text(1, 9, live ? 26 : 31, line_col, line_text);
        if (live) {
            say_text(1, 35, 5, 3, T_SAVE);
        }
        if (line_two != NO_TEXT) {             /* at the end: the button's words on row 2, under the verdict and its reason */
            say_text(ended ? 2 : 1, ended ? 9 : 21, ended ? 31 : live ? 14 : 19, line_two_col, line_two);
        }
        if (line_n1 != NO_NUMBER) {
            say_number(1, 25, 4, 1, line_n1);
        }
        if (line_n2 != NO_NUMBER) {
            say_number(1, 32, 3, 3, line_n2 > 999 ? 999 : line_n2);
        }
        if (line_price && line_n1 != NO_NUMBER && line_n2 != NO_NUMBER) {   /* the signs: S for sand, H for helium (code = char - 32) */
            rows[1][23] = 'S' - 32;
            COL_OF(rows[1])[23] = 1;
            rows[1][30] = 'H' - 32;
            COL_OF(rows[1])[30] = 3;
        }
    }
}

#pragma clang attribute pop
