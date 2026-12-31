/* The line of a war for two on Windows and Linux (docs/MULTIPLAYER.md, steps 0.3.0 and 2): the wire, the engine's meeting, the war's clock,
 * the tries after a lost line, and the room as the pages show it. The game's war callbacks stay in game.c; this file only calls net/
 * (net.h) and the wire (wire.h). Built only where PC_MEET is set (pc/build.py): DOS has no wire here. C89. */
#ifndef PC_MEET_H
#define PC_MEET_H
#include "pc.h"
#include "../net/net.h"

/* The relay's address: the game's own (wss://www.dionysus.dk/bevy/marenox/relay). meet_relay_option takes the program's --relay only for
 * ws:// to 127.0.0.1 or localhost (a relay on this machine); 1 when it is taken. meet_relay gives the address in use. */
int meet_relay_option(const char *url);
const char *meet_relay(void);

/* How a war for two is asked for. meet_want: the head's command line (url: ws:// to 127.0.0.1 for tests, else wss://; mode NET_MAKE or
 * NET_JOIN; code: the six letters of the room to join). Ready and start go by themselves then. meet_ask: the menu (the game's relay; the
 * players press ready and start). Call one of them before meet_open. */
void meet_want(nox_u8 mode, const char *url, const char *code);
void meet_ask(nox_u8 mode, const char *code);
void meet_want_shared(void);                    /* the head's --shared: the host's war is the shared side (both seats on one side) */
int meet_wanted(void);                          /* 1 when meet_want or meet_ask was called */

/* The room: starts the wire and the engine's meeting. war: the callbacks of the game (net.h). 0: not started, meet_reason() says why. */
int meet_open(struct net *n, const struct net_war *war);
/* One picture's work: the line's state, the messages that came, the messages to send, the room's start, and the steps that are due. The
 * callback runs once per step that ran (it may be 0 in a room: no step runs then). */
void meet_frame(void (*each)(void));
/* The war's state: MEET_ROOM before the start, MEET_WAR while it runs, MEET_OVER when it has ended, stopped or was refused. */
#define MEET_NONE 0
#define MEET_ROOM 1
#define MEET_WAR 2
#define MEET_OVER 3
int meet_state(void);
const char *meet_reason(void);                  /* the words of the end, in the program's language (the page shows them big) */
const char *meet_detail(void);                  /* the technical detail under them: the relay's or the system's words (English, may be "") */
void meet_stop(void);                           /* the player leaves: the seat ends (before the war) or the relay keeps it 5 minutes */
void meet_end(int w);                           /* the war is over for this seat: the line is closed; w: the words (a W_ id), or -1 for none */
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
void meet_trace_set(int on);                    /* the head's test with --relay (the pages): the sums are printed as a meet_want's are */

/* the room's code letters: 32 signs, no 0, O, 1 or I (relay/proto.js CODE_CHARS) */
#define MEET_CODE_CHARS "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"

/* The room for the pages (pc/game.c): what the relay has told. seat: 0 made the room, 1 joined it (-1: not in one). here, readied: per
 * seat. note: the words of the last thing that happened (W_ id) or -1. lost: the line is gone and is tried again. rev: changes when a page
 * may show something new. */
int meet_rev(void);
int meet_seated(void);
int meet_seat(void);
int meet_here(int s);
int meet_readied(int s);
int meet_note(void);
int meet_why(void);                             /* the words of the end (W_ id) or -1: the page that asked for the room shows them */
int meet_lost(void);
int meet_start_failed(void);
int meet_both_ready(void);
const char *meet_code(void);                    /* the six letters, once the relay has welcomed the seat; "" before */
void meet_hold(int on);                         /* 1: no step runs (the room's pages are up); 0: the war's loop runs them */
void meet_ready_set(int yes);                   /* this seat's ready state: the relay tells both seats */
void meet_start_asked(void);                    /* the host's Start: begins the war when the engine can (both ready) */
void meet_set_war(nox_u8 war, nox_u8 map, nox_u8 side0, nox_u8 side1, nox_u8 level);   /* the war the host has chosen */
/* the war's screen (game.c): the engine's news one at a time (0 when none), the wait in ms (0: it goes on), the relay's closing of a seat,
 * the computer's ask for a seat (0: the relay has not yet been silent long enough), and this seat's number */
int meet_news_next(nox_u8 *news, nox_u8 *seat, nox_u16 *value);
net_u32 meet_waited(void);
int meet_closed(int s);
int meet_close_seat(int s);
int meet_my_seat(void);
int meet_behind(void);                          /* steps that run at once after coming back (0: none) */

#endif
