/* The engine of a war: steps, bundles, the lead, waiting, leaving, coming back, sums and the journal.
 * The plan is docs/MULTIPLAYER.md; the agreement is net.h. C89: no library, no clock, no memory asked for.
 * Every number that is more than one byte is stored low byte first, by hand, so no alignment is needed (the Amiga). */
#include "net.h"

/* states of a seat's war */
#define NET_S_NONE 0
#define NET_S_ROOM 1            /* in the room, waiting for the start */
#define NET_S_BACK 2            /* came back: the journal is being run through */
#define NET_S_WAR 3
#define NET_S_LOST 4            /* the line is gone: come back with net_meet */
#define NET_S_STOPPED 5         /* over: refused, room over, not the same, or left */

/* the bytes of more[] that net.c keeps for itself */
#define MORE_SENT 0             /* 4 bytes: next step of mine that is not yet on the wire */
#define MORE_HEARD 4            /* 4 bytes for each seat: the time of its last bundle */
#define MORE_GAVE 12            /* bit per seat: gave up in this step */
#define MORE_STARTED 13         /* 1: the start has been run through */
#define MORE_FILM 14            /* 1: a film: no line, no waiting, no records kept */
#define MORE_FILM_STEPS 16      /* 4 bytes: a film: the steps the war ran, from the report's progress */
#define MORE_FILM_KNOWN 20      /* 1: the steps of the film are known */
#define MORE_DEBT 90            /* 2 bytes: the waits not paid back yet, milliseconds */
#define MORE_CALM 92            /* 4 bytes: the calm time that is asked for now */
#define MORE_LOWERED 96         /* 4 bytes: when my lead last went down; 0: never */
#define MORE_RAISED 100         /* 4 bytes: when it last went up; 0: never */
#define MORE_FLAGS 24           /* NET_RING bytes: for my bundle in each ring place, its flags (bit 0 waited, bit 1 a sum, bits 2-3 which sum) */

/* the times, in milliseconds (the plan) */
/* The lead (docs/MULTIPLAYER.md, "The lead"). A wait is a debt; each step that comes in time pays a little of it back. When the
 * debt is too large both leads go one up. After a calm time my lead goes one down; if that was wrong (a raise soon after), the
 * next calm time must be twice as long, so a line that needs its lead is not tried again and again. */
#ifndef LEAD_DEBT_MS
#define LEAD_DEBT_MS 60         /* waits of this many milliseconds together raise both leads */
#endif
#ifndef LEAD_PAY_MS
#define LEAD_PAY_MS 2           /* what a step in time pays back */
#endif
#ifndef LEAD_CALM_MS
#define LEAD_CALM_MS 3000       /* the first calm time, and the longest */
#endif
#ifndef LEAD_CALM_MOST
#define LEAD_CALM_MOST 48000
#endif
#define LEAD_WRONG_MS 15000     /* a raise this soon after going down says that going down was wrong */
#define LEAD_ONCE_MS 500        /* a raise is not followed by another before the first can have worked: there and back on a long line */
#define PING_MS 2000            /* a ping when nothing else went out */
#define SILENT_CLOSE_MS 10000   /* a seat may be closed after this long without a bundle */
/* A step of a seat that comes back is known for sure when the newest record seen is this many steps later:
 * a seat never sends a bundle more than NET_LEAD_FAST steps ahead of what it has run, so 2 * NET_LEAD_FAST is safe. */
#define LEAD_SURE (2 * NET_LEAD_FAST)
/* The most steps a war has: the relay ends a war after three hours (relay/limits.js), 20 steps a second is 216000. A step or a
 * progress beyond this is a wrong journal or a broken bundle: a replay that ran a few hundred million steps would hang. */
#define NET_STEPS_MAX 262144UL

/* ---- bytes, low byte first ---- */
static void put16(nox_u8 *p, nox_u16 v) {
    p[0] = (nox_u8)(v & 0xFF);
    p[1] = (nox_u8)((v >> 8) & 0xFF);
}

static void put32(nox_u8 *p, net_u32 v) {
    int i;
    for (i = 0; i < 4; i++) {
        p[i] = (nox_u8)(v & 0xFF);
        v >>= 8;
    }
}

static nox_u16 get16(const nox_u8 *p) {
    return (nox_u16)(p[0] | (p[1] << 8));
}

static net_u32 get32(const nox_u8 *p) {
    return (net_u32)p[0] | ((net_u32)p[1] << 8) | ((net_u32)p[2] << 16) | ((net_u32)p[3] << 24);
}

static void copy_bytes(nox_u8 *d, const nox_u8 *s, net_u32 len) {
    net_u32 i;
    for (i = 0; i < len; i++) d[i] = s[i];   /* forward: also right when d is before s in one buffer */
}

static void clear_bytes(nox_u8 *d, net_u32 len) {
    net_u32 i;
    for (i = 0; i < len; i++) d[i] = 0;
}

/* ---- the program's functions, when there are any ---- */
static void tell(struct net *n, nox_u8 news, nox_u8 seat, nox_u16 value) {
    if (n->war->tell) n->war->tell(n->who, news, seat, value);
}

static void send_msg(struct net *n, const nox_u8 *m, nox_u16 len) {
    if (n->war->send) n->war->send(n->who, m, len);
}

/* The journal of a war. A film does not keep one: it is the journal. */
static void keep(struct net *n, const nox_u8 *r, nox_u16 len) {
    if (n->more[MORE_FILM]) return;
    if (n->war->keep) n->war->keep(n->who, r, len);
}

static nox_u8 is_over(struct net *n) {
    return n->war->over(n->who) ? 1 : 0;
}

/* ---- the start ---- */
nox_u16 net_start_write(nox_u8 *p, const struct net_start *s) {
    p[0] = s->flags;
    put16(p + 1, s->seed);
    put32(p + 3, s->draw);
    p[7] = s->pace;
    p[8] = s->war;
    p[9] = s->map;
    p[10] = s->side[0];
    p[11] = s->side[1];
    p[12] = s->slot[0];
    p[13] = s->slot[1];
    p[14] = s->level;
    p[15] = s->front;
    p[16] = s->sums;
    p[17] = s->bits;
    return NET_START_BYTES;
}

