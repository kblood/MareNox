/* The engine of a war for one or two people: steps, bundles, the lead, waiting, leaving, coming back, sums and reports.
 * docs/MULTIPLAYER.md is the plan. C89; asks for no memory, reads no clock, opens no line, draws nothing and does not know the core:
 * the program gives it a struct net_war with what it needs, the time in milliseconds, and the messages that came.
 * Everybody uses this file: change it only by adding, in a commit of its own.
 *
 * Alone:     net_alone(n, &war, who, start);   each time a tick is due: net_step(n, now)  (always runs one step then)
 * Together:  net_meet(n, &war, who, hello);    send/receive whole relay messages; net_step the same way, but it may say "waiting"
 *
 * The program keeps the clock it has: it finds out that a step is due (10 a second, 20 at double speed) and calls net_step. When that gives
 * NET_WAITING the step is still due: call again at the next picture and after every message that came in. Never leave a step out together. */
#ifndef NOX_NET_H
#define NOX_NET_H
#include "../core/nox_types.h"
#include "../core/link.h"

typedef unsigned int net_u32;           /* 32 bits on the PC, the web, DOS (32 bit) and the Amiga; net.c checks it when it is built */

#define NET_PROTOCOL 1
#define NET_SEATS 2
#define NET_NOBODY 0xFF

/* Order bytes in one bundle at most, about eight orders a step; what does not fit goes with the next step's. Not a size to
 * choose for a machine: a bundle that is longer is cut here, so every machine in a war must cut at the same place. */
#define NET_ORDERS 64
#ifndef NET_RING
#define NET_RING 64                     /* bundles kept for a seat, a power of 2; more than twice NET_LEAD_FAST + 8 */
#endif
#ifndef NET_WAITROOM
#define NET_WAITROOM 512                /* order bytes given but not in a bundle yet; more are refused by net_order */
#endif
#define NET_LEAD_FIRST 3
#define NET_LEAD_LEAST 2
#define NET_LEAD_MOST 8                 /* and 16 at double speed */
#define NET_LEAD_FAST 16
#define NET_MESSAGE 512                 /* the longest message to the relay */

/* The start of a war: everything a war depends on. Its bytes, the same in the relay's message 2 and 131, a journal and a report:
 * flags 1 (bit 0: the relay draws seed and draw), seed 2, draw 4, pace 1, then: war 1, map 1, side of slot 0 1, side of slot 1 1, slot of seat 0 1,
 * slot of seat 1 1, level 1, front 1, sums 1, bits 1: 18 bytes. Later fields go at the end; a reader skips what it does not know. */
#define NET_START_BYTES 18
struct net_start {
    nox_u8 flags;
    nox_u16 seed;
    net_u32 draw;
    nox_u8 pace;                        /* steps a second both can promise: 10, or 20 (then double speed may be ordered) */
    nox_u8 war;                         /* NET_WAR_... */
    nox_u8 map;                         /* number of the map, or of the mission */
    nox_u8 side[2];                     /* of slot 0 and slot 1 */
    nox_u8 slot[NET_SEATS];             /* of seat 0 and seat 1; NET_NOBODY: no such seat (alone) */
    nox_u8 level;                       /* of the computer, for a slot without a seat: 0 to 2 */
    nox_u8 front;                       /* first row of the night, 0 to 43; NET_NOBODY: from the draw */
    nox_u8 sums;                        /* steps between two sums: 10 or 50 */
    nox_u8 bits;                        /* bit 0: the draw decides who begins where */
};
#define NET_WAR_DUEL 0                  /* one against one */
#define NET_WAR_SHARED 1                /* two seats on one slot against the computer */
#define NET_WAR_MISSION 2               /* a mission with two seats on slot 0 */
#define NET_WAR_ALONE 3                 /* one seat against the computer */
#define NET_WAR_MISSION_ALONE 4

nox_u16 net_start_write(nox_u8 *p, const struct net_start *s);                  /* the bytes written: NET_START_BYTES */
nox_u8 net_start_read(const nox_u8 *p, nox_u16 n, struct net_start *s);         /* 1: read and its values are possible */
/* Turns the draw into what it stands for: front (first between the corners, then among that corner's rows, 17 to 40 or the other 20), and with bit 0 of
 * bits perhaps the places changed (sides and slots of the seats together). Afterwards front is a row and bit 0 is off. The same on every machine. */
void net_start_draw(struct net_start *s);

