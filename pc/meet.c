/* The line of a war for two (pc/meet.h; docs/MULTIPLAYER.md, "Machine by machine" and "When somebody is gone"). The wire is pc/wire.c with the
 * system's part; the engine is net/net.c. This file does what web/together.mjs does: the room is made or joined (hello), both seats say
 * they are ready, seat 0 begins the war with the start message, the steps are due by the clock (100 ms, 50 at double speed; a step that
 * waits stays due), and a lost line is tried again after 1, 2, 4, 8, 8 ... seconds for five minutes, with the code and the secret.
 * Nothing is tried after a refusal or a room that is over. The clock only goes forward (never the wall clock). C89.
 * Built only with PC_MEET (pc/build.py head): DOS and the window program do not have it. */
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#include "pc.h"
#include "meet.h"
#include "wire.h"
#include "gen/rules.h"                  /* NOX_RULES: the fingerprint of the rules (tools/rules_print.py, made by pc/build.py) */

#define MEET_MAP 5                      /* the map of a war begun here: pc.h's MAPS index 5, the plain (the same from both ends) */
#define MEET_CATCH_SLICE 40             /* steps run in one picture after coming back: the rest go on the next picture */
#define MEET_RETRY_FOR_MS (5u * 60u * 1000u)
#define MEET_CONNECT_MS 8000u           /* a try that has not opened by now is given up (docs: whoever joins gives up after 8 s) */
#define MEET_OUT_N 32                   /* messages to the relay kept while the line is full */
#define MEET_OUT_MAX 512                /* the relay's limit for a message from the game (docs/RELAY.md) */
#define MEET_WHY 160

/* the phases of the line */
#define PH_IDLE 0
#define PH_OPENING 1                    /* wire_open was called: waiting for the line to open */
#define PH_LIVE 2                       /* the line is open and the hello is sent */
#define PH_RETRY 3                      /* the line is lost or a try failed: the next at retry_at */
#define PH_DONE 4                       /* no more tries: refused, the room is over, left or given up */

static struct net *mn;                  /* the engine of this war (game.c's g_net) */
static const struct net_war *mw;        /* its callbacks, as the game gave them */
static int wanted;                      /* meet_want was called */
static nox_u8 want_mode;                /* NET_MAKE or NET_JOIN: the first hello */
static char want_url[256];
static nox_u8 want_code[6];
static int trace;                       /* the head's test: "T step sum" lines */
static int phase, state;
static int seated, ready_sent, begun;   /* seated: the relay has welcomed this seat; begun: seat 0 has sent the start */
static int back;                        /* the lost line: the next hello comes back with the room's code and secret */
static int catching;                    /* after coming back: steps run as fast as the bundles allow, a slice a picture */
static net_u32 t0;                      /* step k is due at t0 + k * step ms (rebased when the speed changes) */
static net_u32 try_at, retry_at, lost_at;
static int lost_set, tries, fails;
static char why[MEET_WHY];
static char refused_why[MEET_WHY];      /* the relay's words of a refusal: read before the engine hears the number */
static struct net_start start;          /* the start message seat 0 sends when both are ready */
static nox_u8 inbox[WIRE_MESSAGE_MAX];

static nox_u16 out_len[MEET_OUT_N];
static nox_u8 out_buf[MEET_OUT_N][MEET_OUT_MAX];
static int out_n;
static int out_long;                    /* a message did not fit in the queue: the line is closed and tried again */

static void flush_out_now(void);

net_u32 meet_clock(void) {
#ifdef _WIN32
    return (net_u32)GetTickCount();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (net_u32)((unsigned long)t.tv_sec * 1000ul + (unsigned long)t.tv_nsec / 1000000ul);
#endif
}

void meet_want(nox_u8 mode, const char *url, const char *code) {
    size_t i;
    wanted = 1;
    want_mode = mode;
    strncpy(want_url, url, sizeof want_url - 1);
    want_url[sizeof want_url - 1] = 0;
    for (i = 0; i < 6; i++) want_code[i] = (nox_u8)(code && code[i] ? code[i] : ' ');
    trace = 1;
}

int meet_wanted(void) { return wanted; }
int meet_state(void) { return state; }
const char *meet_reason(void) { return why; }

static void set_why(const char *s) {
    strncpy(why, s, MEET_WHY - 1);
    why[MEET_WHY - 1] = 0;
}

/* no more tries: the line closes; the room or the war is over, and the words say why */
static void finish(const char *s) {
    set_why(s);
    state = MEET_OVER;
    phase = PH_DONE;
    wire_close();
    out_n = 0;
}

/* the player leaves: before the war the seat ends at once; in the war the relay keeps it for five minutes (net.h) */
void meet_stop(void) {
    if (phase == PH_DONE) return;
    if (phase == PH_LIVE && mn) {
        net_leave(mn);
        flush_out_now();
    }
    finish(state == MEET_ROOM ? "You left the room." : "You left the war.");
}

