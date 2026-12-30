/* One seat of a war over the real wire (pc/wire*.c) and the real relay: the engine (net/net.c) with the fake war of net/test/peer.c, and
 * the wire for its messages. Two of these play a war through the relay: pc/test/wire/run.mjs ("war") starts seat 0 with "make",
 * reads its room code from its output, starts seat 1 with "join CODE", and compares the sums the two print step by step.
 *
 *   wire_war make URL SEED STEPS          prints "CODE xxxxxx", then "T step sum" for every step, then "END steps sum"
 *   wire_war join URL CODE SEED STEPS     the same for the other seat
 *
 * The random orders come from SEED. Any news that stops the war (not the same, refused, bad message, room over) or a line that is
 * lost prints "FAIL why" and exits 1. The engine is given the time in milliseconds from this program's clock. C89, built with
 * net.c, report.c and core/link.c (form part) by the driver. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#include "../../../net/net.h"
#include "../../wire.h"

#define FP 0x4E4F5831u          /* the fingerprint of the rules: both seats agree on it */
#define PACE 10                 /* steps a second */
#define STEP_MS 100
#define IDLE_MS 200             /* pings and bundles in time, twice a second */
#define LINGER_MS 1500          /* after its last step a seat stays on the line, so the other gets its last bundles */
#define TIMEOUT_MS 180000

static struct net pn;
static net_u32 hash = 2166136261u;
static net_u32 rng = 1u;
static net_u32 now_v = 0;       /* the time of this pass through the loop */
static net_u32 due = 0;         /* the time the next step is due */
static net_u32 target = 0;
static int started = 0;
static int welcomed = 0;
static int bad = 0;             /* a news that stops the war: its text is in bad_why */
static char bad_why[96];

static net_u32 clock_ms(void) {
#ifdef _WIN32
    return (net_u32)GetTickCount();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (net_u32)((unsigned long)t.tv_sec * 1000ul + (unsigned long)t.tv_nsec / 1000000ul);
#endif
}

static net_u32 next_rand(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static net_u32 mix(net_u32 h, net_u32 v) {
    return (h ^ v) * 16777619u;
}

/* ---- the fake war (as net/test/peer.c has it) ---- */
static void w_start(void *who, const struct net_start *s) {
    (void)who;
    hash = mix(mix(2166136261u, s->seed), s->draw);
    started = 1;
    due = now_v + STEP_MS;
}

static nox_u8 w_order(void *who, nox_u8 slot, const struct link_order *o) {
    nox_u8 i;
    (void)who;
    hash = mix(hash, slot);
    hash = mix(hash, o->code);
    for (i = 0; i < LINK_MASK; i++) hash = mix(hash, o->mask[i]);
    hash = mix(mix(hash, o->what), mix(o->kind, mix(o->x, o->y)));
    return 0;
}

static void w_tick(void *who) {
    (void)who;
    hash = mix(hash, 0x7431u);
    printf("T %lu %08lx\n", (unsigned long)net_steps(&pn), (unsigned long)hash);
}

static net_u32 w_sum(void *who) {
    (void)who;
    return hash;
}

static nox_u8 w_over(void *who) {
    (void)who;
    return 0;
}

static void w_lost(void *who, nox_u8 slot) {
    (void)who;
    hash = mix(hash, 0x4C6Fu + slot);
}

static void w_computer(void *who, nox_u8 slot, nox_u8 level) {
    (void)who;
    hash = mix(hash, 0x4343u + slot * 3u + level);
}

/* the engine's messages go to the relay on the wire; a full queue is waited out (this program has nothing else to do) */
static void w_send(void *who, const nox_u8 *m, nox_u16 n) {
    net_u32 until = clock_ms() + 20000;
    (void)who;
    while (!wire_send(m, n)) {
        if (wire_state() != WIRE_OPEN || clock_ms() > until) {
            bad = 1;
            strcpy(bad_why, "the line was lost while sending");
            return;
        }
        wire_sleep_ms(1);
    }
}

static void w_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    int i;
    (void)who;
    (void)seat;
    (void)value;
    if (news == NET_NEWS_WELCOME) {
        const nox_u8 *code = net_code(&pn);
        printf("CODE ");
        for (i = 0; i < 6; i++) putchar(code[i]);
        printf("\n");
        fflush(stdout);
        welcomed = 1;
    } else if (news == NET_NEWS_REFUSED || news == NET_NEWS_NOT_SAME || news == NET_NEWS_BAD_MESSAGE || news == NET_NEWS_ROOM_OVER) {
        bad = 1;
        sprintf(bad_why, "the war stopped: news %d, value %d", (int)news, (int)value);
    }
}

