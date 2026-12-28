/* What the hand puts into the panel. */
#ifndef PANEL_H
#define PANEL_H
#include "game.h"

#define ITEMS 9                           /* the menu: 3 x 3 places of 10 letters, from column 9, row 2 of the panel */
#define NO_TEXT 0xFF
#define NO_NUMBER 0xFFFF

extern u8 lang;                           /* 0 English, 1 Danish */
extern u8 item_text[ITEMS], item_col[ITEMS];
extern u8 line_text, line_col, line_two, line_two_col;   /* the line above the menu: words, words, numbers */
extern u16 line_n1, line_n2;

void panel_side(u8 side);
void panel_fresh(void);
void panel_window(void);
extern u8 radio_time;                     /* ticks that the words of the mission still stand */
void panel_radio(u8 nr);                  /* words nr of the mission over the line and the menu */
void panel_clock(u16 seconds);            /* under the small map */
#endif
