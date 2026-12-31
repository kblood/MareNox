/* The line of a war for two (pc/meet.h; docs/MULTIPLAYER.md, "Machine by machine" and "When somebody is gone"). The wire is pc/wire.c with the
 * system's part; the engine is net/net.c. This file does what web/together.mjs does: the room is made or joined (hello), both seats say
 * they are ready, seat 0 begins the war with the start message, the steps are due by the clock (100 ms, 50 at double speed; a step that
 * waits stays due), and a lost line is tried again after 1, 2, 4, 8, 8 ... seconds for five minutes, with the code and the secret.
 * Nothing is tried after a refusal or a room that is over. The clock only goes forward (never the wall clock). C89.
 * Two ways in: the head's command line (meet_want: ready and start go by themselves, for the tests) and the menu's pages (meet_ask:
 * the players press ready and start; meet_set_war says what the war is). Built only with PC_MEET. */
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

#define MEET_MAP 5                      /* the map of a war begun by the head: pc.h's MAPS index 5, the plain (the same from both ends) */
#define MEET_CATCH_SLICE 40             /* steps run in one picture after coming back: the rest go on the next picture */
#define MEET_RETRY_FOR_MS (5u * 60u * 1000u)
#define MEET_CONNECT_MS 8000u           /* a try that has not opened by now is given up (docs: whoever joins gives up after 8 s) */
#define MEET_OUT_N 32                   /* messages to the relay kept while the line is full */
#define MEET_OUT_MAX 512                /* the relay's limit for a message from the game (docs/RELAY.md) */
#define MEET_WHY 240                    /* the technical words of an end (the relay's or the system's), in English */
#define MEET_URL 256

/* the phases of the line */
#define PH_IDLE 0
#define PH_OPENING 1                    /* wire_open was called: waiting for the line to open */
#define PH_LIVE 2                       /* the line is open and the hello is sent */
#define PH_RETRY 3                      /* the line is lost or a try failed: the next at retry_at */
#define PH_DONE 4                       /* no more tries: refused, the room is over, left or given up */

/* The relay of the game: the address beside the web page (docs/RELAY.md). The program's --relay option is taken only for 127.0.0.1 or
 * localhost (meet_relay_option); the head's command line names its own. */
static char relay_url[MEET_URL] = "wss://www.dionysus.dk/bevy/marenox/relay";

static struct net *mn;                  /* the engine of this war (game.c's g_net) */
static const struct net_war *mw;        /* its callbacks, as the game gave them */
static int wanted;                      /* meet_want or meet_ask was called */
static int automatic;                   /* the head's way: this seat says ready and begins the war by itself */
static int want_shared;                 /* the head's --shared: the room's war is the shared side (both seats on slot 0, the computer on 1) */
static nox_u8 want_mode;                /* NET_MAKE or NET_JOIN: the first hello */
static char want_url[MEET_URL];
static nox_u8 want_code[6];
static int trace;                       /* the head's test: "T step sum" lines */
static int trace_test;                  /* set by the head's test (meet_trace_set): meet_ask keeps it */
static int phase, state;
static int seated, ready_sent, begun;   /* seated: the relay has welcomed this seat; begun: seat 0 has sent the start */
static int start_asked;                 /* the page's Start was pressed: seat 0 begins the war when the engine can */
static int back;                        /* a line was lost: the next hello comes back with the room's code and secret */
static int catching;                    /* after coming back: steps run as fast as the bundles allow, a slice a picture */
static int hold;                        /* the page is up: no step runs here (the war's own loop runs them once it has begun) */
static int stood;                       /* the step that is due has had to wait for the other's bundle */
static net_u32 t0;                      /* step k is due at t0 + k * step ms (rebased when the speed changes) */
static net_u32 try_at, retry_at, lost_at;
static int lost_set, tries, fails;
static int here[2], ready_of[2], resend; /* the room as the relay tells it: who is here, who is ready; resend: the host says its ready again */
static int my_ready;                    /* this seat's ready state as it was last sent */
static char code_txt[8];                /* the room's code, once welcomed */
static int rev;                         /* counts what the pages may show: they are drawn again when it changes */
static int why_w = -1;                  /* the words of the end (a W_ id from pc/gen/words.h), or -1 */
static int note_w = -1;                 /* the words of the last thing that happened in the room, or -1 */
static char why[MEET_WHY];              /* the technical detail of the end: the relay's words, the system's; English */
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

