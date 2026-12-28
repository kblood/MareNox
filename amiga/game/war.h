/* The war's shared state between the picture (war.c) and the hand (hand.c): the window, and the units chosen. */
#ifndef AMIGA_GAME_WAR_H
#define AMIGA_GAME_WAR_H

#include "../../core/nox.h"

#define WIN_W 15                     /* tiles across the window: 240 dots, the panel is at the right (x 240 to 319) */
#define WIN_H 14                     /* tiles down the window: 224 lines, the top line is 16 dots and the bottom line 16 (y 240) */
#define WIN_X 0                      /* the window's corner on the screen, in dots */
#define WIN_Y 16
#define TILE 16
#define TELL_ORDERS 19              /* told words after the checksums (war.c, hand.c): the orders given, the clicks that chose */
#define TELL_CHOICE 20

extern int cam_x, cam_y;             /* the window's corner on the map, in tiles: 0 .. NOX_W - WIN_W, 0 .. NOX_W - WIN_H */
extern nox_u8 sel[NOX_UPS];          /* 1: one of ours is chosen (the picture marks it) */

/* Moves the window by whole tiles, kept on the map. Every tile of the picture is drawn again then. */
void cam_move(int dx, int dy);

/* Something the picture shows has changed (a click chose units): the next picture scans its tiles. */
void picture_changed(void);

/* The hand: pointer and mouse, the choice of units, the orders (hand.c). Once at the start, then once a picture. */
void hand_start(void);
void hand_frame(void);

/* The picture of the war. war_begin once, after the rules are started (setup.c, or a mission): tick_limit is the number of
   ticks the rules run in the picture (0: no limit). war_frame waits for a picture, reads the mouse and keys, does the hand,
   ticks when due and draws. war_ticks: the ticks so far. */
void war_begin(unsigned long tick_limit);
void war_frame(void);
unsigned long war_ticks(void);

/* Test builds: the E-clock units the picture's parts took so far (war.c has the list: scan, ground, units, waits, hand, night). */
enum { PART_SCAN, PART_GROUND, PART_UNITS, PART_WAIT, PART_HAND, PART_NIGHT, PART_COUNT };
unsigned long war_part(int i);

#endif
