/* ---- long and alone: two more modes of sim.c. Included by sim.c after rules.inc; it uses sim.c's helpers (put16, put32).
 *   long   a bundle from the other seat with more order bytes than NET_ORDERS: read up to NET_ORDERS, whole orders only, and
 *          reported (NET_NEWS_BAD_MESSAGE, value 132); the war goes on at once, so nothing waits for ever. A bundle within the
 *          limit is not reported.
 *   alone  a war alone: pause, orders given in a pause, speed 1, 2 and 4 (3 refused), giving up; the lead is 0 always, and an
 *          order given before net_step is carried out in that very step. */

/* ---- long ---- */
static int lg_orders, lg_bad, lg_bad_value;

static void lg_start(void *who, const struct net_start *s) { (void)who; (void)s; }
static nox_u8 lg_order(void *who, nox_u8 slot, const struct link_order *o) { (void)who; (void)slot; (void)o; lg_orders++; return 0; }
static void lg_tick(void *who) { (void)who; }
static net_u32 lg_sum(void *who) { (void)who; return 0; }
static nox_u8 lg_over(void *who) { (void)who; return 0; }
static void lg_lost(void *who, nox_u8 slot) { (void)who; (void)slot; }
static void lg_computer(void *who, nox_u8 slot, nox_u8 level) { (void)who; (void)slot; (void)level; }
static void lg_send(void *who, const nox_u8 *m, nox_u16 n) { (void)who; (void)m; (void)n; }
static void lg_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    (void)who;
    (void)seat;
    if (news == NET_NEWS_BAD_MESSAGE) { lg_bad++; lg_bad_value = value; }
}

static const struct net_war lg_war = { lg_start, lg_order, lg_tick, lg_sum, lg_over, lg_lost, lg_computer, lg_send, 0, lg_tell, 0 };

/* A message from seat 1 for step s with count stops (6 bytes each) as its orders; the length field is the orders' length. */
static nox_u16 lg_bundle(nox_u8 *m, net_u32 s, nox_u16 bytes) {
    nox_u16 i;
    m[0] = 132;                         /* bundle, from the relay */
    m[1] = 1;                           /* seat 1 */
    put32(m + 2, s);
    m[6] = 0;                           /* no flags */
    put16(m + 7, bytes);
    for (i = 0; i < bytes; i++) m[9 + i] = 0;   /* stops (code 0, mask 0), six bytes each */
    return (nox_u16)(9 + bytes);
}

