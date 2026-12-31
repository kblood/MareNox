/* The test driver of the engine: two engines in virtual time (1 ms steps), a virtual relay (C, after relay/rooms.js), lines with
 * delay, jitter, loss and stalls, a fake war whose state depends on the orders and their places. C89, built with net.c, report.c and
 * the form part of core/link.c (LINK_FORM_ONLY). Modes:
 *   sim wars N      N wars with random lines and orders; both engines must agree at step TARGET and never say NOT_SAME
 *   sim breaks      lines broken at step 100 (each seat, both, in pause, closing + computer, fresh process); coming back by journal
 *   sim waits       the waits table: the same lines as trial/lead/lead.py, 20 minutes, 4 seeds; prints what the engine did
 *   sim fuzz N      N mutated messages (from a real war and its journal) into an engine, plus calls; for the sanitizers
 *   sim film        a war kept as a file, played again: same sums; one changed order byte is found
 *   sim rules       the engine's own orders (draw, give up, pause, speed) scripted, two engines wired straight together
 *   sim size        sizeof(struct net)
 *   sim long        a bundle longer than NET_ORDERS from the other seat: read up to it and reported; the war goes on
 *   sim alone       a war alone: pause, speeds 1, 2 and 4, orders in a pause, giving up; the lead is 0
 * The exit code is the verdict: 0 when every check of the mode holds. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../net.h"
#include "../report.h"

#define QN 128                  /* messages a line holds at most */
#define MAXC 40                 /* connections made in one war */
#define CORP 2000               /* messages kept for the fuzzer */
#define FP 0x4E4F5831u
#define TARGET 300u             /* steps both engines must reach in a war */
#define LIMIT 1200000u          /* 20 minutes of virtual time */
#define LOGN 128                /* sums logged for one engine */

static net_u32 rs = 2463534242u;

static net_u32 rnd(void) {
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return rs;
}

static net_u32 rr(net_u32 a, net_u32 b) {          /* a to b, both included */
    return a + rnd() % (b - a + 1);
}

static net_u32 mix(net_u32 h, net_u32 v) {
    h ^= v;
    h *= 2654435761u;
    h ^= h >> 15;
    return h + 0x9E3779B9u;
}

static nox_u16 get16(const nox_u8 *p) {
    return (nox_u16)(p[0] | (p[1] << 8));
}

static net_u32 get32(const nox_u8 *p) {
    return (net_u32)p[0] | ((net_u32)p[1] << 8) | ((net_u32)p[2] << 16) | ((net_u32)p[3] << 24);
}

static void put16(nox_u8 *p, nox_u16 v) {
    p[0] = (nox_u8)(v & 0xFF);
    p[1] = (nox_u8)(v >> 8);
}

static void put32(nox_u8 *p, net_u32 v) {
    p[0] = (nox_u8)(v & 0xFF);
    p[1] = (nox_u8)((v >> 8) & 0xFF);
    p[2] = (nox_u8)((v >> 16) & 0xFF);
    p[3] = (nox_u8)((v >> 24) & 0xFF);
}

static void die(const char *what) {
    fprintf(stderr, "sim: %s\n", what);
    exit(3);
}

/* ---- lines: a FIFO per direction, arrival times in order, loss and stalls as in trial/lead/lead.py ---- */

struct leg { net_u32 base, jit, loss, stall; };       /* ms, ms (mean jitter), per mille loss, per mille stall */
struct msg { net_u32 at; nox_u16 len; nox_u8 b[NET_MESSAGE]; };
struct lineq { struct msg m[QN]; int head, count; net_u32 last, stall_until; };
struct conn { int alive, seat; struct leg leg; struct lineq *up, *down; };

static void line_push(struct conn *c, struct lineq *q, net_u32 t, const nox_u8 *b, nox_u16 len) {
    net_u32 d, at;
    struct msg *m;
    if (q->count >= QN) die("a line is full");
    d = c->leg.base;
    if (c->leg.jit) d += rnd() % (2 * c->leg.jit + 1);
    if (rnd() % 1000 < c->leg.loss) d += (c->leg.base * 4 > 200) ? c->leg.base * 4 : 200;
    if (c->leg.stall && rnd() % 1000 < c->leg.stall) {
        net_u32 until = t + rr(300, 3000);
        if (until > q->stall_until) q->stall_until = until;
    }
    at = t + d;
    if (at < q->last) at = q->last;
    if (at < q->stall_until) at = q->stall_until;
    q->last = at;
    m = &q->m[(q->head + q->count) % QN];
    m->at = at;
    m->len = len;
    memcpy(m->b, b, len);
    q->count++;
}

static const nox_u8 *line_pop(struct lineq *q, net_u32 t, nox_u16 *len) {
    struct msg *m;
    if (!q->count) return 0;
    m = &q->m[q->head];
    if (m->at > t) return 0;
    q->head = (q->head + 1) % QN;
    q->count--;
    *len = m->len;
    return m->b;
}

/* ---- the world: the relay, its connections, the scenario ---- */

struct scn {
    net_u32 victims;                   /* bit per seat: its line is broken at break_at */
    net_u32 never;                     /* bit per seat: it does not come back */
    net_u32 fresh;                     /* bit per seat: it comes back in a new process (a new struct net and war) */
    net_u32 break_at, back_after;
    int pause;                         /* seat 0 pauses at pause_at, goes on at unpause_at */
    net_u32 pause_at, unpause_at;
    int close;                         /* seat 0 closes the silent seat and orders the computer */
    int drop;                          /* seat 0 loses its line the moment it has asked for the closing: the answer never comes */
    net_u32 orders;                    /* per 100000 ms: chance that an engine gives an order */
    net_u32 pace, sums, skew, target, poll;
    int film, capture;
    net_u32 kill0_at;                  /* seat 0's process dies (its line breaks) when its steps reach this: 0 never */
    int step_orders;                   /* orders by step, not by time: an engine gives its order for step s just before net_step(s) */
};

struct relay {
    int conn_of[2], assigned[2], here[2], ready[2], started, closed[2], has_last[2];
    nox_u8 code[6], secret[2][16], start[NET_START_BYTES];
    net_u32 next[2], last_seen[2];
    nox_u8 last_b[2][NET_MESSAGE];
    nox_u16 last_n[2];
    nox_u8 *jr;                        /* the journal: start, bundles with orders */
    net_u32 jn, jcap;
};

struct world;

struct eng {
    struct world *w;
    struct net n;
    struct net_war ops;
    int conn;                          /* index of its connection, -1: none */
    int started, lost, stopped, recorded, waiting, welcomed, bad, not_same, refused, room_over, computers;
    int closed_seen[2], ready_seen[2], here_seen[2], recording;
    int orders_ok;
    int live;                          /* 0: a fresh process still replaying its journal: it gives no orders */
    int ord_for;                       /* step_orders: the step (+1) whose order is given already */
    int nlog;                          /* sums logged: the step, the sum, the orders carried out so far */
    net_u32 lg_step[LOGN], lg_sum[LOGN], lg_applied[LOGN];
    net_u32 comp_step;                 /* the step at which the computer took a slot (+1); 0: not yet */
    net_u32 due, look, wait_at, fw, applied, state_t, stall, longest, waited, lead_sum, lead_n, seen;
    nox_u8 code[6], secret[16];
    nox_u8 *rec;
    net_u32 recn, reccap;
};

