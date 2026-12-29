/* The player's hand: one pointer and one button (joystick, mouse or keys: hand.s). A press on an own unit chooses it, a press again all of its kind in sight;
 * a drag over the map chooses all fighters in the box. Then a press on the ground sends them, on an enemy lets them
 * attack it. With nothing chosen the menu builds; an own building that makes units shows them. */
#include "game.h"
#include "banks.h"
#include "panel.h"
#include "mission.h"
#include "saved.h"
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)   /* room counts for more than time here */

#define WHITE 1
#define RED 2
#define CYAN 3
#define PURPLE 4
#define GREEN 5
#define YELLOW 7

/* what a place of the menu does */
#define DO_NONE 0
#define DO_BUILD 1
#define DO_MAKE 2
#define DO_STOP 3
#define DO_ALL 4
#define DO_LET_GO 5
#define DO_FIRE 6
#define DO_SIDE 7
#define DO_LANGUAGE 8
#define DO_END 9
#define DO_MODE 10
#define DO_MINE 11
#define DO_LEVEL 12
#define DO_CONTINUE 13
#define HAMMER_CHG 150             /* core/nox_int.h: the charge of the Deep Hammer, 8 ticks a step (as pc/hand.c has it) */

u8 bld_now, n_sel;
static u8 item_do[ITEMS], item_arg[ITEMS], n_items;
static u8 free_war;                       /* what a press on a side starts: 0 the campaign, 1 a war without a task */
static u8 placing, aiming;                /* the kind to place; the big weapon to aim; NOX_NONE */
static u8 stale;                          /* 1: the menu must be made again */
static u8 msg, msg_time, msg_col;
/* the news the line shows in turn, each kind for 2.5 s at least: an attack, then a loss, then the night's power, then the hints */
enum { NEWS_ATTACK, NEWS_LOSS, NEWS_POWER, NEWS_HINT, NEWS_N };
static u8 news[NEWS_N];                   /* the words waiting, NO_TEXT: none */
static u8 last_unit, last_time;           /* for the second press */
u8 dragging;                              /* it owns sprite 6 then (view_goal) */
static u8 over;
static u8 quiet;                          /* ticks until the next cry of alarm */
extern u8 g_alarm[2];                     /* core/nox_int.h: a building was hit */
extern u8 g_alx[2], g_aly[2];             /* core/nox_int.h: by whom (the unit's place) */
extern u16 g_tick;                        /* core/nox_int.h */
u8 tips;                                  /* how many of a free war's four tips have been said */
static u8 night_named, night_said, pow_was, hive_here, ours_was;   /* the night's name once a war; its word of power each night; a hive of ours */
static u8 chosen_kinds(void);

/* The words of an attack: from which side of our core the attacker stands (the first building is ours: the core). */
static u8 attack_text(void)
{
    static const u8 SIDE[8] = {T_ATTACK_NW, T_ATTACK_NE, T_ATTACK_N, T_ATTACK_SW, T_ATTACK_SE, T_ATTACK_S,
                               T_ATTACK_W, T_ATTACK_E};
    u8 ns = 2, ew = 2;                    /* 0 north or west, 1 south or east, 2 level with the core */
    if (g_aly[ME] + 3 < b_y[0]) {
        ns = 0;
    } else if (g_aly[ME] > b_y[0] + 3) {
        ns = 1;
    }
    if (g_alx[ME] + 3 < b_x[0]) {
        ew = 0;
    } else if (g_alx[ME] > b_x[0] + 3) {
        ew = 1;
    }
    if (ns == 2 && ew == 2) {             /* within 3 tiles of the core */
        return T_ATTACK_BASE;
    }
    return SIDE[ns * 3 + ew];
}

static void message(u8 text, u8 col, u8 sound)
{
    msg = text;
    msg_col = col;
    msg_time = 25;
    if (sound) {
        sfx = sound;
    }
}

u8 radio_time, radio_nr;