/* 1: the bytes are a start this engine can run. Only the values are looked at, the rest of the bytes are not read. */
nox_u8 net_start_read(const nox_u8 *p, nox_u16 n, struct net_start *s) {
    if (n < NET_START_BYTES) return 0;
    s->flags = p[0];
    s->seed = get16(p + 1);
    s->draw = get32(p + 3);
    s->pace = p[7];
    s->war = p[8];
    s->map = p[9];
    s->side[0] = p[10];
    s->side[1] = p[11];
    s->slot[0] = p[12];
    s->slot[1] = p[13];
    s->level = p[14];
    s->front = p[15];
    s->sums = p[16];
    s->bits = p[17];
    if (s->pace != 10 && s->pace != 20) return 0;
    if (s->war > NET_WAR_MISSION_ALONE) return 0;
    if (s->sums != 10 && s->sums != 50) return 0;
    if (s->slot[0] > 1 || (s->slot[1] > 1 && s->slot[1] != NET_NOBODY)) return 0;
    if (s->level > 2) return 0;
    if (s->front != NET_NOBODY && s->front > 43) return 0;
    if (s->bits > 1 || s->flags > 1) return 0;
    return 1;
}

/* The draw becomes the places: the first row of the night, and the sides and slots turned round by a draw. The corners first: the
 * rows 17 to 40 (the north-west base is reached first), or the other 20 (41 to 43 and 0 to 16: the south-east base first). Then one
 * row of those. The bit 31 of the draw turns the places round when bit 0 of bits asks for it, and only when the two seats have slots
 * of their own: on a shared side (or alone) the second side is the computer's, and turning would give the players the wrong one. */
void net_start_draw(struct net_start *s) {
    net_u32 d = s->draw;
    nox_u8 t;
    if (s->bits & 1) {
        if ((d & 0x80000000UL) && s->slot[0] != s->slot[1] && s->slot[1] != NET_NOBODY) {
            t = s->side[0]; s->side[0] = s->side[1]; s->side[1] = t;
            t = s->slot[0]; s->slot[0] = s->slot[1]; s->slot[1] = t;
        }
        s->bits = (nox_u8)(s->bits & ~1);
    }
    if (s->front == NET_NOBODY) {
        if (d & 1) {
            s->front = (nox_u8)(17 + (d >> 1) % 24);
        } else {
            nox_u8 i = (nox_u8)((d >> 1) % 20);
            s->front = (nox_u8)(i < 3 ? 41 + i : i - 3);
        }
    }
}

/* ---- the state of the seats ---- */
static void reset_all(struct net *n) {
    clear_bytes((nox_u8 *)n, (net_u32)sizeof(struct net));
}

static void reset_seats(struct net *n) {
    nox_u8 x;
    for (x = 0; x < NET_SEATS; x++) {
        struct net_seat *s = &n->seat[x];
        s->here = 0;
        s->ready = 0;
        s->closed = 0;
        s->gave_up = 0;
        s->draw = 0;
        s->next = 0;
        s->last_step = 0;
    }
}

/* The slot of a seat. The seats that do not exist (alone: seat 1) have no slot. */
static nox_u8 slot_of(const struct net *n, nox_u8 x) {
    return n->start.slot[x];
}

/* A closed seat's bundles are empty from its last step on. My own seat is never closed here (the relay refuses it then); in a film no
 * seat is mine, so both can be. */
static int seat_gone(const struct net *n, nox_u8 x, net_u32 s) {
    return (x != n->me || n->more[MORE_FILM]) && n->seat[x].closed && s >= n->seat[x].last_step;
}

/* The bundle of seat x for step s is here (or it is empty for sure). */
static int seat_ready(const struct net *n, nox_u8 x, net_u32 s) {
    if (seat_gone(n, x, s)) return 1;
    return n->seat[x].next > s;
}

static int step_ready(const struct net *n, net_u32 s) {
    nox_u8 x;
    for (x = 0; x < n->seats; x++) {
        if (!seat_ready(n, x, s)) return 0;
    }
    return 1;
}

/* 1: the lead went up (or is at its most); 0: it went up a moment ago, and that has not had time to work */
static int raise_lead(struct net *n, net_u32 now) {
    nox_u8 most = n->speed >= 2 ? NET_LEAD_FAST : NET_LEAD_MOST;
    net_u32 up = get32(n->more + MORE_RAISED);
    net_u32 down = get32(n->more + MORE_LOWERED);
    net_u32 calm = get32(n->more + MORE_CALM);
    if (up && now - up < LEAD_ONCE_MS) return 0;
    if (n->lead < most) n->lead++;
    put32(n->more + MORE_RAISED, now ? now : 1);
    if (down && now - down < LEAD_WRONG_MS) {
        calm *= 2;
        put32(n->more + MORE_CALM, calm > LEAD_CALM_MOST ? LEAD_CALM_MOST : calm);
        put32(n->more + MORE_LOWERED, 0);
    }
    n->last_wait = now;
    return 1;
}

/* the lead's memory, at the start of a war and after coming back */
static void lead_begins(struct net *n, net_u32 now) {
    put16(n->more + MORE_DEBT, 0);
    put32(n->more + MORE_CALM, LEAD_CALM_MS);
    put32(n->more + MORE_LOWERED, 0);
    put32(n->more + MORE_RAISED, 0);
    n->last_wait = now;
}

/* ---- the journal: records kept for reports ---- */
static void keep_start(struct net *n, const struct net_start *pre) {
    nox_u8 rec[4 + NET_START_BYTES];
    rec[0] = NET_REC_START;
    put16(rec + 1, NET_START_BYTES);
    net_start_write(rec + 3, pre);
    keep(n, rec, 3 + NET_START_BYTES);
}

/* The bundle as the journal has it: step, no flags, the orders. */
static void keep_bundle(struct net *n, nox_u8 x, net_u32 s, const nox_u8 *orders, nox_u16 len) {
    nox_u8 rec[NET_ORDERS + 16];
    rec[0] = NET_REC_BUNDLE;
    rec[1] = x;
    put16(rec + 2, (nox_u16)(7 + len));
    put32(rec + 4, s);
    rec[8] = 0;
    put16(rec + 9, len);
    copy_bytes(rec + 11, orders, len);
    keep(n, rec, (nox_u16)(11 + len));
}

static void keep_sum(struct net *n, net_u32 s, net_u32 sum, nox_u8 x) {
    nox_u8 rec[10];
    rec[0] = NET_REC_SUM;
    put32(rec + 1, s);
    put32(rec + 5, sum);
    rec[9] = x;
    keep(n, rec, 10);
}

static void keep_closed(struct net *n, nox_u8 x, net_u32 s) {
    nox_u8 rec[6];
    rec[0] = NET_REC_CLOSED;
    rec[1] = x;
    put32(rec + 2, s);
    keep(n, rec, 6);
}

/* ---- orders ---- */
static int place_ok(nox_u8 v) {
    return v >= 1 && v <= 30;
}

