/* The mouse and the keyboard of the game on the Amiga (input.c). One call of in_frame a picture reads both; the other calls
   say what it found since that call. */
#ifndef AMIGA_GAME_INPUT_H
#define AMIGA_GAME_INPUT_H

#include "../../core/nox_types.h"

/* Amiga key codes (raw, as the keyboard sends them; the harness's `key` order takes these too) */
#define KEY_SPACE 0x40
#define KEY_BACK 0x41
#define KEY_RETURN 0x44
#define KEY_ESC 0x45
#define KEY_DOWN 0x4D
#define KEY_UP 0x4C
#define KEY_RIGHT 0x4E
#define KEY_LEFT 0x4F
#define KEY_F1 0x50
#define KEY_F2 0x51
#define KEY_HELP 0x5F
#define KEY_CTRL 0x63          /* the Control key: in_held(KEY_CTRL) while it is down (groups: Ctrl+1..9 makes one) */

/* The pointer and the buttons start in the middle of the screen. */
void in_start(void);

/* Sample during a long draw, then publish the accumulated edges at the next frame. */
void in_poll(void);
void in_frame(void);
enum { IN_LEFT_DOWN, IN_LEFT_UP, IN_RIGHT_DOWN, IN_EDGES };
int in_edge(int edge, int *x, int *y);

/* Every button edge since the last call, oldest first (a queue of 8: two clicks in one picture are both there). 1 when one
   was taken into kind and x, y; 0 when none waits. */
int in_event(int *kind, int *x, int *y);
void in_flush_edges(void);

/* The pointer, in dots of the screen (0 .. 319, 0 .. 255). */
int in_x(void);
int in_y(void);

/* The left button: 1 while it is held. The edges are 1 in the picture they happened in. */
int in_left(void);
int in_left_press(void);
int in_left_release(void);
int in_right_press(void);

/* The next key that was pressed (its Amiga code), or -1 when none is waiting. A key taken here is gone. */
int in_key(void);
/* 1 while the key with this Amiga code is down: its press sets it, its key-up code clears it (input.c). The queue of in_key
   is not used for this, so a key held for a while still counts. Not cleared by in_flush. */
int in_held(int code);
/* Leave the current scene at its next input check. */
void in_cancel(void);

/* Discard pending keys and button edges on a screen change. */
void in_flush(void);

#endif
