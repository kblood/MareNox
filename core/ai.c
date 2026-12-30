/* The computer player: one look at one side every 8 ticks. It builds from a list, keeps its houses
 * making units, answers an alarm and sends waves. It pays as a player pays. Its level sets a few
 * numbers (below). Against a person its first wave waits (FIRSTT: 6.8 min easy, 3.2 normal, 2 hard); against a computer it does not.
 * Normal and hard also use the side's transport and support units. A big weapon needs a target in sight.
 * Its aim is not fogged in two places, at every level: army() reads the enemy's whole building list (hard prefers the buildings
 * it has seen, but with none in sight it still marches at the first building of the list), and aim_place() puts a turret towards
 * the enemy's main building, seen or not. Normal's games depend on this, so it stays until the owner decides (docs/BALANCE.md,
 * Round 5 and Round 7). The big weapons fire only at what the enemy has seen; the shaft and mast aims use the enemy's main
 * building only where it has been seen, else the middle of the map. */
#include "nox_int.h"

#ifdef NOX_AI_ROM
#include "ai_rom.h"
#else
#define AI_ROM
#define AI_PLACE static
#define AI_CALL(name) name
#define AI_TAB
#endif

#define END NOX_NONE
static const u8 AI_TAB PLAN[3][19] = {
    {NOX_B_CORE, NOX_B_HIVE, NOX_B_FOUNDRY, NOX_B_PETALS, NOX_B_THORN, NOX_B_HIVE, NOX_B_PETALS, NOX_B_LATTICE, NOX_B_THORN,
     NOX_B_FOUNDRY, NOX_B_PETALS, NOX_B_THORN, NOX_B_HIVE, NOX_B_PETALS, NOX_B_THORN, NOX_B_PETALS, NOX_B_GLASS, END},
    {NOX_B_LANDING, NOX_B_REFINERY, NOX_B_BARRACKS, NOX_B_PANELS, NOX_B_GATEKEEPER, NOX_B_BAY, NOX_B_PANELS, NOX_B_REFINERY,
     NOX_B_PAD, NOX_B_GATEKEEPER, NOX_B_PANELS, NOX_B_BAY, NOX_B_GATEKEEPER, NOX_B_PANELS, NOX_B_PANELS, NOX_B_DRIVER, END},
    {NOX_B_MINEHEAD, NOX_B_BURROW, NOX_B_NAILER, NOX_B_YARD, NOX_B_KETTLE, NOX_B_NAILER, NOX_B_KETTLE, NOX_B_DEN, NOX_B_NAILER,
     NOX_B_YARD, NOX_B_KETTLE, NOX_B_NAILER, NOX_B_BURROW, NOX_B_NAILER, NOX_B_KETTLE, NOX_B_HAMMER, END}};
static const u8 AI_TAB SUPPORT[3][5] = {{NOX_B_MAST, NOX_B_LATTICE, NOX_B_GLASS, END, END}, {NOX_B_PAD, NOX_B_DRIVER, END, END, END},
                               {NOX_B_SHAFT, NOX_B_DEN, NOX_B_SHAFT, NOX_B_HAMMER, NOX_B_SHAFT}};
static const u8 AI_TAB WEAPON[3] = {NOX_B_GLASS, NOX_B_DRIVER, NOX_B_HAMMER};
static const u8 AI_TAB POWER[3] = {NOX_B_PETALS, NOX_B_PANELS, NOX_B_KETTLE};
/* The tables plan_next and make_some read: in the cartridge's ROM with the AI code (AI_TAB, ai_rom.h), not in RAM */
/* how many of a kind it wants, 255: as many as it can pay */
static const u8 AI_TAB WANT[NOX_NUNITS] = {4, 255, 255, 255, 1, 1, 2, 255, 255, 255, 2, 255, 8, 255, 255, 255, 1, 2};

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

