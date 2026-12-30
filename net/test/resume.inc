/* ---- resume and resend: two more modes of sim.c. Included by sim.c after modes.inc; it uses sim.c's helpers.
 *   resume  a seat is closed after its line broke; the computer takes its slot; the war runs on 50 steps or more; then the
 *           survivor's process dies and a NEW process comes back through the journal. Up to the steps its journal holds, its
 *           sums and its computer are those of an engine that never fell out (the same run with no death), and no order is
 *           carried out twice. Past that point the orders the dead process had not sent are gone with it, so the wars part.
 *   resend  a bundle that is sent again after a cut carries its sum (flags, step and value, the same bytes as before); a receiver
 *           that has the bundles in order, or all of them before it runs a step, finds a changed sum in just that bundle. */

/* ---- resume ---- */
#define RS_BREAK 20u            /* seat 1's line breaks at this step: it is closed after the silence time, then the computer takes it */
#define RS_TARGET 190u          /* steps both wars must reach (the lead is still 3 or more: no time-based lowering before 20 s) */
#define RS_KILL 175u            /* seat 0's process dies at this step, after the computer's 50 steps */

static void rs_scn(struct scn *sc, net_u32 kill) {
    plain_scn(sc);
    sc->victims = 2;
    sc->never = 2;
    sc->break_at = RS_BREAK;
    sc->close = 1;
    sc->orders = 0;
    sc->step_orders = 1;
    sc->target = RS_TARGET;
    sc->kill0_at = kill;
    sc->fresh = kill ? 1 : 0;
    sc->back_after = 3000;
    sc->capture = 0;
}