static int mode_long(void) {
    static struct net n;
    struct net_hello h;
    struct net_start st;
    nox_u8 m[NET_MESSAGE];
    int ok = 1;
    int i;
    memset(&h, 0, sizeof h);
    h.mode = NET_MAKE;
    h.pace = 10;
    net_meet(&n, &lg_war, 0, &h, 0);
    m[0] = 129;                         /* welcome: seat 0 of a new room */
    put16(m + 1, NET_PROTOCOL);
    m[3] = 0;
    memset(m + 4, 'A', 6);
    memset(m + 10, 7, 16);
    net_message(&n, m, 26, 0);
    m[0] = 133; m[1] = 1; m[2] = 1;     /* people: seat 1 has joined */
    net_message(&n, m, 3, 0);
    memset(&st, 0, sizeof st);
    st.pace = 10;
    st.sums = 10;
    st.war = NET_WAR_DUEL;
    st.side[0] = 0;
    st.side[1] = 1;
    st.slot[0] = 0;
    st.slot[1] = 1;
    st.front = NET_NOBODY;
    m[0] = 131;                         /* start, from the relay */
    net_start_write(m + 1, &st);
    net_message(&n, m, (nox_u16)(1 + NET_START_BYTES), 0);
    if (net_steps(&n) != 0) { printf("long: the war did not begin\n"); return 0; }

    /* step 0: 50 stops = 300 bytes, more than NET_ORDERS: the 10 whole ones that fit are read, and it is reported once */
    net_message(&n, m, lg_bundle(m, 0, 300), 0);
    if (net_step(&n, 0) != NET_RAN) { printf("long: step 0 waits for a long bundle\n"); ok = 0; }
    printf("long: 300 bytes from the other seat: %d orders read, reported %d time(s) with %d\n", lg_orders, lg_bad, lg_bad_value);
    if (lg_orders != NET_ORDERS / 6 || lg_bad != 1 || lg_bad_value != 132) ok = 0;

    /* step 1: as many stops as fit in NET_ORDERS (10): all read, nothing reported */
    lg_orders = 0;
    lg_bad = 0;
    net_message(&n, m, lg_bundle(m, 1, NET_ORDERS / 6 * 6), 0);
    if (net_step(&n, 0) != NET_RAN) ok = 0;
    if (lg_orders != NET_ORDERS / 6 || lg_bad != 0) { printf("long: a bundle within the limit is not read in full\n"); ok = 0; }

    /* step 2: a bundle of 3 bytes that is not a whole order is read as far as it goes and reported */
    lg_orders = 0;
    m[0] = 132; m[1] = 1; put32(m + 2, 2); m[6] = 0; put16(m + 7, 3); m[9] = 0; m[10] = 0; m[11] = 0;
    net_message(&n, m, 12, 0);
    if (net_step(&n, 0) != NET_RAN) ok = 0;
    if (lg_orders != 0 || lg_bad != 1) { printf("long: a cut order is not reported\n"); ok = 0; }
    for (i = 3; i < 6; i++) {
        /* the rest of the war: empty bundles, so it goes on */
        m[0] = 132; m[1] = 1; put32(m + 2, (net_u32)i); m[6] = 0; put16(m + 7, 0);
        net_message(&n, m, 9, 0);
        if (net_step(&n, 0) != NET_RAN) ok = 0;
    }
    if (net_steps(&n) != 6) ok = 0;
    printf("long: %s\n", ok ? "PASS" : "FAIL");
    return ok;
}

/* ---- alone ---- */
struct aw_war { net_u32 ticks, done_n, done_step, done_answer, lost_calls, lost_slot; };
static struct net *aw_net;

static void aw_start(void *who, const struct net_start *s) { (void)who; (void)s; }
static nox_u8 aw_order(void *who, nox_u8 slot, const struct link_order *o) { (void)who; (void)slot; (void)o; return 0; }
static void aw_tick(void *who) { ((struct aw_war *)who)->ticks++; }
static net_u32 aw_sum(void *who) { (void)who; return 0; }
static nox_u8 aw_over(void *who) { (void)who; return 0; }
static void aw_lost(void *who, nox_u8 slot) { struct aw_war *w = who; w->lost_calls++; w->lost_slot = slot; }
static void aw_computer(void *who, nox_u8 slot, nox_u8 level) { (void)who; (void)slot; (void)level; }
static void aw_send(void *who, const nox_u8 *m, nox_u16 n) { (void)who; (void)m; (void)n; }
static void aw_done(void *who, nox_u8 seat, const struct link_order *o, nox_u8 answer) {
    struct aw_war *w = who;
    (void)seat;
    (void)o;
    w->done_n++;
    w->done_step = net_steps(aw_net);   /* during the step: the step that carries the order out */
    w->done_answer = answer;
}

static const struct net_war aw_ops = { aw_start, aw_order, aw_tick, aw_sum, aw_over, aw_lost, aw_computer, aw_send, 0, 0, aw_done };

/* Gives the order, runs one step, and checks that the order was carried out in that very step. */
static int aw_step(struct net *n, struct aw_war *w, const struct link_order *o, nox_u8 want_answer, int *paused) {
    net_u32 s = net_steps(n);
    net_u32 before = w->done_n;
    if (o && !net_order(n, o)) return 0;
    if (net_step(n, 0) != NET_RAN) return 0;
    if (o && (w->done_n != before + 1 || w->done_step != s || w->done_answer != want_answer)) return 0;
    if (net_paused(n)) (*paused)++;
    return 1;
}

