/* The line of a war for two on Windows and Linux (docs/MULTIPLAYER.md, step 0.3.0): the wire, the engine's meeting, the war's clock and
 * the tries after a lost line. The game's war callbacks stay in game.c; this file only calls net/ (net.h) and the wire (wire.h).
 * Built only where PC_MEET is set (pc/build.py head): DOS and the window program have no wire here. C89. */
#ifndef PC_MEET_H
#define PC_MEET_H
#include "pc.h"
#include "../net/net.h"

/* How a war for two is started: the head's command line (pc/head.c) or, later, the menu. url: the relay's address (ws:// to 127.0.0.1 for
 * tests, else wss://). mode: NET_MAKE or NET_JOIN; code: the six letters of the room to join (NET_JOIN only). Call before game_run. */
void meet_want(nox_u8 mode, const char *url, const char *code);
int meet_wanted(void);                          /* 1 when meet_want was called */

/* The room: starts the wire and the engine's meeting. war: the callbacks of the game (net.h). 0: not started, meet_reason() says why. */
int meet_open(struct net *n, const struct net_war *war);
/* One picture's work: the line's state, the messages that came, the messages to send, the room's start, and the steps that are due. The
 * callback each runs once per step that ran (not called for a pause's steps? it is: the engine runs them; the callback checks net_paused). */
void meet_frame(void (*each)(void));
/* The war's state: MEET_ROOM before the start, MEET_WAR while it runs, MEET_OVER when it has ended, stopped or was refused. */
#define MEET_NONE 0
#define MEET_ROOM 1
#define MEET_WAR 2
#define MEET_OVER 3
int meet_state(void);
const char *meet_reason(void);                  /* a plain sentence once it is OVER (the relay's words, or ours) */
void meet_stop(void);                           /* the player leaves: the seat ends (before the war) or the relay keeps it 5 minutes */
/* The speed of the war's steps has changed (the engine's news), or the speed is given by the program: the clock is set again */
void meet_speed_changed(void);
/* The engine's callbacks that meet.c provides (net_war): sending, the journal (none yet) and the news */
void meet_send(void *who, const nox_u8 *m, nox_u16 n);
void meet_keep(void *who, const nox_u8 *r, nox_u16 n);
void meet_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value);
/* the monotonic clock of the war, in milliseconds (never the wall clock); also the head's clock for a war over the wire */
net_u32 meet_clock(void);
/* the sums of the head's test: printed as "T step sum" every tenth step, when a test asks for it (meet_want sets it) */
void meet_trace_sum(net_u32 step, net_u32 sum);

#endif