static int mode_resume(void) {
    static const struct leg legs_def = { 40, 8, 5, 0 };
    struct scn sa, sb;
    struct leg legs[2];
    struct world *wa, *wb;
    struct eng *ea, *old, *fresh;
    int ok = 1, i, same_old = 0, same_fresh = 0;
    net_u32 seed = 21u;
    legs[0] = legs_def;
    legs[1] = legs_def;

    /* A: the same war, and the survivor never falls out */
    rs_scn(&sa, 0);
    wa = new_world(seed, &sa, legs);
    if (!run(wa, LIMIT) || !wa->e[0] || !wa->e[0]->recorded) { printf("resume: the war without a death did not finish (steps %u, closed %d, ordered %d, computers %d, broke %d, not same %d, bad %d, stopped %d, lost %d)\n", wa->e[0] ? (unsigned)net_steps(&wa->e[0]->n) : 0u, wa->e[0] ? wa->e[0]->closed_seen[1] : -1, wa->closed_ordered, wa->e[0] ? wa->e[0]->computers : -1, wa->broke[1], wa->e[0] ? wa->e[0]->not_same : -1, wa->e[0] ? wa->e[0]->bad : -1, wa->e[0] ? wa->e[0]->stopped : -1, wa->e[0] ? wa->e[0]->lost : -1); free_world(wa); return 0; }
    ea = wa->e[0];
    if (!wa->closed_ordered || ea->computers != 1 || ea->comp_step == 0) { printf("resume: the computer did not take the closed slot\n"); free_world(wa); return 0; }

    /* B: the survivor's process dies at RS_KILL and a new process comes back from the journal */
    rs_scn(&sb, RS_KILL);
    wb = new_world(seed, &sb, legs);
    run(wb, LIMIT);
    old = wb->all[0];                       /* the first engine made: seat 0's old process */
    fresh = wb->e[0];                       /* the process that came back */
    if (!old || !fresh || fresh == old) { printf("resume: no fresh process came back\n"); free_world(wa); free_world(wb); return 0; }
    if (!fresh->recorded) { printf("resume: the new process did not reach step %u\n", (unsigned)RS_TARGET); ok = 0; }
    if (fresh->bad || fresh->not_same || fresh->room_over) { printf("resume: the new process has bad %d, not same %d, room over %d\n", fresh->bad, fresh->not_same, fresh->room_over); ok = 0; }
    if (old->comp_step != ea->comp_step || fresh->comp_step != ea->comp_step) {
        printf("resume: the computer took the slot at step %u (never fell out), %u (old process), %u (new process)\n",
               (unsigned)(ea->comp_step - 1), (unsigned)(old->comp_step - 1), (unsigned)(fresh->comp_step - 1));
        ok = 0;
    }
    if (ea->comp_step - 1 + 50 > RS_KILL) { printf("resume: the war ran only %u steps with the computer before the death\n", (unsigned)(RS_KILL - (ea->comp_step - 1))); ok = 0; }

    /* the sums up to the steps the journal holds (the death step plus the two steps whose bundles were closed) are the same */
    for (i = 0; i < old->nlog; i++) {
        int j, found = 0;
        if (old->lg_step[i] + 2 >= RS_KILL + 3) break;
        for (j = 0; j < ea->nlog && !found; j++) {
            if (ea->lg_step[j] != old->lg_step[i]) continue;
            found = 1;
            if (ea->lg_sum[j] != old->lg_sum[i] || ea->lg_applied[j] != old->lg_applied[i]) {
                printf("resume: the old process differs from the war at step %u\n", (unsigned)old->lg_step[i]);
                ok = 0;
            } else {
                same_old++;
            }
        }
    }
    for (i = 0; i < fresh->nlog; i++) {
        int j, found = 0;
        if (fresh->lg_step[i] + 2 >= RS_KILL + 3) break;
        for (j = 0; j < ea->nlog && !found; j++) {
            if (ea->lg_step[j] != fresh->lg_step[i]) continue;
            found = 1;
            if (ea->lg_sum[j] != fresh->lg_sum[i]) {
                printf("resume: the new process has another sum at step %u: %08x, the war %08x\n", (unsigned)fresh->lg_step[i],
                       (unsigned)fresh->lg_sum[i], (unsigned)ea->lg_sum[j]);
                ok = 0;
            } else if (ea->lg_applied[j] != fresh->lg_applied[i]) {
                printf("resume: the new process carried out %u orders at step %u, the war %u (an order twice or lost)\n",
                       (unsigned)fresh->lg_applied[i], (unsigned)fresh->lg_step[i], (unsigned)ea->lg_applied[j]);
                ok = 0;
            } else {
                same_fresh++;
            }
        }
    }
    if (same_fresh < 15 || same_old < 15) { printf("resume: too few sums compared (%d old, %d new)\n", same_old, same_fresh); ok = 0; }
    printf("resume: seat 0 dies at step %u, the computer took seat 1 at step %u (%u steps before), %d sums of the old process and %d of the\n"
           "        new one match the war that never fell out, the computer at the same step, the new process at step %u: %s\n",
           (unsigned)RS_KILL, (unsigned)(ea->comp_step - 1), (unsigned)(RS_KILL - (ea->comp_step - 1)), same_old, same_fresh,
           (unsigned)net_steps(&fresh->n), ok ? "PASS" : "FAIL");
    free_world(wa);
    free_world(wb);
    return ok;
}

/* ---- resend ---- */
#define NET_S_WAR 3             /* net.c's state of a war in progress (private to net.c: the test looks at it here) */

/* A war alone with a hash of the orders carried out: two engines of one war have the same hash at every step. */
struct rz_war { net_u32 h, ticks, not_same, bad; };

static void rz_start(void *who, const struct net_start *s) { (void)who; (void)s; }
static nox_u8 rz_order(void *who, nox_u8 slot, const struct link_order *o) {
    struct rz_war *w = who;
    nox_u8 i;
    w->h = mix(w->h, slot);
    w->h = mix(w->h, o->code);
    for (i = 0; i < LINK_MASK; i++) w->h = mix(w->h, o->mask[i]);
    w->h = mix(mix(w->h, o->what), mix(o->kind, mix(o->x, o->y)));
    return 0;
}
static void rz_tick(void *who) { struct rz_war *w = who; w->ticks++; w->h = mix(w->h, 0x7431u); }
static net_u32 rz_sum(void *who) { struct rz_war *w = who; return w->h; }
static nox_u8 rz_over(void *who) { (void)who; return 0; }
static void rz_lost(void *who, nox_u8 slot) { (void)who; (void)slot; }
static void rz_computer(void *who, nox_u8 slot, nox_u8 level) { (void)who; (void)slot; (void)level; }
static void rz_send(void *who, const nox_u8 *m, nox_u16 len) {
    struct rz_war *w = who;
    (void)m;
    (void)len;
    (void)w;
}
static void rz_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) {
    struct rz_war *w = who;
    (void)seat;
    (void)value;
    if (news == NET_NEWS_NOT_SAME) w->not_same++;
    if (news == NET_NEWS_BAD_MESSAGE) w->bad++;
}