void radio(u8 nr, u8 ticks)
{
    radio_time = ticks;
    radio_nr = nr;
    panel_radio(nr);
    sfx = SFX_READY;
}

static void radio_off(void)
{
    radio_time = 0;
    panel_fresh();
}

static void let_go(void)
{
    u8 u;
    for (u = 0; u < NOX_UPS; u++) {
        if (sel[u]) {
            sel[u] = 0;
            view_repaint(u);
        }
    }
    n_sel = 0;
    bld_now = NOX_NONE;
    placing = aiming = NOX_NONE;
    stale = 1;
}

static void choose(u8 u)
{
    if (!sel[u]) {
        sel[u] = 1;
        n_sel++;
        view_repaint(u);
    }
    stale = 1;
}

static void item(u8 text, u8 what, u8 arg)
{
    if (n_items < ITEMS) {
        item_text[n_items] = text;
        item_do[n_items] = what;
        item_arg[n_items] = arg;
        n_items++;
    }
}

static u8 have(u8 kind)                   /* a finished building of mine of this kind */
{
    u8 b;
    for (b = 0; b < NOX_BPS; b++) {
        if (b_kind[b] == kind && !b_left[b]) {
            return 1;
        }
    }
    return 0;
}

static void menu(void)
{
    u8 i, k, side = g_side[ME];
    n_items = 0;
    stale = 0;
    if (demo) {
        item(T_QUORUM, DO_SIDE, 0);
        item(T_MANDATE, DO_SIDE, 1);
        item(T_REMNANT, DO_SIDE, 2);
        item(T_LANGUAGE, DO_LANGUAGE, 0);
        item(free_war ? T_CAMPAIGN : T_FREE, DO_MODE, 0);
        if (free_war) {
            item((u8)(T_LVL_0 + comp_level), DO_LEVEL, 0);
        }
        if (save_status == SAVE_OK) {
            n_items = 6;
            item_do[5] = free_war ? DO_LEVEL : DO_NONE;
            if (!free_war) {
                item_text[5] = NO_TEXT;
            }
            item(T_CONTINUE, DO_CONTINUE, 0);
            item((u8)(T_QUORUM + saved.side), DO_CONTINUE, 0);
            item(saved.war < FREE_WAR ? (u8)(T_MSN_1 + saved.war) : T_SAVED_FREE, DO_CONTINUE, 0);
        }
    } else if (nox_winner() != NOX_NONE) {  /* the war is over: no menu; its rows hold the reason of the end */
    } else if (n_sel) {
        item(T_STOP, DO_STOP, 0);
        item(T_ALL, DO_ALL, 0);
        item(T_LET_GO, DO_LET_GO, 0);
        if (chosen_kinds() & 2) {
            item(T_LAY_MINE, DO_MINE, 0);
        }
    } else {
        k = bld_now == NOX_NONE ? NOX_NONE : b_kind[bld_now];
        if (k != NOX_NONE) {
            for (i = 0; i < NOX_NUNITS; i++) {
                if (nox_u_made_at[i] == k && nox_may_make(i)) {
                    item((u8)(U_MOTE + i), DO_MAKE, i);
                }
            }
            if (k == NOX_B_GLASS || k == NOX_B_DRIVER || k == NOX_B_HAMMER) {
                item(T_FIRE, DO_FIRE, bld_now);
            }
        }
        if (n_items) {
            item(T_LET_GO, DO_LET_GO, 0);
        } else {
            for (i = 0; i < NOX_NBLDS; i++) {
                if (nox_b_side[i] == side && nox_may_build(i)) {
                    if ((i == NOX_B_CORE || i == NOX_B_LANDING || i == NOX_B_MINEHEAD) && have(i)) {
                        continue;
                    }
                    item((u8)(B_CORE + i), DO_BUILD, i);
                }
            }
            item(T_ALL, DO_ALL, 0);
            item(T_GIVE_UP, DO_END, 0);
        }
    }
    for (i = n_items; i < ITEMS; i++) {
        item_text[i] = NO_TEXT;
        item_do[i] = DO_NONE;
        item_col[i] = WHITE;
    }
}