/* The orders of the engine itself (codes 8 to 14). Each is checked here on every machine, like the core's orders. */
static nox_u8 engine_order(struct net *n, nox_u8 x, const struct link_order *o) {
    switch (o->code) {
    case LINK_PAUSE:
        if (o->what > 1) return LINK_NO;
        n->paused = o->what;
        tell(n, NET_NEWS_PAUSE, x, o->what);
        return 0;
    case LINK_SPEED:
        /* seat 0 only; 2 only when the start's pace allows it; alone, 4 (four times) is allowed as well, 3 is not in the plan */
        if (x != 0 || o->what == 0 || o->what > 4 || o->what == 3) return LINK_NO;
        if (n->seats == 2 && (o->what == 4 || (o->what == 2 && n->start.pace < 20))) return LINK_NO;
        n->speed = o->what;
        tell(n, NET_NEWS_SPEED, x, o->what);
        return 0;
    case LINK_GIVE_UP:
        n->seat[x].gave_up = 1;
        n->more[MORE_GAVE] = (nox_u8)(n->more[MORE_GAVE] | (1 << x));
        tell(n, NET_NEWS_GAVE_UP, x, 0);
        return 0;
    case LINK_DRAW:
        /* only in a duel between people: each seat is a slot of its own */
        if (o->what > 1 || n->seats != 2 || n->start.war != NET_WAR_DUEL) return LINK_NO;
        n->seat[x].draw = o->what;
        tell(n, NET_NEWS_DRAW, x, o->what);
        if (n->seat[0].draw && n->seat[1].draw && !is_over(n)) n->war->lost(n->who, NET_NOBODY);
        return 0;
    case LINK_COMPUTER: {
        /* only for a slot whose seats have all gone (closed from its last step on) */
        nox_u8 slot = o->what;
        nox_u8 level = o->kind;
        nox_u8 y;
        int any = 0;
        int all_gone = 1;
        if (slot > 1 || level > 2) return LINK_NO;
        for (y = 0; y < n->seats; y++) {
            if (slot_of(n, y) != slot) continue;
            any = 1;
            if (!seat_gone(n, y, n->step)) all_gone = 0;
        }
        if (!any || !all_gone) return LINK_NO;
        n->war->computer(n->who, slot, level);
        tell(n, NET_NEWS_COMPUTER, x, slot);
        return 0;
    }
    case LINK_LOOK:
        if (!place_ok(o->x) || !place_ok(o->y)) return LINK_NO;
        return 0;
    case LINK_CHOSEN:
        return 0;
    default:
        return LINK_NO;
    }
}

static void do_order(struct net *n, nox_u8 x, const struct link_order *o) {
    nox_u8 answer = LINK_NO;
    if (o->code < LINK_PAUSE) {
        /* the core's own orders: refused alike everywhere when the values are not sane */
        if (link_sane(o)) answer = n->war->order(n->who, slot_of(n, x), o);
    } else {
        answer = engine_order(n, x, o);
    }
    if (n->war->done) n->war->done(n->who, x, o, answer);
}

/* The orders of seat x's bundle for step s, in the order they were given. An order that cannot be read ends the bundle. */
static void run_orders(struct net *n, nox_u8 x, net_u32 s) {
    nox_u16 len;
    nox_u16 at = 0;
    const nox_u8 *p;
    if (n->seat[x].next <= s) return;     /* no bundle: empty */
    len = n->seat[x].len[s % NET_RING];
    p = n->seat[x].orders[s % NET_RING];
    if (!len) return;
    keep_bundle(n, x, s, p, len);
    while (at < len) {
        struct link_order o;
        nox_u8 got = link_read(p + at, (nox_u16)(len - at), &o);
        if (!got) {
            tell(n, NET_NEWS_BAD_MESSAGE, x, 0);
            break;
        }
        at = (nox_u16)(at + got);
        do_order(n, x, &o);
    }
}

/* A slot that has lost is told once: a slot where somebody has given up and nobody is left to fight on (a seat the relay has closed is
 * not left). Both at once is a draw. Looked at in the step of a giving up and in the first step of a closed seat, so it is the same step
 * on every machine and in a film. */
static void settle_gave(struct net *n) {
    nox_u8 g = n->more[MORE_GAVE];
    int has[2];
    int all[2];
    nox_u8 y;
    for (y = 0; y < n->seats && n->seats == 2; y++) {
        if (seat_gone(n, y, n->step) && n->seat[y].last_step == n->step) g = 1;
    }
    if (!g) return;
    n->more[MORE_GAVE] = 0;
    if (is_over(n)) return;
    has[0] = has[1] = 0;
    all[0] = all[1] = 1;
    for (y = 0; y < n->seats; y++) {
        nox_u8 sl = slot_of(n, y);
        if (sl > 1) continue;
        if (n->seat[y].gave_up) has[sl] = 1;
        else if (!seat_gone(n, y, n->step)) all[sl] = 0;
    }
    if (has[0] && all[0] && has[1] && all[1]) n->war->lost(n->who, NET_NOBODY);
    else if (has[0] && all[0]) n->war->lost(n->who, 0);
    else if (has[1] && all[1]) n->war->lost(n->who, 1);
}

static void not_same(struct net *n) {
    n->state = NET_S_STOPPED;
    tell(n, NET_NEWS_NOT_SAME, 0, 0);
}

/* A sum of the other seat for step s: compared with ours when we have it, else kept until we do. */
static void handle_sum(struct net *n, net_u32 s, net_u32 sum) {
    nox_u8 idx;
    net_u32 every = n->start.sums;
    if (!every || s % every) return;
    idx = (nox_u8)((s / every) & 3);
    if (n->sum_have[idx] && n->sum_step[idx] == s) {
        if (n->sum_mine[idx] != sum) not_same(n);
        return;
    }
    n->sum_other_have[idx] = 1;
    n->sum_other_step[idx] = s;
    n->sum_other[idx] = sum;
}

/* One step: the orders of both seats (seat 0 first in even steps), settle the leaving, tick, sums. 0: the war stopped (not the same). */
static int run_step(struct net *n) {
    net_u32 s = n->step;
    nox_u8 first = (nox_u8)(s & 1);       /* 0: seat 0 first; 1: seat 1 first */
    nox_u8 x;
    for (x = 0; x < 2; x++) {
        run_orders(n, (nox_u8)(x ^ first), s);
    }
    settle_gave(n);
    if (!n->paused && !is_over(n)) n->war->tick(n->who);
    if (s % n->start.sums == 0) {
        nox_u8 idx = (nox_u8)((s / n->start.sums) & 3);
        net_u32 sum = n->war->sum(n->who);
        n->sum_have[idx] = 1;
        n->sum_step[idx] = s;
        n->sum_mine[idx] = sum;
        n->sum_to_send = (nox_u8)(n->sum_to_send | (1 << idx));
        keep_sum(n, s, sum, n->me);
        if (n->sum_other_have[idx] && n->sum_other_step[idx] == s) {
            n->sum_other_have[idx] = 0;
            keep_sum(n, s, n->sum_other[idx], (nox_u8)(1 - n->me));
            if (n->sum_other[idx] != sum) {
                n->step = s + 1;
                not_same(n);
                return 0;
            }
        }
    }
    n->step = s + 1;
    return 1;
}