/* the program's --relay: only ws:// to 127.0.0.1 or localhost (a relay on this machine, for tests). 1 when it is taken. */
static int local_url(const char *u) {
    static const char *const ok[2] = {"ws://127.0.0.1", "ws://localhost"};
    size_t i, n;
    for (i = 0; i < 2; i++) {
        n = strlen(ok[i]);
        if (!strncmp(u, ok[i], n) && (u[n] == 0 || u[n] == ':' || u[n] == '/')) return 1;
    }
    return 0;
}

int meet_relay_option(const char *url) {
    if (!url || !local_url(url) || strlen(url) >= sizeof relay_url) return 0;
    strcpy(relay_url, url);
    return 1;
}

const char *meet_relay(void) { return relay_url; }

/* the head's command line: the address and the room given there; ready and start go by themselves; the sums are printed */
void meet_want(nox_u8 mode, const char *url, const char *code) {
    size_t i;
    wanted = 1;
    automatic = 1;
    want_mode = mode;
    strncpy(want_url, url, sizeof want_url - 1);
    want_url[sizeof want_url - 1] = 0;
    for (i = 0; i < 6; i++) want_code[i] = (nox_u8)(code && code[i] ? code[i] : ' ');
    trace = 1;
}

/* the head's --shared: the war the host begins is the shared side (meet_open); the other seat gets it from the start message */
void meet_want_shared(void) {
    want_shared = 1;
}

/* the menu: the relay of the game, the room made or joined; the players press ready and start (meet_ready_set, meet_start_asked) */
void meet_ask(nox_u8 mode, const char *code) {
    size_t i;
    wanted = 1;
    automatic = 0;
    want_mode = mode;
    strncpy(want_url, relay_url, sizeof want_url - 1);
    want_url[sizeof want_url - 1] = 0;
    for (i = 0; i < 6; i++) want_code[i] = (nox_u8)(code && code[i] ? code[i] : ' ');
    trace = trace_test;
}

int meet_wanted(void) { return wanted; }
int meet_state(void) { return state; }

/* the words of the end, in the program's language; the technical detail is meet_detail */
const char *meet_reason(void) { return why_w >= 0 ? word(why_w) : why; }
const char *meet_detail(void) { return why; }

/* a word for the end, and the relay's or the system's detail (English, may be "") */
static void finish_word(int w, const char *detail) {
    why_w = w;
    strncpy(why, detail ? detail : "", MEET_WHY - 1);
    why[MEET_WHY - 1] = 0;
    state = MEET_OVER;
    phase = PH_DONE;
    wire_close();
    out_n = 0;
    rev++;
}

/* the words of a line that could not be made: the system's sentence for OpenSSL and WebSocket, else the relay cannot be reached */
static int line_word(const char *d) {
    if (strstr(d, "OpenSSL")) return W_TG_NO_TLS;
    if (strstr(d, "Windows 8")) return W_TG_NO_WS;       /* only the missing functions; a refused upgrade is a relay that cannot be reached */
    return W_TG_NO_LINE;
}

/* the player leaves: before the war the seat ends at once; in the war the relay keeps it for five minutes (net.h) */
void meet_stop(void) {
    meet_end(state == MEET_WAR ? W_TG_YOU_LEFT_WAR : W_TG_YOU_LEFT_ROOM);
}

/* the war has its result, or it could not begin: the line is closed with other words than "you left", or with none (-1) */
void meet_end(int w) {
    if (phase == PH_DONE) return;
    if (phase == PH_LIVE && mn) {
        net_leave(mn);
        flush_out_now();
    }
    finish_word(w, "");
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
        finish_word(W_TG_RETRY_OUT, "");
        return;
    }
    retry_at = now + retry_delay(tries++);
    phase = PH_RETRY;
    rev++;
}

/* a try to open failed before the line was up. Before the room is ours, three failures (or one that timed out) end it: a player waits
 * no longer with no word; after the room is ours the tries go on */
static void failed_try(net_u32 now, const char *w, int timeout) {
    if (!seated && (timeout || ++fails >= 3)) {
        finish_word(timeout ? W_TG_NO_ANSWER : line_word(w), w);
        return;
    }
    schedule_retry(now);
}

