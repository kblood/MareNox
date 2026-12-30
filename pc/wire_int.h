/* Between wire.c (the queues, the state, the thread) and the systems' parts: wire_win.c (WinHTTP) and wire_linux.c (sockets, OpenSSL).
 * Not for the game: only pc/wire*.c and the wire tests include it. C89. */
#ifndef PC_WIRE_INT_H
#define PC_WIRE_INT_H
#include "wire.h"

struct wire_url {
    int tls;                            /* 1: wss://, 0: ws:// (127.0.0.1 only) */
    char host[256];
    int port;
    char path[512];                     /* starts with / */
};

/* wire.c's, used by the backends */
int wire_url_parse(const char *url, struct wire_url *u);    /* 1: a line we may open; 0: not a wire address, or ws:// to another host */
void wire_lock(void);
void wire_unlock(void);
void wire_set_state(int st, const char *why);               /* takes the lock itself */
void wire_wait_out(wire_u32 ms);                             /* the thread waits for work to send, or ms: no polling */
int wire_closing(void);                                     /* 1 after wire_close was called; the lock is taken here */
int wire_next_out(nox_u8 *buf, wire_u32 *n);                 /* the oldest message to send, into buf (WIRE_MESSAGE_MAX): 1 when there was one */
int wire_put_in(const nox_u8 *p, wire_u32 n);                /* a message that came in: 1 when kept; 0 when the queue is full (try again) */

/* the platform's: one thread runs wire_backend_run until the line ends or wire_closing() is set; wire_backend_abort() unblocks it
 * (it is called with no lock held, after wire_closing() became 1). wire_random fills n bytes with random bytes: 1 when it could. */
void wire_backend_run(const struct wire_url *u);
void wire_backend_abort(void);
int wire_random(nox_u8 *p, wire_u32 n);

#endif