static const struct net_war rz_ops = { rz_start, rz_order, rz_tick, rz_sum, rz_over, rz_lost, rz_computer, rz_send, 0, rz_tell, 0 };

/* the messages the sender sent: its bundles, by step (the same order as the steps) */
#define RZ_MAX 64
static nox_u8 rz_cap[RZ_MAX][NET_MESSAGE];
static nox_u16 rz_cap_n[RZ_MAX];
static int rz_cap_k;
static net_u32 rz_sent_sum[4];          /* the sender's sum at steps 10, 20, 30 (index by step / 10) */
static struct rz_war rz_sender;

static void rz_send_cap(void *who, const nox_u8 *m, nox_u16 len) {
    (void)who;
    if (m[0] == 3 && rz_cap_k < RZ_MAX) {
        memcpy(rz_cap[rz_cap_k], m, len);
        rz_cap_n[rz_cap_k] = len;
        rz_cap_k++;
    }
}

static const struct net_war rz_sender_ops = { rz_start, rz_order, rz_tick, rz_sum, rz_over, rz_lost, rz_computer, rz_send_cap, 0, rz_tell, 0 };

/* welcome as seat x of a new room, the other seat joined, the start: the same set-up for the sender and the receivers */
static void rz_setup(struct net *n, const struct net_war *war, void *who, nox_u8 me, struct net_start *st) {
    nox_u8 m[NET_MESSAGE];
    struct net_hello h;
    memset(&h, 0, sizeof h);
    h.mode = NET_MAKE;
    h.pace = 10;
    net_meet(n, war, who, &h, 0);
    m[0] = 129;
    put16(m + 1, NET_PROTOCOL);
    m[3] = me;
    memset(m + 4, 'B', 6);
    memset(m + 10, 9, 16);
    net_message(n, m, 26, 0);
    m[0] = 133; m[1] = 1; m[2] = (nox_u8)(1 - me);
    net_message(n, m, 3, 0);
    m[0] = 131;
    net_start_write(m + 1, st);
    net_message(n, m, (nox_u16)(1 + NET_START_BYTES), 0);
}

/* The bundle k the sender sent, as the relay gives it to a seat: 132, the seat, then the bundle's body. The capture holds the
 * bundle's message to the relay: type 3, then the body. The bundles 5 to 27 are the ones sent again after the cut. */
static nox_u16 rz_index(nox_u16 k, nox_u16 cap_base) {
    return k < 5 ? k : (nox_u16)(cap_base + (k - 5));
}

/* gives seat x's bundle k (from the capture) to net; flip: one bit of its sum changed (bytes 10 to 13 of the capture) */
static void rz_deliver(struct net *n, nox_u8 x, nox_u16 at, int flip, net_u32 now) {
    nox_u8 m[NET_MESSAGE];
    nox_u16 len = rz_cap_n[at];
    m[0] = 132;
    m[1] = x;
    memcpy(m + 2, rz_cap[at] + 1, len - 1);
    if (flip) m[2 + 9] ^= 0x01;        /* the sum's low byte: 10 - 1 in the capture, 2 in front of the body */
    net_message(n, m, (nox_u16)(len + 1), now);
}

/* seat 1's bundle for step s: empty (no orders, no flags) */
static void rz_empty(struct net *n, net_u32 s, net_u32 now) {
    nox_u8 m[9];
    m[0] = 132;
    m[1] = 1;
    put32(m + 2, s);
    m[6] = 0;
    put16(m + 7, 0);
    net_message(n, m, 9, now);
}