static int mode_alone(void) {
    static struct net a;
    static struct aw_war w;
    struct net_start st;
    struct link_order o;
    int ok = 1, paused = 0, i;
    net_u32 total;
    memset(&st, 0, sizeof st);
    st.pace = 10;
    st.sums = 10;
    st.war = NET_WAR_ALONE;
    st.side[0] = 0;
    st.side[1] = 1;
    st.slot[0] = 0;
    st.slot[1] = NET_NOBODY;
    st.level = 1;
    st.front = NET_NOBODY;
    memset(&w, 0, sizeof w);
    aw_net = &a;
    net_alone(&a, &aw_ops, &w, &st);
    if (net_lead(&a) != 0 || net_speed(&a) != 1 || net_paused(&a)) ok = 0;
    for (i = 0; i < 10; i++) if (!aw_step(&a, &w, 0, 0, &paused)) ok = 0;
    if (w.ticks != 10) { printf("alone: 10 steps, %u ticks\n", (unsigned)w.ticks); ok = 0; }

    /* a pause, with an order given in it (stop) and one more pause step */
    memset(&o, 0, sizeof o);
    o.code = LINK_PAUSE;
    o.what = 1;
    if (!aw_step(&a, &w, &o, 0, &paused) || !net_paused(&a)) { printf("alone: the pause order is not in its step\n"); ok = 0; }
    memset(&o, 0, sizeof o);
    o.code = LINK_STOP;
    if (!aw_step(&a, &w, &o, 0, &paused)) { printf("alone: an order in a pause is not in its step\n"); ok = 0; }
    for (i = 0; i < 4; i++) if (!aw_step(&a, &w, 0, 0, &paused)) ok = 0;
    if (w.ticks != 10) { printf("alone: a tick ran in a pause (%u)\n", (unsigned)w.ticks); ok = 0; }

    /* the pause goes off; speeds 2 and 4 are kept, 3 is refused and nothing changes */
    memset(&o, 0, sizeof o);
    o.code = LINK_PAUSE;
    o.what = 0;
    if (!aw_step(&a, &w, &o, 0, &paused) || net_paused(&a)) { printf("alone: the pause does not go off\n"); ok = 0; }
    memset(&o, 0, sizeof o);
    o.code = LINK_SPEED;
    o.what = 2;
    if (!aw_step(&a, &w, &o, 0, &paused) || net_speed(&a) != 2) { printf("alone: speed 2 is not kept\n"); ok = 0; }
    o.what = 3;
    if (!aw_step(&a, &w, &o, LINK_NO, &paused) || net_speed(&a) != 2) { printf("alone: speed 3 is not refused\n"); ok = 0; }
    o.what = 4;
    if (!aw_step(&a, &w, &o, 0, &paused) || net_speed(&a) != 4) { printf("alone: speed 4 is not kept\n"); ok = 0; }
    o.what = 1;
    if (!aw_step(&a, &w, &o, 0, &paused) || net_speed(&a) != 1) { printf("alone: speed 1 is not back\n"); ok = 0; }
    for (i = 0; i < 5; i++) if (!aw_step(&a, &w, 0, 0, &paused)) ok = 0;

    /* giving up: the only seat's slot has lost, once */
    memset(&o, 0, sizeof o);
    o.code = LINK_GIVE_UP;
    if (!aw_step(&a, &w, &o, 0, &paused)) ok = 0;
    if (w.lost_calls != 1 || w.lost_slot != 0) { printf("alone: giving up: %u calls, slot %u\n", (unsigned)w.lost_calls, (unsigned)w.lost_slot); ok = 0; }
    for (i = 0; i < 3; i++) if (!aw_step(&a, &w, 0, 0, &paused)) ok = 0;
    if (w.lost_calls != 1) ok = 0;

    total = net_steps(&a);
    if (w.ticks != total - (net_u32)paused) {
        printf("alone: %u ticks for %u steps with %d in a pause\n", (unsigned)w.ticks, (unsigned)total, paused);
        ok = 0;
    }
    if (net_lead(&a) != 0) ok = 0;
    printf("alone: %u steps, %u ticks, %d in a pause, %u orders carried out, pause, speed 1/2/4, give up, lead 0: %s\n",
           (unsigned)total, (unsigned)w.ticks, paused, (unsigned)w.done_n, ok ? "PASS" : "FAIL");
    return ok;
}
