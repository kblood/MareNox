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
#define KEY_HELP 0x5F

/* The pointer and the buttons start in the middle of the screen. */
void in_start(void);

/* Reads the mouse, the left and right buttons and the keyboard, once a picture. */
void in_frame(void);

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

/* Forgets the keys that were pressed and not yet taken (a new screen starts with none). */
void in_flush(void);

#endif