static int mode_resend(void) {
    static struct net sender, recv;
    static struct rz_war rw[4];
    struct net_start st;
    struct link_order o;
    nox_u8 journal[64], m[NET_MESSAGE];
    nox_u16 cap_base, jn, k;
    int ok = 1, i;
    net_u32 s;
    memset(&st, 0, sizeof st);
    st.pace = 10;
    st.sums = 10;
    st.war = NET_WAR_DUEL;
    st.side[0] = 0;
    st.side[1] = 1;
    st.slot[0] = 0;
    st.slot[1] = 1;
    st.front = NET_NOBODY;
    memset(&rz_sender, 0, sizeof rz_sender);
    rz_cap_k = 0;

    /* the sender: 25 steps, an order before each, seat 1 empty: its bundles 0 to 27 are closed and sent */
    rz_setup(&sender, &rz_sender_ops, &rz_sender, 0, &st);
    if (sender.state != NET_S_WAR) { printf("resend: the sender did not begin\n"); return 0; }
    for (s = 0; s < 25; s++) {
        memset(&o, 0, sizeof o);
        o.code = LINK_MOVE;
        o.mask[0] = (nox_u8)(s + 1);
        o.x = (nox_u8)(1 + s % 29);
        o.y = (nox_u8)(2 + s % 27);
        net_order(&sender, &o);
        rz_empty(&sender, s, s * 100);
        if (net_step(&sender, s * 100) != NET_RAN) { printf("resend: step %u of the sender waits\n", (unsigned)s); return 0; }
        if (s % 10 == 0) rz_sent_sum[s / 10] = rz_sender.h;
    }
    if (rz_cap_k != 28) { printf("resend: %d bundles were sent, 28 expected\n", rz_cap_k); return 0; }

    /* the cut: the line is lost and the sender comes back; the relay has bundles 0 to 4 of its (its next is 5) */
    net_line_lost(&sender, 2500);
    cap_base = (nox_u16)rz_cap_k;
    {
        struct net_hello h;
        memset(&h, 0, sizeof h);
        h.mode = NET_COME_BACK;
        h.pace = 10;
        net_meet(&sender, &rz_sender_ops, &rz_sender, &h, 2500);
    }
    jn = 0;
    journal[jn++] = 1;                  /* start, as the relay has it */
    journal[jn++] = NET_START_BYTES;
    journal[jn++] = 0;
    net_start_write(journal + jn, &st);
    jn = (nox_u16)(jn + NET_START_BYTES);
    journal[jn++] = 3;                  /* progress: the next step of each seat */
    journal[jn++] = 2;
    put32(journal + jn, 5);
    jn = (nox_u16)(jn + 4);
    put32(journal + jn, 0);
    jn = (nox_u16)(jn + 4);
    journal[jn++] = 4;                  /* end */
    m[0] = 134;
    m[1] = 0;
    m[2] = 0;
    m[3] = 1;
    memcpy(m + 4, journal, jn);
    net_message(&sender, m, (nox_u16)(4 + jn), 2500);
    if (sender.state != NET_S_WAR) { printf("resend: the sender did not come back to the war\n"); return 0; }

    /* every bundle sent again is the same bytes as the one before: its flags and its sum with it */
    for (k = 5; k < cap_base; k++) {
        nox_u16 r = rz_index(k, cap_base);
        nox_u16 q = (nox_u16)(cap_base + (k - 5));
        if (q >= rz_cap_k || rz_cap_n[q] != rz_cap_n[k] || memcmp(rz_cap[q], rz_cap[k], rz_cap_n[k]) != 0) {
            printf("resend: bundle %u sent again is not the same as before\n", (unsigned)k);
            ok = 0;
        }
        (void)r;
    }
    /* bundle 14 carries the sum of step 10 (closed after step 11 ran), both before the cut and sent again */
    for (i = 0; i < 2; i++) {
        nox_u16 at = i == 0 ? 14 : rz_index(14, cap_base);
        if (!(rz_cap[at][5] & 2) || get32(rz_cap[at] + 6) != 10 || get32(rz_cap[at] + 10) != rz_sent_sum[1]) {
            printf("resend: bundle 14 %s does not carry the sum of step 10 (flags %u)\n", i ? "sent again" : "as first sent", (unsigned)rz_cap[at][5]);
            ok = 0;
        }
    }

    /* the receivers: seat 1 of the same war. R0 gets the bundles in order, each followed by the steps that are due; R1 gets all
     * of them before it runs a step (the sums are waiting for it); R2 and R3 are as R0 and R1, with bundle 14 (sent again) changed
     * in one bit of its sum: the war must find that and say NOT_SAME. */
    for (i = 0; i < 4; i++) {
        int in_order = (i == 0 || i == 2);
        int change = i >= 2;
        nox_u16 kk;
        memset(&rw[i], 0, sizeof rw[i]);
        memset(&recv, 0, sizeof recv);
        rz_setup(&recv, &rz_ops, &rw[i], 1, &st);
        if (recv.state != NET_S_WAR) { printf("resend: receiver %d did not begin\n", i); return 0; }
        for (kk = 0; kk < 28; kk++) {
            nox_u16 at = rz_index(kk, cap_base);
            rz_deliver(&recv, 0, at, change && kk == 14, kk * 100);
            if (in_order) while (net_step(&recv, kk * 100) == NET_RAN) { }
        }
        while (net_step(&recv, 3000) == NET_RAN) { }
        s = net_steps(&recv);
        if (!change) {
            if (rw[i].not_same || s < 25) {
                printf("resend: receiver %d (%s): %u steps, NOT_SAME %u: the bundles sent again are not the same war\n", i,
                       in_order ? "in order" : "all first", (unsigned)s, (unsigned)rw[i].not_same);
                ok = 0;
            } else {
                printf("resend: receiver %d (%s) ran %u steps with the bundles sent again, no difference\n", i,
                       in_order ? "in order" : "all first", (unsigned)s);
            }
        } else {
            if (rw[i].not_same != 1) {
                printf("resend: receiver %d (%s): the one changed sum was NOT found (%u)\n", i, in_order ? "in order" : "all first", (unsigned)rw[i].not_same);
                ok = 0;
            } else {
                printf("resend: receiver %d (%s): the sum changed in bundle 14 alone is found (NOT_SAME once, %u steps)\n", i,
                       in_order ? "in order" : "all first", (unsigned)s);
            }
        }
    }
    printf("resend: %s\n", ok ? "PASS" : "FAIL");
    return ok;
}

