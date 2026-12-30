/* ---- rules: the engine's own orders, scripted. Two engines wired straight together (no lines, no delay), and one alone.
 * Each check is made where the plan says it: a draw, a give up on a shared side, a pause given by both in one step, a
 * speed alone. The two engines must end with the same trail (every order's seat, code and answer, in the order run) and the
 * same sums; a check that the plan states is written out in the table below. Included by sim.c. */
#define RQ 256
struct rwar {
    net_u32 trail;                      /* every order carried out and its answer, in order: equal on both machines or it differs */
    net_u32 ticks;
    int over, lost_calls, lost_slot, alone, me, done_calls;
};
static struct net rn[2];
static struct net ra;                   /* alone */
static struct rwar rw[2];
static struct rwar rwa;
static struct net_war rops;
static struct rq { nox_u8 b[NET_MESSAGE]; nox_u16 n; int to; } rqueue[RQ];
static int rqh, rqt;
static net_u32 rnow;

static void rqpush(int to, const nox_u8 *b, nox_u16 n) {
    if ((rqt + 1) % RQ == rqh) die("rules: the wire queue is full");
    memcpy(rqueue[rqt].b, b, n);
    rqueue[rqt].n = n;
    rqueue[rqt].to = to;
    rqt = (rqt + 1) % RQ;
}

static void rpump(void) {
    while (rqh != rqt) {
        struct rq *q = &rqueue[rqh];
        rqh = (rqh + 1) % RQ;
        net_message(&rn[q->to], q->b, q->n, rnow);
    }
}

static void r_start(void *who, const struct net_start *s) { (void)who; (void)s; }
static nox_u8 r_order(void *who, nox_u8 slot, const struct link_order *o) {
    struct rwar *w = who;
    w->trail = w->trail * 31u + o->code * 7u + slot + 1u;
    return 0;
}
static void r_tick(void *who) { ((struct rwar *)who)->ticks++; }
static net_u32 r_sum(void *who) { struct rwar *w = who; return w->trail ^ (w->ticks * 2654435761u); }
static nox_u8 r_over(void *who) { return (nox_u8)((struct rwar *)who)->over; }
static void r_lost(void *who, nox_u8 slot) {
    struct rwar *w = who;
    w->over = 1;
    w->lost_calls++;
    w->lost_slot = slot;
}
static void r_computer(void *who, nox_u8 slot, nox_u8 level) { (void)who; (void)slot; (void)level; }
static void r_send(void *who, const nox_u8 *m, nox_u16 n) {
    struct rwar *w = who;
    nox_u8 out[NET_MESSAGE];
    int from = w->me;
    if (w->alone) return;
    if (m[0] == 3) {                     /* a bundle: the relay passes it on to the other seat as 132 */
        out[0] = 132;
        out[1] = (nox_u8)from;
        memcpy(out + 2, m + 1, n - 1);
        rqpush(1 - from, out, (nox_u16)(n + 1));
    } else if (m[0] == 2) {              /* the start: to both as 131 */
        out[0] = 131;
        memcpy(out + 1, m + 1, n - 1);
        rqpush(0, out, n);
        rqpush(1, out, n);
    }
}
static void r_done(void *who, nox_u8 seat, const struct link_order *o, nox_u8 answer) {
    struct rwar *w = who;
    w->trail = w->trail * 37u + seat * 3u + o->code + answer * 11u + 1u;
    w->done_calls++;
}

static void rules_ops(void) {
    memset(&rops, 0, sizeof rops);
    rops.start = r_start;
    rops.order = r_order;
    rops.tick = r_tick;
    rops.sum = r_sum;
    rops.over = r_over;
    rops.lost = r_lost;
    rops.computer = r_computer;
    rops.send = r_send;
    rops.done = r_done;
}