struct world {
    struct relay r;
    struct conn *c[MAXC];
    int nc;
    struct eng *e[2];
    struct eng *all[8];
    int nall;
    struct leg legs[2];
    struct scn sc;
    struct net_start st;
    net_u32 t, back_at[2], broke_at[2];
    int broke[2], back_done[2], ready[2], begun, pause_on, unpause_on, closed_ordered, paused_at_break;
    nox_u8 corp[CORP][NET_MESSAGE];
    nox_u16 corp_len[CORP];
    int ncorp;
};

static int new_conn(struct world *w, const struct leg *leg) {
    struct conn *c;
    if (w->nc >= MAXC) die("too many connections");
    c = calloc(1, sizeof *c);
    if (!c) die("out of memory");
    c->alive = 1;
    c->seat = -1;
    c->leg = *leg;
    c->up = calloc(1, sizeof *c->up);
    c->down = calloc(1, sizeof *c->down);
    if (!c->up || !c->down) die("out of memory");
    w->c[w->nc] = c;
    return w->nc++;
}

static void send_conn(struct world *w, int ci, const nox_u8 *m, nox_u16 len) {
    struct conn *c = w->c[ci];
    if (c->alive) line_push(c, c->down, w->t, m, len);
}

static void relay_to(struct world *w, int seat, const nox_u8 *m, nox_u16 len) {
    if (w->r.conn_of[seat] >= 0) send_conn(w, w->r.conn_of[seat], m, len);
}

static void relay_all(struct world *w, const nox_u8 *m, nox_u16 len) {
    relay_to(w, 0, m, len);
    relay_to(w, 1, m, len);
}

static void relay_others(struct world *w, int from, const nox_u8 *m, nox_u16 len) {
    relay_to(w, 1 - from, m, len);
}

static void jr_add(struct relay *r, const nox_u8 *b, net_u32 n) {
    if (r->jn + n > r->jcap) {
        net_u32 cap = (r->jn + n) * 2 + 256;
        nox_u8 *p = realloc(r->jr, cap);
        if (!p) die("out of memory");
        r->jr = p;
        r->jcap = cap;
    }
    memcpy(r->jr + r->jn, b, n);
    r->jn += n;
}

static net_u32 rec_len(const nox_u8 *b, net_u32 left) {
    if (left < 1) return 0;
    switch (b[0]) {
    case 1: return left < 3 ? 0 : 3 + get16(b + 1);
    case 2: return left < 4 ? 0 : 4 + get16(b + 2);
    case 3: return 10;
    case 4: return 1;
    case 6: return left < 6 ? 0 : 6;
    default: return 0;
    }
}

/* The journal as the relay sends it on a return: the records, then the progress and the end, in pieces of up to 500 bytes. */
static void relay_journal(struct world *w, int s) {
    struct relay *r = &w->r;
    nox_u8 *all;
    net_u32 alln = 0, at = 0, piece = 0;
    nox_u8 rec[10];
    all = malloc(r->jn + 11);
    if (!all) die("out of memory");
    if (r->jn) memcpy(all, r->jr, r->jn);
    alln = r->jn;
    rec[0] = 3;
    rec[1] = 2;
    put32(rec + 2, r->next[0]);
    put32(rec + 6, r->next[1]);
    memcpy(all + alln, rec, 10);
    alln += 10;
    all[alln++] = 4;
    while (at < alln) {
        net_u32 begin = at, n = 0, rl;
        nox_u8 out[NET_MESSAGE];
        while (at < alln) {
            rl = rec_len(all + at, alln - at);
            if (rl == 0 || at + rl > alln) die("the relay's journal is broken");
            if (n + rl > NET_MESSAGE - 4) break;
            n += rl;
            at += rl;
        }
        if (n == 0) die("a journal record does not fit a piece");
        out[0] = 134;
        out[1] = (nox_u8)(piece & 0xFF);
        out[2] = (nox_u8)(piece >> 8);
        out[3] = (nox_u8)(at >= alln ? 1 : 0);
        memcpy(out + 4, all + begin, n);
        relay_to(w, s, out, (nox_u16)(4 + n));
        piece++;
    }
    free(all);
}

static void refuse(struct world *w, int ci, nox_u8 num) {
    nox_u8 m[2];
    m[0] = 130;
    m[1] = num;
    send_conn(w, ci, m, 2);
}

static void relay_hello(struct world *w, int ci, const nox_u8 *m) {
    struct relay *r = &w->r;
    struct conn *c = w->c[ci];
    nox_u8 out[32];
    int mode = m[7], s = -1, i;
    if (get16(m + 1) != NET_PROTOCOL) { refuse(w, ci, 1); return; }
    if (mode == NET_MAKE) {
        if (r->assigned[0]) { refuse(w, ci, 2); return; }
        s = 0;
        for (i = 0; i < 6; i++) r->code[i] = (nox_u8)('A' + rnd() % 26);
        for (i = 0; i < 16; i++) r->secret[0][i] = (nox_u8)rnd();
        r->assigned[0] = 1;
    } else if (mode == NET_JOIN) {
        if (!r->assigned[0] || r->assigned[1] || memcmp(m + 8, r->code, 6) != 0) { refuse(w, ci, 3); return; }
        s = 1;
        for (i = 0; i < 16; i++) r->secret[1][i] = (nox_u8)rnd();
        r->assigned[1] = 1;
    } else if (mode == NET_COME_BACK) {
        for (i = 0; i < 2; i++) {
            if (r->assigned[i] && r->conn_of[i] < 0 && memcmp(m + 14, r->secret[i], 16) == 0) s = i;
        }
        if (s < 0) { refuse(w, ci, 4); return; }
    } else {
        refuse(w, ci, 5);
        return;
    }
    c->seat = s;
    r->conn_of[s] = ci;
    r->here[s] = 1;
    r->last_seen[s] = w->t;
    out[0] = 129;
    put16(out + 1, NET_PROTOCOL);
    out[3] = (nox_u8)s;
    memcpy(out + 4, r->code, 6);
    memcpy(out + 10, r->secret[s], 16);
    send_conn(w, ci, out, 26);
    if (mode == NET_JOIN) {
        nox_u8 j[3];
        j[0] = 133; j[1] = 1; j[2] = 0;
        send_conn(w, ci, j, 3);                          /* seat 0 is here */
        j[2] = (nox_u8)s;
        relay_others(w, s, j, 3);
        if (r->ready[0]) {
            nox_u8 rd[4];
            rd[0] = 133; rd[1] = 2; rd[2] = 0; rd[3] = 1;
            send_conn(w, ci, rd, 4);
        }
    }
    if (mode == NET_COME_BACK) {
        nox_u8 bk[3];
        if (r->started) relay_journal(w, s);
        bk[0] = 133; bk[1] = 4; bk[2] = (nox_u8)s;
        relay_others(w, s, bk, 3);
    }
}