/* the engine's sends go into the line's queue, whole and in order; a queue that is full closes the line, and the engine sends again from its
 * own progress after coming back (docs/MULTIPLAYER.md, "The lead") */
void meet_send(void *who, const nox_u8 *m, nox_u16 n) {
    (void)who;
    if (n > MEET_OUT_MAX || out_n >= MEET_OUT_N) {
        out_long = 1;
        return;
    }
    memcpy(out_buf[out_n], m, n);
    out_len[out_n] = n;
    out_n++;
}

void meet_keep(void *who, const nox_u8 *r, nox_u16 n) {
    (void)who;
    (void)r;
    (void)n;                            /* the journal of a war on the line is a later step */
}

/* gives the queued messages to the line, in order; stops at the first one the line does not take now */
static void flush_out_now(void) {
    int i = 0, k;
    while (i < out_n && wire_send(out_buf[i], out_len[i])) i++;
    if (i == 0) return;
    for (k = i; k < out_n; k++) {
        memcpy(out_buf[k - i], out_buf[k], MEET_OUT_MAX);
        out_len[k - i] = out_len[k];
    }
    out_n -= i;
}

static net_u32 step_ms(void) { return net_speed(mn) >= 2 ? 50u : 100u; }

/* the clock starts where the war is now: step k is due at now plus the steps the war has run */
static void rebase(void) { t0 = meet_clock() - net_steps(mn) * step_ms(); }

void meet_speed_changed(void) {
    if (state == MEET_WAR) rebase();
}

/* the retries: 1, 2, 4, then 8 seconds for ever; five minutes from the first loss at the most (web/wire.js) */
static net_u32 retry_delay(int k) { return 1000u * (k < 3 ? (1u << k) : 8u); }

static void schedule_retry(net_u32 now) {
    if (!lost_set) {
        lost_set = 1;
        lost_at = now;
        tries = 0;
    }
    if (now - lost_at >= MEET_RETRY_FOR_MS) {
        finish("The relay could not be reached for five minutes.");
        return;
    }
    retry_at = now + retry_delay(tries++);
    phase = PH_RETRY;
}

/* a try to open failed before the line was up. Before the room is ours, three failures (or one that timed out) end it: a player waits
 * no longer with no word; after the room is ours the tries go on */
static void failed_try(net_u32 now, const char *w, int timeout) {
    if (!seated && (timeout || ++fails >= 3)) {
        finish(w[0] ? w : "The relay cannot be reached.");
        return;
    }
    schedule_retry(now);
}

/* the line is lost: before the room is ours the room is over for us; after that the hello comes back with the code and the secret */
static void line_lost(net_u32 now, const char *w) {
    printf("LOST %s\n", w[0] ? w : "the line");
    fflush(stdout);
    if (!seated) {
        finish(w[0] ? w : "The line was lost before the room was made.");
        return;
    }
    if (mn) net_line_lost(mn, now);
    back = 1;
    out_n = 0;
    schedule_retry(now);
}

static void try_open(net_u32 now) {
    wire_close();
    out_n = 0;
    out_long = 0;
    if (!wire_open(want_url)) {
        failed_try(now, wire_reason(), 0);
        return;
    }
    phase = PH_OPENING;
    try_at = now;
}

/* the hello: a room made or joined, or (after a lost line) the seat back with its code and secret */
static void send_hello(net_u32 now) {
    struct net_hello h;
    memset(&h, 0, sizeof h);
    h.fingerprint = (net_u32)NOX_RULES;
    if (back && seated) {
        h.mode = NET_COME_BACK;
        memcpy(h.code, net_code(mn), 6);
        memcpy(h.secret, net_secret(mn), 16);
    } else {
        h.mode = want_mode;
        memcpy(h.code, want_code, 6);
    }
    h.machine = 2;                      /* pc */
    h.language = lang ? 1 : 0;
    h.pace = 20;                        /* steps a second this machine promises: double speed may be ordered */
    net_meet(mn, mw, 0, &h, now);
}

/* a message from the relay: the refusal's words are read here (the engine gives only its number); the rest goes to the engine */
static void read_line(net_u32 now) {
    nox_u16 n, i, k = 0;
    while (phase == PH_LIVE && (n = wire_take(inbox, WIRE_MESSAGE_MAX)) != 0) {
        if (inbox[0] == 130 && n >= 2) {          /* refused: the number, then a plain sentence */
            for (i = 2; i < n && k < MEET_WHY - 1; i++) refused_why[k++] = (char)inbox[i];
            refused_why[k] = 0;
            printf("REFUSED %d %s\n", (int)inbox[1], refused_why);
            fflush(stdout);
            k = 0;
        }
        net_message(mn, inbox, n, now);
    }
}

