/* One engine of a war, for net/test/relay_two.mjs: the engine (net.c) with a fake war, as sim.c has it. The state is a hash of
 * the orders carried out and of the ticks, so two engines that ran the same war have the same hash at every step.
 * It talks on stdin and stdout only, in frames: type (1 byte), length (2 bytes, low byte first), body. The driver gives the
 * time in milliseconds with every command; this program reads no clock. The random orders come from the seed on the command
 * line. Built with net.c, report.c and the form part of core/link.c by run.py. C89. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "../net.h"

#define FP 0x4E4F5831u          /* the fingerprint of the rules: the driver's peers agree on it */
#define PACE 10

static struct net pn;           /* the engine */
static net_u32 hash;            /* the fake war's state */
static net_u32 rng;

static net_u32 next_rand(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static net_u32 mix(net_u32 h, net_u32 v) {
    return (h ^ v) * 16777619u;
}

static void out_frame(nox_u8 type, const nox_u8 *body, nox_u16 n) {
    nox_u8 head[3];
    head[0] = type;
    head[1] = (nox_u8)(n & 0xFF);
    head[2] = (nox_u8)((n >> 8) & 0xFF);
    fwrite(head, 1, 3, stdout);
    if (n) fwrite(body, 1, n, stdout);
    fflush(stdout);
}

static void out_u32(nox_u8 *p, net_u32 v) {
    p[0] = (nox_u8)(v & 0xFF);
    p[1] = (nox_u8)((v >> 8) & 0xFF);
    p[2] = (nox_u8)((v >> 16) & 0xFF);
    p[3] = (nox_u8)((v >> 24) & 0xFF);
}

static net_u32 in_u32(const nox_u8 *p) {
    return (net_u32)p[0] | ((net_u32)p[1] << 8) | ((net_u32)p[2] << 16) | ((net_u32)p[3] << 24);
}

/* ---- the fake war ---- */
static void w_start(void *who, const struct net_start *s) {
    (void)who;
    hash = mix(mix(2166136261u, s->seed), s->draw);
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
    nox_u8 b[8];
    (void)who;
    hash = mix(hash, 0x7431u);
    out_u32(b, net_steps(&pn));         /* the step that is run now */
    out_u32(b + 4, hash);
    out_frame('t', b, 8);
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

static void w_send(void *who, const nox_u8 *m, nox_u16 n) {
    (void)who;
    out_frame('s', m, n);
}

static void w_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    nox_u8 b[24];
    (void)who;
    if (news == NET_NEWS_WELCOME) {
        /* the room's code and this seat's secret: the driver needs them to come back */
        memcpy(b, net_code(&pn), 6);
        memcpy(b + 6, net_secret(&pn), 16);
        out_frame('w', b, 22);
        return;
    }
    b[0] = news;
    b[1] = seat;
    b[2] = (nox_u8)(value & 0xFF);
    b[3] = (nox_u8)(value >> 8);
    out_frame('e', b, 4);
}

static const struct net_war war = { w_start, w_order, w_tick, w_sum, w_over, w_lost, w_computer, w_send, 0, w_tell, 0 };

/* ---- the commands ---- */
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

static void ack(nox_u8 cmd, nox_u8 result) {
    nox_u8 b[2];
    b[0] = cmd;
    b[1] = result;
    out_frame('k', b, 2);
}

static void command(nox_u8 type, const nox_u8 *b, nox_u16 n) {
    switch (type) {
    case 'H': {                         /* mode 1 make, 2 join, 3 come back; code 6; secret 16; now 4 */
        struct net_hello h;
        if (n != 27) return;
        memset(&h, 0, sizeof h);
        h.fingerprint = FP;
        h.mode = b[0];
        memcpy(h.code, b + 1, 6);
        memcpy(h.secret, b + 7, 16);
        h.machine = 2;                  /* pc */
        h.language = 0;
        h.pace = PACE;
        net_meet(&pn, &war, 0, &h, in_u32(b + 23));
        ack('H', 1);
        return;
    }
    case 'm':                           /* now 4, then a whole message from the relay */
        if (n < 5) return;
        net_message(&pn, b + 4, (nox_u16)(n - 4), in_u32(b));
        return;
    case 'R':
        net_ready(&pn, b[0]);
        return;
    case 'B': {                         /* the start, from seat 0 */
        struct net_start st;
        nox_u8 r = 0;
        if (n != NET_START_BYTES) return;
        if (net_start_read(b, n, &st)) r = net_begin(&pn, &st);
        ack('B', r);
        return;
    }
    case 'S': {                         /* now 4, one in order: 1 to give an order first; a step is run if it is due */
        nox_u8 r;
        nox_u8 rb[5];
        if (n != 5) return;
        if (b[4]) random_order();
        r = (nox_u8)net_step(&pn, in_u32(b));
        rb[0] = r;
        out_u32(rb + 1, net_steps(&pn));
        out_frame('r', rb, 5);
        return;
    }
    case 'L':                           /* now 4: the line is gone */
        net_line_lost(&pn, in_u32(b));
        return;
    case 'I':                           /* now 4: pings, and my bundles up to the lead */
        net_idle(&pn, in_u32(b));
        return;
    case 'C': {                         /* seat 1, now 4: ask the relay to close it */
        nox_u8 r;
        if (n != 5) return;
        r = net_close_seat(&pn, b[0], in_u32(b + 1));
        ack('C', r);
        return;
    }
    case 'V': {                         /* slot 1, level 1: the computer takes the slot */
        struct link_order o;
        nox_u8 r;
        memset(&o, 0, sizeof o);
        o.code = LINK_COMPUTER;
        o.what = b[0];
        o.kind = b[1];
        r = net_order(&pn, &o);
        ack('V', r);
        return;
    }
    case 'Q':
        exit(0);
    default:
        return;
    }
}

static int read_exact(nox_u8 *p, size_t n) {
    size_t got = 0;
    while (got < n) {
        size_t k = fread(p + got, 1, n - got, stdin);
        if (k == 0) return 0;
        got += k;
    }
    return 1;
}

int main(int argc, char **argv) {
    static nox_u8 body[20 * 1024];      /* a relay message is at most 16 KB (a journal piece) and 512 bytes for the rest */
    nox_u8 head[3];
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    rng = argc > 1 ? (net_u32)strtoul(argv[1], 0, 10) * 2654435761u + 1u : 1u;
    memset(&pn, 0, sizeof pn);
    for (;;) {
        nox_u16 n;
        if (!read_exact(head, 3)) return 0;
        n = (nox_u16)(head[1] | (head[2] << 8));
        if (n > sizeof body) return 2;      /* not a frame of this program: stop */
        if (n && !read_exact(body, n)) return 0;
        command(head[0], body, n);
    }
}