/* The levels: easy 0, normal 1, hard 2; the computer's side: Quorum 0, Mandate 1, Remnant 2. An ordinary person wins about 53 %
 * against normal, about 17 % against hard, and a newcomer about 82 % against easy (docs/BALANCE.md, Round 10).
 * PAY and DIG are the computer's alone: a person (a slot no computer plays) always has 8 and 8.
 *   PAY    the sand a load brings home, in eighths (8 pays the whole load), by level and side
 *   DIG    ticks a Remnant digger waits between two grains of sand it digs home (8: a person's pace), by level
 *   MAXW   the largest wave: a wave grows by two while it stays under this, by level
 *   FIRSTW the size of the first wave, by level
 *   FIRSTT the first wave against a person goes no sooner than this many 16 ticks (1.6 s) into the war, by level: easy 6.8 minutes,
 *          normal 3.2, hard 2. "A person" is a slot that no computer plays (g_ai, as nox_computer sets it): two computers (the demo,
 *          run.py) have no wait, as before the wait was made.
 * Normal's computer also goes at EARLY_F fighters, from EARLY_T on (3 minutes), before its wait is over: the C64's pace (c64/game/test.py rich).
 * Easy looks an eighth as often (ai_tick). The test build (-DNOX_TUNE) sets these with MN_TUNE (person.c, nox_tune). */
#ifdef NOX_TUNE
#define TAB static u8
#else
#define TAB static const u8
#endif
TAB PAY[3][3] = {{2, 2, 2}, {7, 6, 8}, {8, 8, 8}};
TAB DIG[3] = {26, 8, 8};
TAB MAXW[3] = {7, 15, 15};
TAB FIRSTW[3] = {5, 5, 3};
TAB FIRSTT[3] = {255, 120, 75};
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

/* Easy looks an eighth as often. Hard goes early, with few, and does not wait long for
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
AI_ROM static u8 plan_next(u8 slot)
{
    static u8 have[NOX_NBLDS];
    u8 side = g_side[slot], b = slot ? NOX_BPS : 0, end = g_btop[slot], k, i;
    const u8 *p = PLAN[side];
    for (k = 0; k < NOX_NBLDS; k++) {
        have[k] = 0;
    }
    for (; b < end; b++) {
        k = b_kind[b];
        if (k != NOX_NONE) {
            have[k]++;
        }
    }
    if (a_level[slot] && g_nb[slot] >= 5) {
        /* Reserve enough daylight generation to charge a weapon the side has built. */
        k = POWER[side];
        if (have[WEAPON[side]] && have[k] < 5 && g_used[slot] > 20 + have[k] * nox_b_power[k]) {
            return k;
        }
        for (i = 0; i < 5; i++) {
            k = SUPPORT[side][i];
            if (k == END) {
                break;
            }
            if (have[k] < (k == NOX_B_SHAFT ? (u8)(1 + (i >> 1)) : 1) &&
                (nox_b_needs[k] == NOX_NONE || c_bld[nox_b_needs[k]]) &&
                g_sand[slot] >= nox_b_sand[k] && g_he4[slot] >= (u16)(nox_b_helium[k] << 2)) {
                return k;
            }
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

/* Move an axis by at most n tiles towards the destination. */
static u8 toward(u8 from, u8 to, u8 n)
{
    if (to > (u8)(from + n)) {
        return (u8)(from + n);
    }
    if (from > (u8)(to + n)) {
        return (u8)(from - n);
    }
    return to;
}

/* Where the next house should stand: a collectors' house by the sand, a turret on the enemy's side. */
static void aim_place(u8 slot, u8 kind)
{
    u8 x = a_hx[slot], y = a_hy[slot], e = slot ? 0 : NOX_BPS, b, tx, ty;
    if (kind == NOX_B_SHAFT || kind == NOX_B_MAST) {
        /* towards the enemy's main building, but only where this side has seen it; else towards the middle of the map */
        if (b_kind[e] != NOX_NONE && see_ever(slot, NOX_CELL(b_x[e], b_y[e])) > 1) {
            tx = b_x[e];
            ty = b_y[e];
        } else {
            tx = NOX_W / 2;
            ty = NOX_W / 2;
        }
        b = kind == NOX_B_SHAFT ? shaft_near(slot, tx, ty) : (slot ? NOX_BPS : 0);
        if (b != NOX_NONE) {
            a_px[slot] = toward(b_x[b], tx, 6);
            a_py[slot] = toward(b_y[b], ty, 6);
            return;
        }
    }
    if (kind == NOX_B_HIVE || kind == NOX_B_REFINERY) {
        sand_near(x, y, 3, NOX_W / 2, &x, &y);
    } else if (nox_b_damage[kind] && b_kind[e] != NOX_NONE) {
        if (!a_level[slot] || c_bld[kind] || !sand_near(x, y, 3, 10, &x, &y)) {
            x = b_x[e];
            y = b_y[e];
        }
    }
    a_px[slot] = toward(a_hx[slot], x, 6);
    a_py[slot] = toward(a_hy[slot], y, 6);
}

/* Tries a few places round that; a street of one tile stays free round every house. */
AI_PLACE void try_place(u8 slot, u8 kind)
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
AI_ROM static void saves(u8 slot, u8 next)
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
AI_ROM static void make_some(u8 slot)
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
    if (a_level[slot]) {
        /* Other factories also advance a_pick. Give the first support unit its own turn. */
        if (k == NOX_B_BAY && !c_unit[NOX_U_HOPPER] && c_bld[NOX_B_PAD]) {
            u = NOX_U_HOPPER - 1;
        } else if (k == NOX_B_DEN && c_unit[NOX_U_MOLE] && !c_unit[NOX_U_WHISPER]) {
            u = NOX_U_WHISPER - 1;
        } else if (k == NOX_B_FOUNDRY && !c_unit[NOX_U_RELAY] && c_bld[NOX_B_LATTICE]) {
            u = NOX_U_RELAY - 1;
        }
    }
    for (i = 0; i < NOX_NUNITS; i++) {
        if (++u >= NOX_NUNITS) {
            u = 0;
        }
        if (nox_u_made_at[u] == k) {
            if (!a_level[slot] && u == NOX_U_MOLE) {
                continue;
            }
            if (WANT[u] != 255 && c_unit[u] >= (u8)(WANT[u] * (nox_u_role[u] == NOX_ROLE_COLLECTOR ?
                    (u == NOX_U_MOTE ? c_bld[NOX_B_HIVE] : u == NOX_U_HAULER ? c_bld[NOX_B_REFINERY] : 1) : 1))) {
                continue;
            }
            if (nox_u_role[u] != NOX_ROLE_COLLECTOR && g_sand[slot] < nox_u_sand[u] + a_save[slot]) {
                continue;
            }
            if (AI_CALL(nox_make)(b, u)) {
                a_pick[slot] = u;
                return;
            }
        }
    }
}

