/* The wire: one line to the relay, whole messages only (docs/MULTIPLAYER.md, "Machine by machine"; the relay's messages are in
 * docs/RELAY.md). Windows and Linux; the game's picture is never held up by it: the system's calls run in a thread of their own.
 * C89. Built only by the SDL programs and the wire tests (pc/build.py), never by DOS.
 *
 *   wire_open(url)        starts the line in its own thread: ws:// (only to 127.0.0.1, for tests) or wss:// (the system checks the
 *                         certificate and the name; never switched off). 1: started; 0: not started, wire_reason() says why.
 *   wire_state()          WIRE_OPENING, WIRE_OPEN, or WIRE_LOST (then wire_reason() is a plain English sentence) or WIRE_NONE.
 *   wire_send(p, n)       queues one message (n bytes, at most WIRE_MESSAGE_MAX). Never blocks. 0 when the queue would be full or
 *                         the line is not open.
 *   wire_take(buf, most)  the next whole message that came in: its length, or 0 when there is none. buf must have room for
 *                         WIRE_MESSAGE_MAX; a message that does not fit in most stays in the queue and 0 is given.
 *   wire_close()          ends the line and its thread (waits for the thread, which ends at once). Any state after it is WIRE_NONE.
 *
 * Nothing is kept on disk; no name or address is logged. The relay's room codes are never printed by this file. */
#ifndef PC_WIRE_H
#define PC_WIRE_H
#include "../core/nox_types.h"

typedef unsigned int wire_u32;      /* 32 bits on Windows and Linux (pc.h says the same for u32) */

#define WIRE_MESSAGE_MAX (16 * 1024 + 64)   /* the largest message either way: the relay's 16 KB pass and a journal piece, with the head */
#define WIRE_QUEUE_MAX (64 * 1024)          /* bytes waiting to be sent, each message with its 2-byte length */
#define WIRE_INQ_MAX (256 * 1024)           /* bytes that came in and are not taken yet; the thread waits while it is full */
#define WIRE_REASON_MAX 160

#define WIRE_NONE 0
#define WIRE_OPENING 1
#define WIRE_OPEN 2
#define WIRE_LOST 3

int wire_open(const char *url);
int wire_state(void);
const char *wire_reason(void);
int wire_send(const nox_u8 *p, nox_u16 n);
nox_u16 wire_take(nox_u8 *buf, nox_u16 most);
void wire_close(void);
void wire_wait(wire_u32 ms);                 /* waits until a message came in or the state changed, or ms passed: call it instead of polling */
void wire_sleep_ms(wire_u32 ms);          /* a plain sleep of the thread that calls it */

#endif
