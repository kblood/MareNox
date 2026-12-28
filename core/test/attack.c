/* Attack orders: every unit that can hit a building, sent (NOX_ATTACK) at each building of an enemy side, from eight directions and
 * from 1 to 6 tiles off the building's edge; on some runs a house of its own side stands between them. A run passes when the
 * unit shoots (at anything) within a minute: a unit that stands and never shoots is the stall. Prints "ok" or "FAIL" lines; the exit code counts the failures. */
#include <stdio.h>
#include "../nox_int.h"

#define WAIT 600                          /* ticks: a minute */
#define MAXSHOW 40

static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
static const int DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

static unsigned char flat[256];
static int runs, fails, shown;

static void fresh(u8 a, u8 b)
{
    int i;
    for (i = 0; i < 256; i++) flat[i] = '.';
    nox_start(flat, a, b, 0, 9);
}

/* a house of side s, the first kind of that side: it stands in the way */
static u8 house_of(u8 s)
{
    u8 k;
    for (k = 0; k < NOX_NBLDS; k++) if (nox_b_side[k] == s) return k;
    return NOX_NONE;
}

/* Whether unit a has shot in the last tick: the view's event of a shot, a: who. Any target counts. */
static int fired(u8 a)
{
    u8 i;
    int shot = 0;
    for (i = 0; i < g_nev; i++) if (g_ev[i][0] == NOX_EV_SHOT && g_ev[i][1] == a) shot = 1;
    return shot;
}

/* One run: 1 when the building is hit within WAIT ticks, 0 when not, -1 when the set-up does not fit. The building's corner is
 * (14, 14); the attacker stands gap + 1 tiles off its edge in direction d (for a direction that is straight across, its middle). */
static int run_one(u8 uk, u8 bk, int d, int gap, int blocker, int *ticks)
{
    u8 s = nox_u_side[uk], e = nox_b_side[bk], a, b;
    int w = nox_b_w[bk], h = nox_b_h[bk], ax, ay, mx, my, t;
    fresh(s, e);
    b = nox_put_bld(bk, 14, 14);
    if (b == NOX_NONE) return -1;
    ax = DX[d] > 0 ? 14 + w + gap : DX[d] < 0 ? 13 - gap : 14 + (w - 1) / 2;
    ay = DY[d] > 0 ? 14 + h + gap : DY[d] < 0 ? 13 - gap : 14 + (h - 1) / 2;
    if (ax < 1 || ay < 1 || ax > 30 || ay > 30) return -1;
    a = nox_put_unit(uk, (u8)ax, (u8)ay);
    if (a == NOX_NONE) return -1;
    if (blocker) {
        u8 h2 = house_of(s);
        mx = (ax + 14 + (w - 1) / 2) / 2;
        my = (ay + 14 + (h - 1) / 2) / 2;
        if (h2 == NOX_NONE || nox_put_bld(h2, (u8)mx, (u8)my) == NOX_NONE) return -1;
    }
    nox_order(a, NOX_ATTACK, b_x[b], b_y[b]);
    for (t = 0; t < WAIT && !fired(a); t++) nox_tick();
    *ticks = t;
    return fired(a);
}

static void show(u8 uk, u8 bk, int d, int gap, int blocker, int t)
{
    if (shown++ < MAXSHOW)
        printf("FAIL unit %d on building %d, from %d (%d,%d), gap %d, blocker %d: no hit in %d ticks\n", uk, bk, d,
               DX[d], DY[d], gap, blocker, t);
}

int main(void)
{
    u8 uk, bk, e, s;
    int d, gap, blk, r, t, passed = 0, cases = 0;
    for (uk = 0; uk < NOX_NUNITS; uk++) {
        if (!nox_dmg[uk * NOX_NROLES + NOX_ROLE_BUILDING]) continue;
        s = nox_u_side[uk];
        for (e = 1; e <= 2; e++) {
            u8 es = (u8)((s + e) % 3);
            for (bk = 0; bk < NOX_NBLDS; bk++) {
                if (nox_b_side[bk] != es || nox_b_w[bk] == 0) continue;
                for (blk = 0; blk < 2; blk++) for (d = 0; d < 8; d++) for (gap = 0; gap < 6; gap++) {
                    r = run_one(uk, bk, d, gap, blk, &t);
                    if (r < 0) continue;
                    cases++;
                    runs++;
                    if (r) passed++;
                    else {
                        fails++;
                        show(uk, bk, d, gap, blk, t);
                    }
                }
            }
        }
    }
    printf("attack orders: %d runs, %d hit, %d without a hit in a minute\n", cases, passed, fails);
    printf("%s attacks on buildings reach their target\n", fails ? "FAIL" : "ok  ");
    return fails ? 1 : 0;
}
