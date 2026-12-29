/* The computer player: one look at one side every 8 ticks. It builds from a list, keeps its houses
 * making units, answers an alarm and sends waves. It pays as a player pays. Its level sets a few
 * numbers (below). Against a person its first wave waits (FIRSTT: 6 min easy, 4 normal, 2 hard); against a computer it does not.
 * It is not fogged where it aims: army() and big_weapon() take any enemy building from the whole list, and aim_place() puts a turret towards the
 * enemy's main building, at any level. Normal's games depend on this, so it stays until the owner
 * decides (docs/BALANCE.md, Round 5 and Round 7). */
#include "nox_int.h"

#define END NOX_NONE
static const u8 PLAN[3][19] = {
    {NOX_B_CORE, NOX_B_HIVE, NOX_B_FOUNDRY, NOX_B_PETALS, NOX_B_THORN, NOX_B_HIVE, NOX_B_PETALS, NOX_B_LATTICE, NOX_B_THORN,
     NOX_B_FOUNDRY, NOX_B_PETALS, NOX_B_THORN, NOX_B_HIVE, NOX_B_PETALS, NOX_B_THORN, NOX_B_PETALS, NOX_B_GLASS, END},
    {NOX_B_LANDING, NOX_B_REFINERY, NOX_B_BARRACKS, NOX_B_PANELS, NOX_B_GATEKEEPER, NOX_B_BAY, NOX_B_PANELS, NOX_B_REFINERY,
     NOX_B_PAD, NOX_B_GATEKEEPER, NOX_B_PANELS, NOX_B_BAY, NOX_B_GATEKEEPER, NOX_B_PANELS, NOX_B_PANELS, NOX_B_DRIVER, END},
    {NOX_B_MINEHEAD, NOX_B_BURROW, NOX_B_NAILER, NOX_B_YARD, NOX_B_KETTLE, NOX_B_NAILER, NOX_B_KETTLE, NOX_B_DEN, NOX_B_NAILER,
     NOX_B_YARD, NOX_B_KETTLE, NOX_B_NAILER, NOX_B_BURROW, NOX_B_NAILER, NOX_B_KETTLE, NOX_B_HAMMER, END}};
/* how many of a kind it wants, 255: as many as it can pay */
static const u8 WANT[NOX_NUNITS] = {4, 255, 255, 255, 1, 1, 2, 255, 255, 255, 2, 255, 8, 255, 255, 255, 0, 2};

#define MAKES(k) ((k) == NOX_B_HIVE || (k) == NOX_B_FOUNDRY || (k) == NOX_B_BARRACKS || (k) == NOX_B_BAY || \
                  (k) == NOX_B_MINEHEAD || (k) == NOX_B_BURROW || (k) == NOX_B_YARD || (k) == NOX_B_DEN)

static u8 a_try[2];                      /* where it looks for a place to build */
static u8 a_px[2], a_py[2];              /* round here */
static nox_u16 a_save[2];                /* sand it will not spend on fighters */
static u8 a_next[2];                     /* the building whose turn it is to make something */
static u8 a_pick[2];
static u8 a_wave[2];                     /* so many before it goes */
static u8 a_level[2];                    /* 0 easy, 1 normal, 2 hard */
static u8 a_idle[2];                     /* looks since then: who never gets so many goes with fewer */
static u8 a_hx[2], a_hy[2], a_known[2];  /* its own main building */

/* The levels: easy 0, normal 1, hard 2; the computer's side: Quorum 0, Mandate 1, Remnant 2. An ordinary person wins about 58 %
 * against normal, about 30 % against hard (docs/BALANCE.md, Round 9).
 * PAY and DIG are the computer's alone: a person (a slot no computer plays) always has 8 and 8.
 *   PAY    the sand a load brings home, in eighths (8 pays the whole load), by level and side
 *   DIG    ticks a Remnant digger waits between two grains of sand it digs home (8: a person's pace), by level
 *   MAXW   the largest wave: a wave grows by two while it stays under this, by level
 *   FIRSTW the size of the first wave, by level
 *   FIRSTT the first wave against a person goes no sooner than this many 16 ticks (1.6 s) into the war, by level: easy 6 minutes,
 *          normal 4, hard 2. "A person" is a slot that no computer plays (g_ai, as nox_computer sets it): two computers (the demo,
 *          run.py) have no wait, as before the wait was made.
 * Normal's computer also goes at EARLY_F fighters, from EARLY_T on (3 minutes), before its wait is over: the C64's pace (c64/game/test.py rich).
 * Easy looks an eighth as often (ai_tick). The test build (-DNOX_TUNE) sets these with MN_TUNE (person.c, nox_tune). */