/* ---- wrong: a journal with a wrong record 6 (a seat that is not there, our own seat, a step far away) must not crash or hang;
 * the program is told (BAD_MESSAGE) and nothing waits in silence. A closed seat's last step is the step the journal's
 * progress gives for it: any other is wrong, and the journal is dropped. ---- */
static int wrong_case(int which) {
    static struct net n;
    static struct rz_war w;
    struct net_start st;
    struct net_hello h;
    nox_u8 journal[80], m[NET_MESSAGE];
    nox_u16 jn = 0, k;
    net_u32 now = 0, runs = 0;
    int ok = 1;
    memset(&st, 0, sizeof st);
    st.pace = 10;
    st.sums = 10;
    st.war = NET_WAR_DUEL;
    st.side[0] = 0;
    st.side[1] = 1;
    st.slot[0] = 0;
    st.slot[1] = 1;
    st.front = NET_NOBODY;
    memset(&n, 0, sizeof n);
    memset(&w, 0, sizeof w);
    memset(&h, 0, sizeof h);
    h.mode = NET_COME_BACK;
    h.pace = 10;
    net_meet(&n, &rz_ops, &w, &h, 0);
    journal[jn++] = 1;
    journal[jn++] = NET_START_BYTES;
    journal[jn++] = 0;
    net_start_write(journal + jn, &st);
    jn = (nox_u16)(jn + NET_START_BYTES);
    /* record 6: which 0 seat 7; 1 our own seat 0; 2 seat 1 closed at a step far away; 3 the progress of seat 0 far away */
    journal[jn++] = 6;
    journal[jn++] = (nox_u8)(which == 0 ? 7 : (which == 1 ? 0 : 1));
    put32(journal + jn, which == 2 ? 9999999u : 4u);
    jn = (nox_u16)(jn + 4);
    journal[jn++] = 3;                  /* progress: seat 0 next 5, seat 1 next 4 (3: seat 0 far away, 100000000) */
    journal[jn++] = 2;
    put32(journal + jn, which == 3 ? 100000000u : 5u);
    jn = (nox_u16)(jn + 4);
    put32(journal + jn, 4);
    jn = (nox_u16)(jn + 4);
    journal[jn++] = 4;
    m[0] = 134;
    m[1] = 0;
    m[2] = 0;
    m[3] = 1;
    memcpy(m + 4, journal, jn);
    net_message(&n, m, (nox_u16)(4 + jn), now);
    /* the war then runs on its own clock: no step may wait in silence without a word to the program */
    for (k = 0; k < 200; k++) {
        now += 100;
        if (net_step(&n, now) == NET_RAN) runs++;
    }
    if (w.bad < 1) ok = 0;                          /* the program is told */
    if (runs > 0 && n.state == 3) ok = 0;          /* a war that runs on must have been a right journal */
    printf("wrong record 6 (%s): %u BAD message(s), %u steps run in 200 tries, state %u: %s\n",
           which == 0 ? "seat 7" : (which == 1 ? "our own seat" : (which == 2 ? "seat 1, step 9999999" : "progress of seat 0, 100000000")), (unsigned)w.bad, (unsigned)runs,
           (unsigned)n.state, ok ? "PASS" : "FAIL");
    return ok;
}