/* Check the next few tiles on the route of an infantryman before giving the ordinary wave order. */
AI_PLACE u8 clear_boulder(u8 u, u8 x, u8 y)
{
    u8 px = u_x[u], py = u_y[u], i;
    for (i = 0; i < 5 && (px != x || py != y); i++) {
        px = px < x ? (u8)(px + 1) : px > x ? (u8)(px - 1) : px;
        py = py < y ? (u8)(py + 1) : py > y ? (u8)(py - 1) : py;
        if (GROUND(NOX_TILE(px, py)) == NOX_G_BOULDER) {
            unit_goto(u, NOX_ATTACK, px, py);
            return 1;
        }
    }
    return 0;
}

/* Give the passengers time to board before taking their first infantry step. */
AI_PLACE void airlift(u8 slot, u8 x, u8 y)
{
    u8 start = slot ? NOX_UPS : 0, end = g_utop[slot], u, h, n;
    for (h = start; h < end; h++) {
        if (u_kind[h] != NOX_U_HOPPER || u_mode[h] != NOX_ATTACK || u_dark[h] ||
            u_tx[h] != x || u_ty[h] != y || steps(h, x, y) <= 3) {
            continue;
        }
        for (u = start, n = 2; u < end && n; u++) {
            if (u_kind[u] == NOX_U_TROOPER && u_mode[u] <= NOX_ATTACK && u_tgt[u] == NOX_NONE &&
                steps(u, u_x[h], u_y[h]) <= 1) {
                unit_goto(u, NOX_ATTACK, x, y);
                u_wake[u] = (u8)(g_now + 8);
                n--;
            }
        }
        if (n < 2) {
            return;
        }
    }
}

