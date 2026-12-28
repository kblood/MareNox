/* The C64 game: start, one war after another, and the loop. A tick of the rules is five pictures; what is left of them moves
 * the window and fills the small map. When a tick takes longer the war goes slower, the pointer and the music do not. */
#include "game.h"
#include "banks.h"
#include "panel.h"
#include "scenes.h"
#include "wish.h"
#include "mission.h"

u8 demo, war, comp_level;
static u8 tick_at, scroll_at, was_war, tune_wait;

#define REG(at) (*(volatile u8 *)(at))
#define STAGE(n) (REG(0x0340) = (n))      /* for the tests: how far the start has come */
#define TICK 5

static const u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

static void tune(u8 nr)
{
    tune_bank = nr == NOX_NONE ? 0 : (u8)(BANK_TUNES + nr);
    tune_start = 1;
}

u8 msn_bank;
u16 msn_at;
static u16 sec_left;
static u8 sec, ended;

/* The mission's part of a tick: its words, its clock, its end. */
static void mission(void)
{
    u8 i;
    if (demo || war >= FREE_WAR) {
        return;
    }
    for (i = 0; i < g_nev; i++) {
        if (g_ev[i][0] == NOX_EV_SAY) {
            radio(g_ev[i][1], 100);
        }
    }
    if (nox_winner() != NOX_NONE) {
        if (!ended) {
            ended = 1;
            radio(nox_winner() == g_side[ME] ? 1 : 2, 60);
        }
        return;
    }
    if (g_limit && !sec) {
        sec = 10;
        panel_clock(sec_left);
        if (sec_left) {
            sec_left--;
        }
    }
    sec--;
}

/* bytes of the mission's rules, for core/mission.c */
void nox_far(u8 *to, u16 at, u8 n) { cart_get(to, msn_bank, msn_at + 256 + at, n); }

/* the start's code to $E000, or what it makes way for to $EC00; both are in one bank */
static void code_in(u8 *to, u16 at)
{
    do {
        cart_get(to, BANK_COLD, at, 128);
        to += 128;
        at += 128;
    } while (to != (u8 *)0xF800);
}

#define cold() code_in((u8 *)0xE000, 0x8000)
#define late() code_in((u8 *)0xEC00, 0x9800)

COLD static void new_game(u8 me, u8 other, u8 is_demo)
{
    u8 map = is_demo ? DEMO_MAP : (u8)(war - FREE_WAR), free = is_demo || war >= FREE_WAR;
    u8 i, x, y;
    u16 seed;
    tune(NOX_NONE);
    demo = all_seen = is_demo;
    i = (u8)(6 * me + war);
    msn_bank = (u8)(BANK_MISSIONS + (i >> 1));
    msn_at = i & 1 ? 0xA000 : 0x8000;
    for (i = 0; i < 4; i++) {              /* the map lies in the map's letters while the rules read it */
        cart_get(CHARSET + ((u16)i << 6), free ? BANK_MISC : msn_bank, (free ? 0xA800 + ((u16)map << 8) : msn_at) + ((u16)i << 6), 64);
    }
    seed = (u16)((frames << 8) | 0x5A);
    if (free) {
        nox_start(CHARSET, me, other, (u8)(frames % NOX_SUN_LOOP), seed);
        nox_put_bld(MAIN[me], 3, 3);
        nox_put_bld(MAIN[other], 26, 27);
        nox_computer(1);
        if (is_demo) {
            nox_computer(0);
        } else {
            nox_level(1, comp_level);
        }
    } else {
        nox_mission(0, CHARSET, seed);
    }
    x = u_x[0];                            /* the window begins at what is ours */
    y = u_y[0];
    if (b_kind[0] != NOX_NONE) {
        x = b_x[0];
        y = b_y[0];
    }
    vx = x > COLS / 4 ? (u8)((x << 1) - COLS / 2) : 0;
    vy = y > ROWS / 4 ? (u8)((y << 1) - ROWS / 2) : 0;
    if (vx > VX_MAX) {
        vx = VX_MAX;
    }
    if (vy > VY_MAX) {
        vy = VY_MAX;
    }
    view_start();
    view_all();
    view_night();
    hand_start();
    panel_side(me);
    panel_fresh();
    panel_window();
    hand_tick();
    panel_words();
    if (!free) {
        sec_left = g_limit;
        radio(0, 120);
    }
    ended = sec = 0;
    was_war = 0;
    tune_wait = 0;
    tune(is_demo ? TUNE_TITLE : (u8)(TUNE_SIDES + 3 * me));
    tick_at = scroll_at = frames;
}

void war_new(u8 me, u8 other, u8 is_demo)
{
    REG(0xD011) = 0x0B;                    /* dark while it is made */
    REG(0xD015) = 0;
    cold();
    new_game(me, other, is_demo);
    late();
    REG(0xD011) = 0x1B;
}

static void film(u8 first, u8 second, u8 side)
{
    WISH[W_PROGRAM] = PROGRAM_FILM;
    WISH[W_LANG] = lang;
    WISH[W_SCENE] = first;
    WISH[W_SCENE + 1] = second;
    WISH[W_SIDE] = side;
    WISH[W_WAR] = war;
    leave();
}