static void relay_msg(struct world *w, int ci, const nox_u8 *m, nox_u16 len) {
    struct relay *r = &w->r;
    int seat = w->c[ci]->seat;
    net_u32 t = w->t;
    if (len < 1) return;
    if (seat < 0) {
        if (m[0] == 1 && len == 33) relay_hello(w, ci, m);
        return;
    }
    r->last_seen[seat] = t;
    switch (m[0]) {
    case 2:                                   /* start, from seat 0 when both are here and ready */
        if (seat != 0 || r->started || len != 1 + NET_START_BYTES) return;
        if (!r->here[0] || !r->here[1] || !r->ready[0] || !r->ready[1]) return;
        r->started = 1;
        memcpy(r->start, m + 1, NET_START_BYTES);
        {
            nox_u8 rec[3 + NET_START_BYTES];
            nox_u8 out[1 + NET_START_BYTES];
            rec[0] = 1;
            put16(rec + 1, NET_START_BYTES);
            memcpy(rec + 3, r->start, NET_START_BYTES);
            jr_add(r, rec, sizeof rec);
            out[0] = 131;
            memcpy(out + 1, r->start, NET_START_BYTES);
            relay_all(w, out, sizeof out);
        }
        return;
    case 3: {                                 /* a bundle: step, flags, [sum], orders */
        const nox_u8 *body = m + 1;
        net_u32 blen = (net_u32)len - 1, step, off;
        nox_u16 olen;
        nox_u8 out[NET_MESSAGE];
        if (!r->started || r->closed[seat] || blen < 7) return;
        step = get32(body);
        off = (body[4] & 2) ? 13 : 5;
        if (blen < off + 2) return;
        olen = get16(body + off);
        if (blen != off + 2 + olen) return;
        r->next[seat] = step + 1;
        if (olen > 0) {
            nox_u8 hd[4];
            hd[0] = 2; hd[1] = (nox_u8)seat; put16(hd + 2, (nox_u16)blen);
            jr_add(r, hd, 4);
            jr_add(r, body, blen);
        }
        memcpy(r->last_b[seat], body, blen);
        r->last_n[seat] = (nox_u16)blen;
        r->has_last[seat] = 1;
        out[0] = 132;
        out[1] = (nox_u8)seat;
        memcpy(out + 2, body, blen);
        relay_all(w, out, (nox_u16)(blen + 2));
        return;
    }
    case 4: {                                 /* ready */
        nox_u8 out[4];
        if (r->started || len != 2) return;
        r->ready[seat] = m[1] ? 1 : 0;
        out[0] = 133; out[1] = 2; out[2] = (nox_u8)seat; out[3] = (nox_u8)r->ready[seat];
        relay_all(w, out, 4);
        return;
    }
    case 6: {                                 /* close the seat y, when it has been silent for 10 s */
        nox_u8 y;
        if (!r->started || len != 2) return;
        y = m[1];
        if (y > 1 || (int)y == seat || r->closed[y]) return;
        if (t - r->last_seen[y] >= 10000) {
            nox_u8 out[NET_MESSAGE];
            r->closed[y] = 1;
            {                                 /* the journal: from the seat's next step on, its bundles are empty */
                nox_u8 cr[6];
                cr[0] = 6; cr[1] = y; put32(cr + 2, r->next[y]);
                jr_add(r, cr, 6);
            }
            out[0] = 133; out[1] = 5; out[2] = y;
            if (r->has_last[y]) {
                out[3] = 1;
                put16(out + 4, r->last_n[y]);
                memcpy(out + 6, r->last_b[y], r->last_n[y]);
                relay_to(w, seat, out, (nox_u16)(6 + r->last_n[y]));
            } else {
                out[3] = 0;
                relay_to(w, seat, out, 4);
            }
        } else {
            nox_u8 soft[2];
            soft[0] = 130; soft[1] = 17;
            relay_to(w, seat, soft, 2);
        }
        return;
    }
    case 7: {                                 /* ping: answered with a pong */
        nox_u8 pong = 135;
        relay_to(w, seat, &pong, 1);
        return;
    }
    default:
        return;
    }
}

static void relay_pump(struct world *w) {
    int ci;
    for (ci = 0; ci < w->nc; ci++) {
        struct conn *c = w->c[ci];
        const nox_u8 *m;
        nox_u16 len;
        if (!c->alive) continue;
        while ((m = line_pop(c->up, w->t, &len)) != 0) relay_msg(w, ci, m, len);
    }
}

/* A seat's line breaks: the relay keeps the seat's place and tells the other seat. */
static void break_seat(struct world *w, int s) {
    struct relay *r = &w->r;
    struct conn *c;
    nox_u8 g[3];
    if (r->conn_of[s] < 0) return;
    c = w->c[r->conn_of[s]];
    c->alive = 0;
    c->up->count = 0;
    c->down->count = 0;
    r->conn_of[s] = -1;
    r->here[s] = 0;
    r->last_seen[s] = w->t;
    g[0] = 133; g[1] = 3; g[2] = (nox_u8)s;
    relay_others(w, s, g, 3);
    w->broke[s] = 1;
    w->broke_at[s] = w->t;
    if (w->e[s]) {
        net_line_lost(&w->e[s]->n, w->t);
        w->e[s]->lost = 1;
    }
}

/* ---- the engine's side: callbacks of the fake war and of the program ---- */

static void cb_start(void *who, const struct net_start *s) {
    struct eng *e = who;
    e->started = 1;
    e->fw = mix(0x51u, s->seed);
    e->fw = mix(e->fw, s->draw);
    e->fw = mix(e->fw, s->war);
    e->due = e->w->t;
    if (e->w->sc.skew && e == e->w->e[1]) e->due += 300;   /* as trial/lead/lead.py: seat 1 starts 300 ms late */
}

static nox_u8 cb_order(void *who, nox_u8 slot, const struct link_order *o) {
    struct eng *e = who;
    int i;
    e->fw = mix(e->fw, 0x100u + slot * 64 + o->code);
    e->fw = mix(e->fw, (net_u32)o->x * 64 + o->y);
    e->fw = mix(e->fw, (net_u32)o->what * 256 + o->kind + ((net_u32)o->made << 8));
    for (i = 0; i < LINK_MASK; i++) e->fw = mix(e->fw, o->mask[i]);
    e->applied++;
    return 0;
}

static void cb_tick(void *who) {
    struct eng *e = who;
    e->fw = mix(e->fw, 0xF00Du);
}

static net_u32 cb_sum(void *who) {
    struct eng *e = who;
    if (e->nlog < LOGN) {
        e->lg_step[e->nlog] = net_steps(&e->n);
        e->lg_sum[e->nlog] = e->fw;
        e->lg_applied[e->nlog] = e->applied;
        e->nlog++;
    }
    return e->fw;
}

static nox_u8 cb_over(void *who) {
    (void)who;
    return 0;
}

