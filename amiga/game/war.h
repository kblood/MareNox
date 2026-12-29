/* The war's shared state between the picture (war.c) and the hand (hand.c): the window and the panel's keys. */
#ifndef AMIGA_GAME_WAR_H
#define AMIGA_GAME_WAR_H

#include "../../core/nox.h"
#include "panel.h"

#define WIN_W PNL_WIN_W              /* tiles across the window (15): the map's window is 240 x 224 dots at (0, 16) */
#define WIN_H PNL_WIN_H              /* tiles down the window (14) */
#define TILE 16
/* The checksums take told words 13 to 42 (one a 100 ticks, up to 3000 ticks); the hand's counts come after them. */
#define TELL_ORDERS 43              /* told word: the orders the hand gave (hand.c) */
#define TELL_CHOICE 44              /* told word: the clicks that chose a unit (hand.c) */
#define TELL_PLACING 74             /* told word: the kind being placed plus one after a click, 0 when none (hand.c) */
#define TELL_PLACE_OK 75            /* told word: for a click on the map while a building is placed: 1 the square passes the
                                       rules, 2 it does not, 0 no building was being placed (hand.c) */
#define TELL_PRESS 76               /* told word: the left button's presses the hand saw (hand.c) */
#define TELL_RELEASE 77             /* told word: the left button's releases the hand saw (hand.c) */
#define TELL_CLICK 78               /* told word: the releases that were clicks, on the map or the panel (hand.c) */
#define TELL_BOX 79                 /* told word: the releases that were boxes (a drag from the map) (hand.c) */

void war_look_at_ours(void);
extern int cam_x, cam_y;             /* the panel and map window's corner in tiles */

/* Moves the window by whole tiles and clamps it to the map. */
void cam_move(int dx, int dy);

/* Something the picture shows has changed (a click chose units): the next picture scans its tiles. */
void picture_changed(void);

/* The language of the panel's words: 0 English, 1 Danish. Set by the menus; read when a war starts. */
void war_set_lang(int lang);

/* The hand: pointer and mouse, the panel's clicks and keys. Once at the start, then once a picture. */
void hand_start(void);
void hand_frame(void);

/* The tile under the pointer, in the map (absolute); -1, -1 when the pointer is not on the window. */
void war_pointer(int tx, int ty);

/* A key the panel did not take goes to the caller (war_keep_key, from hand.c): war_take_key gives the oldest one, 1 with
   the key in *k, or 0 when none waits. */
void war_keep_key(int k);
int war_take_key(int *k);

/* The picture of the war. war_begin once, after the rules are started (setup.c, or a mission): tick_limit is the number of
   ticks the rules run in the picture (0: no limit). It loads the panel's files the first time (the data area: dk_start must
   have run) and starts the panel for the side that plays slot 0. war_frame waits for a picture, reads the mouse and keys,
   does the hand, ticks when due and draws. war_ticks: the ticks so far. */
void war_begin(unsigned long tick_limit);
/* The units' and the buildings' pictures, from the disk into the chip memory (once; about four seconds). war_begin does it when
   nobody did; the briefing does it while its text is read. 1 when they are there. */
int war_art(void);
void war_frame(void);
unsigned long war_ticks(void);

/* The mission of the war (campaign.c; NULL for a free war), after war_begin: its places (the goal's frames and dots in green,
   the places to keep in red, blinking), its goal line on the panel, and its task words in the say box. */
void war_mission(const nox_u8 *blob);
/* The say box: the mission's words again (T), or taken away (Esc, a click, a key; or after 12 s by itself). */
void war_say_again(void);
void war_say_close(void);
int war_saying(void);
/* Space: the window goes to the alarm's place. 1 when there is an alarm (and the window moved). */
int war_alarm_look(void);
/* The map is drawn again on the next picture (after a box was drawn over it). */
void war_redraw(void);
void war_redraw_now(void);
#ifdef NOX_SAVE
/* Restart the rules clock after a modal box or disk operation. */
void war_resume_clock(void);
void war_restore_counts(unsigned long made, unsigned long lost);
#endif
/* The units made and lost by our side in this war, so far (the end box). */
void war_counts(unsigned long *made, unsigned long *lost);
/* The language of the war's words (0 English, 1 Danish). */
int war_get_lang(void);
#ifdef WAR_PROFILE
int war_check_scroll(void);
#endif

#endif