static u8 lacking;                     /* the word for what colour_of found short: T_NO_HELIUM, T_NEEDS or T_NO_SAND */

/* What the menu's place costs and may do, as a colour; lacking says what for a colour that refuses. */
static u8 colour_of(u8 i)
{
    u8 a = item_arg[i], need;
    u16 sand;
    if (item_do[i] == DO_BUILD) {
        need = nox_b_needs[a];
        sand = nox_b_sand[a];
        if (g_he4[ME] < (nox_b_helium[a] << 2)) {
            lacking = T_NO_HELIUM;
            return RED;
        }
    } else if (item_do[i] == DO_MAKE) {
        need = nox_u_needs[a];
        sand = nox_u_sand[a];
        if (g_he4[ME] < ((u16)nox_u_helium[a] << 2)) {
            lacking = T_NO_HELIUM;
            return RED;
        }
    } else {
        return item_do[i] == DO_SIDE ? (a == 0 ? CYAN : a == 1 ? YELLOW : GREEN) : CYAN;
    }
    if (need != NOX_NONE && !have(need)) {
        lacking = T_NEEDS;
        return PURPLE;
    }
    if (g_sand[ME] < sand) {
        lacking = T_NO_SAND;
        return RED;
    }
    return WHITE;
}

static u8 item_at(u8 x, u8 y)             /* the menu's place under the pointer */
{
    u8 c = x >> 2, i;
    if (y < 176 || c < 9 || c > 38 || radio_time) {
        return NOX_NONE;
    }
    i = (u8)((c < 19 ? 0 : c < 29 ? 1 : 2) + (y < 184 ? 0 : y < 192 ? 3 : 6));
    return i < n_items ? i : NOX_NONE;
}

/* The unit under a point of the map: any letter it covers. */
static u8 unit_at(u8 mx, u8 my, u8 from, u8 to)
{
    u8 u;
    for (u = from; u < to; u++) {
        if (v_on[u] && (u8)(mx - v_x[u]) < 2 && (u8)(my - v_y[u]) < 2) {
            return u;
        }
    }
    return NOX_NONE;
}

/* Remnant units chosen: they go in at our shafts; riders only: they lay mines. */
/* What is chosen: bit 0, a Remnant unit (it goes in at our shafts); bit 1, only riders and one of them can still lay (2 in its life). */
static __attribute__((noinline)) u8 chosen_kinds(void)
{
    u8 u, rem = 0, other = 0, any = 0, lay = 0;
    for (u = 0; u < NOX_UPS; u++) {
        if (sel[u] && u_kind[u] != NOX_NONE) {
            any = 1;
            rem |= nox_u_side[u_kind[u]] == NOX_SIDE_REMNANT;
            other |= u_kind[u] != NOX_U_RIDER;
            lay |= u_kind[u] == NOX_U_RIDER && u_load[u] < 2;
        }
    }
    return rem | (any && !other && lay ? 2 : 0);
}

/* A finished shaft or minehead of ours: building b, or the building under m_occ's letter o. */
static __attribute__((noinline)) u8 shaft_b(u8 b)
{
    return b < NOX_BPS && (b_kind[b] == NOX_B_SHAFT || b_kind[b] == NOX_B_MINEHEAD) && !b_left[b];
}

static __attribute__((noinline)) u8 shaft_at(u8 o)
{
    return (o & NOX_BLD) && shaft_b(o & 0x7F);
}

static __attribute__((noinline)) void lay_mines(void)
{
    u8 u;
    for (u = 0; u < NOX_UPS; u++) {
        if (sel[u]) {
            nox_order(u, NOX_MOVE, u_x[u], u_y[u]);
        }
    }
    sfx = SFX_CLICK;
}