/* A whisper shadows the wave until there is a machine it can take. Already within reach, it waits. */
AI_PLACE void send_whisper(u8 u, u8 x, u8 y)
{
    u8 slot = NOX_USLOT(u), j = slot ? 0 : NOX_UPS, end = g_utop[slot ^ 1], k, d, best = NOX_NONE, least = 8;
    u16 t;
    for (; j < end; j++) {
        k = u_kind[j];
        if (k == NOX_NONE || k == NOX_U_TROOPER || u_mode[j] >= NOX_UNDER || NOX_HIDDEN(j) ||
            u_hp[j] >= (nox_u_hp[k] >> 1) || see_ever(slot, u_cell[j]) <= 1) {
            continue;
        }
        d = steps(u, u_x[j], u_y[j]);
        if (d < least) {
            best = j;
            least = d;
        }
    }
    if (best == NOX_NONE) {
        unit_goto(u, NOX_MOVE, x, y);
    } else if (least > 3) {
        t = room_near(NOX_U_WHISPER, u_x[best], u_y[best]);
        if (t) {
            unit_goto(u, NOX_MOVE, (u8)(t & (NOX_W - 1)), (u8)(t >> NOX_WS));
        }
    }
}

/* Try visible buildings. A Hammer without a shaft in line or a Glass in shadow keeps its charge. */
AI_ROM static void big_weapon(u8 slot)
{
    u8 b = slot ? NOX_BPS : 0, e, k, x, y;
    for (; b < g_btop[slot]; b++) {
        k = b_kind[b];
        if (b_left[b] || b_chg[b] < (k == NOX_B_GLASS ? GLASS_CHG : k == NOX_B_DRIVER ? DRIVER_CHG : HAMMER_CHG)) {
            continue;
        }
        for (e = slot ? 0 : NOX_BPS; e < g_btop[slot ^ 1]; e++) {
            if (b_kind[e] != NOX_NONE) {
                x = b_x[e];
                y = b_y[e];
                if (AI_CALL(see_ever)(slot, NOX_CELL(x, y)) > 1 && AI_CALL(nox_fire)(b, x, y)) {
                    return;
                }
                if (k == NOX_B_HAMMER) {
                    x = (u8)(x + nox_b_w[b_kind[e]] - 1);
                    y = (u8)(y + nox_b_h[b_kind[e]] - 1);
                    if (AI_CALL(see_ever)(slot, NOX_CELL(x, y)) > 1 && AI_CALL(nox_fire)(b, x, y)) {
                        return;
                    }
                }
            }
        }
    }
}

static u8 distance(u8 ax, u8 ay, u8 bx, u8 by)
{
    u8 dx = ax > bx ? (u8)(ax - bx) : (u8)(bx - ax);
    u8 dy = ay > by ? (u8)(ay - by) : (u8)(by - ay);
    return dx > dy ? dx : dy;
}

/* Send one reserve to a threatened collector. Nearby idle fighters already answer the rules' local call. */
AI_ROM static void protect(u8 slot)
{
    u8 start = slot ? NOX_UPS : 0, end = g_utop[slot], u, k, d, best = NOX_NONE, least = 16;
    u8 x = g_hx[slot], y = g_hy[slot], threatened = 0;
    for (u = start; u < end; u++) {
        k = u_kind[u];
        if (k == NOX_NONE) {
            continue;
        }
        if (nox_u_role[k] == NOX_ROLE_COLLECTOR || (nox_u_damage[k] && u_mode[u] == NOX_STOP && u_tgt[u] == NOX_NONE)) {
            d = distance(x, y, u_x[u], u_y[u]);
            if (nox_u_role[k] == NOX_ROLE_COLLECTOR) {
                threatened |= d <= HELP_NEAR;
            } else if (d < least) {
                best = u;
                least = d;
            }
        }
    }
    if (threatened && best != NOX_NONE) {
        AI_CALL(unit_goto)(best, NOX_ATTACK, x, y);
    }
}

/* Whether the first wave may go now: at once against a computer; against a person from FIRSTT on, or earlier for normal's
 * computer with EARLY_F fighters (all, idle or not) from EARLY_T on. */
AI_ROM static u8 may_wave(u8 slot, u8 all)
{
    if (g_ai[slot ^ 1] || g_tick >= ((nox_u16)FIRSTT[a_level[slot]] << 4)) {
        return 1;
    }
    return a_level[slot] == 1 && g_tick >= EARLY_T && all >= EARLY_F;
}