static int mode_wrong(void) {
    int ok = 1;
    ok = wrong_case(0) && ok;
    ok = wrong_case(1) && ok;
    ok = wrong_case(2) && ok;
    ok = wrong_case(3) && ok;
    printf("wrong: %s\n", ok ? "PASS" : "FAIL");
    return ok;
}

/* ---- journal: random journals (valid and broken, cut into pieces anywhere, records 1 to 6 with wrong seats and steps) into a
 * process that comes back. Seeded (sim's generator). Invariant: a journal with its end is never a silent wait: the war runs, or
 * the program is told (BAD_MESSAGE), or the seat is gone. Nothing crashes, nothing loops (run under the sanitizers). ---- */
#define JN_MAX 1400             /* bytes of one journal */

static nox_u16 jn_put_bundle(nox_u8 *p, nox_u8 seat, net_u32 step) {
    nox_u16 olen = (nox_u16)rr(0, 24), i, at = 0, body = 0;
    nox_u8 flags = (nox_u8)(rnd() % 4);
    nox_u8 tmp[64];
    if (rnd() % 20 == 0) flags = (nox_u8)(rnd() % 256);     /* a flag this engine does not know */
    put32(tmp, step);
    tmp[4] = flags;
    at = 5;
    if (flags & 2) {
        put32(tmp + at, (net_u32)rr(0, 60));
        put32(tmp + at + 4, rnd());
        at = (nox_u16)(at + 8);
    }
    put16(tmp + at, olen);
    at = (nox_u16)(at + 2);
    for (i = 0; i < olen && at < 60; i++) tmp[at++] = (nox_u8)(rnd() % 16);
    body = at;
    if (rnd() % 30 == 0) body = (nox_u16)(body - 1);       /* a length that does not add up */
    p[0] = 2;
    p[1] = seat;
    put16(p + 2, body);
    memcpy(p + 4, tmp, body);
    return (nox_u16)(4 + body);
}

static nox_u16 jn_put_start(nox_u8 *p, int valid) {
    struct net_start st;
    memset(&st, 0, sizeof st);
    st.pace = 10;
    st.sums = 10;
    st.war = NET_WAR_DUEL;
    st.side[0] = 0;
    st.side[1] = 1;
    st.slot[0] = 0;
    st.slot[1] = 1;
    st.front = NET_NOBODY;
    st.seed = (nox_u16)rnd();
    st.draw = rnd();
    p[0] = 1;
    put16(p + 1, valid ? NET_START_BYTES : (nox_u16)rr(0, 30));
    if (valid) net_start_write(p + 3, &st);
    else { nox_u16 i; for (i = 0; i < 30; i++) p[3 + i] = (nox_u8)rnd(); }
    return (nox_u16)(3 + (valid ? NET_START_BYTES : 30));
}

