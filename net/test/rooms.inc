/* ---- rooms: a seat before its war and at its edges, one engine and the relay's messages written by hand (docs/RELAY.md): a room that waits
 * sends pings; a line lost in the room is come back to in the room; a journal whose sums differ stays stopped; a side is lost when the seat
 * left on it has given up and the other is closed, in both orders, and in a film of it. Included by sim.c after rules.inc. */
static int rm_pings, rm_ready, rm_starts, rm_bad, rm_not_same, rm_caught, rm_started;
static nox_u8 *rm_rec;
static net_u32 rm_n, rm_cap;

static void rm_send(void *who, const nox_u8 *m, nox_u16 n) {
    (void)who; (void)n;
    if (m[0] == 7) rm_pings++;
    if (m[0] == 4) rm_ready++;
    if (m[0] == 2) rm_starts++;
}
static void rm_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    (void)who; (void)seat; (void)value;
    if (news == NET_NEWS_BAD_MESSAGE) rm_bad++;
    if (news == NET_NEWS_NOT_SAME) rm_not_same++;
    if (news == NET_NEWS_CAUGHT_UP) rm_caught++;
    if (news == NET_NEWS_STARTED) rm_started++;
}
static void rm_keep(void *who, const nox_u8 *r, nox_u16 n) {
    (void)who;
    if (rm_n + n > rm_cap) {
        rm_cap = (rm_n + n) * 2;
        rm_rec = realloc(rm_rec, rm_cap);
        if (!rm_rec) die("out of memory");
    }
    memcpy(rm_rec + rm_n, r, n);
    rm_n += n;
}
static void rm_people(struct net *n, nox_u8 what, nox_u8 seat, int value) {   /* value -1: none */
    nox_u8 m[4];
    m[0] = 133; m[1] = what; m[2] = seat; m[3] = (nox_u8)value;
    net_message(n, m, (nox_u16)(value < 0 ? 3 : 4), rnow);
}
static void rm_meet(struct net *n, struct rwar *w, nox_u8 mode, nox_u8 seat) {
    struct net_hello h;
    nox_u8 m[26];
    memset(&h, 0, sizeof h);
    h.fingerprint = FP;
    h.mode = mode;
    h.pace = 10;
    net_meet(n, &rops, w, &h, rnow);
    m[0] = 129; m[1] = 1; m[2] = 0; m[3] = seat;
    memset(m + 4, 'A', 6);
    memset(m + 10, 0x55, 16);
    net_message(n, m, 26, rnow);
}
static void rm_clear(void) {
    memset(rn, 0, sizeof rn);
    memset(rw, 0, sizeof rw);
    rm_pings = rm_ready = rm_starts = rm_bad = rm_not_same = rm_caught = rm_started = 0;
    rm_n = 0;
    rnow = 1000;
}
static nox_u16 rm_journal_start(nox_u8 *m, const struct net_start *s) {        /* type, piece, last, then the start record */
    m[0] = 134; m[1] = 0; m[2] = 0; m[3] = 1;
    m[4] = NET_REC_START;
    put16(m + 5, NET_START_BYTES);
    net_start_write(m + 7, s);
    return 7 + NET_START_BYTES;
}
static nox_u16 rm_progress(nox_u8 *m, net_u32 a, net_u32 b) {
    m[0] = NET_REC_PROGRESS; m[1] = 2;
    put32(m + 2, a);
    put32(m + 6, b);
    m[10] = NET_REC_END;
    return 11;
}
static void rm_start_of(struct net_start *s) {
    memset(s, 0, sizeof *s);
    s->pace = 10;
    s->war = NET_WAR_SHARED;
    s->map = 1;
    s->side[1] = 1;
    s->front = 0;
    s->sums = 10;
}
/* seat 0 on a shared side, in a war; gives up at give_at and seat 1 is closed after its step close_at. The step where the side was lost, +1. */
static net_u32 rm_leave(net_u32 give_at, net_u32 close_at) {
    struct net *n = &rn[0];
    struct net_start s;
    struct link_order o;
    nox_u8 m[40];
    net_u32 k, lost = 0;
    rm_clear();
    rm_meet(n, &rw[0], NET_MAKE, 0);
    rm_start_of(&s);
    m[0] = 131;
    net_start_write(m + 1, &s);
    net_message(n, m, 1 + NET_START_BYTES, rnow);
    for (k = 0; k < 60; k++) {
        if (k < close_at) {
            m[0] = 132; m[1] = 1; put32(m + 2, k); m[6] = 0; put16(m + 7, 0);
            net_message(n, m, 9, rnow);
        } else if (k == close_at) {
            if (net_step(n, rnow) != NET_WAITING) return 0;       /* nothing of seat 1 here: the war stands still until it is closed */
            rm_people(n, 5, 1, 0);
        }
        if (k == give_at) {
            memset(&o, 0, sizeof o);
            o.code = LINK_GIVE_UP;
            if (!net_order(n, &o)) return 0;
        }
        rnow += 100;
        if (net_step(n, rnow) != NET_RAN) return 0;
        if (rw[0].lost_calls && !lost) lost = net_steps(n);
    }
    return rw[0].lost_calls == 1 && rw[0].lost_slot == 0 && !rm_bad ? lost : 0;
}
static int rm_film(net_u32 lost) {              /* the war just run, read back from its records: the side is lost at the same step */
    struct net_film f;
    nox_u8 *file;
    net_u32 at = 0;
    int ok;
    net_report_end(&rn[0]);
    file = malloc(12 + rm_n);
    if (!file) die("out of memory");
    net_report_head(file, FP);
    memcpy(file + 12, rm_rec, rm_n);
    memset(&rwa, 0, sizeof rwa);
    rwa.alone = 1;
    rops.send = 0; rops.tell = 0; rops.keep = 0;
    ok = net_film(&ra, &rops, &rwa, &f, file, 12 + rm_n, FP);
    while (ok && net_film_step(&ra, &f)) if (rwa.lost_calls && !at) at = net_steps(&ra);
    ok = ok && !f.bad && at == lost && rwa.lost_calls == 1 && rwa.ticks == rw[0].ticks;
    rops.send = rm_send; rops.tell = rm_tell; rops.keep = rm_keep;
    free(file);
    return ok;
}