static void press_menu(u8 i)
{
    u8 a = item_arg[i], u;
    switch (item_do[i]) {
    case DO_BUILD:
        if (colour_of(i) == WHITE) {
            placing = a;
            sfx = SFX_CLICK;
        } else {
            message(lacking, RED, SFX_NO);
        }
        break;
    case DO_MAKE:
        if (nox_make(bld_now, a)) {
            sfx = SFX_CLICK;
        } else {                           /* refused: busy, or the queue is full or holds another kind (nothing lacks) */
            message(b_left[bld_now] ? T_BUSY : colour_of(i) == WHITE ? T_QUEUE_BUSY : lacking, RED, SFX_NO);
        }
        break;
    case DO_STOP:
        for (u = 0; u < NOX_UPS; u++) {
            if (sel[u]) {
                nox_order(u, NOX_STOP, 0, 0);
            }
        }
        sfx = SFX_CLICK;
        break;
    case DO_ALL:
        let_go();
        for (u = 0; u < NOX_UPS; u++) {
            if (u_kind[u] != NOX_NONE && nox_u_damage[u_kind[u]]) {
                choose(u);
            }
        }
        sfx = SFX_CLICK;
        break;
    case DO_LET_GO:
        let_go();
        sfx = SFX_CLICK;
        break;
    case DO_FIRE:
        aiming = a;
        sfx = SFX_CLICK;
        break;
    case DO_SIDE:
        war_story(a, free_war ? (u8)(FREE_WAR + (frames & 7)) : mod6_small(progress.won[a]));
        break;
    case DO_LANGUAGE:
        lang ^= 1;
        panel_fresh();
        save_progress();
        break;
    case DO_MODE:
        free_war ^= 1;
        sfx = SFX_CLICK;
        break;
    case DO_LEVEL:
        comp_level = mod3_small((u8)(comp_level + 1));
        sfx = SFX_CLICK;
        say_text(3, 29, 10, CYAN, (u8)(T_LVL_0 + comp_level));
        save_progress();
        break;
    case DO_CONTINUE:
        save_message(war_continue() == SAVE_OK ? SAVE_NONE : save_status);
        break;
    case DO_MINE:
        lay_mines();
        break;
    case DO_END:
        war_new(0, 1, 1);
        break;
    }
}