static void cb_lost(void *who, nox_u8 slot) {
    struct eng *e = who;
    e->fw = mix(e->fw, 0x1051u + slot);
}

static void cb_computer(void *who, nox_u8 slot, nox_u8 level) {
    struct eng *e = who;
    if (!e->comp_step) e->comp_step = net_steps(&e->n) + 1;
    e->computers++;
    e->fw = mix(e->fw, 0xC0u + slot * 4 + level);
}

static void cb_send(void *who, const nox_u8 *m, nox_u16 len) {
    struct eng *e = who;
    struct conn *c;
    if (e->conn < 0) return;
    c = e->w->c[e->conn];
    if (c->alive) line_push(c, c->up, e->w->t, m, len);
}

static void cb_keep(void *who, const nox_u8 *rec, nox_u16 len) {
    struct eng *e = who;
    if (!e->recording) return;
    if (e->recn + len > e->reccap) {
        net_u32 cap = (e->recn + len) * 2 + 1024;
        nox_u8 *p = realloc(e->rec, cap);
        if (!p) die("out of memory");
        e->rec = p;
        e->reccap = cap;
    }
    memcpy(e->rec + e->recn, rec, len);
    e->recn += len;
}

static void cb_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    struct eng *e = who;
    switch (news) {
    case NET_NEWS_WELCOME:
        e->welcomed = 1;
        memcpy(e->code, net_code(&e->n), 6);
        memcpy(e->secret, net_secret(&e->n), 16);
        break;
    case NET_NEWS_REFUSED: e->refused++; break;
    case NET_NEWS_JOINED: case NET_NEWS_BACK: if (seat < 2) e->here_seen[seat] = 1; break;
    case NET_NEWS_GONE: if (seat < 2) e->here_seen[seat] = 0; break;
    case NET_NEWS_READY: if (seat < 2) e->ready_seen[seat] = value; break;
    case NET_NEWS_CLOSED: if (seat < 2) e->closed_seen[seat] = 1; break;
    case NET_NEWS_ROOM_OVER: e->room_over = 1; break;
    case NET_NEWS_CAUGHT_UP: e->live = 1; break;
    case NET_NEWS_NOT_SAME: e->not_same = 1; break;
    case NET_NEWS_BAD_MESSAGE: e->bad++; break;
    default: break;
    }
}

static void cb_done(void *who, nox_u8 seat, const struct link_order *o, nox_u8 answer) {
    (void)who; (void)seat; (void)o; (void)answer;
}

static struct eng *new_eng(struct world *w, int ci) {
    struct eng *e;
    if (w->nall >= 8) die("too many engines");
    e = calloc(1, sizeof *e);
    if (!e) die("out of memory");
    e->w = w;
    e->conn = ci;
    e->live = 1;
    e->ops.start = cb_start;
    e->ops.order = cb_order;
    e->ops.tick = cb_tick;
    e->ops.sum = cb_sum;
    e->ops.over = cb_over;
    e->ops.lost = cb_lost;
    e->ops.computer = cb_computer;
    e->ops.send = cb_send;
    e->ops.keep = cb_keep;
    e->ops.tell = cb_tell;
    e->ops.done = cb_done;
    w->all[w->nall++] = e;
    return e;
}

static void make_hello(struct net_hello *h, nox_u8 mode, const nox_u8 *code, const nox_u8 *secret, nox_u8 pace) {
    memset(h, 0, sizeof *h);
    h->fingerprint = FP;
    h->mode = mode;
    if (code) memcpy(h->code, code, 6);
    if (secret) memcpy(h->secret, secret, 16);
    h->machine = 2;
    h->language = 0;
    h->pace = pace;
}

static void make_order(struct eng *e, struct link_order *o) {
    net_u32 k = rnd() % 100;
    int i;
    memset(o, 0, sizeof *o);
    if (k < 8) {
        o->code = LINK_PAUSE;
        o->what = (nox_u8)(rnd() % 2);
    } else if (k < 12) {
        o->code = LINK_SPEED;
        o->what = (nox_u8)(1 + rnd() % 2);
    } else if (k < 35) {
        o->code = LINK_MOVE;
        for (i = 0; i < LINK_MASK; i++) o->mask[i] = (nox_u8)rnd();
        o->x = (nox_u8)rr(1, 30);
        o->y = (nox_u8)rr(1, 30);
    } else if (k < 50) {
        o->code = LINK_ATTACK;
        for (i = 0; i < LINK_MASK; i++) o->mask[i] = (nox_u8)rnd();
        o->x = (nox_u8)rr(1, 30);
        o->y = (nox_u8)rr(1, 30);
    } else if (k < 60) {
        o->code = LINK_HIT;
        for (i = 0; i < LINK_MASK; i++) o->mask[i] = (nox_u8)rnd();
        o->what = (nox_u8)rnd();
        o->kind = (nox_u8)rnd();
        o->x = (nox_u8)rr(1, 30);
        o->y = (nox_u8)rr(1, 30);
    } else if (k < 70) {
        o->code = LINK_BUILD;
        o->kind = (nox_u8)rr(0, 4);
        o->x = (nox_u8)rr(1, 30);
        o->y = (nox_u8)rr(1, 30);
    } else if (k < 80) {
        o->code = LINK_LOOK;
        o->x = (nox_u8)rr(1, 30);
        o->y = (nox_u8)rr(1, 30);
    } else if (k < 90) {
        o->code = LINK_FIELD;
        o->what = (nox_u8)rnd();
        o->kind = (nox_u8)rnd();
        o->x = (nox_u8)rnd();
        o->y = (nox_u8)rnd();
    } else {
        o->code = LINK_MAKE;
        o->what = (nox_u8)rnd();
        o->kind = (nox_u8)rnd();
        o->made = (nox_u8)rnd();
    }
    (void)e;
}

static void engine_tick(struct world *w, struct eng *e) {
    net_u32 t = w->t, period;
    net_u32 sp;
    int r;
    if (e->started && !e->lost && !e->stopped && t >= e->due && t >= e->look) {
        if (w->sc.poll) e->look = t + 1 + rnd() % (2 * w->sc.poll);     /* a program that looks at its clock only now and then */
        if (w->sc.step_orders && e->live && e->ord_for != (int)net_steps(&e->n) + 1) {
            /* the order of this step, the same whatever the time: given once, just before the step is run */
            struct link_order o;
            net_u32 s = net_steps(&e->n);
            int seat = e == w->e[0] ? 0 : 1;
            memset(&o, 0, sizeof o);
            o.code = LINK_MOVE;
            o.mask[0] = (nox_u8)(((s * 7 + seat) % 255) + 1);
            o.mask[1] = (nox_u8)(s % 255);
            o.x = (nox_u8)(1 + s % 29);
            o.y = (nox_u8)(1 + (s * 7 + 3) % 29);
            e->ord_for = (int)s + 1;
            if (net_order(&e->n, &o)) e->orders_ok++;
        }
        r = net_step(&e->n, t);
        if (r == NET_RAN) {
            if (e->waiting) {
                net_u32 wt = t - e->wait_at;
                e->waiting = 0;
                if (net_steps(&e->n) > 100) {
                    if (wt > 1) e->stall++;
                    if (wt > 50) e->seen++;      /* three pictures: a person may see it */
                    e->waited += wt;
                    if (wt > e->longest) e->longest = wt;
                }
            }
            if (net_steps(&e->n) > 100) {
                e->lead_sum += net_lead(&e->n);
                e->lead_n++;
            }
            sp = net_speed(&e->n);
            if (sp == 0) sp = 1;
            period = 100 / sp;
            e->due = t + period;
            if (!e->recorded && net_steps(&e->n) >= w->sc.target) {
                e->recorded = 1;
                e->state_t = e->fw;
            }
        } else if (r == NET_WAITING) {
            if (!e->waiting) {
                e->waiting = 1;
                e->wait_at = t;
            }
        } else {
            e->stopped = 1;
        }
    }
    if (!e->lost && e->conn >= 0 && t % 500 == 0) net_idle(&e->n, t);
    if (w->sc.orders && e->started && !e->lost && !e->stopped && rnd() % 100000 < w->sc.orders) {
        struct link_order o;
        make_order(e, &o);
        if (net_order(&e->n, &o)) e->orders_ok++;
    }
}