/* ---- our own bundles ---- */

/* Takes the waiting orders that fit in one bundle, whole ones only, into dst; the rest stays in the room. */
static nox_u16 take_orders(struct net *n, nox_u8 *dst) {
    nox_u16 at = 0;
    while (at < n->room_len) {
        struct link_order o;
        nox_u8 got = link_read(n->room + at, (nox_u16)(n->room_len - at), &o);
        if (!got || at + got > NET_ORDERS) break;
        at = (nox_u16)(at + got);
    }
    copy_bytes(dst, n->room, at);
    copy_bytes(n->room, n->room + at, (net_u32)(n->room_len - at));
    n->room_len = (nox_u16)(n->room_len - at);
    return at;
}

/* Builds and sends my bundle for step k (the orders now waiting, and what the flags say). Alone nothing is sent. */
static void close_one(struct net *n, net_u32 k, net_u32 now) {
    nox_u8 idx = (nox_u8)(k % NET_RING);
    nox_u8 buf[NET_MESSAGE];      /* buf[0] is the type (3: bundle), the body follows */
    nox_u8 flags = 0;
    nox_u8 i;
    nox_u16 len;
    nox_u16 at = 6;               /* where the length goes, after the type, step and flags */
    struct net_seat *me = &n->seat[n->me];
    len = take_orders(n, me->orders[idx]);
    me->len[idx] = len;
    me->next = k + 1;
    n->closed_up_to = k + 1;
    if (n->waited) {
        flags = (nox_u8)(flags | 1);
        n->waited = 0;
    }
    for (i = 0; i < 4 && !(flags & 2); i++) {
        if (n->sum_to_send & (1 << i)) {
            flags = (nox_u8)(flags | 2 | (i << 2));   /* the sum's index goes with the flags: resend_mine sends it again */
            n->sum_to_send = (nox_u8)(n->sum_to_send & ~(1 << i));
            put32(buf + 6, n->sum_step[i]);
            put32(buf + 10, n->sum_mine[i]);
            at = 14;
        }
    }
    n->more[MORE_FLAGS + idx] = (nox_u8)(flags & 0x0F);
    buf[0] = 3;
    put32(buf + 1, k);
    buf[5] = (nox_u8)(flags & 3);
    put16(buf + at, len);
    copy_bytes(buf + at + 2, me->orders[idx], len);
    send_msg(n, buf, (nox_u16)(at + 2 + len));
    put32(n->more + MORE_SENT, k + 1);
    put32(n->more + MORE_HEARD + 4 * n->me, now);
    n->last_sent = now;
}

/* Closes my bundles up to step target (they are sent as they close). */
static void close_to(struct net *n, net_u32 target, net_u32 now) {
    while (n->closed_up_to <= target) close_one(n, n->closed_up_to, now);
}

/* After a line comes back: the bundles from step p on are sent again from the ring, with the flags they had (the wait, and a
 * sum with its step and value, while the sum is still in its place of the four). */
static void resend_mine(struct net *n, net_u32 from) {
    net_u32 k;
    nox_u8 buf[NET_MESSAGE];
    for (k = from; k < n->closed_up_to; k++) {
        nox_u8 idx = (nox_u8)(k % NET_RING);
        nox_u8 was = n->more[MORE_FLAGS + idx];
        nox_u8 flags = (nox_u8)(was & 1);
        nox_u8 si = (nox_u8)((was >> 2) & 3);
        nox_u16 len = n->seat[n->me].len[idx];
        nox_u16 at = 6;
        if ((was & 2) && n->sum_have[si] && n->sum_step[si] <= k) {   /* not a later sum that has taken the place since */
            flags = (nox_u8)(flags | 2);
            put32(buf + 6, n->sum_step[si]);
            put32(buf + 10, n->sum_mine[si]);
            at = 14;
        }
        buf[0] = 3;
        put32(buf + 1, k);
        buf[5] = flags;
        put16(buf + at, len);
        copy_bytes(buf + at + 2, n->seat[n->me].orders[idx], len);
        send_msg(n, buf, (nox_u16)(at + 2 + len));
    }
    put32(n->more + MORE_SENT, n->closed_up_to);
}

/* ---- bundles of the other seat ---- */

/* Clears the ring for the steps from..to-1 that have no record: they are empty (the journal has no record for them). */
static void clear_gap(struct net *n, nox_u8 x, net_u32 from, net_u32 to) {
    net_u32 k;
    if (to - from > NET_RING) from = to - NET_RING;
    for (k = from; k < to; k++) n->seat[x].len[k % NET_RING] = 0;
}

/* The bytes of a bundle's orders that are read when it carries more than NET_ORDERS: the whole orders at its start that fit
 * in NET_ORDERS. Every machine reads the same bundle the same way, so they agree; the rest is dropped and reported. A bundle
 * longer than that is not sent by this engine, so this is for a broken or a cheating seat: its sums then differ and the war stops. */
static nox_u16 whole_orders(const nox_u8 *p, nox_u16 n) {
    nox_u16 at = 0;
    while (at < n) {
        struct link_order o;
        nox_u8 got = link_read(p + at, (nox_u16)(n - at), &o);
        if (!got || at + got > NET_ORDERS) break;
        at = (nox_u16)(at + got);
    }
    return at;
}

/* A bundle as it is on the wire (also in the journal). 1: taken, or late and dropped; 0: broken, dropped. */
static nox_u8 ingest_bundle(struct net *n, nox_u8 x, const nox_u8 *b, nox_u16 len, nox_u8 journal, net_u32 now) {
    net_u32 step;
    net_u32 sstep = 0;
    net_u32 sum = 0;
    nox_u8 flags;
    nox_u16 p = 5;
    nox_u16 olen;
    net_u32 nx;
    nox_u8 idx;
    nox_u8 too_long;
    if (len < 7) return 0;
    flags = b[4];
    if (flags & 0xFC) return 0;
    if (flags & 2) {
        if (len < 13) return 0;
        sstep = get32(b + 5);
        sum = get32(b + 9);
        p = 13;
    }
    if (len < p + 2) return 0;
    olen = get16(b + p);
    p = (nox_u16)(p + 2);
    if ((net_u32)len != (net_u32)p + olen) return 0;
    too_long = olen > NET_ORDERS;
    if (too_long) olen = whole_orders(b + p, olen);   /* the same rule on every machine: see whole_orders */
    step = get32(b);
    if (step >= NET_STEPS_MAX) return 0;
    if (n->seat[x].closed) return 1;          /* after its last step: nothing comes from a closed seat */
    nx = n->seat[x].next;
    if (step < nx) return 1;                  /* late or doubled */
    if (step > nx) {
        if (!journal) return 0;               /* the relay sends in order: a gap on a line is not ours */
        clear_gap(n, x, nx, step);
    }
    idx = (nox_u8)(step % NET_RING);
    n->seat[x].len[idx] = olen;
    copy_bytes(n->seat[x].orders[idx], b + p, olen);
    n->seat[x].next = step + 1;
    if (too_long) tell(n, NET_NEWS_BAD_MESSAGE, x, 132);   /* read up to NET_ORDERS, the rest is dropped and said */
    if (!journal) {
        put32(n->more + MORE_HEARD + 4 * x, now);
        if (flags & 1) raise_lead(n, now);    /* the other waited: both leads go up */
    }
    if ((flags & 2) && x != n->me) handle_sum(n, sstep, sum);
    return 1;
}