/* one journal: records, cut into pieces; returns its length in bytes, with the pieces' ends in cut[] and the last piece's end flag */
static nox_u16 jn_make(nox_u8 *j, nox_u16 *cut, int *ncut, int *with_end) {
    nox_u16 at = 0, nrec, r;
    int valid_start = rnd() % 5 != 0;
    *with_end = rnd() % 10 != 0;
    at = jn_put_start(j, valid_start);
    nrec = (nox_u16)rr(0, 12);
    for (r = 0; r < nrec && at < JN_MAX - 80; r++) {
        net_u32 k = rnd() % 100;
        if (k < 45) {
            at = (nox_u16)(at + jn_put_bundle(j + at, (nox_u8)(rnd() % 3 == 0 ? rnd() % 4 : rnd() % 2), rr(0, 40)));
        } else if (k < 60) {
            nox_u8 cnt = (nox_u8)(rnd() % 10 == 0 ? rnd() % 4 : 2);
            nox_u8 x;
            j[at] = 3;
            j[at + 1] = cnt;
            at = (nox_u16)(at + 2);
            for (x = 0; x < cnt; x++) { put32(j + at, rr(0, 45)); at = (nox_u16)(at + 4); }
        } else if (k < 80) {
            j[at] = 6;
            j[at + 1] = (nox_u8)(rnd() % 10 == 0 ? rnd() % 256 : rnd() % 2 + (rnd() % 5 == 0 ? 2 : 0));
            put32(j + at + 2, rnd() % 10 == 0 ? rnd() : rr(0, 45));
            at = (nox_u16)(at + 6);
        } else if (k < 88) {
            at = (nox_u16)(at + jn_put_start(j + at, rnd() % 2));    /* a start again */
        } else {
            j[at] = (nox_u8)(rnd() % 10);                        /* junk */
            at = (nox_u16)(at + 1);
        }
    }
    if (*with_end) { j[at] = 4; at = (nox_u16)(at + 1); }
    *ncut = 0;
    if (rnd() % 3 == 0 && at > 10) {
        /* cut into up to three pieces at a random place, sometimes in the middle of a record */
        int c;
        for (c = 0; c < 2; c++) cut[(*ncut)++] = (nox_u16)rr(1, at - 1);
    }
    return at;
}

static int mode_journal(net_u32 count) {
    static struct net n;
    static struct rz_war w;
    net_u32 i, silent = 0, told = 0, wars = 0;
    for (i = 0; i < count; i++) {
        nox_u8 j[JN_MAX + 16], m[NET_MESSAGE];
        nox_u16 cut[2], total, from = 0, p, stop;
        int ncut, with_end, c;
        struct net_hello h;
        net_u32 t = 0;
        total = jn_make(j, cut, &ncut, &with_end);
        memset(&n, 0, sizeof n);
        memset(&w, 0, sizeof w);
        memset(&h, 0, sizeof h);
        h.mode = NET_COME_BACK;
        h.pace = 10;
        net_meet(&n, &rz_ops, &w, &h, 0);
        /* pieces: up to the cuts (sorted), the last one holds the end */
        if (ncut == 2 && cut[0] > cut[1]) { nox_u16 x = cut[0]; cut[0] = cut[1]; cut[1] = x; }
        for (c = 0; c <= ncut; c++) {
            nox_u16 to = c < ncut ? cut[c] : total;
            nox_u16 mlen;
            if (to <= from) continue;
            mlen = (nox_u16)(to - from);
            if (mlen + 4 > NET_MESSAGE) mlen = (nox_u16)(NET_MESSAGE - 4);
            m[0] = 134;
            put16(m + 1, (nox_u16)c);
            m[3] = (nox_u8)(c == ncut && with_end ? 1 : 0);
            memcpy(m + 4, j + from, mlen);
            net_message(&n, m, (nox_u16)(4 + mlen), t);
            from = to;
            t += 3;
        }
        /* the war goes on (or waits, and says so): a few steps, orders, a message of the same war */
        stop = 0;
        for (p = 0; p < 40; p++) {
            t += 100;
            net_step(&n, t);
            if (p % 5 == 0) {
                struct link_order o;
                memset(&o, 0, sizeof o);
                o.code = LINK_PAUSE;
                o.what = (nox_u8)(rnd() % 2);
                net_order(&n, &o);
            }
        }
        if (n.state == 3) wars++;
        if (w.bad) told++;
        if (with_end && n.state == 2 && w.bad == 0) { silent++; }   /* back, the journal read, nothing said: a silent wait */
        (void)stop;
    }
    printf("journal: %u journals, %u wars run on, %u told the program (BAD), %u silent waits\n", (unsigned)count, (unsigned)wars, (unsigned)told, (unsigned)silent);
    return silent == 0;
}