static int mode_rooms(void) {
    int fails = 0, i;
    struct net *n = &rn[0];
    struct net_start s;
    nox_u8 m[80];
    nox_u16 l;
    net_u32 lost;
    rules_ops();
    rops.send = rm_send;
    rops.tell = rm_tell;
    rops.keep = rm_keep;

    /* 1. a host waits a minute for its friend: a ping every two seconds, so the relay (30 s) never finds the line silent */
    rm_clear();
    rm_meet(n, &rw[0], NET_MAKE, 0);
    for (i = 0; i < 600; i++) { rnow += 100; net_idle(n, rnow); }
    if (!rule_report("a room that waits a minute sends its pings", rm_pings >= 29 && rm_pings <= 30, "")) fails++;

    /* 2. the line is lost in the room, and the seat is back in it: ready and the start work again */
    rm_people(n, 1, 1, -1);
    rm_people(n, 2, 0, 1);
    rm_people(n, 2, 1, 1);
    net_line_lost(n, rnow);
    rm_start_of(&s);
    i = net_begin(n, &s) == 0;
    rm_meet(n, &rw[0], NET_COME_BACK, 0);
    m[0] = 134; m[1] = 0; m[2] = 0; m[3] = 1;
    l = (nox_u16)(4 + rm_progress(m + 4, 0, 0));
    net_message(n, m, l, rnow);
    i = i && net_begin(n, &s) == 0;              /* who is here and ready comes after the journal */
    rm_people(n, 2, 0, 1);
    rm_people(n, 2, 1, 1);
    rm_people(n, 1, 1, -1);
    net_ready(n, 1);
    i = i && rm_ready == 1 && net_begin(n, &s) == 1 && rm_starts == 1;
    m[0] = 131;
    net_start_write(m + 1, &s);
    net_message(n, m, 1 + NET_START_BYTES, rnow);
    if (!rule_report("a line lost in the room: back in the room, and the war begins", i && rm_started == 1 && !rm_bad && !rm_caught, "")) fails++;

    /* 3. the other leaves the room and another comes: the ready of the first is not the second's */
    rm_clear();
    rm_meet(n, &rw[0], NET_MAKE, 0);
    rm_people(n, 1, 1, -1);
    rm_people(n, 2, 0, 1);
    rm_people(n, 2, 1, 1);
    rm_people(n, 3, 1, -1);
    rm_people(n, 1, 1, -1);
    if (!rule_report("a new guest is not ready because the last one was", net_begin(n, &s) == 0, "")) fails++;

    /* 4. a journal with a sum that is not ours: the war stops and stays stopped */
    rm_clear();
    rm_meet(n, &rw[0], NET_COME_BACK, 0);
    l = rm_journal_start(m, &s);
    m[l++] = NET_REC_BUNDLE; m[l++] = 1; put16(m + l, 15); l = (nox_u16)(l + 2);
    put32(m + l, 0); m[l + 4] = 2; put32(m + l + 5, 0); put32(m + l + 9, 0xDEADBEEFul); put16(m + l + 13, 0);
    l = (nox_u16)(l + 15);
    l = (nox_u16)(l + rm_progress(m + l, 40, 40));
    net_message(n, m, l, rnow);
    if (!rule_report("a journal whose sums differ: told once, and stopped for good",
                     rm_not_same == 1 && !rm_caught && net_step(n, rnow) == NET_STOPPED, "")) fails++;

    /* 5. a shared side: the other seat is closed, then the one that is left gives up; and the other way round */
    lost = rm_leave(30, 20);
    if (!rule_report("shared side: the other is closed, the last gives up: lost once", lost > 30 && lost < 40, "")) fails++;
    if (!rule_report("the same war read back from its file", rm_film(lost), "")) fails++;
    lost = rm_leave(10, 20);
    if (!rule_report("shared side: one has given up, the other is closed: lost then", lost == 21, "")) fails++;
    if (!rule_report("the same war read back from its file", rm_film(lost), "")) fails++;
    free(rm_rec);
    return fails == 0;
}