static void engines_pump(struct world *w) {
    int s;
    for (s = 0; s < 2; s++) {
        struct eng *e = w->e[s];
        struct conn *c;
        const nox_u8 *m;
        nox_u16 len;
        if (!e || e->conn < 0) continue;
        c = w->c[e->conn];
        if (!c->alive) continue;
        while ((m = line_pop(c->down, w->t, &len)) != 0) {
            if (w->sc.capture && w->ncorp < CORP) {
                memcpy(w->corp[w->ncorp], m, len);
                w->corp_len[w->ncorp] = len;
                w->ncorp++;
            }
            net_message(&e->n, m, len, w->t);
        }
    }
}

static void return_seat(struct world *w, int s) {
    struct eng *old = w->e[s], *e;
    struct net_hello h;
    int ci = new_conn(w, &w->legs[s]);
    if (w->sc.fresh & (1u << s)) {
        e = new_eng(w, ci);
        e->recording = 0;
        e->live = 0;                      /* a fresh process: no orders until its journal is run */
        w->e[s] = e;
    } else {
        e = old;
        e->conn = ci;
    }
    make_hello(&h, NET_COME_BACK, old->code, old->secret, (nox_u8)w->sc.pace);
    e->lost = 0;
    e->waiting = 0;
    e->due = w->t;
    net_meet(&e->n, &e->ops, e, &h, w->t);
    w->back_done[s] = 1;
}

/* One step of the scenario: the set-up of the room, breaks and returns, pause, closing. */
static net_u32 drop_at;                /* when seat 0 loses its line after asking for a closing (0: not asked) */

static void scenario(struct world *w) {
    struct eng *e0 = w->e[0], *e1 = w->e[1];
    int s;
    if (!e0) {
        struct net_hello h;
        int ci = new_conn(w, &w->legs[0]);
        e0 = new_eng(w, ci);
        e0->recording = w->sc.film;
        w->e[0] = e0;
        make_hello(&h, NET_MAKE, 0, 0, (nox_u8)w->sc.pace);
        net_meet(&e0->n, &e0->ops, e0, &h, w->t);
        return;
    }
    if (!e1 && e0->welcomed) {
        struct net_hello h;
        int ci = new_conn(w, &w->legs[1]);
        e1 = new_eng(w, ci);
        w->e[1] = e1;
        make_hello(&h, NET_JOIN, e0->code, 0, (nox_u8)w->sc.pace);
        net_meet(&e1->n, &e1->ops, e1, &h, w->t);
        return;
    }
    if (!w->ready[0] && e0->welcomed) {
        net_ready(&e0->n, 1);
        w->ready[0] = 1;
    }
    if (e1 && !w->ready[1] && e1->welcomed) {
        net_ready(&e1->n, 1);
        w->ready[1] = 1;
    }
    if (!w->begun && e1 && w->ready[0] && w->ready[1]) {
        w->st.pace = (nox_u8)w->sc.pace;
        w->st.sums = (nox_u8)w->sc.sums;
        if (net_begin(&e0->n, &w->st)) w->begun = 1;
    }
    if (!e1) return;
    for (s = 0; s < 2; s++) {
        struct eng *e = w->e[s];
        if (!w->broke[s] && (w->sc.victims & (1u << s)) && e->started && net_steps(&e->n) >= w->sc.break_at) {
            if (w->sc.pause) w->paused_at_break = net_paused(&e->n);
            break_seat(w, s);
            w->back_at[s] = w->t + w->sc.back_after;
        }
        if (w->broke[s] && !w->back_done[s] && !(w->sc.never & (1u << s)) && w->t >= w->back_at[s]) {
            return_seat(w, s);
        }
    }
    if (w->sc.pause && !w->pause_on && e0->started && !e0->lost && net_steps(&e0->n) >= w->sc.pause_at) {
        struct link_order o;
        memset(&o, 0, sizeof o);
        o.code = LINK_PAUSE;
        o.what = 1;
        if (net_order(&e0->n, &o)) w->pause_on = 1;
    }
    if (w->pause_on && !w->unpause_on && !e0->lost && net_steps(&e0->n) >= w->sc.unpause_at) {
        struct link_order o;
        memset(&o, 0, sizeof o);
        o.code = LINK_PAUSE;
        o.what = 0;
        if (net_order(&e0->n, &o)) w->unpause_on = 1;
    }
    if (w->sc.drop && drop_at && w->t >= drop_at && !w->broke[0]) {
        /* the answer to the closing is lost with the line: the closing is in the journal only */
        drop_at = 0;
        break_seat(w, 0);
        w->back_at[0] = w->t + w->sc.back_after;
    }
    if (w->sc.kill0_at && !w->broke[0] && e0->started && !e0->lost && net_steps(&e0->n) >= w->sc.kill0_at) {
        /* seat 0's process dies: its line breaks, it is not run again; the same process is not used after the return */
        break_seat(w, 0);
        w->back_at[0] = w->t + w->sc.back_after;
    }
    if (w->sc.close && !w->closed_ordered && w->broke[1] && !e0->lost && e0->started) {
        if (e0->closed_seen[1]) {
            struct link_order o;
            memset(&o, 0, sizeof o);
            o.code = LINK_COMPUTER;
            o.what = e0->n.start.slot[1];     /* the slot of seat 1 (the start draw may have turned the slots round) */
            o.kind = 1;                       /* the computer's level */
            if (net_order(&e0->n, &o)) w->closed_ordered = 1;
        } else if (w->t % 500 == 0) {
            if (net_close_seat(&e0->n, 1, w->t) && w->sc.drop) drop_at = w->t + 60;   /* the relay has the request by then (40 ms and jitter), its answer not yet */
        }
    }
}

