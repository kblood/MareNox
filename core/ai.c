/* The computer player: one look at one side every 8 ticks. It builds from a list, keeps its houses
 * making units, answers an alarm and sends waves. It pays as a player pays and knows only where the
 * enemy's main building stood at the start. */
#include "nox_int.h"

#define END NOX_NONE
static const u8 PLAN[3][22] = {
    {NOX_B_HIVE, NOX_B_PETALS, NOX_B_FOUNDRY, NOX_B_THORN, NOX_B_PETALS, NOX_B_HIVE, NOX_B_LATTICE,
     NOX_B_PETALS, NOX_B_THORN, NOX_B_FOUNDRY, NOX_B_PETALS, NOX_B_THORN, NOX_B_THORN, NOX_B_PETALS, NOX_B_GLASS, END},
    {NOX_B_REFINERY, NOX_B_PANELS, NOX_B_BARRACKS, NOX_B_BAY, NOX_B_GATEKEEPER, NOX_B_PANELS, NOX_B_REFINERY,
     NOX_B_PAD, NOX_B_PANELS, NOX_B_GATEKEEPER, NOX_B_BAY, NOX_B_PANELS, NOX_B_GATEKEEPER, NOX_B_PANELS, NOX_B_DRIVER, END},
    {NOX_B_BURROW, NOX_B_YARD, NOX_B_KETTLE, NOX_B_NAILER, NOX_B_DEN, NOX_B_KETTLE, NOX_B_NAILER,
     NOX_B_YARD, NOX_B_NAILER, NOX_B_KETTLE, NOX_B_BURROW, NOX_B_NAILER, NOX_B_HAMMER, END}};
/* how many of a kind it wants, 255: as many as it can pay */
static const u8 WANT[NOX_NUNITS] = {4, 255, 255, 255, 1, 1, 2, 255, 255, 255, 2, 255, 5, 255, 255, 255, 0, 2};

static u8 a_try[2];                      /* where it looks for a place to build */
static u8 a_next[2];                     /* the building whose turn it is to make something */
static u8 a_pick[2];
static u8 a_wave[2];                     /* so many before it goes */
static u8 a_hx[2], a_hy[2], a_known[2];  /* its own main building */

void ai_reset(void)
{
    u8 s;
    for (s = 0; s < 2; s++) {
        a_try[s] = a_next[s] = a_pick[s] = a_hx[s] = a_hy[s] = a_known[s] = 0;
        a_wave[s] = 5;
    }
}

/* What the plan wants next: counts what stands or is being built. */
static u8 plan_next(u8 slot)
{
    static u8 have[NOX_NBLDS];
    const u8 *p = PLAN[g_side[slot]];
    u8 b = slot ? NOX_BPS : 0, end = g_btop[slot], k;
    for (k = 0; k < NOX_NBLDS; k++) {
        have[k] = 0;
    }
    for (; b < end; b++) {
        k = b_kind[b];
        if (k != NOX_NONE) {
            have[k]++;
        }
    }
    for (; (k = *p) != END; p++) {
        if (have[k]) {
            have[k]--;
        } else if (nox_b_needs[k] == NOX_NONE || c_bld[nox_b_needs[k]]) {
            return k;
        }
    }
    return END;
}

/* Tries a few places round the base; a street of one tile stays free round every house. */
static void try_place(u8 slot, u8 kind)
{
    u8 n, r, i, x, y, w, h, bx, by, ok;
    u16 t;
    for (n = 6; n; n--) {
        i = a_try[slot]++;
        r = i & 0x60 ? 8 : 4;            /* first near the main building, then farther out */
        x = (u8)(a_hx[slot] - r + 1 + (random8() & (u8)(2 * r - 1)));
        y = (u8)(a_hy[slot] - r + 1 + (random8() & (u8)(2 * r - 1)));
        w = nox_b_w[kind];
        h = nox_b_h[kind];
        if (x < 2 || y < 2 || x + w > NOX_W - 2 || y + h > NOX_W - 2) {
            continue;
        }
        ok = 1;
        for (by = 0; by < h + 2 && ok; by++) {
            t = NOX_TILE(x - 1, y - 1 + by);
            for (bx = 0; bx < w + 2; bx++) {
                if ((m_occ[t + bx] & NOX_BLD) || m_amt[t + bx]) {
                    ok = 0;
                    break;
                }
            }
        }
        if (ok && nox_build(kind, x, y) != NOX_NONE) {
            a_try[slot] = 0;
            return;
        }
    }
}