static void press_map(u8 mx, u8 my)
{
    u8 tx = mx >> 1, ty = my >> 1, u, o, k, boulder, any = 0, fight;
    if (placing != NOX_NONE) {
        if (nox_build(placing, tx, ty) != NOX_NONE) {
            placing = NOX_NONE;
            sfx = SFX_READY;
        } else {
            message(T_NO_ROOM, RED, SFX_NO);
        }
        return;
    }
    if (aiming != NOX_NONE) {
        u8 hammer = b_kind[aiming] == NOX_B_HAMMER;
        if (nox_fire(aiming, tx, ty)) {
            sfx = SFX_BOOM;
        } else if (hammer && b_chg[aiming] >= HAMMER_CHG) {
            message(T_NOT_IN_LINE, RED, SFX_NO);     /* a charged hammer refuses only off the lines of its shafts: it stays aimed */
            return;
        } else {
            message(hammer ? T_CHARGING : T_NO_ROOM, RED, SFX_NO);
        }
        aiming = NOX_NONE;
        return;
    }
    u = unit_at(mx, my, 0, NOX_UPS);
    if (u != NOX_NONE && sel[u] && (chosen_kinds() & 2)) {     /* riders only: fire on one of them lays a mine */
        lay_mines();
        return;
    }
    if (u != NOX_NONE) {
        if (u == last_unit && (u8)(frames - last_time) < 30) {     /* twice: all of its kind in sight */
            for (o = 0; o < NOX_UPS; o++) {
                if (v_on[o] && u_kind[o] == u_kind[u] && (u8)(v_x[o] - vx) < COLS && (u8)(v_y[o] - vy) < ROWS) {
                    choose(o);
                }
            }
        } else {
            let_go();
            choose(u);
        }
        last_unit = u;
        last_time = frames;
        sfx = SFX_CLICK;
        return;
    }
    o = m_occ[NOX_TILE(tx, ty)];
    if (shaft_at(o) && (chosen_kinds() & 1)) {        /* Remnant units go in at the shaft by themselves */
        for (u = 0; u < NOX_UPS; u++) {
            if (sel[u] && u_kind[u] != NOX_NONE && nox_u_side[u_kind[u]] == NOX_SIDE_REMNANT) {
                nox_order(u, NOX_MOVE, b_x[o & 0x7F], b_y[o & 0x7F]);
            }
        }
        sfx = SFX_CLICK;
        return;
    }
    if ((o & NOX_BLD) && (u8)(o & 0x7F) < NOX_BPS) {
        let_go();
        bld_now = o & 0x7F;
        sfx = SFX_CLICK;
        return;
    }
    if (!n_sel) {
        let_go();
        return;
    }
    fight = unit_at(mx, my, NOX_UPS, NOX_UNITS);
    if (fight == NOX_NONE && (o & NOX_BLD)) {
        fight = o;
    }
    boulder = (m_ground[NOX_TILE(tx, ty)] & 7) == NOX_G_BOULDER;
    for (u = 0; u < NOX_UPS; u++) {
        if (sel[u] && u_kind[u] != NOX_NONE) {
            if (fight != NOX_NONE) {
                nox_hit(u, fight);
            } else {                           /* troopers and oxen break a boulder: they attack it */
                k = u_kind[u];
                nox_order(u, nox_u_damage[k] || (boulder && (k == NOX_U_TROOPER || k == NOX_U_OX)) ? NOX_ATTACK : NOX_MOVE, tx, ty);
            }
            any = 1;
        }
    }
    if (any) {
        sfx = SFX_CLICK;
    }
}

static void box(u8 x0, u8 y0, u8 x1, u8 y1)   /* in letters of the map */
{
    u8 u, t, w, h, all;
    if (x0 > x1) {
        t = x0; x0 = x1; x1 = t;
    }
    if (y0 > y1) {
        t = y0; y0 = y1; y1 = t;
    }
    w = (u8)(x1 - x0 + 2);
    h = (u8)(y1 - y0 + 2);
    let_go();
    for (all = 0; all < 2 && !n_sel; all++) {     /* fighters; when there are none, the others */
        for (u = 0; u < NOX_UPS; u++) {
            if (v_on[u] && (all || nox_u_damage[u_kind[u]]) && (u8)(v_x[u] + 1 - x0) < w && (u8)(v_y[u] + 1 - y0) < h) {
                choose(u);
            }
        }
    }
    if (n_sel) {
        sfx = SFX_CLICK;
    }
}

extern u8 m_head[], g_tag[];              /* core/mission.c: the mission's lines, the things it names */
static u8 goal_tags;                      /* which of them the task wants gone; 0: its place is fixed, or it has none */
static u8 goal_n, goal_i, goal_px[3], goal_py[3];     /* the fixed places: the three of the ring are shown by turns */

/* Where the task is: nox_goal (core/mission.c) in two halves. The first runs at the start of a war or of a saved one. */
COLD2 void goal_start(void)
{
    const u8 *c;
    goal_on = goal_tags = goal_n = goal_i = 0;
    for (c = m_head + m_head[16]; *c; c += 6) {
        if (goal_n < 3 && (c[0] == NOX_MC_AT || c[0] == NOX_MC_FREE || c[0] == NOX_MC_STAND)) {
            goal_px[goal_n] = goal_x = c[3];       /* a pad to stand on and to keep free is named twice: no harm */
            goal_py[goal_n++] = goal_y = c[4];
            goal_on = 1;
        }
        if (c[0] == NOX_MC_GONE) {
            goal_tags |= c[1];
        }
    }
    view_goal();
}