static void rules_setup(int shared, nox_u8 slot1) {
    struct net_hello h;
    struct net_start s;
    nox_u8 m[40];
    int x;
    rnow = 1000;
    memset(rn, 0, sizeof rn);
    memset(rw, 0, sizeof rw);
    rqh = rqt = 0;
    rw[0].me = 0;
    rw[1].me = 1;
    memset(&h, 0, sizeof h);
    h.fingerprint = FP;
    h.mode = NET_MAKE;
    h.machine = 2;
    h.pace = 10;
    net_meet(&rn[0], &rops, &rw[0], &h, rnow);
    h.mode = NET_JOIN;
    net_meet(&rn[1], &rops, &rw[1], &h, rnow);
    for (x = 0; x < 2; x++) {            /* the relay's welcome: protocol, seat, code, secret */
        m[0] = 129; m[1] = 1; m[2] = 0; m[3] = (nox_u8)x;
        memset(m + 4, 'A', 6);
        memset(m + 10, 0x55, 16);
        net_message(&rn[x], m, 26, rnow);
    }
    m[0] = 133; m[1] = 1; m[2] = 1;      /* seat 1 joined */
    net_message(&rn[0], m, 3, rnow);
    net_message(&rn[1], m, 3, rnow);
    for (x = 0; x < 2; x++) {            /* both ready */
        m[0] = 133; m[1] = 2; m[2] = (nox_u8)x; m[3] = 1;
        net_message(&rn[0], m, 4, rnow);
        net_message(&rn[1], m, 4, rnow);
    }
    memset(&s, 0, sizeof s);
    s.pace = 10;
    s.war = shared ? NET_WAR_SHARED : NET_WAR_DUEL;
    s.map = 1;
    s.side[0] = 0;
    s.side[1] = 1;
    s.slot[0] = 0;
    s.slot[1] = slot1;
    s.front = NET_NOBODY;
    s.sums = 10;
    if (!net_begin(&rn[0], &s)) die("rules: the war does not begin");
    rpump();
}

/* Runs both engines until each has run steps steps, delivering the wire between. */
static void rules_go(net_u32 steps) {
    int i, progress;
    for (i = 0; i < 100000; i++) {
        int e;
        progress = 0;
        for (e = 0; e < 2; e++) {
            while (net_steps(&rn[e]) < steps && net_step(&rn[e], rnow) == NET_RAN) progress = 1;
        }
        rpump();
        if (!progress && rqh == rqt && net_steps(&rn[0]) >= steps && net_steps(&rn[1]) >= steps) return;
        rnow += 10;
    }
    die("rules: the war does not get to the step");
}

static void rules_order(int seat, nox_u8 code, nox_u8 what) {
    struct link_order o;
    memset(&o, 0, sizeof o);
    o.code = code;
    o.what = what;
    o.x = 5;                             /* a place inside the ring, for the orders that have one */
    o.y = 5;
    if (!net_order(&rn[seat], &o)) die("rules: an order was refused");
}

static int rules_same(void) {
    return net_steps(&rn[0]) == net_steps(&rn[1]) && rw[0].trail == rw[1].trail && rw[0].ticks == rw[1].ticks &&
           rw[0].over == rw[1].over && rw[0].lost_calls == rw[1].lost_calls && rw[0].lost_slot == rw[1].lost_slot &&
           net_paused(&rn[0]) == net_paused(&rn[1]) && net_speed(&rn[0]) == net_speed(&rn[1]);
}

static int rule_report(const char *name, int ok, const char *note) {
    printf("%-58s %s  %s\n", name, ok ? "PASS" : "FAIL", note);
    return ok;
}