static int finished(struct world *w) {
    int s;
    if (!w->e[0] || !w->e[1]) return 0;
    for (s = 0; s < 2; s++) {
        if (w->sc.never & (1u << s)) continue;
        if (!w->e[s]->recorded) return 0;
    }
    if (w->sc.close && (!w->closed_ordered || !w->e[0]->computers)) return 0;
    return 1;
}

static int run(struct world *w, net_u32 limit) {
    for (w->t = 0; w->t < limit; w->t++) {
        int s;
        relay_pump(w);
        engines_pump(w);
        for (s = 0; s < 2; s++) if (w->e[s]) engine_tick(w, w->e[s]);
        scenario(w);
        if (finished(w)) return 1;
    }
    return 0;
}

static struct world *new_world(net_u32 seed, const struct scn *sc, const struct leg *legs) {
    struct world *w;
    rs = seed * 2654435761u + 12345u;
    if (!rs) rs = 1;
    w = calloc(1, sizeof *w);
    if (!w) die("out of memory");
    w->sc = *sc;
    w->legs[0] = legs[0];
    w->legs[1] = legs[1];
    w->r.conn_of[0] = -1;
    w->r.conn_of[1] = -1;
    w->st.flags = 0;
    w->st.seed = (nox_u16)rnd();
    w->st.draw = rnd();
    w->st.war = NET_WAR_DUEL;
    w->st.map = 1;
    w->st.side[0] = 0;
    w->st.side[1] = 1;
    w->st.slot[0] = 0;
    w->st.slot[1] = 1;
    w->st.level = 0;
    w->st.front = NET_NOBODY;
    w->st.sums = (nox_u8)sc->sums;
    w->st.bits = (nox_u8)(rnd() & 1);
    return w;
}

static void free_world(struct world *w) {
    int i;
    for (i = 0; i < w->nall; i++) {
        free(w->all[i]->rec);
        free(w->all[i]);
    }
    for (i = 0; i < w->nc; i++) {
        free(w->c[i]->up);
        free(w->c[i]->down);
        free(w->c[i]);
    }
    free(w->r.jr);
    free(w);
}

static void plain_scn(struct scn *sc) {
    memset(sc, 0, sizeof *sc);
    sc->orders = 150;
    sc->pace = 10;
    sc->sums = 10;
    sc->target = TARGET;
}

/* ---- the modes ---- */

static int mode_wars(net_u32 count) {
    net_u32 k, fails = 0, orders = 0, steps = 0, stalls = 0, lines = 0;
    for (k = 0; k < count; k++) {
        struct scn sc;
        struct leg legs[2];
        struct world *w;
        struct eng *e0, *e1;
        int ok, i;
        net_u32 seed = k + 1;
        rs = seed * 7919u + 1u;
        for (i = 0; i < 2; i++) {
            legs[i].base = rr(5, 150);
            legs[i].jit = rr(0, 20);
            legs[i].loss = rr(0, 10);
            legs[i].stall = rr(0, 3);
        }
        plain_scn(&sc);
        sc.pace = rnd() % 2 ? 20 : 10;
        sc.sums = rnd() % 2 ? 50 : 10;
        w = new_world(seed, &sc, legs);
        ok = run(w, LIMIT);
        e0 = w->e[0];
        e1 = w->e[1];
        if (e0 && e1) {
            ok = ok && e0->recorded && e1->recorded && e0->state_t == e1->state_t;
            ok = ok && !e0->bad && !e1->bad && !e0->not_same && !e1->not_same && !e0->room_over && !e1->room_over;
            orders += e0->applied;
            steps += net_steps(&e0->n);
            stalls += e0->stall + e1->stall;
            lines++;
        } else {
            ok = 0;
        }
        if (!ok) {
            fails++;
            if (fails <= 10 && e0 && e1) {
                fprintf(stderr, "war %u: FAIL recorded %d/%d states %08x/%08x bad %d/%d not_same %d/%d steps %u/%u\n",
                        (unsigned)seed, e0->recorded, e1->recorded, e0->state_t, e1->state_t, e0->bad, e1->bad,
                        e0->not_same, e1->not_same, net_steps(&e0->n), net_steps(&e1->n));
            }
        }
        free_world(w);
    }
    printf("wars: %u run, %u ok, %u failed; orders applied %u; steps run %u; stalls %u\n",
           (unsigned)count, (unsigned)(count - fails), (unsigned)fails, (unsigned)orders, (unsigned)steps, (unsigned)stalls);
    (void)lines;
    return fails == 0;
}

struct variant { const char *name; net_u32 victims, never, fresh; int pause, close; net_u32 back_after; int drop; };

static int mode_breaks(void) {
    static const struct variant vs[] = {
        { "seat 0 out at 100, back after 3 s", 1, 0, 0, 0, 0, 3000, 0 },
        { "seat 1 out at 100, back after 3 s", 2, 0, 0, 0, 0, 3000, 0 },
        { "seat 1 out at 100, back after 40 s (no close)", 2, 0, 0, 0, 0, 40000, 0 },
        { "both out at 100, back after 3 s", 3, 0, 0, 0, 0, 3000, 0 },
        { "seat 1 out in pause, back after 3 s", 2, 0, 0, 1, 0, 3000, 0 },
        { "seat 1 back in a new process", 2, 0, 2, 0, 0, 3000, 0 },
        { "seat 0 back in a new process", 1, 0, 1, 0, 0, 3000, 0 },
        { "both back in new processes", 3, 0, 3, 0, 0, 3000, 0 },
        { "seat 1 never back: closed, computer takes its slot", 2, 2, 0, 0, 1, 0, 0 },
        { "seat 1 never back, seat 0 drops as it asks, back in a new process", 2, 2, 1, 0, 1, 3000, 1 }
    };
    int fails = 0, v, s;
    for (v = 0; v < (int)(sizeof vs / sizeof vs[0]); v++) {
        struct scn sc;
        struct leg legs[2];
        struct world *w;
        int ok;
        int i;
        rs = 99991u * (v + 1);
        for (i = 0; i < 2; i++) {
            legs[i].base = 40;
            legs[i].jit = 8;
            legs[i].loss = 5;
            legs[i].stall = 0;
        }
        plain_scn(&sc);
        sc.victims = vs[v].victims;
        sc.never = vs[v].never;
        sc.fresh = vs[v].fresh;
        sc.break_at = 100;
        sc.back_after = vs[v].back_after;
        sc.pause = vs[v].pause;
        sc.pause_at = 90;
        sc.unpause_at = 150;
        sc.close = vs[v].close;
        sc.drop = vs[v].drop;
        drop_at = 0;
        sc.orders = vs[v].pause ? 0 : 150;
        sc.capture = 0;
        w = new_world((net_u32)(v + 1), &sc, legs);
        ok = run(w, LIMIT);
        if (vs[v].pause) ok = ok && w->paused_at_break == 1;
        if (vs[v].close) ok = ok && w->closed_ordered && w->e[0]->computers == 1;
        if (w->e[0] && w->e[1]) {
            for (s = 0; s < 2; s++) {
                if (sc.never & (1u << s)) continue;
                ok = ok && w->e[s]->recorded && !w->e[s]->bad && !w->e[s]->not_same && !w->e[s]->room_over;
            }
            if (!(sc.never & 1u) && !(sc.never & 2u)) ok = ok && w->e[0]->state_t == w->e[1]->state_t;
        } else {
            ok = 0;
        }
        printf("%-56s %s", vs[v].name, ok ? "PASS" : "FAIL");
        if (w->e[0] && w->e[1]) {
            printf("  steps %u/%u, news bad %d/%d, not same %d/%d%s%s\n",
                   net_steps(&w->e[0]->n), net_steps(&w->e[1]->n), w->e[0]->bad, w->e[1]->bad,
                   w->e[0]->not_same, w->e[1]->not_same,
                   vs[v].pause ? (w->paused_at_break ? ", paused at the break" : ", NOT paused at the break") : "",
                   vs[v].close ? (w->e[0]->computers ? ", computer ordered" : (w->closed_ordered ? ", computer order not run" : (w->e[0]->closed_seen[1] ? ", closed, order refused" : ", NOT closed"))) : "");
        } else {
            printf("  no war\n");
        }
        if (!ok) fails++;
        free_world(w);
    }
    printf("breaks: %d of %d passed\n", (int)(sizeof vs / sizeof vs[0]) - fails, (int)(sizeof vs / sizeof vs[0]));
    return fails == 0;
}