AI_ROM static void army(u8 slot)
{
    u8 u = slot ? NOX_UPS : 0, end = g_utop[slot], n = 0, all = 0, x, y = 0, k, b, e, i;
    u8 side = g_side[slot], level = a_level[slot], alarm = g_alarm[slot], best = 255, score, shaft = NOX_NONE;
    u8 cleared = 0, mined = 0, laid;
    big_weapon(slot);
    if (alarm) {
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
        /* Hard favours exposed, weakened buildings. The first building is its initial march destination: the whole list is
         * read at every level (docs/BALANCE.md, Round 7; the header of this file). */
        b = slot ? 0 : NOX_BPS;
        e = g_btop[slot ^ 1];
        i = level == 2 ? 0 : (u8)(AI_CALL(random8)() & 7);
        x = NOX_NONE;
        for (k = b; k < e; k++) {
            if (b_kind[k] != NOX_NONE) {
                if (level == 2) {
                    if (x == NOX_NONE) {
                        x = b_x[k];
                        y = b_y[k];
                    }
                    if (AI_CALL(see_ever)(slot, NOX_CELL(b_x[k], b_y[k])) > 1) {
                        score = (u8)((b_hp[k] >> 2) + (nox_b_damage[b_kind[k]] ? 24 : 0) +
                                     (distance(a_hx[slot], a_hy[slot], b_x[k], b_y[k]) >> 2));
                        if (score < best) {
                            best = score;
                            x = b_x[k];
                            y = b_y[k];
                        }
                    }
                    continue;
                }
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
        if (!may_wave(slot, all)) {
            return;
        }
        if (level && side == NOX_SIDE_QUORUM && all >= 3 && n < 3) {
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
    if (level && !alarm && side == NOX_SIDE_REMNANT && c_bld[NOX_B_SHAFT]) {
        shaft = AI_CALL(shaft_near)(slot, x, y);
    }
    u = slot ? NOX_UPS : 0;
    for (; u < end; u++) {
        k = u_kind[u];
        if (k == NOX_NONE || u_mode[u] != NOX_STOP || u_tgt[u] != NOX_NONE) {
            continue;
        }
        if (level && !alarm && k == NOX_U_RELAY) {
            AI_CALL(unit_goto)(u, NOX_MOVE, toward(x, a_hx[slot], 3), toward(y, a_hy[slot], 3));
        } else if (nox_u_damage[k] || (level && (k == NOX_U_MOLE || k == NOX_U_WHISPER))) {
            if (level && k == NOX_U_RIDER && !mined && u_load[u] < 2 &&
                (alarm || distance(x, y, u_x[u], u_y[u]) <= 10)) {
                /* the look's one mine: a tile that holds a mine already lays none, so the next rider may lay it */
                laid = u_load[u];
                AI_CALL(unit_send)(u, NOX_MOVE, u_x[u], u_y[u]);
                mined = u_load[u] != laid;
            }
            if (shaft != NOX_NONE && k >= NOX_U_RIDER && k != NOX_U_MOLE &&
                distance(x, y, b_x[shaft], b_y[shaft]) + 3 < distance(x, y, u_x[u], u_y[u])) {
                AI_CALL(unit_send)(u, NOX_ATTACK, b_x[shaft], b_y[shaft]);
                if (u_job[u] == JOB_SHAFT) {
                    continue;
                }
                /* No tunnel: the nearest shaft is the wave's own, or walking is quicker. unit_send has set the order to
                 * that shaft; take it back to idle, so the wave's order below (or the whisper's wait) is what the unit has. */
                AI_CALL(unit_goto)(u, NOX_STOP, u_x[u], u_y[u]);
            }
            if (level && !alarm && k == NOX_U_TROOPER && !cleared && AI_CALL(clear_boulder)(u, x, y)) {
                cleared = 1;
            } else if (k == NOX_U_WHISPER) {
                AI_CALL(send_whisper)(u, x, y);
            } else {
                AI_CALL(unit_goto)(u, NOX_ATTACK, x, y);
            }
        }
    }
    if (level && !alarm && side == NOX_SIDE_MANDATE && c_unit[NOX_U_HOPPER]) {
        AI_CALL(airlift)(slot, x, y);
    }
}

AI_ROM void ai_tick(u8 slot)
{
    u8 k, b, end;
    if (!a_level[slot] && ((u8)g_tick & 0xE0)) {
        return;
    }
    if (a_level[slot] && g_help[slot]) {
        protect(slot);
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
                AI_CALL(try_place)(slot, k);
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