/* the line is lost: before the room is ours the room is over for us; after that the hello comes back with the code and the secret */
static void line_lost(net_u32 now, int word_if_early, const char *w) {
    printf("LOST %s\n", w[0] ? w : "the line");
    fflush(stdout);
    if (!seated) {
        finish_word(word_if_early, w);
        return;
    }
    if (mn) net_line_lost(mn, now);
    back = 1;
    out_n = 0;
    note_w = W_TG_LOST;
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
    rev++;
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

/* the relay's number of a refusal (relay/proto.js REFUSAL) to its words: 1 to 24, else the general line */
static int refusal_word(int num) { return num >= 1 && num <= 24 ? W_TG_REF1 + (num - 1) : W_TG_REF_OTHER; }
/* the relay's number of a room's end to its words (relay/proto.js ROOM_OVER): 1 to 7, else the general line */
static int over_word(int reason) { return reason >= 1 && reason <= 7 ? W_TG_OVER1 + (reason - 1) : W_TG_OVER_OTHER; }

/* a message from the relay: the refusal's words are read here (the engine gives only its number); the rest goes to the engine */
static void read_line(net_u32 now) {
    nox_u16 n, i, k = 0;
    while (phase == PH_LIVE && (n = wire_take(inbox, WIRE_MESSAGE_MAX)) != 0) {
        if (inbox[0] == 130 && n >= 2) {          /* refused: the number, then the relay's plain sentence (kept for the detail) */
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
    if (state != MEET_WAR || hold) return;
    due = (now - t0) / sm + 1;          /* step 0 is due at once: steps due = floor(elapsed / step) + 1 */
    while (budget-- > 0 && (catching || net_steps(mn) < due)) {
        r = net_step(mn, now);
        if (r == NET_RAN) {
            /* after a wait the war goes on from there and does not hurry to where it would have been: the two machines' clocks fall into
             * step with each other, and the lead need only cover the line (docs/MULTIPLAYER.md, "The lead"; web/together.mjs pump) */
            if (stood) {
                stood = 0;
                if (!catching) {
                    t0 = now - (net_steps(mn) - 1) * sm;
                    due = net_steps(mn);
                }
            }
            if (each) each();
            if (state != MEET_WAR) break;
            continue;
        }
        if (r == NET_WAITING) {
            stood = 1;
            if (catching) {
                catching = 0;
                rebase();
            }
            break;
        }
        finish_word(W_TG_ENGINE_STOP, "the engine stopped the war");
        break;
    }
}

static void live(net_u32 now, void (*each)(void)) {
    int st;
    read_line(now);
    if (phase != PH_LIVE) return;
    st = wire_state();
    if (st != WIRE_OPEN) {
        line_lost(now, W_TG_LOST_EARLY, wire_reason());
        return;
    }
    if (out_long) {
        out_long = 0;
        wire_close();
        line_lost(now, W_TG_LINE_LONG, "a message did not fit");
        return;
    }
    if (resend && seated && net_me(mn) == 0) {     /* the guest has come: the host's ready state goes to it again */
        resend = 0;
        if (my_ready) net_ready(mn, 1);
    }
    if (automatic && seated && !ready_sent) {
        net_ready(mn, 1);
        ready_sent = 1;
        my_ready = 1;
    }
    /* seat 0 begins: by itself in the head's way, when the page's Start was pressed otherwise; the engine says when it can (not while a
     * seat that came back to its room waits for the relay's word on who is there) */
    if (seated && net_me(mn) == 0 && state == MEET_ROOM && !begun && (automatic ? ready_sent : start_asked)) {
        if (net_begin(mn, &start)) {
            begun = 1;
        } else {
            start_asked = 0;
            note_w = W_TG_START_FAILED;
            rev++;
        }
    }
    run_steps(each, now);
    if (phase == PH_LIVE) net_idle(mn, now);
    flush_out_now();
}

/* the engine's news: the room, the start, the clock, and the words that end it */
/* the engine's news for the war's screen (game.c, meet_news_next): a short queue; the newest is dropped when the page has not taken the older */
#define NEWS_Q 16
static struct { nox_u8 news, seat; nox_u16 value; } news_q[NEWS_Q];
static int news_n;
static int closed_of[2];                /* the relay has closed this seat (NET_NEWS_CLOSED): the computer may take its slot */

void meet_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    int i, mine;
    (void)who;
    seat = seat ? 1 : 0;
    mine = seated ? net_me(mn) : 0;
    if (news_n < NEWS_Q) {
        news_q[news_n].news = news;
        news_q[news_n].seat = seat;
        news_q[news_n].value = value;
        news_n++;
    }
    if (news == NET_NEWS_CLOSED) closed_of[seat] = 1;
    switch (news) {
    case NET_NEWS_WELCOME:
        seated = 1;
        fails = 0;
        if (state == MEET_ROOM) {       /* first in, or back in a room that waits: the relay says after this who is here and ready */
            here[0] = here[1] = ready_of[0] = ready_of[1] = 0;
            ready_sent = begun = start_asked = 0;
        }
        here[seat] = 1;                 /* the seat the welcome gives is ours */
        if (seat == 1) here[0] = 1;     /* the host is in the room already when the guest comes in */
        for (i = 0; i < 6; i++) code_txt[i] = (char)net_code(mn)[i];
        code_txt[6] = 0;
        printf("CODE ");
        for (i = 0; i < 6; i++) putchar(net_code(mn)[i]);
        printf("\n");
        fflush(stdout);
        if (state == MEET_ROOM) lost_set = tries = 0;     /* the outage is over (in a war it is over when the war has caught up) */
        note_w = -1;
        rev++;
        break;
    case NET_NEWS_JOINED:
        here[seat] = 1;
        if (mine == 0 && seat == 1) {
            resend = 1;                 /* the other has come: say my ready state again, so that it knows it */
            note_w = -1;
        }
        rev++;
        break;
    case NET_NEWS_READY:
        ready_of[seat] = value == 1;
        rev++;
        break;
    case NET_NEWS_GONE:
        here[seat] = 0;
        ready_of[seat] = 0;
        note_w = seat == mine ? W_TG_LOST : W_TG_GONE;
        rev++;
        break;
    case NET_NEWS_BACK:
        here[seat] = 1;
        note_w = W_TG_BACK_AGAIN;
        rev++;
        break;
    case NET_NEWS_CLOSED:
        note_w = W_TG_CLOSED_SEAT;
        rev++;
        break;
    case NET_NEWS_GAVE_UP:
        note_w = W_TG_GAVE_UP;
        rev++;
        break;
    case NET_NEWS_REFUSED:
        if (value == 15 || value == 17) {           /* soft: the war cannot start now, or the seat is not silent long enough: the line stays */
            note_w = refusal_word((int)value);
            rev++;
            if (value == 15) begun = start_asked = 0;    /* the war did not begin: Start can be pressed again */
            break;
        }
        /* 22 (the line reads too slowly) and 24 (it was silent: a computer that slept) end the line, not the room or its war: the relay
         * closes it, and this seat comes back as after any lost line */
        if (seated && (value == 22 || value == 24)) break;
        /* a room that is not there any more when its seat comes back: it is over (no code was typed) */
        finish_word(seated && value == 4 ? W_TG_OVER_OTHER : refusal_word((int)value), refused_why);
        break;
    case NET_NEWS_ROOM_OVER:
        finish_word(over_word((int)value), "");
        break;
    case NET_NEWS_NOT_SAME:
        finish_word(W_TG_NOT_SAME, "the sums differ");
        break;
    case NET_NEWS_STARTED:
        state = MEET_WAR;
        news_n = 0;                     /* what happened in the room is not told in the war */
        catching = 0;
        t0 = meet_clock();              /* step 0 is due now */
        note_w = -1;
        rev++;
        break;
    case NET_NEWS_CAUGHT_UP:
        printf("BACK\n");
        fflush(stdout);
        catching = 1;
        lost_set = 0;                   /* the outage is over: the next one starts its five minutes again */
        tries = 0;
        note_w = -1;
        rev++;
        break;
    case NET_NEWS_SPEED:
        rebase();
        break;
    case NET_NEWS_BAD_MESSAGE:
        note_w = W_TG_BAD_MESSAGE;
        rev++;
        break;
    default:
        break;
    }
}

/* the room's state for the pages (pc/game.c) */
int meet_rev(void) { return rev; }

/* the war's screen: the next engine news, one at a time; 0 when none is waiting */
int meet_news_next(nox_u8 *news, nox_u8 *seat, nox_u16 *value) {
    int i;
    if (news_n == 0) return 0;
    *news = news_q[0].news, *seat = news_q[0].seat, *value = news_q[0].value;
    for (i = 1; i < news_n; i++) news_q[i - 1] = news_q[i];
    news_n--;
    return 1;
}
/* the war's wait: milliseconds the war has stood still for the line (0: it goes on); the other seat's closing as the relay said it */
net_u32 meet_waited(void) { return state == MEET_WAR && mn ? net_waited(mn, meet_clock()) : 0; }
int meet_closed(int s) { return s >= 0 && s < 2 && closed_of[s]; }
/* the computer takes over the other seat: asks the relay; 0: not silent for long enough yet (the page asks again) */
int meet_close_seat(int s) { return state == MEET_WAR && mn && net_close_seat(mn, (nox_u8)s, meet_clock()); }
/* the steps that can be run at once after coming back (the page's "coming back: n steps to go") */
int meet_behind(void) { return state == MEET_WAR && mn ? net_behind(mn) : 0; }
/* this seat's number in the war */
int meet_my_seat(void) { return mn && seated ? net_me(mn) : 0; }
int meet_seated(void) { return seated; }
int meet_seat(void) { return seated ? net_me(mn) : -1; }
int meet_here(int s) { return s >= 0 && s < 2 && here[s]; }
int meet_readied(int s) { return s >= 0 && s < 2 && ready_of[s]; }
int meet_note(void) { return note_w; }
int meet_why(void) { return why_w; }
int meet_lost(void) { return phase == PH_RETRY || (phase == PH_OPENING && seated); }
int meet_start_failed(void) { return note_w == W_TG_START_FAILED; }
int meet_both_ready(void) { return seated && here[1] && ready_of[0] && ready_of[1] && phase == PH_LIVE; }
const char *meet_code(void) { return seated ? code_txt : ""; }
void meet_hold(int on) { hold = on != 0; }
/* the page's ready state: the relay says it to both seats; this one shows it when the relay does */
void meet_ready_set(int yes) {
    if (!seated || phase != PH_LIVE || !mn) return;
    net_ready(mn, yes ? 1 : 0);
    my_ready = yes ? 1 : 0;
}
/* the page's Start: seat 0 begins the war at the next picture, when both are ready (the engine says no before) */
void meet_start_asked(void) {
    start_asked = 1;
    note_w = -1;
    rev++;
}
/* the war the room has chosen: war NET_WAR_DUEL or NET_WAR_SHARED, the map, the two sides, the computer's level. Seat 0 keeps slot 0; the
 * second seat is on slot 1, or on slot 0 with both seats in a war with the computer (as web/glue.c). */
void meet_set_war(nox_u8 war, nox_u8 map, nox_u8 side0, nox_u8 side1, nox_u8 level) {
    start.war = war;
    start.map = map;
    start.side[0] = side0;
    start.side[1] = side1;
    start.slot[0] = 0;
    start.slot[1] = war == NET_WAR_SHARED ? 0 : 1;
    start.level = level;
}

/* the words of the head's command line: meet_open starts the line for the room made or joined */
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
    if (want_shared) {                  /* both seats on slot 0; the computer keeps slot 1 at level 1 (as web/room.mjs starts it) */
        start.war = NET_WAR_SHARED;
        start.slot[1] = 0;
        start.level = 1;
    }
    start.front = NET_NOBODY;
    start.sums = 10;
    start.bits = automatic || trace_test ? 0 : 1;   /* the draw decides who begins where, as on the page; a test's script knows its places */
    state = MEET_ROOM;
    phase = PH_IDLE;
    seated = ready_sent = begun = back = catching = lost_set = tries = fails = 0;
    start_asked = hold = stood = 0;
    news_n = closed_of[0] = closed_of[1] = 0;            /* nothing of the war before this one is told in it */
    here[0] = here[1] = ready_of[0] = ready_of[1] = resend = my_ready = 0;
    code_txt[0] = 0;
    why_w = note_w = -1;
    out_n = 0;
    out_long = 0;
    why[0] = 0;
    refused_why[0] = 0;
    rev++;
    now = meet_clock();
    /* no wire_close here: the wire's lock is made by wire_open, so the first call must be that one */
    if (!wire_open(want_url)) {
        finish_word(line_word(wire_reason()), wire_reason());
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
            rev++;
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

void meet_trace_set(int on) {
    trace_test = trace = on != 0;
}

void meet_trace_sum(net_u32 step, net_u32 sum) {
    if (trace && step % 10 == 0) {
        printf("T %lu %08lx\n", (unsigned long)step, (unsigned long)sum);
        fflush(stdout);
    }
}
