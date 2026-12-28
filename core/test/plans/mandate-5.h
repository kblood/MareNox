/* Mission 5 of the Mandate (missions/mandate-5.toml): Ortiz out (M5). See docs/missions/mandate.md. */
/* Ortiz is a mender (no gun). She waits in the crater ring until its south lock is open (the person sees it: the tile is no rim).
 * Then she waits eight tiles behind the road front, and moves up to four tiles behind it only while the front is clear for 5 s.
 * She goes back when an enemy shooter stands within 6 tiles of her. When the gate is open and nothing stands within 5 tiles of it,
 * she goes to the exit. The team (the fighters) clears the Quorum south of the ring, holds the road front, and then the gate. The plan
 * takes every turn, so no generic order moves her. */
#define M5_LOCK_X 24                      /* the lock: the 2 x 2 tiles at 24,10 */
#define M5_LOCK_Y 10
#define M5_GATE_X 2                       /* the gate: the 2 x 2 tiles at 2,22 */
#define M5_GATE_Y 22
#define M5_WAIT_X 22                      /* her wait, east of the road gap */
#define M5_WAIT_Y 18
#define M5_BEHIND_X 18                    /* her place behind the front, when it is clear */
#define M5_BEHIND_Y 14
#define M5_FRONT_X 14                     /* the road front, west of the road gap */
#define M5_FRONT_Y 13
#define M5_GATE_FRONT_X 4                 /* the team's place in front of the gate */
#define M5_GATE_FRONT_Y 20
#define M5_CLEAR_TICKS 50                 /* the front is clear for 5 s */

static int m5_clear_since = -1;           /* the tick the front became clear; -1 when it is not */
static int m5_lock_known, m5_gate_known;  /* the person has seen the lock and the gate open: it stays known */

/* the escorted unit (Ortiz): the first named unit of the goal's "at" line that stands, or NOX_NONE */
static int m5_ortiz(void)
{
    int i;
    for (i = 0; i < 8; i++) {
        if (((gl_at_mask >> i) & 1) && g_tag[i] < NOX_BLD && u_kind[g_tag[i]] != NOX_NONE) {
            return g_tag[i];
        }
    }
    return NOX_NONE;
}

/* a tile the fog shows that is no rim: the lock or the gate has opened */
static int m5_open(int x, int y)
{
    return seen(x, y) && (m_ground[NOX_TILE(x, y)] & 7) != NOX_G_RIM;
}

/* an enemy unit that the fog shows within r tiles of x, y; with shoot set, only one that can hurt: 1 when there is one */
static int m5_enemy(int r, int x, int y, int shoot, int *ox, int *oy)
{
    int u, d, bd = 999, n = 0;
    for (u = NOX_UPS; u < NOX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || !seen(u_x[u], u_y[u]) || (shoot && !nox_u_damage[u_kind[u]])) {
            continue;
        }
        d = dist(u_x[u], u_y[u], x, y);
        if (d <= r && d < bd) {
            bd = d;
            *ox = u_x[u];
            *oy = u_y[u];
            n = 1;
        }
    }
    return n;
}

/* the fighters of ours that stand idle go to x, y with NOX_ATTACK; the number that went */
static int m5_idle_go(int x, int y)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (fighter(u) && u_mode[u] == NOX_STOP) {
            nox_order((nox_u8)u, NOX_ATTACK, (nox_u8)x, (nox_u8)y);
            n++;
        }
    }
    return n;
}

/* the team's turn: what the fog shows within 9 tiles of x, y is hit; else the idle fighters gather at x, y */
static int m5_team(int x, int y)
{
    int ex = 0, ey = 0;
    if (m5_enemy(9, x, y, 0, &ex, &ey)) {
        return m5_idle_go(ex, ey) > 0;
    }
    return gather(x, y);
}

/* Ortiz goes to x, y: when that is a new place, or she stands still away from it. Her last order is kept in m5_gx, m5_gy. */
static int m5_gx = -1, m5_gy = -1;
static void m5_walk(int o, int x, int y)
{
    if (x == m5_gx && y == m5_gy && u_mode[o] != NOX_STOP) {
        return;
    }
    if (dist(u_x[o], u_y[o], x, y) <= 1) {
        return;
    }
    m5_gx = x;
    m5_gy = y;
    nox_order((nox_u8)o, NOX_MOVE, (nox_u8)x, (nox_u8)y);
}

/* the plan of mission 5: one order at most a turn; 1 when it has taken the turn (always, so nothing else moves Ortiz) */
static int plan_mandate_5(void)
{
    int o = m5_ortiz(), ex = 0, ey = 0, now = (int)nox_ticks();
    int lock, gate;
    if (o == NOX_NONE) {
        return 1;
    }
    m5_lock_known = m5_lock_known || m5_open(M5_LOCK_X, M5_LOCK_Y);
    m5_gate_known = m5_gate_known || m5_open(M5_GATE_X, M5_GATE_Y);
    lock = m5_lock_known;
    gate = m5_gate_known;
    if (!lock) {
        /* the crater is shut: the team clears what it sees south of the ring; Ortiz stays where she is */
        m5_team(21, 21);
        return 1;
    }
    if (!gate) {
        /* the team holds the road front while enemies stand near it; once the front is clear for 5 s, the team goes on to
         * the gate, to look at it and clear what stands there. Ortiz comes up behind the front when it is clear, and goes back
         * to her wait when a shooter stands within 6 tiles of her. */
        int clear;
        if (m5_enemy(6, M5_FRONT_X, M5_FRONT_Y, 0, &ex, &ey)) {
            m5_clear_since = -1;
        } else if (m5_clear_since < 0) {
            m5_clear_since = now;
        }
        clear = m5_clear_since >= 0 && now - m5_clear_since >= M5_CLEAR_TICKS;
        m5_team(clear ? M5_GATE_FRONT_X : M5_FRONT_X, clear ? M5_GATE_FRONT_Y : M5_FRONT_Y);
        if (m5_enemy(6, u_x[o], u_y[o], 1, &ex, &ey)) {
            m5_walk(o, M5_WAIT_X, M5_WAIT_Y);
        } else if (clear) {
            m5_walk(o, M5_BEHIND_X, M5_BEHIND_Y);
        } else {
            m5_walk(o, M5_WAIT_X, M5_WAIT_Y);
        }
        return 1;
    }
    /* the gate is open: the team goes to its place in front of it; Ortiz goes when nothing stands within 5 tiles of the gate */
    m5_team(M5_GATE_FRONT_X, M5_GATE_FRONT_Y);
    if (!m5_enemy(5, M5_GATE_X, M5_GATE_Y, 0, &ex, &ey)) {
        m5_walk(o, 2, 26);                                /* the exit */
    } else {
        m5_walk(o, M5_BEHIND_X, M5_BEHIND_Y);
    }
    return 1;
}