static const struct net_war war = { w_start, w_order, w_tick, w_sum, w_over, w_lost, w_computer, w_send, 0, w_tell, 0 };

static void random_order(void) {
    struct link_order o;
    nox_u8 i;
    memset(&o, 0, sizeof o);
    o.code = LINK_MOVE;
    for (i = 0; i < LINK_MASK; i++) o.mask[i] = (nox_u8)next_rand();
    o.mask[0] &= 0x0F;                  /* a few of the first units: the fake war does not care which */
    o.x = (nox_u8)(1 + next_rand() % 30);
    o.y = (nox_u8)(1 + next_rand() % 30);
    net_order(&pn, &o);
}

static int fail(const char *why) {
    printf("FAIL %s\n", why);
    fflush(stdout);
    wire_close();
    return 1;
}

int main(int argc, char **argv) {
    struct net_hello h;
    struct net_start s;
    nox_u8 buf[WIRE_MESSAGE_MAX];
    int make, begun = 0, ready_sent = 0, ended = 0;
    net_u32 t0, idle_at = 0, linger_until = 0;
    unsigned long seed, steps;
    nox_u16 n;

    if (argc < 5) {
        printf("usage: wire_war make URL SEED STEPS | join URL CODE SEED STEPS\n");
        return 2;
    }
    make = strcmp(argv[1], "make") == 0;
    if (!make && (strcmp(argv[1], "join") != 0 || argc < 6 || strlen(argv[3]) != 6)) {
        printf("usage: wire_war make URL SEED STEPS | join URL CODE SEED STEPS\n");
        return 2;
    }
    seed = strtoul(make ? argv[3] : argv[4], 0, 10);
    steps = strtoul(make ? argv[4] : argv[5], 0, 10);
    target = (net_u32)steps;
    rng = (net_u32)seed * 2654435761u + 1u;

    if (!wire_open(argv[2])) return fail(wire_reason());
    t0 = clock_ms();
    while (wire_state() == WIRE_OPENING) {
        if (clock_ms() - t0 > 20000) return fail("the line did not open in 20 s");
        wire_wait(20);
    }
    if (wire_state() != WIRE_OPEN) return fail(wire_reason());

    memset(&pn, 0, sizeof pn);
    memset(&h, 0, sizeof h);
    h.fingerprint = FP;
    h.mode = make ? NET_MAKE : NET_JOIN;
    if (!make) memcpy(h.code, argv[3], 6);
    h.machine = 2;                      /* pc */
    h.language = 0;
    h.pace = PACE;
    now_v = clock_ms() - t0;
    net_meet(&pn, &war, 0, &h, now_v);

    for (;;) {
        now_v = clock_ms() - t0;
        if (now_v > TIMEOUT_MS) return fail("the war took too long");
        if (wire_state() == WIRE_LOST) return fail(wire_reason());
        if (bad) return fail(bad_why);
        /* what came from the relay goes to the engine, every whole message */
        while ((n = wire_take(buf, WIRE_MESSAGE_MAX)) != 0) net_message(&pn, buf, n, now_v);
        if (bad) return fail(bad_why);
        if (welcomed && !ready_sent) {
            net_ready(&pn, 1);
            ready_sent = 1;
        }
        /* seat 0 begins once both are ready; the relay draws the seed and the draw */
        if (make && !begun && ready_sent) {
            memset(&s, 0, sizeof s);
            s.flags = 1;                /* the relay draws seed and draw */
            s.pace = PACE;
            s.war = NET_WAR_DUEL;
            s.side[0] = 0;
            s.side[1] = 1;
            s.slot[0] = 0;
            s.slot[1] = 1;
            s.level = 0;
            s.front = NET_NOBODY;
            s.sums = 10;
            s.bits = 0;
            if (net_begin(&pn, &s)) begun = 1;
        }
        if (started && net_steps(&pn) < target && now_v >= due) {
            if (next_rand() % 3 == 0) random_order();
            if (net_step(&pn, now_v) == NET_STOPPED) return fail("the engine stopped the war");
            due = now_v + STEP_MS;
            if (due < now_v) due = now_v;
        }
        if (now_v >= idle_at) {
            net_idle(&pn, now_v);
            idle_at = now_v + IDLE_MS;
        }
        if (!ended && net_steps(&pn) >= target) {
            printf("END %lu %08lx\n", (unsigned long)net_steps(&pn), (unsigned long)hash);
            fflush(stdout);
            ended = 1;
            linger_until = now_v + LINGER_MS;
        }
        if (ended && now_v >= linger_until) break;
        wire_wait(10);
    }
    wire_close();
    return 0;
}
