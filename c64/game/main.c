/* The C64 game: start, one war after another, and the loop. A tick of the rules is five pictures; what is left of them moves
 * the window and fills the small map. When a tick takes longer the war goes slower, the pointer and the music do not. */
#include "game.h"
#include "banks.h"
#include "panel.h"
#include "scenes.h"
#include "wish.h"
#include "mission.h"
#include "saved.h"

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
__attribute__((used)) Progress progress;
__attribute__((used)) SavedWar saved;
u8 save_status;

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
            if (nox_winner() == g_side[ME] && progress.won[g_side[ME]] <= war) {
                progress.won[g_side[ME]] = war + 1;
                save_progress();
            }
            radio(nox_winner() == g_side[ME] ? 1 : 2, 60);
        }
        return;
    }
    if (g_limit && !sec) {
        sec = 10;
        if (sec_left) {
            sec_left--;
        }
        panel_clock(sec_left);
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

static void mission_bank(u8 side)
{
    u8 i = (u8)(6 * side + war);
    if (war >= FREE_WAR) {                 /* a free war has no mission: no bank is named (the rules read none) */
        msn_bank = NOX_NONE;
        return;
    }
    msn_bank = (u8)(BANK_MISSIONS + (i >> 1));
    msn_at = i & 1 ? 0xA000 : 0x8000;
}

COLD static void new_game(u8 me, u8 other, u8 is_demo)
{
    u8 map = is_demo ? DEMO_MAP : (u8)(war - FREE_WAR), free = is_demo || war >= FREE_WAR;
    u8 i, x, y;
    u16 seed;
    tune(NOX_NONE);
    demo = all_seen = is_demo;
    mission_bank(me);
    for (i = 0; i < 4; i++) {              /* the map lies in the map's letters while the rules read it */
        cart_get(CHARSET + ((u16)i << 6), free ? BANK_MISC : msn_bank, (free ? 0xA800 + ((u16)map << 8) : msn_at) + ((u16)i << 6), 64);
    }
    seed = (u16)((frames << 8) | 0x5A);
    if (free) {
        nox_start(CHARSET, me, other, mod_wide(frames, NOX_SUN_LOOP), seed);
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
    say_text(4, 0, 8, 1, NO_TEXT);
    panel_fresh();
    panel_window();
    hand_tick();
    panel_words();
    if (!free) {
        goal_start();
        sec_left = g_limit + 1;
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

/* What ends a war needs nothing of it any more: it runs from the start's code too (cold() first), and so does the start. */
COLD2 static void film(u8 first, u8 second, u8 side)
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
    cold();
    film((u8)(SC_QUORUM_1 + 6 * side + nr), NOX_NONE, side);
}

COLD2 static void task_over(u8 side, u8 lost)
{
    u8 won = (u8)(SC_WIN_QUORUM + side);
    if (lost) {
        film(SC_DEFEAT, NOX_NONE, side);   /* and the same war again */
    }
    if (++war == 6) {
        film(won, (u8)(SC_END_QUORUM + side), NOX_NONE);
    }
    film(won, (u8)(SC_QUORUM_1 + 6 * side + war), side);
}

void war_over(void)
{
    u8 side = g_side[ME], lost = nox_winner() != side;
    if (war >= FREE_WAR) {
        war_new(0, 1, 1);
        return;
    }
    cold();
    task_over(side, lost);
}

extern u8 save_swap(u8 command);

__attribute__((noinline)) u8 save_io(u8 command)
{
    u8 r = save_swap(command);
    tick_at = scroll_at = frames;
    return r;
}

void save_progress(void)
{
    progress.lang = lang;
    progress.level = comp_level;
    if (save_io(SAVE_PROGRESS) != SAVE_OK) {
        save_message(SAVE_NO_CHIP);
    }
}

u8 war_save(void)
{
    u8 now = frames, r, old_side = saved.side, old_war = saved.war;
    say_text(1, 9, 31, 7, T_SAVING);
    while ((u8)(frames - now) < 2) {
    }
    saved.side = g_side[ME];
    saved.war = war;
    saved.x = vx;
    saved.y = vy;
    saved.sec = sec;
    saved.clock = sec_left;
    saved.radio_nr = radio_nr;
    saved.radio_time = radio_time;
    saved.mood = was_war;
    saved.wait = tune_wait;
    r = save_io(SAVE_WAR);
    if (r == SAVE_OK) {
        save_status = SAVE_OK;
    } else {
        saved.side = old_side;
        saved.war = old_war;
    }
    panel_fresh();
    return r;
}

COLD static void before_continue(void)
{
    view_start();
    hand_start();
    panel_side(saved.side);
}

/* Above the restored way fields; late() replaces it once it has returned. */
COLD2 static u8 resume_game(void)
{
    u8 r;
    before_continue();
    r = save_io(SAVE_LOAD);
    if (r != SAVE_OK) {
        return r;
    }
    REG(0xD011) = 0x0B;
    demo = all_seen = ended = 0;
    tips = 4;                              /* a war that goes on has had them */
    war = saved.war;
    mission_bank(saved.side);
    vx = saved.x;
    vy = saved.y;
    sec = saved.sec;
    sec_left = saved.clock;
    was_war = saved.mood;
    tune_wait = saved.wait;
    view_ground();
    view_all();
    view_night();
    panel_window();
    panel_fresh();
    say_text(4, 0, 8, 1, NO_TEXT);
    if (g_mission) {
        goal_start();
        if (g_limit) {
            panel_clock(sec_left);
        }
    }
    if (saved.radio_time && saved.war < FREE_WAR) {     /* a save of a free war may still say so: it has no words */
        radio(saved.radio_nr, saved.radio_time);
    }
    tune((u8)(TUNE_SIDES + 3 * saved.side + was_war));
    return r;
}

u8 war_continue(void)
{
    u8 r;
    say_text(1, 9, 31, 7, T_LOADING);
    cold();
    r = resume_game();
    if (r != SAVE_OK) {
        save_status = r;
        war_new(0, 1, 1);
        return r;
    }
    late();
    tick_at = scroll_at = frames;
    REG(0xD011) = 0x1B;
    __asm__ volatile(".globl resume_done\nresume_done:");
    return r;
}

/* Calm, battle and the end have tunes of their own; battle goes on for some seconds after the last shot at us. */
static void tunes(void)
{
    u8 i, war = 0, w = nox_winner();
    if (demo) {
        if (w != NOX_NONE) {
            u8 k = mod3_small(frames);
            war_new(k, (u8)(k == 2 ? 0 : k + 1), 1);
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

COLD2 static u8 has_records(void)
{
    u8 left, right;
    cart_get(&left, 48, 0x8000, 1);
    cart_get(&right, 56, 0x8000, 1);
    return left != 0xFF || right != 0xFF;
}

COLD2 static void first_start(void)
{
    u16 i;
    for (i = 0; i < 0x400; i++) {          /* what the music and the interrupt keep */
        ((u8 *)0x0400)[i] = 0;
    }
    REG(0xDC03) = 0;
    REG(0xDD02) |= 3;
    REG(0xDD00) &= 0xFC;                   /* the VIC sees $C000 to $FFFF */
    REG(0xD016) = 0x18;
    REG(0xD018) = 0x12;
    REG(0xD020) = 0;
    REG(0xD022) = 0;
    hand_x = 80;
    hand_y = 80;
    panel_start();
    STAGE(2);
    irq_start();
    progress.lang = WISH[W_LANG] != 0;
    if (has_records()) {
        save_status = save_io(SAVE_LOOK);
    }
    lang = progress.lang;
    comp_level = progress.level;
}

int main(void)
{
    u8 i, last = 0, seen;
    STAGE(1);
    REG(0x01) = 0x35;
    REG(0xD011) = 0x0B;
    REG(0xD01A) = 0;
    cold();
    first_start();
    i = WISH[W_SIDE];
    if (i < 3) {
        war = WISH[W_WAR];
        war_new(i, 0, 0);
    } else {
        war_new(0, 1, 1);
    }
    if (save_status >= SAVE_BAD) {
        save_message(save_status);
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
            __asm__ volatile(".globl tick_done\ntick_done:\n nop");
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