#ifdef NOX_TUNE
#define TAB static u8
#else
#define TAB static const u8
#endif
TAB PAY[3][3] = {{3, 3, 3}, {7, 8, 8}, {7, 8, 8}};
TAB DIG[3] = {21, 11, 11};
TAB MAXW[3] = {7, 15, 15};
TAB FIRSTW[3] = {5, 5, 3};
TAB FIRSTT[3] = {225, 150, 75};
#define EARLY_F 12                       /* normal: fighters that send the first wave before FIRSTT ... */
#define EARLY_T 1800                     /* ... from this tick on (3 minutes): never sooner */

void ai_reset(void)
{
    u8 s;
    for (s = 0; s < 2; s++) {
        a_try[s] = a_next[s] = a_pick[s] = a_hx[s] = a_hy[s] = a_known[s] = a_idle[s] = 0;
        a_wave[s] = 5;
        a_save[s] = 0;
        a_level[s] = 1;
    }
}

/* The sand a load of n brings home: the level's eighths, rounded to the nearest sand. A person's load is paid whole. */
nox_u16 ai_pay(nox_u8 slot, nox_u16 n)
{
    if (g_ai[slot]) {
        n = (nox_u16)((n * PAY[a_level[slot]][g_side[slot]] + 4) >> 3);
    }
    return n;
}

/* Ticks a Remnant digger waits between two grains of sand it digs home: its pace by level (work.c, borer()). */
u8 ai_dig(u8 slot)
{
    return g_ai[slot] ? DIG[a_level[slot]] : 8;
}

/* Easy looks an eighth as often. Hard goes early, with few, straight for the enemy's main building, and does not wait long for
 * more fighters or for its fourth house. */
NOX_COLD void nox_level(nox_u8 slot, nox_u8 level)
{
    if (level > 2) {
        return;
    }
    slot &= 1;
    a_level[slot] = level;
    a_wave[slot] = FIRSTW[level];
}

#ifdef NOX_TUNE
/* the test build: sets one number of the table; i 0..8 PAY (level * 3 + side), 9..11 DIG, 12..14 MAXW, 15..17 FIRSTW, 18..20 FIRSTT */
void nox_tune(nox_u8 i, nox_u16 v)
{
    if (i < 9) {
        PAY[i / 3][i % 3] = (u8)v;
    } else if (i < 12) {
        DIG[i - 9] = (u8)v;
    } else if (i < 15) {
        MAXW[i - 12] = (u8)v;
    } else if (i < 18) {
        FIRSTW[i - 15] = (u8)v;
    } else {
        FIRSTT[i - 18] = (u8)v;
    }
}
#endif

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
        } else if ((nox_b_needs[k] == NOX_NONE || c_bld[nox_b_needs[k]]) &&
                   g_he4[slot] >= (u16)(nox_b_helium[k] << 2)) {
            return k;
        }
    }
    return END;
}

/* At most 6 tiles from home, towards the other number. */
static u8 near_home(u8 home, u8 to)
{
    if (to > (u8)(home + 6)) {
        return (u8)(home + 6);
    }
    if (home > (u8)(to + 6)) {
        return (u8)(home - 6);
    }
    return to;
}