/* Runs the steps that are sure: each seat's step is in, or the step is so far behind the newest record (journal only). */
static int sure(struct net *n, net_u32 s) {
    net_u32 mx = 0;
    nox_u8 x;
    for (x = 0; x < n->seats; x++) {
        if (n->seat[x].next > mx) mx = n->seat[x].next;
    }
    for (x = 0; x < n->seats; x++) {
        if (seat_gone(n, x, s) || n->seat[x].next > s) continue;
        if (s + LEAD_SURE < mx) continue;     /* a record of x for s would be before the newest one, so it is not there */
        return 0;
    }
    return 1;
}

/* Journal: runs the steps that are sure. A war that has stopped (the sums differ) stays stopped. */
static void catch_up(struct net *n) {
    while (n->state == NET_S_BACK && sure(n, n->step)) {
        if (!run_step(n)) return;
    }
}

/* ---- starting a war ---- */
static void begin_war(struct net *n, const struct net_start *st, net_u32 now, nox_u8 to) {
    struct net_start drawn = *st;
    nox_u8 x;
    keep_start(n, st);
    net_start_draw(&drawn);
    n->start = drawn;
    n->state = to;
    n->step = 0;
    n->closed_up_to = 0;
    n->lead = n->seats == 2 ? NET_LEAD_FIRST : 0;
    n->waited = 0;
    n->waiting = 0;
    n->due_since = 0;
    n->paused = 0;
    n->speed = 1;
    n->sum_to_send = 0;
    n->more[MORE_GAVE] = 0;
    for (x = 0; x < 4; x++) {
        n->sum_have[x] = 0;
        n->sum_other_have[x] = 0;
    }
    for (x = 0; x < NET_SEATS; x++) {
        n->seat[x].closed = 0;
        n->seat[x].gave_up = 0;
        n->seat[x].draw = 0;
        n->seat[x].next = 0;
        n->seat[x].last_step = 0;
        put32(n->more + MORE_HEARD + 4 * x, now);
    }
    if (n->seats == 1) n->seat[1].closed = 1;   /* alone: the other seat does not exist and its bundles are empty */
    lead_begins(n, now);
    n->more[MORE_STARTED] = 1;
    n->war->start(n->who, &n->start);
    tell(n, NET_NEWS_STARTED, 0, 0);
}

/* ---- the public functions ---- */

void net_alone(struct net *n, const struct net_war *war, void *who, const struct net_start *s) {
    struct net_start st = *s;
    reset_all(n);
    n->war = war;
    n->who = who;
    n->seats = 1;
    n->me = 0;
    if (st.sums != 10 && st.sums != 50) st.sums = 10;
    begin_war(n, &st, 0, NET_S_WAR);
}

void net_meet(struct net *n, const struct net_war *war, void *who, const struct net_hello *h, net_u32 now) {
    nox_u8 buf[33];
    nox_u8 i;
    n->war = war;
    n->who = who;
    n->hello = *h;
    n->seats = 2;
    if (h->mode == NET_COME_BACK) {
        n->state = NET_S_BACK;
    } else {
        reset_seats(n);
        n->state = NET_S_ROOM;
        for (i = 0; i < 6; i++) n->room_code[i] = 0;
    }
    buf[0] = 1;                                    /* hello */
    put16(buf + 1, NET_PROTOCOL);
    put32(buf + 3, h->fingerprint);
    buf[7] = h->mode;
    for (i = 0; i < 6; i++) buf[8 + i] = h->code[i];
    for (i = 0; i < 16; i++) buf[14 + i] = h->secret[i];
    buf[30] = h->machine;
    buf[31] = h->language;
    buf[32] = h->pace;
    send_msg(n, buf, 33);
    n->last_sent = now;
}

void net_line_lost(struct net *n, net_u32 now) {
    (void)now;
    n->waiting = 0;
    if (n->state == NET_S_WAR || n->state == NET_S_BACK) n->state = NET_S_LOST;
    else if (n->state == NET_S_ROOM) n->state = NET_S_STOPPED;
}

void net_ready(struct net *n, nox_u8 yes) {
    nox_u8 buf[2];
    if (n->state != NET_S_ROOM) return;
    buf[0] = 4;
    buf[1] = yes ? 1 : 0;
    n->seat[n->me].ready = buf[1];
    send_msg(n, buf, 2);
}

nox_u8 net_begin(struct net *n, const struct net_start *s) {
    nox_u8 buf[1 + NET_START_BYTES];
    if (n->state != NET_S_ROOM || n->me != 0) return 0;
    if (!n->seat[0].here || !n->seat[1].here || !n->seat[0].ready || !n->seat[1].ready) return 0;
    buf[0] = 2;                                    /* start */
    net_start_write(buf + 1, s);
    send_msg(n, buf, (nox_u16)(1 + NET_START_BYTES));
    return 1;
}

void net_leave(struct net *n) {
    nox_u8 b = 5;
    if (n->state == NET_S_ROOM || n->state == NET_S_WAR || n->state == NET_S_BACK || n->state == NET_S_LOST) {
        send_msg(n, &b, 1);
    }
    n->state = NET_S_STOPPED;
}

const nox_u8 *net_code(const struct net *n) {
    return n->room_code;
}

const nox_u8 *net_secret(const struct net *n) {
    return n->room_secret;
}

nox_u8 net_order(struct net *n, const struct link_order *o) {
    nox_u8 tmp[LINK_LONGEST];
    nox_u8 got;
    if (n->state != NET_S_WAR && n->state != NET_S_BACK && n->state != NET_S_LOST) return 0;
    if (o->code >= LINK_CODES) return 0;      /* LINK_LONGEST is the longest order in bytes, not a code */
    if (o->code < LINK_PAUSE && !link_sane(o)) return 0;
    got = link_write(tmp, o);
    if (!got || (nox_u16)(n->room_len + got) > NET_WAITROOM) return 0;
    copy_bytes(n->room + n->room_len, tmp, got);
    n->room_len = (nox_u16)(n->room_len + got);
    return 1;
}