/* What the engine needs of the program. who is the program's own pointer, handed through. A function that may be 0 is marked so. */
struct net_war {
    void (*start)(void *who, const struct net_start *s);                        /* begin this war (after net_start_draw); alone and together */
    nox_u8 (*order)(void *who, nox_u8 slot, const struct link_order *o);        /* carry out: link_do */
    void (*tick)(void *who);                                                    /* nox_tick() */
    net_u32 (*sum)(void *who);                                                  /* nox_checksum32() */
    nox_u8 (*over)(void *who);                                                  /* 1: the war has a winner or is a draw */
    void (*lost)(void *who, nox_u8 slot);                                       /* nox_end: this slot has lost; NET_NOBODY: a draw */
    void (*computer)(void *who, nox_u8 slot, nox_u8 level);                     /* nox_level and nox_computer */
    void (*send)(void *who, const nox_u8 *message, nox_u16 n);                  /* a whole message to the relay, type byte first; may be 0 alone */
    void (*keep)(void *who, const nox_u8 *record, nox_u16 n);                   /* a record for the journal, see below; may be 0 */
    void (*tell)(void *who, nox_u8 news, nox_u8 seat, nox_u16 value);           /* NET_NEWS_...; may be 0 */
    /* An order of any seat has had its step: answer as from link_do (0 or LINK_NO for the orders of the engine itself). Here the view hears whether
     * its house was begun, and draws the partner's ring (LINK_LOOK) and chosen units (LINK_CHOSEN). Called before the step's tick; may be 0. */
    void (*done)(void *who, nox_u8 seat, const struct link_order *o, nox_u8 answer);
};

/* ---- the journal: how a war is kept, played again and reported ----
 * Records, the same as in the relay's journal (docs/RELAY.md) with one more, the sum:
 *   1 start     length 2, the start's bytes (as the relay sent them, before net_start_draw)
 *   2 bundle    seat 1, length 2, the bundle's body as on the wire; only bundles with orders in them
 *   3 progress  count 1, then for every seat 4: its next step. In files and reports the count is one more, and the last 4 are the steps that were run
 *   4 end
 *   5 sum       step 4, sum 4, seat 1: whose it is. Only in files and reports
 *   6 closed    seat 1, step 4: from this step on every bundle of the seat is empty. In files and reports, and in the relay's journal where the seat was closed
 * A file (NOXREP01.REP, a journal in CI) is the 8 bytes "NOXJRNL1", the fingerprint 4, then records up to an end. A progress record comes last before the end. */
#define NET_REC_START 1
#define NET_REC_BUNDLE 2
#define NET_REC_PROGRESS 3
#define NET_REC_END 4
#define NET_REC_SUM 5
#define NET_REC_CLOSED 6

/* news: what the program shows. The words are the program's. */
#define NET_NEWS_WELCOME 1              /* seat: mine. The code and the secret are in net_code, net_secret */
#define NET_NEWS_REFUSED 2              /* value: the relay's number (docs/RELAY.md); the line is of no more use */
#define NET_NEWS_JOINED 3               /* seat */
#define NET_NEWS_READY 4                /* seat, value 1 or 0 */
#define NET_NEWS_GONE 5                 /* seat: its line is lost, the relay keeps its place for 5 minutes */
#define NET_NEWS_BACK 6                 /* seat */
#define NET_NEWS_CLOSED 7               /* seat: closed; if it is the last of its slot, order LINK_COMPUTER can be given now */
#define NET_NEWS_ROOM_OVER 8            /* value: the relay's reason */
#define NET_NEWS_STARTED 9              /* the war has begun (war.start has been called) */
#define NET_NEWS_PAUSE 10               /* seat, value 1 or 0 */
#define NET_NEWS_SPEED 11               /* seat, value 1 or 2 */
#define NET_NEWS_GAVE_UP 12             /* seat */
#define NET_NEWS_DRAW 13                /* seat, value 1 or 0: offers a draw, or takes the offer back */
#define NET_NEWS_COMPUTER 14            /* seat that ordered it, value: the slot */
#define NET_NEWS_NOT_SAME 15            /* the sums differ: the war has stopped. A report can be made */
#define NET_NEWS_BAD_MESSAGE 16         /* value: its type. The message was dropped */
#define NET_NEWS_CAUGHT_UP 17           /* back in the war after net_meet with NET_COME_BACK */

/* net_step's answers */
#define NET_RAN 1                       /* the step was run (tick was called unless there is a pause or the war is over) */
#define NET_WAITING 0                   /* somebody's bundle is missing: the step is still due */
#define NET_STOPPED 2                   /* no war: not begun, not the same, refused, or the room is over */