void war_story(u8 side, u8 nr)
{
    war = nr;
    if (nr >= FREE_WAR) {
        nr = side + 1 + (frames & 1);      /* one of the two others */
        war_new(side, (u8)(nr > 2 ? nr - 3 : nr), 0);
        return;
    }
    film((u8)(SC_QUORUM_1 + 6 * side + nr), NOX_NONE, side);
}

void war_over(void)
{
    u8 side = g_side[ME], won = (u8)(SC_WIN_QUORUM + side);
    if (war >= FREE_WAR) {
        war_new(0, 1, 1);
        return;
    }
    if (nox_winner() != side) {
        film(SC_DEFEAT, NOX_NONE, side);   /* and the same war again */
    }
    if (++war == 6) {
        film(won, (u8)(SC_END_QUORUM + side), NOX_NONE);
    }
    film(won, (u8)(SC_QUORUM_1 + 6 * side + war), side);
}

/* Calm, battle and the end have tunes of their own; battle goes on for some seconds after the last shot at us. */
static void tunes(void)
{
    u8 i, war = 0, w = nox_winner();
    if (demo) {
        if (w != NOX_NONE) {
            war_new((u8)(frames % 3), (u8)((frames % 3) == 2 ? 0 : (frames % 3) + 1), 1);
        }
        return;
    }
    if (w != NOX_NONE) {
        if (was_war != 2) {
            was_war = 2;
            tune(w == g_side[ME] ? (u8)(TUNE_SIDES + 3 * g_side[ME] + 2) : TUNE_DEFEAT);
        }
        return;
    }
    for (i = 0; i < g_nev; i++) {
        if (g_ev[i][0] == NOX_EV_SHOT) {
            war = 1;
        }
    }
    if (war) {
        tune_wait = 120;
        if (!was_war) {
            was_war = 1;
            tune((u8)(TUNE_SIDES + 3 * g_side[ME] + 1));
        }
    } else if (tune_wait && --tune_wait == 0) {
        was_war = 0;
        tune((u8)(TUNE_SIDES + 3 * g_side[ME]));
    }
}

/* Nobody at the joystick and no war chosen: the window goes where a shot falls, or from one base to the other. */
static u8 drift(void)
{
    static u8 to_x, to_y, stay;
    u8 e, x = 0, y = 0;
    if (!demo || hand_still != 255 || (frames & 3)) {
        return 0;
    }
    if (vx == to_x && vy == to_y) {
        if (++stay < 100) {                /* eight seconds */
            return 0;
        }
        stay = 0;
        for (e = 0; e < g_nev; e++) {
            if (g_ev[e][0] == NOX_EV_SHOT && !(g_ev[e][1] & NOX_BLD)) {
                x = u_x[g_ev[e][1]];
                y = u_y[g_ev[e][1]];
            }
        }
        if (!x) {
            e = to_x ? 0 : NOX_BPS;
            x = to_x ? 3 : 27;
            y = to_x ? 3 : 27;
            if (b_kind[e] != NOX_NONE) {
                x = b_x[e];
                y = b_y[e];
            }
        }
        x = x > COLS / 4 ? (u8)((x << 1) - COLS / 2) : 0;
        y = y > ROWS / 4 ? (u8)((y << 1) - ROWS / 2) : 0;
        to_x = x > VX_MAX ? VX_MAX : x;
        to_y = y > VY_MAX ? VY_MAX : y;
    }
    /* by turns, so that it goes aslant */
    x = vx < to_x ? 8 : vx > to_x ? 4 : 0;
    y = vy < to_y ? 2 : vy > to_y ? 1 : 0;
    return x && ((frames & 4) || !y) ? x : y;
}

int main(void)
{
    u16 i;
    u8 last = 0, seen;
    STAGE(1);
    REG(0x01) = 0x35;
    REG(0xD011) = 0x0B;
    REG(0xD01A) = 0;
    for (i = 0; i < 0x400; i++) {          /* what the music and the interrupt keep */
        ((u8 *)0x0400)[i] = 0;
    }
    REG(0xDC02) = 0;
    REG(0xDD02) |= 3;
    REG(0xDD00) &= 0xFC;                   /* the VIC sees $C000 to $FFFF */
    REG(0xD016) = 0x18;
    REG(0xD018) = 0x12;
    REG(0xD020) = 0;
    REG(0xD022) = 0;
    hand_x = 80;
    hand_y = 80;
    cold();
    panel_start();
    STAGE(2);
    irq_start();
    lang = WISH[W_LANG] != 0;
    i = WISH[W_SIDE];
    if (i < 3) {
        war = WISH[W_WAR];
        war_new((u8)i, 0, 0);
    } else {
        war_new(0, 1, 1);
    }
    STAGE(3);
    for (;;) {
        while (frames == last) {
        }
        last = frames;
        hand_do();
        seen = (u8)(frames - tick_at);
        if (seen >= TICK) {
            tick_at = seen > 3 * TICK ? frames : (u8)(tick_at + TICK);
            nox_tick();
            view_tick();
            hand_tick();
            mission();
            panel_words();
            tunes();
        } else if ((seen = hand_want ? hand_want : drift()) != 0 && (u8)(frames - scroll_at) >= 2) {
            scroll_at = frames;
            if (view_scroll(seen)) {
                panel_window();
            }
        } else {
            panel_mini();
        }
    }
}