/* The second, each 2 seconds: the next of the places, or the first of the things to be gone that we have ever seen. No mission has
 * more than one such line, nor more than three places. */
static void goal_look(void)
{
    u8 i, t, x, y, m = goal_tags;
    if (m) {
        goal_on = 0;
    } else if (goal_n) {
        goal_x = goal_px[goal_i];
        goal_y = goal_py[goal_i];
        if (++goal_i == goal_n) {
            goal_i = 0;
        }
    }
    for (i = 0; m; i++, m >>= 1) {
        t = g_tag[i];
        if (!(m & 1) || t >= NOX_GONE) {
            continue;
        }
        if (t & NOX_BLD) {
            x = b_x[t & 0x7F];
            y = b_y[t & 0x7F];
        } else {
            x = u_x[t];
            y = u_y[t];
        }
        if (s_fog[ME][(u8)(((y >> 1) << 4) | (x >> 1))]) {
            goal_x = x;
            goal_y = y;
            goal_on = 1;
            break;
        }
    }
    view_goal();
}

static void corner(void)
{
    SPRITE_PTR[6] = SPRITE_0 + SPR_CORNER;
    sprite_put(6, (u16)(24 + ((u16)down_x << 1)), (u8)(50 + down_y), 1);
}

static u8 far(void)                       /* the pointer has left the place of the press */
{
    return (u8)(hand_x - down_x + 5) > 10 || (u8)(hand_y - down_y + 9) > 18;
}

void hand_do(void)
{
    u8 e = hand_ev, i, x, y;
    if (hand_fire && down_y < 160 && !demo && placing == NOX_NONE && aiming == NOX_NONE) {
        if (!dragging && far()) {
            dragging = 1;
            corner();
        }
    }
    if (!e) {
        return;
    }
    hand_ev = 0;
    if (e & 4) {
        let_go();
    }
    if (nox_winner() != NOX_NONE && (e & 1) && !demo) {
        war_over();
    }
    if (e & 2) {
        if (dragging) {
            dragging = 0;
            view_goal();
            y = up_y < 160 ? up_y : 159;
            box((u8)(vx + (down_x >> 2)), (u8)(vy + (down_y >> 3)), (u8)(vx + (up_x >> 2)), (u8)(vy + (y >> 3)));
        } else if (down_y < 160) {
            if (!demo) {
                press_map((u8)(vx + (down_x >> 2)), (u8)(vy + (down_y >> 3)));
            }
        } else if (down_x < 32 && down_y < 192) {        /* the small map: a dot is 2 wide and 1 high */
            x = down_x > 10 ? (u8)((down_x - 10) << 1) : 0;
            y = (u8)(down_y - 160);
            y = y > 5 ? (u8)((y - 5) << 1) : 0;
            vx = x > VX_MAX ? VX_MAX : x;
            vy = y > VY_MAX ? VY_MAX : y;
            view_all();
            view_night();
            panel_window();
        } else {
            if (down_x < 32) {
                if (!demo && g_mission) {  /* the clock: what was the task? (a free war has none) */
                    radio(0, 100);
                }
            } else if (radio_time) {
                radio_off();
                stale = 1;
                return;
            } else if (!demo && down_x >= 140 && down_y >= 168 && down_y < 176) {
                save_message(war_save());
            }
            i = item_at(down_x, down_y);
            if (i != NOX_NONE) {
                press_menu(i);
            }
        }
        stale = 1;
    }
}

void save_message(u8 status)
{
    if (status) {
        message((u8)(T_SAVED + status - SAVE_OK), status == SAVE_OK ? GREEN : RED, 0);
    }
}