static void make_some(u8 slot, u8 keep)
{
    u8 b = (u8)(a_next[slot] + (slot ? NOX_BPS : 0)), k, i, u;
    a_next[slot]++;
    if (b + 1 >= g_btop[slot]) {
        a_next[slot] = 0;
    }
    k = b_kind[b];
    if (k == NOX_NONE || b_left[b] || b_qn[b]) {
        return;
    }
    u = a_pick[slot];
    for (i = 0; i < NOX_NUNITS; i++) {
        if (++u >= NOX_NUNITS) {
            u = 0;
        }
        if (nox_u_made_at[u] == k) {
            i = NOX_NUNITS - 6;          /* a house's kinds lie side by side */
            if (WANT[u] != 255 && c_unit[u] >= (u8)(WANT[u] * (nox_u_role[u] == NOX_ROLE_COLLECTOR ?
                    (u == NOX_U_MOTE ? c_bld[NOX_B_HIVE] : u == NOX_U_HAULER ? c_bld[NOX_B_REFINERY] : 1) : 1))) {
                continue;
            }
            if (keep && nox_u_role[u] != NOX_ROLE_COLLECTOR && g_sand[slot] < nox_u_sand[u] + 150) {
                continue;
            }
            if (nox_make(b, u)) {
                a_pick[slot] = u;
                return;
            }
        }
    }
}

static void army(u8 slot)
{
    u8 u = slot ? NOX_UPS : 0, end = g_utop[slot], n = 0, x, y = 0, k, b, e;
    if (g_alarm[slot]) {
        x = g_alx[slot];
        y = g_aly[slot];
        g_alarm[slot] = 0;
    } else {
        for (; u < end; u++) {
            k = u_kind[u];
            if (k != NOX_NONE && nox_u_damage[k] && u_mode[u] == NOX_STOP) {
                n++;
            }
        }
        if (n < a_wave[slot]) {
            return;
        }
        /* any building of the enemy, another one each time */
        b = slot ? 0 : NOX_BPS;
        e = g_btop[slot ^ 1];
        n = (u8)(random8() & 7);
        x = NOX_NONE;
        for (k = b; k < e; k++) {
            if (b_kind[k] != NOX_NONE) {
                x = b_x[k];
                y = b_y[k];
                if (!n) {
                    break;
                }
                n--;
            }
        }
        if (x == NOX_NONE) {
            return;
        }
        if (a_wave[slot] < 14) {
            a_wave[slot] += 2;
        }
    }
    u = slot ? NOX_UPS : 0;
    for (; u < end; u++) {
        k = u_kind[u];
        if (k != NOX_NONE && nox_u_damage[k] && u_mode[u] == NOX_STOP && u_tgt[u] == NOX_NONE) {
            unit_goto(u, NOX_ATTACK, x, y);
        }
    }
}

void ai_tick(u8 slot)
{
    u8 k, b;
    switch ((u8)(g_tick >> 4) & 3) {
    case 1:
        army(slot);
        return;
    case 0:
    case 2:
        if (!a_known[slot]) {
            b = slot ? NOX_BPS : 0;
            a_hx[slot] = b_x[b];
            a_hy[slot] = b_y[b];
            a_known[slot] = 1;
        }
        k = plan_next(slot);
        if (k != END) {
            if (g_sand[slot] >= nox_b_sand[k] && g_he4[slot] >= (u16)(nox_b_helium[k] << 2) &&
                g_nb[slot] < NOX_BPS) {
                try_place(slot, k);
                return;
            }
            /* saves for the first four houses, later only a little */
            if (g_nb[slot] < 5) {
                return;
            }
            make_some(slot, 1);
            return;
        }
        make_some(slot, 0);
        return;
    default:
        make_some(slot, g_nb[slot] < 5);
        return;
    }
}