/* a step is about to run: what its wait, or that there was none, says about the lead */
static void lead_step(struct net *n, net_u32 now) {
    net_u32 debt = get16(n->more + MORE_DEBT);
    if (n->waiting) {
        debt += now - n->due_since;
        if (debt > LEAD_DEBT_MS) {
            if (raise_lead(n, now)) n->waited = 1;   /* the next bundle says so: the other raises its lead too */
            debt = 0;
        }
    } else {
        debt = debt > LEAD_PAY_MS ? debt - LEAD_PAY_MS : 0;
    }
    put16(n->more + MORE_DEBT, (nox_u16)debt);
    if (now - n->last_wait >= get32(n->more + MORE_CALM) && n->lead > NET_LEAD_LEAST) {
        n->lead--;
        put32(n->more + MORE_LOWERED, now ? now : 1);
        n->last_wait = now;
    }
}

nox_u8 net_step(struct net *n, net_u32 now) {
    net_u32 s;
    if (n->state == NET_S_BACK || n->state == NET_S_LOST) return NET_WAITING;
    if (n->state != NET_S_WAR) return NET_STOPPED;
    s = n->step;
    close_to(n, s + n->lead, now);          /* my bundles go up to step + lead, before the step is looked at */
    if (!step_ready(n, s)) {
        if (!n->waiting) {
            n->waiting = 1;
            n->due_since = now;
        }
        return NET_WAITING;
    }
    if (n->seats == 2) lead_step(n, now);
    n->waiting = 0;
    if (!run_step(n)) return NET_STOPPED;
    return NET_RAN;
}

/* A ping when nothing else goes out, in a war and in a room that waits: the relay closes a line that is silent for 30 seconds
 * (relay/limits.js IDLE_MS), and a host may wait for its friend for half an hour. */
void net_idle(struct net *n, net_u32 now) {
    if (n->seats != 2 || (n->state != NET_S_WAR && n->state != NET_S_ROOM && n->state != NET_S_BACK)) return;
    if (n->state == NET_S_WAR) close_to(n, n->step + n->lead, now);
    if (now - n->last_sent >= PING_MS) {
        nox_u8 b = 7;                       /* ping */
        send_msg(n, &b, 1);
        n->last_sent = now;
    }
}

nox_u8 net_close_seat(struct net *n, nox_u8 seat, net_u32 now) {
    nox_u8 buf[2];
    if (n->state != NET_S_WAR || n->seats != 2 || seat >= 2 || seat == n->me) return 0;
    if (now - get32(n->more + MORE_HEARD + 4 * seat) < SILENT_CLOSE_MS) return 0;
    buf[0] = 6;                             /* close seat */
    buf[1] = seat;
    send_msg(n, buf, 2);
    return 1;
}

nox_u8 net_paused(const struct net *n) {
    return n->paused;
}

nox_u8 net_speed(const struct net *n) {
    return n->speed;
}

nox_u8 net_me(const struct net *n) {
    return n->me;
}

nox_u8 net_my_slot(const struct net *n) {
    return slot_of(n, n->me);
}

net_u32 net_steps(const struct net *n) {
    return n->step;
}

nox_u16 net_behind(const struct net *n) {
    net_u32 mx = 0;
    net_u32 k;
    nox_u8 x;
    if (n->state != NET_S_BACK) return 0;
    for (x = 0; x < n->seats; x++) {
        if (n->seat[x].next > mx) mx = n->seat[x].next;
    }
    if (mx <= n->step + LEAD_SURE + 1) return 0;
    k = mx - LEAD_SURE - 1 - n->step;
    return k > 65535UL ? 65535 : (nox_u16)k;
}

net_u32 net_waited(const struct net *n, net_u32 now) {
    return n->waiting ? now - n->due_since : 0;
}

nox_u8 net_lead(const struct net *n) {
    return n->lead;
}

/* ---- a whole message from the relay ---- */

static void on_welcome(struct net *n, const nox_u8 *b, nox_u16 len) {
    nox_u8 x;
    if (len != 25 || get16(b) != NET_PROTOCOL) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 129); return; }
    if (n->state != NET_S_ROOM && n->state != NET_S_BACK) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 129); return; }
    x = b[2];
    if (x > 1) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 129); return; }
    copy_bytes(n->room_code, b + 3, 6);
    copy_bytes(n->room_secret, b + 9, 16);
    n->me = x;
    n->seats = 2;
    n->seat[x].here = 1;
    tell(n, NET_NEWS_WELCOME, x, 0);
}

static void on_refused(struct net *n, const nox_u8 *b, nox_u16 len) {
    nox_u8 num;
    if (len < 1) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 130); return; }
    num = b[0];
    tell(n, NET_NEWS_REFUSED, 0, num);
    if (num == 15 || num == 17) return;     /* soft: the line stays open */
    /* the line is closed by the relay. Because it was silent or slow (24, 22): a room that waits can be come back to; after any of these: a war */
    if (n->state == NET_S_ROOM && (num == 22 || num == 24)) { n->state = NET_S_LOST; return; }
    if ((n->state == NET_S_WAR || n->state == NET_S_BACK) &&
        (num == 16 || num == 18 || num == 19 || num == 21 || num == 22 || num == 23 || num == 24)) {
        n->state = NET_S_LOST;
        n->waiting = 0;
        return;
    }
    n->state = NET_S_STOPPED;
}

static void on_start_out(struct net *n, const nox_u8 *b, nox_u16 len, net_u32 now) {
    struct net_start st;
    if (n->state != NET_S_ROOM) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 131); return; }
    if (!net_start_read(b, len, &st)) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 131); return; }
    begin_war(n, &st, now, NET_S_WAR);
}

static void on_bundle_out(struct net *n, const nox_u8 *b, nox_u16 len, net_u32 now) {
    nox_u8 x;
    if (n->state != NET_S_WAR) return;
    if (len < 1) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 132); return; }
    x = b[0];
    if (x >= n->seats || x == n->me) return;   /* my own bundles come back to me: nothing to do */
    if (!ingest_bundle(n, x, b + 1, (nox_u16)(len - 1), 0, now)) tell(n, NET_NEWS_BAD_MESSAGE, x, 132);
}