/* Once a tick: who is still there, the menu, the line above it, the pointer's look. */
void hand_tick(void)
{
    u8 u, first = NOX_NONE, n = 0, i, k, look = SPR_CURSOR;
    static u8 count, kinds;
    volatile u8 *vic = (volatile u8 *)0xD000;
    count++;
    for (u = 0; u < NOX_UPS; u++) {
        if (sel[u]) {
            if (u_kind[u] == NOX_NONE) {
                sel[u] = 0;
                stale = 1;
            } else {
                n++;
                if (first == NOX_NONE) {
                    first = u;
                }
            }
        }
    }
    n_sel = n;
    k = n_sel ? chosen_kinds() : 0;       /* a rider has laid its second mine, or the choice has changed: the menu now */
    if (k != kinds) {
        kinds = k;
        stale = 1;
    }
    if (bld_now != NOX_NONE && b_kind[bld_now] == NOX_NONE) {
        bld_now = NOX_NONE;
        stale = 1;
    }
    if (radio_time && --radio_time == 0) {
        radio_off();
    }
    if (stale || (count & 7) == 0) {
        menu();
    }
    over = item_at(hand_x, hand_y);
    for (i = 0; i < n_items; i++) {
        k = colour_of(i);
        item_col[i] = i == over && (k == WHITE || demo) ? YELLOW : k;
    }
    if (g_alarm[ME] && !demo) {            /* the words once; the dot and the quiet time follow the newest attack */
        if (!quiet) {
            news[NEWS_ATTACK] = attack_text();
        }
        quiet = 150;
        dot_on = 1;
        dot_x = g_alx[ME];
        dot_y = g_aly[ME];
    } else if (quiet) {
        quiet--;
        if (!quiet) {
            dot_on = 0;
        }
    }
    if (!demo) {
        g_alarm[ME] = 0;
    }
    if (!demo && (count & 15) == 0) {          /* once in 16 ticks: the building loops are long */
        {
            u8 dark = 0, b, ours = 0;
            hive_here = 0;
            for (b = 0; b < NOX_BLDS; b++) {      /* our hive; the night over one of our houses; how many stand */
                if (b_kind[b] != NOX_NONE && NOX_BSLOT(b) == ME) {
                    ours++;
                    if (b_kind[b] == NOX_B_HIVE) {
                        hive_here = 1;
                    }
                    if (NOX_DARK(b_y[b])) {
                        dark = 1;
                    }
                }
            }
            if (ours < ours_was) {                /* one of ours fell (a new one in the same time may hide it) */
                news[NEWS_LOSS] = T_LOST;
            }
            ours_was = ours;
            if (dark && !night_named) {
                night_named = 1;
                news[NEWS_HINT] = T_NIGHT;
            }
            if (!dark) {
                night_said = 0;
            } else if (pow_was > g_made[ME] && !night_said) {
                night_said = 1;
                news[NEWS_POWER] = T_NIGHT_POWER;
            }
            pow_was = g_made[ME];
        }
        if (!g_mission && tips < 4 && g_tick >> 8 >= tips && news[NEWS_HINT] == NO_TEXT) {   /* one in 25 seconds */
            news[NEWS_HINT] = (u8)(T_TIP_GOAL_QUORUM + 3 * tips++ + g_side[ME]);
        }
        goal_look();
    }
    if (!msg_time && !demo) {             /* the news takes the line in turn: red for the first two kinds */
        for (k = 0; k < NEWS_N; k++) {
            if (news[k] != NO_TEXT) {
                message(news[k], k < NEWS_LOSS + 1 ? RED : WHITE, k == NEWS_ATTACK ? SFX_NO : 0);
                news[k] = NO_TEXT;
                break;
            }
        }
    }
    line_two = NO_TEXT;
    line_price = 0;
    line_n1 = line_n2 = NO_NUMBER;
    line_col = YELLOW;
    if (nox_winner() != NOX_NONE && !demo) {
        /* a draw (both lost their last building in one tick) is a draw in a free war; in a mission it is a loss */
        k = nox_winner();
        line_text = k == NOX_DRAW && !g_mission ? T_DRAW : k == g_side[ME] ? (g_mission ? T_WON_TASK : T_WON_FREE) : g_mission ? T_LOST_TASK : T_LOST_FREE;
        line_two = T_AGAIN;
        line_two_col = WHITE;
    } else if (msg_time) {
        msg_time--;
        line_text = msg;
        line_col = msg_col;
        if (msg == T_NEEDS && over != NOX_NONE) {
            k = item_do[over] == DO_BUILD ? nox_b_needs[item_arg[over]] : item_do[over] == DO_MAKE ? nox_u_needs[item_arg[over]] : NOX_NONE;
            if (k != NOX_NONE) {
                line_two = (u8)(B_CORE + k);
                line_two_col = RED;
            }
        }
    } else if (demo && over != NOX_NONE && item_do[over] == DO_LEVEL) {
        line_text = T_COMPUTER;
    } else if (demo) {
        line_text = free_war ? T_CHOOSE_FREE : T_CHOOSE;
    } else if (placing != NOX_NONE) {
        line_text = T_PLACE;
        line_two = (u8)(B_CORE + placing);
        line_two_col = WHITE;
    } else if (aiming != NOX_NONE) {
        line_text = T_AIM;
    } else if (over != NOX_NONE && (item_do[over] == DO_BUILD || item_do[over] == DO_MAKE)) {
        k = item_arg[over];
        line_text = item_text[over];
        line_price = 1;
        line_n1 = item_do[over] == DO_BUILD ? nox_b_sand[k] : nox_u_sand[k];
        line_n2 = item_do[over] == DO_BUILD ? nox_b_helium[k] : nox_u_helium[k];
    } else if (n) {
        line_text = (u8)(U_MOTE + u_kind[first]);
        line_col = WHITE;
        line_n1 = u_hp[first];
        line_n2 = n;
    } else if (bld_now != NOX_NONE) {
        line_text = (u8)(B_CORE + b_kind[bld_now]);
        line_col = WHITE;
        line_n1 = b_hp[bld_now];
        line_n2 = b_qn[bld_now];
    } else {
        line_text = hive_here ? T_BUILD_NEXT : T_BUILD;
    }
    if (line_n1 != NO_NUMBER && (count & 32)) {        /* a unit or a building: by turns its numbers and what it is for */
        line_text += D_MOTE - U_MOTE;
        line_price = 0;
        line_n1 = line_n2 = NO_NUMBER;
    }
    if (hand_y < 160) {
        u8 tx = (u8)(vx + (hand_x >> 2)) >> 1, ty = (u8)(vy + (hand_y >> 3)) >> 1;
        if (placing != NOX_NONE) {
            look = nox_can_build(placing, tx, ty) ? SPR_CURSOR + 3 : SPR_CURSOR + 2;
        } else if (aiming != NOX_NONE) {
            look = SPR_CURSOR + 2;
        } else if (n_sel && (chosen_kinds() & 1) && shaft_at(m_occ[NOX_TILE(tx, ty)])) {   /* green: Remnant units go in here */
            look = SPR_CURSOR + 3;
        }
    }
    SPRITE_PTR[0] = (u8)(SPRITE_0 + look);
    vic[0x27] = look == SPR_CURSOR + 3 ? GREEN : look == SPR_CURSOR + 2 ? RED : WHITE;
}

COLD void hand_start(void)
{
    u8 u;
    for (u = 0; u < NOX_UPS; u++) {
        sel[u] = 0;
    }
    n_sel = 0;
    bld_now = placing = aiming = last_unit = NOX_NONE;
    msg_time = quiet = radio_time = 0;
    for (u = 0; u < NEWS_N; u++) {
        news[u] = NO_TEXT;
    }
    tips = 0;
    night_named = night_said = pow_was = hive_here = ours_was = 0;
    dot_on = goal_on = goal_tags = 0;
    dragging = 0;
    hand_ev = 0;
    view_goal();
    menu();
}

#pragma clang attribute pop