struct net_hello {
    net_u32 fingerprint;
    nox_u8 mode;                        /* NET_MAKE, NET_JOIN, NET_COME_BACK */
    nox_u8 code[6];                     /* to join or come back */
    nox_u8 secret[16];                  /* to come back */
    nox_u8 machine;                     /* 1 web, 2 pc, 3 dos, 4 amiga */
    nox_u8 language;                    /* 0 English, 1 Danish */
    nox_u8 pace;                        /* steps a second this machine promises: 10 or 20 */
};
#define NET_MAKE 1
#define NET_JOIN 2
#define NET_COME_BACK 3

struct net_seat {
    nox_u8 here, ready, closed, gave_up, draw;
    net_u32 next;                       /* the step of the next bundle that is taken from it */
    net_u32 last_step;                  /* with closed: its last bundle's step + 1 */
    nox_u16 len[NET_RING];
    nox_u8 orders[NET_RING][NET_ORDERS];
};

/* The program makes one of these (static) and looks only at it through the functions; the fields are net.c's. */
struct net {
    const struct net_war *war;
    void *who;
    struct net_hello hello;
    struct net_start start;
    struct net_seat seat[NET_SEATS];
    nox_u8 state, me, seats, paused, speed, lead, waiting, waited, room_code[6], room_secret[16];
    net_u32 step;                       /* the step that is next to be run */
    net_u32 closed_up_to;               /* my bundles up to here are sent */
    net_u32 due_since, last_wait, last_sent;
    net_u32 sum_step[4], sum_mine[4], sum_other_step[4], sum_other[4];
    nox_u8 sum_have[4], sum_other_have[4], sum_to_send;
    nox_u16 room_len, room_first;       /* orders given, not in a bundle yet */
    nox_u8 room[NET_WAITROOM];
    nox_u8 out[NET_MESSAGE];
    nox_u8 more[128];                   /* for what net.c finds out it needs: this file need not change for it */
};

void net_alone(struct net *n, const struct net_war *war, void *who, const struct net_start *s);
void net_meet(struct net *n, const struct net_war *war, void *who, const struct net_hello *h, net_u32 now);  /* the line is open: sends the hello */
/* A whole message from the relay. A journal piece is run through at once: the program may show "coming back" between two pieces. */
void net_message(struct net *n, const nox_u8 *message, nox_u16 len, net_u32 now);
void net_line_lost(struct net *n, net_u32 now);                                 /* the wire has closed. Come back: open it again, net_meet with NET_COME_BACK */

/* In the room, before the war */
void net_ready(struct net *n, nox_u8 yes);
nox_u8 net_begin(struct net *n, const struct net_start *s);                     /* seat 0, when both are ready; 0: not now */
void net_leave(struct net *n);
const nox_u8 *net_code(const struct net *n);                                    /* 6 letters */
const nox_u8 *net_secret(const struct net *n);                                  /* 16 bytes: kept by the program, to come back with */

/* In the war */
nox_u8 net_order(struct net *n, const struct link_order *o);                    /* 1: it goes with a bundle; 0: not now (no war, waiting room full, not link_sane) */
nox_u8 net_step(struct net *n, net_u32 now);                                    /* a step is due: NET_RAN, NET_WAITING or NET_STOPPED */
void net_idle(struct net *n, net_u32 now);                                      /* at least twice a second when no step is due: pings, bundles in time */
nox_u8 net_close_seat(struct net *n, nox_u8 seat, net_u32 now);                 /* ask the relay; 0: it has not been silent for 10 s */
nox_u8 net_paused(const struct net *n);
nox_u8 net_speed(const struct net *n);                                          /* 1 or 2: 10 or 20 steps a second; alone also 4 */
nox_u8 net_me(const struct net *n);                                             /* my seat */
nox_u8 net_my_slot(const struct net *n);
net_u32 net_steps(const struct net *n);                                         /* steps that have been run */
nox_u16 net_behind(const struct net *n);                                        /* steps that can be run at once with no clock (after coming back) */
net_u32 net_waited(const struct net *n, net_u32 now);                           /* milliseconds the war has stood still now; 0: it goes on */
nox_u8 net_lead(const struct net *n);

/* A war from a file: plays the records again as fast as the program calls. Used by the reports, CI and later for watching. */
struct net_film { const nox_u8 *p; net_u32 n, at, last; nox_u8 bad; };
nox_u8 net_film(struct net *n, const struct net_war *war, void *who, struct net_film *f, const nox_u8 *bytes, net_u32 len, net_u32 fingerprint); /* 0: not such a file, or other rules */
nox_u8 net_film_step(struct net *n, struct net_film *f);                        /* 1: a step was run; 0: the end, or f->bad: a sum in the file is not ours (1) or the file is broken (2) */

#endif