static void on_people(struct net *n, const nox_u8 *b, nox_u16 len, net_u32 now) {
    nox_u8 x;
    if (len < 2) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 133); return; }
    x = b[1];
    switch (b[0]) {
    case 1:                                 /* joined */
        if (x > 1 || len != 2) break;
        n->seat[x].here = 1;
        tell(n, NET_NEWS_JOINED, x, 0);
        return;
    case 2:                                 /* ready */
        if (x > 1 || len != 3) break;
        n->seat[x].ready = b[2] == 1;
        tell(n, NET_NEWS_READY, x, b[2] == 1);
        return;
    case 3:                                 /* gone: in a room its ready goes with it (another may take the place) */
        if (x > 1 || len != 2) break;
        n->seat[x].here = 0;
        n->seat[x].ready = 0;
        tell(n, NET_NEWS_GONE, x, 0);
        return;
    case 4:                                 /* back */
        if (x > 1 || len != 2) break;
        n->seat[x].here = 1;
        tell(n, NET_NEWS_BACK, x, 0);
        return;
    case 5: {                               /* closed: then the seat's last bundle, if there is one */
        nox_u16 l = 0;
        if (x > 1 || x == n->me || len < 3 || n->state != NET_S_WAR) break;
        if (b[2] == 1) {
            if (len < 5) break;
            l = get16(b + 3);
            if (len != 5 + l) break;
            if (!ingest_bundle(n, x, b + 5, l, 0, now)) break;
        } else if (len != 3) {
            break;
        }
        n->seat[x].closed = 1;
        n->seat[x].last_step = n->seat[x].next;
        keep_closed(n, x, n->seat[x].last_step);
        tell(n, NET_NEWS_CLOSED, x, 0);
        return;
    }
    case 6:                                 /* the room is over: the reason, and a text the relay sends */
        if (len < 3 || (nox_u16)(3 + b[2]) > len) break;
        n->state = NET_S_STOPPED;
        tell(n, NET_NEWS_ROOM_OVER, 0, b[1]);
        return;
    default:
        break;
    }
    tell(n, NET_NEWS_BAD_MESSAGE, 0, 133);
}

/* The journal of a seat that comes back, one piece at a time. Records come in the order the relay got them. */
static void finish_journal(struct net *n, net_u32 now) {
    net_u32 from;
    if (n->state != NET_S_BACK) return;          /* stopped on the way */
    if (!n->more[MORE_STARTED]) {
        /* the war has not begun: the seat is in its room again. The relay says next who is here and who is ready (docs/RELAY.md). */
        nox_u8 x;
        for (x = 0; x < NET_SEATS; x++) {
            n->seat[x].here = x == n->me;
            n->seat[x].ready = 0;
        }
        n->state = NET_S_ROOM;
        return;
    }
    from = n->seat[n->me].next;
    if (n->closed_up_to < from) n->closed_up_to = from;   /* the steps before: on the wire already */
    resend_mine(n, from);
    n->seat[n->me].next = n->closed_up_to;
    catch_up(n);
    if (n->state != NET_S_BACK) return;          /* the sums differ: told already, and the war stays stopped */
    n->state = NET_S_WAR;
    n->waiting = 0;
    lead_begins(n, now);
    tell(n, NET_NEWS_CAUGHT_UP, n->me, 0);
}

static void on_journal(struct net *n, const nox_u8 *b, nox_u16 len, net_u32 now) {
    nox_u16 at;
    if (n->state != NET_S_BACK) return;
    if (len < 3) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 134); return; }
    at = 3;
    while (at < len) {
        nox_u8 t = b[at];
        if (t == NET_REC_START) {
            nox_u16 l;
            struct net_start st;
            if ((nox_u16)(len - at) < 3) break;
            l = get16(b + at + 1);
            if ((nox_u16)(len - at - 3) < l) break;
            if (!n->more[MORE_STARTED]) {
                if (!net_start_read(b + at + 3, l, &st)) break;
                begin_war(n, &st, now, NET_S_BACK);
            }
            at = (nox_u16)(at + 3 + l);
        } else if (t == NET_REC_BUNDLE) {
            nox_u16 l;
            nox_u8 x;
            if ((nox_u16)(len - at) < 4 || !n->more[MORE_STARTED]) break;
            x = b[at + 1];
            l = get16(b + at + 2);
            if (x > 1 || (nox_u16)(len - at - 4) < l) break;
            if (!ingest_bundle(n, x, b + at + 4, l, 1, now)) break;
            at = (nox_u16)(at + 4 + l);
            catch_up(n);
        } else if (t == NET_REC_PROGRESS) {
            nox_u8 cnt;
            nox_u8 x;
            if ((nox_u16)(len - at) < 2) break;
            cnt = b[at + 1];
            if (cnt != 2 || (nox_u16)(len - at) < 2 + 4 * cnt) break;
            /* a closed seat has no bundle after its last step, so the progress has that step for it: any other, the journal is wrong */
            for (x = 0; x < 2; x++) {
                net_u32 p = get32(b + at + 2 + 4 * x);
                if (p > NET_STEPS_MAX || (x != n->me && n->seat[x].closed && n->seat[x].last_step != p)) break;
            }
            if (x < 2) { tell(n, NET_NEWS_BAD_MESSAGE, x, 134); break; }
            for (x = 0; x < 2; x++) {
                net_u32 p = get32(b + at + 2 + 4 * x);
                /* steps before p with no record are empty: cleared, so no old bundle of the ring is taken for them */
                if (p > n->seat[x].next) clear_gap(n, x, n->seat[x].next, p);
                /* for my own seat p is set even when it is lower: closing moved my next on ahead of what the relay got, and
                 * finish_journal sends my bundles again from p */
                if (x == n->me || p > n->seat[x].next) n->seat[x].next = p;
            }
            finish_journal(n, now);
            break;                          /* the progress is the last record before the end */
        } else if (t == NET_REC_CLOSED) {
            /* the relay closed a seat while we were away: from its step on, every bundle of it is empty */
            nox_u8 x;
            if ((nox_u16)(len - at) < 6 || !n->more[MORE_STARTED]) break;
            x = b[at + 1];
            if (x > 1 || x == n->me) break;
            n->seat[x].closed = 1;
            n->seat[x].last_step = get32(b + at + 2);
            at = (nox_u16)(at + 6);
            tell(n, NET_NEWS_CLOSED, x, 0);   /* the program may now order the computer for the slot */
            catch_up(n);
        } else if (t == NET_REC_END) {
            finish_journal(n, now);
            break;
        } else {
            break;
        }
    }
    if (at < len && n->state == NET_S_BACK) tell(n, NET_NEWS_BAD_MESSAGE, 0, 134);
}