static int mode_waits(void) {
    static const struct { const char *name; net_u32 base1, jit1, loss1, base2, jit2, loss2; } lines[] = {
        { "same town      10 ms", 10, 2, 1, 10, 2, 1 },
        { "same country   20 ms", 20, 5, 2, 20, 5, 2 },
        { "Europe         40 ms", 40, 8, 5, 40, 8, 5 },
        { "poor wifi      40 ms", 40, 30, 20, 40, 30, 20 },
        { "over an ocean 100 ms", 30, 5, 2, 100, 15, 10 },
        { "both far      120 ms", 120, 20, 10, 120, 20, 10 }
    };
    int li, seed, host;
    printf("%-22s %-6s %10s %10s %12s %9s %10s\n", "line (one way a leg)", "clock", "waits/min", "over 50 ms", "ms wait/min", "longest", "mean lead");
    printf("(the lead is the engine's own; trial/lead/lead.py prints the plan's fixed and adaptive rows for the same lines. clock: a program that\n"
           "looks at its clock every millisecond, or every 1 to 32 ms by chance, as a page or a program with a window does)\n");
    for (li = 0; li < (int)(sizeof lines / sizeof lines[0]); li++) for (host = 0; host < 2; host++) {
        double waits = 0, ms = 0, lead = 0, seen = 0;
        net_u32 longest = 0;
        for (seed = 1; seed <= 4; seed++) {
            struct scn sc;
            struct leg legs[2];
            struct world *w;
            struct eng *e0, *e1;
            plain_scn(&sc);
            sc.target = 100000u;            /* never reached: the war runs its 20 minutes */
            sc.orders = 0;
            sc.skew = 1;
            sc.poll = host ? 16 : 0;
            legs[0].base = lines[li].base1; legs[0].jit = lines[li].jit1; legs[0].loss = lines[li].loss1; legs[0].stall = 0;
            legs[1].base = lines[li].base2; legs[1].jit = lines[li].jit2; legs[1].loss = lines[li].loss2; legs[1].stall = 0;
            w = new_world((net_u32)seed, &sc, legs);
            run(w, LIMIT);
            e0 = w->e[0];
            e1 = w->e[1];
            if (e0->longest > longest) longest = e0->longest;
            if (e1->longest > longest) longest = e1->longest;
            waits += (double)(e0->stall + e1->stall) / 40.0;
            seen += (double)(e0->seen + e1->seen) / 40.0;
            ms += (double)(e0->waited + e1->waited) / 40.0;
            lead += (double)(e0->lead_sum + e1->lead_sum) / (double)(e0->lead_n + e1->lead_n);
            free_world(w);
        }
        printf("%-22s %-6s %10.1f %10.1f %12.0f %9u %10.1f\n", lines[li].name, host ? "32 ms" : "1 ms", waits / 4.0, seen / 4.0, ms / 4.0,
               (unsigned)longest, lead / 4.0);
    }
    return 1;
}

static int mode_fuzz(net_u32 count) {
    struct scn sc;
    struct leg legs[2];
    struct world *w;
    struct eng *fz;
    struct net_hello h;
    struct link_order o;
    net_u32 i, t = 0, rounds = 0, applied = 0;
    int ok;
    plain_scn(&sc);
    sc.victims = 2;
    sc.break_at = 60;
    sc.back_after = 3000;
    sc.capture = 1;
    sc.target = 150;
    legs[0].base = 20; legs[0].jit = 3; legs[0].loss = 0; legs[0].stall = 0;
    legs[1].base = 20; legs[1].jit = 3; legs[1].loss = 0; legs[1].stall = 0;
    w = new_world(77u, &sc, legs);
    ok = run(w, LIMIT);
    if (!ok || w->ncorp < 10) die("the corpus did not come out of a war");
    fz = new_eng(w, -1);
    make_hello(&h, NET_MAKE, 0, 0, 10);
    net_meet(&fz->n, &fz->ops, fz, &h, 0);
    for (i = 0; i < count; i++) {
        nox_u8 buf[NET_MESSAGE];
        nox_u16 len;
        net_u32 k = rnd() % 10, cnt, j;
        int kind = (int)(rnd() % 4);
        int c = (int)(rnd() % w->ncorp);
        len = w->corp_len[c];
        memcpy(buf, w->corp[c], len);
        if (k < 4 && len > 0) {
            cnt = 1 + rnd() % 4;
            for (j = 0; j < cnt; j++) buf[rnd() % len] ^= (nox_u8)(1u << (rnd() % 8));
        } else if (k < 6) {
            len = (nox_u16)(rnd() % (len + 1));
        } else if (k < 8) {
            cnt = rnd() % 32;
            for (j = 0; j < cnt && len < NET_MESSAGE; j++) buf[len++] = (nox_u8)rnd();
        } else if (k < 9 && len > 0) {
            buf[0] = (nox_u8)(rnd() % 140);
        } else {
            len = (nox_u16)(rnd() % NET_MESSAGE);
            for (j = 0; j < len; j++) buf[j] = (nox_u8)rnd();
        }
        t += 1 + rnd() % 3;
        net_message(&fz->n, buf, len, t);
        if (i % 16 == 0) net_step(&fz->n, t);
        if (i % 64 == 0) {
            memset(&o, 0, sizeof o);
            o.code = (nox_u8)(kind == 0 ? LINK_PAUSE : (kind == 1 ? LINK_MOVE : LINK_BUILD));
            o.what = (nox_u8)(rnd() % 2);
            o.x = (nox_u8)rr(0, 31);
            o.y = (nox_u8)rr(0, 31);
            if (net_order(&fz->n, &o)) applied++;
            net_idle(&fz->n, t);
            if (rnd() % 8 == 0) net_line_lost(&fz->n, t);
        }
        if (i % 256 == 0) {
            rounds++;
            if (rnd() % 2) {
                make_hello(&h, NET_MAKE, 0, 0, 10);
                net_meet(&fz->n, &fz->ops, fz, &h, t);
            } else {
                net_alone(&fz->n, &fz->ops, fz, &w->st);
            }
        }
    }
    printf("fuzz: %u messages from a corpus of %d, %u rounds, %u orders accepted, last state %s\n",
           (unsigned)count, w->ncorp, (unsigned)rounds, (unsigned)applied, "reached without a crash");
    free_world(w);
    return 1;
}