/* the steps that are due now run; a step that waits stays due. After coming back the steps run in slices (CATCH_UP_SLICE) */
static void run_steps(void (*each)(void), net_u32 now) {
    net_u32 due, sm = step_ms();
    int budget = catching ? MEET_CATCH_SLICE : 0x7fffffff;
    nox_u8 r;
    if (state != MEET_WAR) return;
    due = (now - t0) / sm + 1;          /* step 0 is due at once: steps due = floor(elapsed / step) + 1 */
    while (budget-- > 0 && (catching || net_steps(mn) < due)) {
        r = net_step(mn, now);
        if (r == NET_RAN) {
            if (each) each();
            if (state != MEET_WAR) break;
            continue;
        }
        if (r == NET_WAITING) {
            if (catching) {
                catching = 0;
                rebase();
            }
            break;
        }
        finish("The engine stopped the war.");
        break;
    }
}

static void live(net_u32 now, void (*each)(void)) {
    int st;
    read_line(now);
    if (phase != PH_LIVE) return;
    st = wire_state();
    if (st != WIRE_OPEN) {
        line_lost(now, wire_reason());
        return;
    }
    if (out_long) {
        out_long = 0;
        wire_close();
        line_lost(now, "The line was closed: a message did not fit.");
        return;
    }
    if (seated && !ready_sent) {
        net_ready(mn, 1);
        ready_sent = 1;
    }
    if (want_mode == NET_MAKE && !back && ready_sent && !begun && state == MEET_ROOM) {
        if (net_begin(mn, &start)) begun = 1;
    }
    run_steps(each, now);
    if (phase == PH_LIVE) net_idle(mn, now);
    flush_out_now();
}

/* the engine's news: the room, the start, the clock, and the words that end it */
void meet_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    int i;
    (void)who;
    (void)seat;
    switch (news) {
    case NET_NEWS_WELCOME:
        seated = 1;
        fails = 0;
        printf("CODE ");
        for (i = 0; i < 6; i++) putchar(net_code(mn)[i]);
        printf("\n");
        fflush(stdout);
        break;
    case NET_NEWS_REFUSED:
        if (value == 15 || value == 17) break;      /* soft: the war cannot start now, or the seat is not silent long enough: the line stays */
        finish(refused_why[0] ? refused_why : "The relay refused the room.");
        break;
    case NET_NEWS_ROOM_OVER:
        finish("The room is over.");
        break;
    case NET_NEWS_NOT_SAME:
        finish("The two wars are no longer the same.");
        break;
    case NET_NEWS_STARTED:
        state = MEET_WAR;
        catching = 0;
        t0 = meet_clock();              /* step 0 is due now */
        break;
    case NET_NEWS_CAUGHT_UP:
        printf("BACK\n");
        fflush(stdout);
        catching = 1;
        lost_set = 0;                   /* the outage is over: the next one starts its five minutes again */
        tries = 0;
        break;
    case NET_NEWS_SPEED:
        rebase();
        break;
    default:
        break;
    }
}

int meet_open(struct net *n, const struct net_war *war) {
    net_u32 now;
    if (!wanted) return 0;
    mn = n;
    mw = war;
    memset(&start, 0, sizeof start);
    start.flags = 1;                    /* the relay draws the seed and the draw */
    start.pace = 20;
    start.war = NET_WAR_DUEL;
    start.map = MEET_MAP;
    start.side[0] = 0;                  /* Quorum in the north-west, Mandate in the south-east: the scripts of the tests know it */
    start.side[1] = 1;
    start.slot[0] = 0;
    start.slot[1] = 1;
    start.front = NET_NOBODY;
    start.sums = 10;
    start.bits = 0;                     /* no swap of the places: seat 0 keeps slot 0 */
    state = MEET_ROOM;
    phase = PH_IDLE;
    seated = ready_sent = begun = back = catching = lost_set = tries = fails = 0;
    out_n = 0;
    out_long = 0;
    why[0] = 0;
    refused_why[0] = 0;
    now = meet_clock();
    /* no wire_close here: the wire's lock is made by wire_open, so the first call must be that one */
    if (!wire_open(want_url)) {
        finish(wire_reason());
        return 0;
    }
    phase = PH_OPENING;
    try_at = now;
    return 1;
}

void meet_frame(void (*each)(void)) {
    net_u32 now;
    int st;
    if (phase == PH_IDLE || phase == PH_DONE) return;
    now = meet_clock();
    switch (phase) {
    case PH_RETRY:
        if (now - retry_at < 0x80000000u) try_open(now);
        break;
    case PH_OPENING:
        st = wire_state();
        if (st == WIRE_OPEN) {
            phase = PH_LIVE;
            send_hello(now);
            flush_out_now();
        } else if (st == WIRE_LOST || st == WIRE_NONE) {
            failed_try(now, wire_reason(), 0);
        } else if (now - try_at >= MEET_CONNECT_MS) {
            wire_close();
            failed_try(now, "The relay did not answer in 8 seconds.", 1);
        }
        break;
    case PH_LIVE:
        live(now, each);
        break;
    default:
        break;
    }
}

void meet_trace_sum(net_u32 step, net_u32 sum) {
    if (trace && step % 10 == 0) {
        printf("T %lu %08lx\n", (unsigned long)step, (unsigned long)sum);
        fflush(stdout);
    }
}