static int mode_rules(void) {
    int fails = 0;
    struct net_start s;
    struct link_order o;
    char note[160];
    rules_ops();
    /* 1. alone: speed 1, 2 and 4 are the plan's; 3 is not and must not change the speed */
    {
        int ok = 1;
        nox_u8 sp[3] = { 3, 2, 4 };
        int i;
        for (i = 0; i < 3; i++) {
            memset(&s, 0, sizeof s);
            s.pace = 10; s.war = NET_WAR_ALONE; s.map = 1; s.side[0] = 0; s.side[1] = 1;
            s.slot[0] = 0; s.slot[1] = NET_NOBODY; s.front = NET_NOBODY; s.sums = 10;
            memset(&rwa, 0, sizeof rwa);
            rwa.alone = 1;
            rnow = 1000;
            memset(&ra, 0, sizeof ra);
            net_alone(&ra, &rops, &rwa, &s);
            memset(&o, 0, sizeof o);
            o.code = LINK_SPEED;
            o.what = sp[i];
            net_order(&ra, &o);
            net_step(&ra, rnow);
            net_step(&ra, rnow + 100);
            if (sp[i] == 3 && net_speed(&ra) != 1) ok = 0;
            if (sp[i] == 2 && net_speed(&ra) != 2) ok = 0;
            if (sp[i] == 4 && net_speed(&ra) != 4) ok = 0;
        }
        sprintf(note, "speed alone: 3 refused, 2 and 4 kept");
        if (!rule_report("alone: speed 3 is refused, 2 and 4 are kept", ok, note)) fails++;
    }
    /* 2. duel: both draw in one bundle, seat 1 also moves in it: a draw, at the same step on both, and the same trail */
    rules_setup(0, 1);
    rules_order(0, LINK_DRAW, 1);
    rules_order(1, LINK_DRAW, 1);
    rules_order(1, LINK_LOOK, 0);
    rules_go(30);
    if (!rule_report("duel: a draw offered by both in one step is a draw",
                     rw[0].lost_calls == 1 && rw[1].lost_calls == 1 && rw[0].lost_slot == NET_NOBODY &&
                     rw[1].lost_slot == NET_NOBODY && rules_same(), "")) fails++;
    /* 3. duel: a draw offered and taken back in one bundle: no draw; the other's offer alone does not end it */
    rules_setup(0, 1);
    rules_order(0, LINK_DRAW, 1);
    rules_order(0, LINK_DRAW, 0);
    rules_order(1, LINK_DRAW, 1);
    rules_go(30);
    if (!rule_report("duel: a draw offered and taken back is no draw",
                     rw[0].lost_calls == 0 && rw[1].lost_calls == 0 && !rw[0].over && rules_same(), "")) fails++;
    /* 4. shared side (two seats, slot 0): one seat gives up, nothing; the second, the side is lost once, on both */
    rules_setup(1, 0);
    rules_order(0, LINK_GIVE_UP, 0);
    rules_go(30);
    if (!rule_report("shared side: one of two gives up, the side stands",
                     rw[0].lost_calls == 0 && rw[1].lost_calls == 0 && rules_same(), "")) fails++;
    rules_order(1, LINK_GIVE_UP, 0);
    rules_go(60);
    if (!rule_report("shared side: the second gives up, the side is lost once",
                     rw[0].lost_calls == 1 && rw[1].lost_calls == 1 && rw[0].lost_slot == 0 && rw[1].lost_slot == 0 &&
                     rules_same(), "")) fails++;
    /* 5. pause: both give one in the same bundle; seat 1 is last in an even step, so the pause is 0 */
    rules_setup(0, 1);
    rules_order(0, LINK_PAUSE, 1);
    rules_order(1, LINK_PAUSE, 0);
    rules_go(4);
    if (!rule_report("pause given by both in one step: both machines agree",
                     net_paused(&rn[0]) == 0 && net_paused(&rn[1]) == 0 && rules_same(), "")) fails++;
    /* 7. duel at pace 10: speed 2 and 4 are refused from seat 0; seat 1 may not change the speed at all */
    rules_setup(0, 1);
    rules_order(0, LINK_SPEED, 2);
    rules_order(0, LINK_SPEED, 4);
    rules_order(1, LINK_SPEED, 2);
    rules_go(6);
    if (!rule_report("duel at pace 10: speed 2 or 4, or from seat 1, is refused",
                     net_speed(&rn[0]) == 1 && net_speed(&rn[1]) == 1 && rules_same(), "")) fails++;
    /* 6. the same bundle has a draw and a give up of both slots: a draw (both slots lost), once, and the war stops moving on */
    rules_setup(0, 1);
    rules_order(0, LINK_GIVE_UP, 0);
    rules_order(1, LINK_GIVE_UP, 0);
    rules_order(1, LINK_LOOK, 0);
    rules_go(20);
    if (!rule_report("both sides give up in one step: a draw, once, same on both",
                     rw[0].lost_calls == 1 && rw[1].lost_calls == 1 && rw[0].lost_slot == NET_NOBODY &&
                     rw[1].lost_slot == NET_NOBODY && rules_same(), "")) fails++;
    return fails == 0;
}