/* Where the next house should stand: a collectors' house by the sand, a turret on the enemy's side. */
static void aim_place(u8 slot, u8 kind)
{
    u8 x = a_hx[slot], y = a_hy[slot], e = slot ? 0 : NOX_BPS;
    if (kind == NOX_B_HIVE || kind == NOX_B_REFINERY) {
        sand_near(x, y, 3, NOX_W / 2, &x, &y);
    } else if (nox_b_damage[kind] && b_kind[e] != NOX_NONE) {
        x = b_x[e];
        y = b_y[e];
    }
    a_px[slot] = near_home(a_hx[slot], x);
    a_py[slot] = near_home(a_hy[slot], y);
}

/* Tries a few places round that; a street of one tile stays free round every house. */
static void try_place(u8 slot, u8 kind)
{
    u8 n, m, x, y, w, h, bx, by, ok;
    u16 t;
    if (!a_try[slot]) {
        aim_place(slot, kind);
    }
    w = nox_b_w[kind];
    h = nox_b_h[kind];
    for (n = 6, m = 20; n && m; m--) {
        if (++a_try[slot] == 100) {
            /* no room there: anywhere round the main building */
            a_px[slot] = a_hx[slot];
            a_py[slot] = a_hy[slot];
        }
        x = (u8)(a_px[slot] - 7 + (random8() & 7));
        x = (u8)(x + (random8() & 7));
        y = (u8)(a_py[slot] - 7 + (random8() & 7));
        y = (u8)(y + (random8() & 7));
        if (x < 2 || y < 2 || x + w > NOX_W - 2 || y + h > NOX_W - 2) {
            continue;
        }
        n--;
        ok = 1;
        for (by = 0; by < h + 2 && ok; by++) {
            t = NOX_TILE(x - 1, y - 1 + by);
            for (bx = 0; bx < w + 2; bx++) {
                /* no sand beside it either, but where there is little room that may be */
                if ((m_occ[t + bx] & NOX_BLD) || (a_try[slot] < 100 && m_amt[t + bx])) {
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

/* It saves for the next house while it has few houses, or more fighters than houses. */
static void saves(u8 slot, u8 next)
{
    u8 k, n = 0;
    for (k = 0; k < NOX_NUNITS; k++) {
        if (nox_u_side[k] == g_side[slot] && nox_u_damage[k]) {
            n = (u8)(n + c_unit[k]);
        }
    }
    a_save[slot] = next != END && (g_nb[slot] < 4 - (a_level[slot] >> 1) || n > g_nb[slot]) ? nox_b_sand[next] : 0;
}

/* The next idle house makes something. */
static void make_some(u8 slot)
{
    u8 b, k = NOX_NONE, i, u;
    for (i = (u8)(g_btop[slot] - (slot ? NOX_BPS : 0)); i; i--) {
        b = (u8)(a_next[slot] + (slot ? NOX_BPS : 0));
        a_next[slot]++;
        if (b + 1 >= g_btop[slot]) {
            a_next[slot] = 0;
        }
        k = b_kind[b];
        if (k != NOX_NONE && !b_left[b] && !b_qn[b] && MAKES(k)) {
            break;
        }
    }
    if (!i) {
        return;
    }
    u = a_pick[slot];
    for (i = 0; i < NOX_NUNITS; i++) {
        if (++u >= NOX_NUNITS) {
            u = 0;
        }
        if (nox_u_made_at[u] == k) {
            if (WANT[u] != 255 && c_unit[u] >= (u8)(WANT[u] * (nox_u_role[u] == NOX_ROLE_COLLECTOR ?
                    (u == NOX_U_MOTE ? c_bld[NOX_B_HIVE] : u == NOX_U_HAULER ? c_bld[NOX_B_REFINERY] : 1) : 1))) {
                continue;
            }
            if (nox_u_role[u] != NOX_ROLE_COLLECTOR && g_sand[slot] < nox_u_sand[u] + a_save[slot]) {
                continue;
            }
            if (nox_make(b, u)) {
                a_pick[slot] = u;
                return;
            }
        }
    }
}

/* The big weapon goes off as soon as it is ready, at any building of the enemy. */
static void big_weapon(u8 slot, u8 x, u8 y)
{
    u8 b = slot ? NOX_BPS : 0;
    for (; b < g_btop[slot]; b++) {
        if (b_kind[b] != NOX_NONE && b_chg[b] && !b_left[b]) {
            nox_fire(b, x, y);
        }
    }
}

/* Whether the first wave may go now: at once against a computer; against a person from FIRSTT on, or earlier for normal's
 * computer with EARLY_F fighters (all, idle or not) from EARLY_T on. */
static u8 may_wave(u8 slot, u8 all)
{
    if (g_ai[slot ^ 1] || g_tick >= ((nox_u16)FIRSTT[a_level[slot]] << 4)) {
        return 1;
    }
    return a_level[slot] == 1 && g_tick >= EARLY_T && all >= EARLY_F;
}

static void army(u8 slot)
{
    u8 u = slot ? NOX_UPS : 0, end = g_utop[slot], n = 0, all = 0, x, y = 0, k, b, e, i;
    if (g_alarm[slot]) {
        x = g_alx[slot];
        y = g_aly[slot];
        g_alarm[slot] = 0;
    } else {
        for (; u < end; u++) {
            k = u_kind[u];
            if (k != NOX_NONE && nox_u_damage[k]) {
                all++;
                if (u_mode[u] == NOX_STOP) {
                    n++;
                }
            }
        }
        /* any building of the enemy, another one each time */
        b = slot ? 0 : NOX_BPS;
        e = g_btop[slot ^ 1];
        i = a_level[slot] == 2 ? 0 : (u8)(random8() & 7);
        x = NOX_NONE;
        for (k = b; k < e; k++) {
            if (b_kind[k] != NOX_NONE) {
                x = b_x[k];
                y = b_y[k];
                if (!i) {
                    break;
                }
                i--;
            }
        }
        if (x == NOX_NONE) {
            return;
        }
        big_weapon(slot, x, y);
        if (!may_wave(slot, all)) {
            return;
        }
        if (n < a_wave[slot]) {
            if (++a_idle[slot] == (a_level[slot] == 2 ? 10 : 20)) {
                a_idle[slot] = 0;
                if (a_wave[slot] > 1) {
                    a_wave[slot]--;
                }
            }
            return;
        }
        a_idle[slot] = 0;
        if (a_wave[slot] + 2 <= MAXW[a_level[slot]]) {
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
    u8 k, b, end;
    if (!a_level[slot] && ((u8)g_tick & 0xE0)) {
        return;
    }
    switch ((u8)(g_tick >> 4) & 3) {
    case 1:
        army(slot);
        return;
    case 0:
    case 2:
        if (!a_known[slot]) {
            /* its home is the first of its own buildings that stands (number 0 is not always placed yet) */
            b = slot ? NOX_BPS : 0;
            end = (u8)(b + NOX_BPS);
            while (b < end && b_kind[b] == NOX_NONE) {
                b++;
            }
            if (b < end) {
                a_hx[slot] = b_x[b];
                a_hy[slot] = b_y[b];
                a_known[slot] = 1;
            }
        }
        k = plan_next(slot);
        if (k != END) {
            /* the Remnant's diggers come before its houses */
            if ((g_side[slot] != NOX_SIDE_REMNANT || c_unit[NOX_U_BORER] > g_nb[slot] || c_unit[NOX_U_BORER] > 6) &&
                g_sand[slot] >= nox_b_sand[k] && g_he4[slot] >= (u16)(nox_b_helium[k] << 2) &&
                g_nb[slot] < NOX_BPS) {
                try_place(slot, k);
                if (!a_try[slot]) {
                    return;
                }
            }
        }
        saves(slot, k);
        make_some(slot);
        return;
    default:
        make_some(slot);
        return;
    }
}

#if defined(NOX_SAVE) || defined(NOX_SAVE_FIELDS)
/* The computer's own memory of each side. See save.c. */
STATE_BEGIN(ai_state)
    SV8(a_try) SV8(a_px) SV8(a_py) SV16(a_save) SV8(a_next) SV8(a_pick) SV8(a_wave)
    SV8(a_level) SV8(a_idle) SV8(a_hx) SV8(a_hy) SV8(a_known)
STATE_END
#endif