static int mode_film(void) {
    struct scn sc;
    struct leg legs[2];
    struct world *w;
    struct eng *e0, *fe;
    struct net_film f;
    nox_u8 *file;
    net_u32 flen, at, steps, fsteps, flip = 0;
    int ok, found = 0, i;
    nox_u8 head[12];
    plain_scn(&sc);
    sc.film = 1;
    sc.target = 300;
    legs[0].base = 30; legs[0].jit = 5; legs[0].loss = 5; legs[0].stall = 0;
    legs[1].base = 60; legs[1].jit = 10; legs[1].loss = 5; legs[1].stall = 0;
    w = new_world(5u, &sc, legs);
    ok = run(w, LIMIT);
    e0 = w->e[0];
    if (!ok || !e0) die("the film war did not finish");
    net_report_end(&e0->n);
    net_report_head(head, FP);
    flen = 12 + e0->recn;
    file = malloc(flen);
    if (!file) die("out of memory");
    memcpy(file, head, 12);
    memcpy(file + 12, e0->rec, e0->recn);
    steps = net_steps(&e0->n);
    fe = new_eng(w, -1);
    /* the same file twice: once as it is, then with one order byte changed */
    for (i = 0; i < 2; i++) {
        if (i == 1) {
            /* a bundle with orders from the first half of the war: its last byte is an order byte */
            at = 12;
            found = 0;
            while (at < flen && !found) {
                nox_u8 t = file[at];
                net_u32 l;
                if (t == 1) {
                    l = 3 + get16(file + at + 1);
                } else if (t == 2) {
                    l = 4 + get16(file + at + 2);
                    if (get32(file + at + 4) < steps / 2 && get16(file + at + 9) > 0) {
                        flip = at + l - 1;
                        found = 1;
                        break;
                    }
                } else if (t == 3) {
                    l = 2 + 4 * file[at + 1];
                } else if (t == 4) {
                    l = 1;
                } else if (t == 5) {
                    l = 10;
                } else if (t == 6) {
                    l = 6;
                } else {
                    die("the file is not as the war wrote it");
                    l = 0;
                }
                at += l;
            }
            if (!found) die("no bundle with orders to change");
            file[flip] ^= 0x01;
        }
        memset(&f, 0, sizeof f);
        if (!net_film(&fe->n, &fe->ops, fe, &f, file, flen, FP)) { printf("film: the file was not read\n"); return 0; }
        while (net_film_step(&fe->n, &f)) { }
        fsteps = net_steps(&fe->n);
        if (i == 0) {
            ok = !f.bad && fsteps == steps && fe->fw == e0->fw;
            printf("film: as written: %s (bad %d, war steps %u), %u steps, %u bytes, state %s\n", ok ? "PASS" : "FAIL", f.bad, (unsigned)steps, (unsigned)fsteps, (unsigned)flen,
                   fe->fw == e0->fw ? "the same" : "DIFFERENT");
            if (!ok) { free(file); free_world(w); return 0; }
        } else {
            ok = f.bad != 0;
            printf("film: one order byte changed at %u: %s (bad %d)\n", (unsigned)flip, ok ? "FOUND" : "NOT FOUND", f.bad);
        }
    }
    free(file);
    free_world(w);
    return ok;
}

/* the draw: seats with slots of their own are turned round by bit 31, a shared side and a seat with nobody never are */
static int mode_draw(void) {
    static const nox_u8 slots[3][2] = {{0, 1}, {0, 0}, {0, NET_NOBODY}};
    int ok = 1, k, hi, bit, turned, good;
    for (k = 0; k < 3; k++) for (hi = 0; hi < 2; hi++) for (bit = 0; bit < 2; bit++) {
        struct net_start s;
        memset(&s, 0, sizeof s);
        s.side[0] = 2, s.side[1] = 1;
        s.slot[0] = slots[k][0], s.slot[1] = slots[k][1];
        s.front = NET_NOBODY, s.bits = (nox_u8)bit;
        s.draw = (hi ? 0x80000000UL : 0UL) | 5UL;
        net_start_draw(&s);
        turned = k == 0 && hi && bit;
        good = s.side[0] == (turned ? 1 : 2) && s.side[1] == (turned ? 2 : 1) && s.slot[0] == slots[k][turned ? 1 : 0]
            && s.slot[1] == slots[k][turned ? 0 : 1] && !s.bits && s.front == 17 + (s.draw >> 1) % 24;
        if (!good) printf("draw: slots %d %d, bit 31 %d, asked %d: sides %d %d slots %d %d row %d\n", slots[k][0], slots[k][1], hi, bit,
                          s.side[0], s.side[1], s.slot[0], s.slot[1], s.front), ok = 0;
    }
    printf("draw: %s\n", ok ? "PASS" : "FAIL");
    return ok;
}

#include "rules.inc"
#include "modes.inc"
#include "resume.inc"
#include "rooms.inc"

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "wars";
    net_u32 count = argc > 2 ? (net_u32)atol(argv[2]) : 0;
    int ok = 1;
    if (strcmp(mode, "wars") == 0) ok = mode_wars(count ? count : 100);
    else if (strcmp(mode, "breaks") == 0) ok = mode_breaks();
    else if (strcmp(mode, "waits") == 0) ok = mode_waits();
    else if (strcmp(mode, "fuzz") == 0) ok = mode_fuzz(count ? count : 1000000);
    else if (strcmp(mode, "film") == 0) ok = mode_film();
    else if (strcmp(mode, "rules") == 0) ok = mode_rules();
    else if (strcmp(mode, "long") == 0) ok = mode_long();
    else if (strcmp(mode, "alone") == 0) ok = mode_alone();
    else if (strcmp(mode, "resume") == 0) ok = mode_resume();
    else if (strcmp(mode, "resend") == 0) ok = mode_resend();
    else if (strcmp(mode, "wrong") == 0) ok = mode_wrong();
    else if (strcmp(mode, "filmclose") == 0) ok = mode_filmclose();
    else if (strcmp(mode, "journal") == 0) ok = mode_journal(count ? count : 200000);
    else if (strcmp(mode, "draw") == 0) ok = mode_draw();
    else if (strcmp(mode, "rooms") == 0) ok = mode_rooms();
    else if (strcmp(mode, "size") == 0) printf("sizeof(struct net) = %lu\n", (unsigned long)sizeof(struct net));
    else { fprintf(stderr, "sim: unknown mode %s\n", mode); return 3; }
    return ok ? 0 : 1;
}