void net_message(struct net *n, const nox_u8 *m, nox_u16 len, net_u32 now) {
    if (len < 1) { tell(n, NET_NEWS_BAD_MESSAGE, 0, 0); return; }
    switch (m[0]) {
    case 129: on_welcome(n, m + 1, (nox_u16)(len - 1)); return;
    case 130: on_refused(n, m + 1, (nox_u16)(len - 1)); return;
    case 131: on_start_out(n, m + 1, (nox_u16)(len - 1), now); return;
    case 132: on_bundle_out(n, m + 1, (nox_u16)(len - 1), now); return;
    case 133: on_people(n, m + 1, (nox_u16)(len - 1), now); return;
    case 134: on_journal(n, m + 1, (nox_u16)(len - 1), now); return;
    case 135: return;                       /* pong */
    default: tell(n, NET_NEWS_BAD_MESSAGE, 0, m[0]); return;
    }
}

/* ---- films: a journal played again ---- */

/* The magic of a journal file and the fingerprint it was made with. */
/* A report's progress (count 3: the next step of each seat, then the steps run) tells a film where its war ends. Found before the first step. */
static void film_scan(struct net *n, const nox_u8 *p, net_u32 len) {
    net_u32 at = 0, l;
    while (at < len) {
        nox_u8 t = p[at];
        if (t == NET_REC_START) {
            if (len - at < 3) return;
            l = 3 + get16(p + at + 1);
        } else if (t == NET_REC_BUNDLE) {
            if (len - at < 4) return;
            l = 4 + get16(p + at + 2);
        } else if (t == NET_REC_PROGRESS) {
            if (len - at < 2) return;
            l = 2 + 4 * p[at + 1];
            if (p[at + 1] == 3) {
                if (len - at < 14) return;
                copy_bytes(n->more + MORE_FILM_STEPS, p + at + 10, 4);
                n->more[MORE_FILM_KNOWN] = 1;
            }
        } else if (t == NET_REC_END) {
            return;
        } else if (t == NET_REC_SUM) {
            l = 10;
        } else if (t == NET_REC_CLOSED) {
            l = 6;
        } else {
            return;
        }
        if (len - at < l) return;
        at += l;
    }
}

static const nox_u8 film_magic[8] = { 'N', 'O', 'X', 'J', 'R', 'N', 'L', '1' };

nox_u8 net_film(struct net *n, const struct net_war *war, void *who, struct net_film *f, const nox_u8 *bytes, net_u32 len, net_u32 fingerprint) {
    struct net_start st;
    nox_u16 l;
    nox_u8 i;
    if (len < 12) return 0;
    for (i = 0; i < 8; i++) {
        if (bytes[i] != film_magic[i]) return 0;
    }
    if (get32(bytes + 8) != fingerprint) return 0;
    reset_all(n);
    n->war = war;
    n->who = who;
    n->seats = 2;
    n->me = 0;
    n->more[MORE_FILM] = 1;
    f->p = bytes + 12;
    f->n = len - 12;
    f->at = 0;
    f->last = 0;
    f->bad = 0;
    if (f->n < 3 || f->p[0] != NET_REC_START) return 0;
    l = get16(f->p + 1);
    if (f->n - 3 < l) return 0;
    if (!net_start_read(f->p + 3, l, &st)) return 0;
    f->p += 3 + l;
    f->n -= 3 + l;
    if (st.sums != 10 && st.sums != 50) return 0;
    film_scan(n, f->p, f->n);
    begin_war(n, &st, 0, NET_S_WAR);
    return 1;
}

nox_u8 net_film_step(struct net *n, struct net_film *f) {
    net_u32 s;
    nox_u8 x;
    if (f->bad || n->state != NET_S_WAR) return 0;
    s = n->step;
    /* the records of this step's bundles and of closings, in the order they were run */
    for (;;) {
        if (f->n < 1) {
            f->bad = 2;                     /* no end record: the file is cut */
            return 0;
        }
        if (f->p[0] == NET_REC_BUNDLE) {
            nox_u16 l;
            net_u32 bs;
            const nox_u8 *body;
            nox_u16 at = 5;
            nox_u16 olen;
            nox_u16 done = 0;
            if (f->n < 4) { f->bad = 2; return 0; }
            x = f->p[1];
            l = get16(f->p + 2);
            if (x > 1 || l < 7 || f->n - 4 < l) { f->bad = 2; return 0; }
            body = f->p + 4;
            bs = get32(body);
            if (bs < s) { f->bad = 2; return 0; }
            if (bs > s) break;
            if (body[4] & 0xFC) { f->bad = 2; return 0; }
            if (body[4] & 2) at = 13;
            if (l < at + 2) { f->bad = 2; return 0; }
            olen = get16(body + at);
            at = (nox_u16)(at + 2);
            if ((nox_u16)(l - at) != olen) { f->bad = 2; return 0; }
            while (done < olen) {
                struct link_order o;
                nox_u8 got = link_read(body + at + done, (nox_u16)(olen - done), &o);
                if (!got) { f->bad = 2; return 0; }   /* the run wrote only orders it could read */
                done = (nox_u16)(done + got);
                do_order(n, x, &o);
            }
            f->p += 4 + l;
            f->n -= 4 + l;
        } else if (f->p[0] == NET_REC_CLOSED) {
            if (f->n < 6) { f->bad = 2; return 0; }
            x = f->p[1];
            if (x > 1) { f->bad = 2; return 0; }
            n->seat[x].closed = 1;
            n->seat[x].last_step = get32(f->p + 2);
            f->p += 6;
            f->n -= 6;
        } else {
            break;
        }
    }
    if ((f->p[0] == NET_REC_PROGRESS || f->p[0] == NET_REC_END) && !(n->more[MORE_FILM_KNOWN] && s < get32(n->more + MORE_FILM_STEPS))) return 0;   /* the end: the steps the report has */
    settle_gave(n);
    if (!n->paused && !is_over(n)) n->war->tick(n->who);
    if (s % n->start.sums == 0) {
        nox_u8 idx = (nox_u8)((s / n->start.sums) & 3);
        n->sum_have[idx] = 1;
        n->sum_step[idx] = s;
        n->sum_mine[idx] = n->war->sum(n->who);
    }
    /* the sums that come now: each must be ours */
    if (f->n >= 1 && f->p[0] == NET_REC_SUM && f->n < 10) { f->bad = 2; return 0; }
    while (f->n >= 10 && f->p[0] == NET_REC_SUM) {
        net_u32 k = get32(f->p + 1);
        net_u32 v = get32(f->p + 5);
        nox_u8 idx = (nox_u8)((k / n->start.sums) & 3);
        if (k > s) break;                   /* a later step's sum: it comes after that step's bundles, so it is read then */
        if (k < s || k % n->start.sums) { f->bad = 2; return 0; }
        if (!n->sum_have[idx] || n->sum_step[idx] != k) { f->bad = 2; return 0; }
        if (n->sum_mine[idx] != v) { f->bad = 1; return 0; }
        f->p += 10;
        f->n -= 10;
    }
    n->step = s + 1;
    f->at++;
    f->last = s;
    return 1;
}