/* ---- filmclose: a war with a closed seat kept as a file (records 1 to 6 and the sums), played again by the film reader: the
 * same sums, the same steps, the computer taken, the closing read at its place. ---- */
static int mode_filmclose(void) {
    static const struct leg legs_def = { 40, 8, 5, 0 };
    struct scn sc;
    struct leg legs[2];
    struct world *w;
    struct eng *e0, *fe;
    struct net_film f;
    nox_u8 *file, head[12];
    net_u32 flen, at, steps, sixes = 0;
    int ok = 1;
    legs[0] = legs_def;
    legs[1] = legs_def;
    rs_scn(&sc, 0);
    sc.film = 1;
    w = new_world(21u, &sc, legs);
    if (!run(w, LIMIT) || !w->e[0]) { printf("filmclose: the war did not finish\n"); free_world(w); return 0; }
    e0 = w->e[0];
    net_report_end(&e0->n);
    net_report_head(head, FP);
    flen = 12 + e0->recn;
    file = malloc(flen);
    if (!file) die("out of memory");
    memcpy(file, head, 12);
    memcpy(file + 12, e0->rec, e0->recn);
    steps = net_steps(&e0->n);
    /* the records of the file: count the closing records (type 6) */
    at = 12;
    while (at < flen) {
        nox_u8 t = file[at];
        net_u32 l;
        if (t == 1) l = 3 + get16(file + at + 1);
        else if (t == 2) l = 4 + get16(file + at + 2);
        else if (t == 3) l = 2 + 4 * file[at + 1];
        else if (t == 4) l = 1;
        else if (t == 5) l = 10;
        else if (t == 6) { l = 6; sixes++; }
        else { printf("filmclose: the file has a record %u we did not write\n", (unsigned)t); free(file); free_world(w); return 0; }
        if (at + l > flen) { printf("filmclose: the file is cut\n"); ok = 0; break; }
        at += l;
    }
    if (sixes != 1) { printf("filmclose: %u closing records in the file, 1 expected\n", (unsigned)sixes); ok = 0; }
    fe = new_eng(w, -1);
    memset(&f, 0, sizeof f);
    if (!net_film(&fe->n, &fe->ops, fe, &f, file, flen, FP)) { printf("filmclose: the file was not read\n"); free(file); free_world(w); return 0; }
    while (net_film_step(&fe->n, &f)) { }
    if (f.bad || net_steps(&fe->n) != steps || fe->fw != e0->fw || fe->computers != e0->computers || fe->applied != e0->applied) {
        printf("filmclose: bad %u, steps %u of %u, state %s, computers %d of %d, orders %u of %u\n", (unsigned)f.bad,
               (unsigned)net_steps(&fe->n), (unsigned)steps, fe->fw == e0->fw ? "the same" : "DIFFERENT", fe->computers, e0->computers,
               (unsigned)fe->applied, (unsigned)e0->applied);
        ok = 0;
    }
    printf("filmclose: the war with a closed seat read back from its file: %u steps, %u closing record, the same state, the computer %s: %s\n",
           (unsigned)net_steps(&fe->n), (unsigned)sixes, fe->computers ? "taken" : "NOT taken", ok ? "PASS" : "FAIL");
    free(file);
    free_world(w);
    return ok;
}
