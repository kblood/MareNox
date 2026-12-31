/* The PC game: main, the title menu, the campaign (briefing, war, win or lose), free war, watch, the war's clock and its
 * end. The rules are the core's; the hand, view, sound and story are the other parts'. C89, whole numbers, no allocation.
 * Ten ticks a second by plat_ms whatever the picture rate; the war speed (1, 2, 4) is hand's `speed`. Progress and settings
 * go to MARENOX.SAV beside the data (plat_file): delete it for a clean run of a script. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "pc.h"
#include "../core/missions.h"             /* nox_msn_rules, nox_msn_map, nox_msn_words: made by core/missions.py */
#include "../core/mission.h"              /* the NOX_MC_* conditions of a mission (the rules bytes) */
#include "../core/maps/maps.h"            /* map_open .. map_poor: the eight free maps */
#include "../net/net.h"                   /* the engine of a war (docs/MULTIPLAYER.md): alone here, with one seat and lead 0 */
#ifdef PC_MEET
#include "meet.h"                       /* a war for two over the wire (Windows, Linux; the head program for now) */
#endif

#ifndef PC_NET_SUMS
#define PC_NET_SUMS 10                    /* steps between two checksums: 10 here, 50 on DOS (dos/build.py) */
#endif


/* ---- the menu's colours: 208..215 (the menu's own range of pc.h), set by main ---- */
#define MN_BACK 208
#define MN_LINE 209
#define MN_TEXT 210
#define MN_HI 211
#define MN_DIM 212
#define MN_TITLE 213
#define MN_WHITE 214
#define MN_OK 215

#define G_SAVE "MARENOX.SAV"
#define G_TICK 100                        /* the clock: 100 units make a tick; a unit is a speed step of a millisecond */
#define G_LAG 300                         /* most units kept when a picture took too long */
#define G_END_MS 3000                     /* the words of the end show this long before the end screen */
#define G_BATTLE 120                      /* ticks without a shot before the calm tune comes back (12 s) */
#define G_ROW 16
#define G_TOP 46
#define G_AUTO_MS 120000                  /* the war saves by itself this often (2 minutes), and when it is closed */

enum { WAR_NONE, WAR_WON, WAR_LOST, WAR_QUIT, WAR_AGAIN };    /* WAR_NONE: a save could not be loaded, so no war was played; WAR_AGAIN: Try again */

typedef struct {
    int idx;                              /* mission number in the tables, -1 for a free war */
    int side;                             /* our side */
    int map;                              /* the free war's map, 0 .. 7 */
    int battle, wait, made, lost;         /* the tune, its countdown, our made and lost things */
    int me;                               /* our slot: 0, or 1 in a free war begun with game_me */
} Fight;

static u8 back[SCR_W * SCR_H];            /* the picture behind the menus */
static u32 war_ticks;                     /* the war's game time in ticks: nox_tick's count, 32 bits (the core's own wraps at 109 minutes) */
static int free_me;                       /* tests: the slot of the player in the free war begun next (game_me); missions are always 0 */
static int won[3][6];                     /* the campaign: missions won, by side and number - 1 */
static int intro_seen, volume = 5;
static int war_level = 0;                  /* the free war's computer: 0 easy (the first choice), 1 normal, 2 hard; kept in MARENOX.SAV */
static int advice_opt = 1, free_done;     /* the advice line of a first free war (on by default); a free war has been played to its end */
static int menu_dir;                      /* left or right pressed on the row that was picked: -1, 1 */
static int m_py = 12, m_top = G_TOP, m_row = G_ROW, m_logo;   /* the menu's box, its first row, the row height; the title has the logo */

static const u8 MENU_RGB[8 * 3] = {
    0x0b, 0x0f, 0x14,  0xc9, 0xa2, 0x4a,  0xd8, 0xe6, 0xf0,  0x1f, 0x5f, 0x73,
    0x5a, 0x66, 0x70,  0xff, 0xc6, 0x48,  0xff, 0xff, 0xff,  0x5c, 0xc4, 0x5a
};
static const u8 *const MAPS[8] = {map_open, map_crater, map_strait, map_islands, map_rims, map_plain, map_boulders, map_poor};
static const char *const SIDE_KEY[3] = {"quorum", "mandate", "remnant"};
static const u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

/* ---- the platform's sound is locked while snd.c changes its state (pc.h) ---- */
static void tune_now(const char *name)
{
    plat_sound(0);
    snd_tune(name);
    plat_sound(1);
}

static void effect(int sfx, int near)
{
    plat_sound(0);
    snd_effect(sfx, near);
    plat_sound(1);
}

static const char *side_tune(int side, const char *kind)
{
    static char name[24];
    sprintf(name, "%s-%s", SIDE_KEY[side], kind);
    return name;
}

static const char *sname(int side) { return word(W_SIDE_QUORUM + side); }

/* the words of a mission's number a in our language: the table holds English, Danish pairs; 0 when there are none */
static const char *say_of(int idx, int a)
{
    const char *const *w;
    int i, k = 2 * a + lang;
    if (idx < 0 || !nox_msn_words[idx]) return 0;
    w = nox_msn_words[idx];
    for (i = 0; w[i]; i++) if (i == k) return w[i];
    return 0;
}

static int mission_made(int idx) { return nox_msn_rules[idx] != 0; }

/* ---- progress and settings: a short text file beside the data ---- */
static void save_game(void)
{
    FILE *f = fopen(plat_save_file(G_SAVE), "w");
    int s, k;
    if (!f) return;
    fprintf(f, "lang %d\nvol %d\nintro %d\nadvice %d\nfreedone %d\nlevel %d\nfull %d\n", lang, volume, intro_seen, advice_opt, free_done, war_level, plat_is_full());
    for (s = 0; s < 3; s++) for (k = 0; k < 6; k++) if (won[s][k]) fprintf(f, "won %d %d\n", s, k);
    fclose(f);
}

static void load_game(void)
{
    FILE *f = fopen(plat_save_file(G_SAVE), "r");
    char w[16];
    int v, s, k;
    if (!f) return;
    while (fscanf(f, "%15s", w) == 1) {
        if (!strcmp(w, "lang") && fscanf(f, "%d", &v) == 1) lang = v ? 1 : 0;
        else if (!strcmp(w, "vol") && fscanf(f, "%d", &v) == 1) volume = v < 0 ? 0 : v > 8 ? 8 : v;
        else if (!strcmp(w, "intro") && fscanf(f, "%d", &v) == 1) intro_seen = v != 0;
        else if (!strcmp(w, "advice") && fscanf(f, "%d", &v) == 1) advice_opt = v != 0;
        else if (!strcmp(w, "freedone") && fscanf(f, "%d", &v) == 1) free_done = v != 0;
        else if (!strcmp(w, "level") && fscanf(f, "%d", &v) == 1) war_level = v < 0 ? 0 : v > 2 ? 2 : v;
        else if (!strcmp(w, "full") && fscanf(f, "%d", &v) == 1) plat_full(v != 0);   /* the window as it was left */
        else if (!strcmp(w, "won") && fscanf(f, "%d %d", &s, &k) == 2) {
            if (s >= 0 && s < 3 && k >= 0 && k < 6) won[s][k] = 1;
        }
        else break;
    }
    fclose(f);
}

static void set_volume(int v)
{
    volume = v < 0 ? 0 : v > 8 ? 8 : v;
    plat_sound(0);
    vol_tune = vol_effect = volume;
    plat_sound(1);
}

/* ---- keys and the pointer ---- */
static int has(int key)                   /* 1 when this key was pressed in the picture (it stays there) */
{
    int i;
    for (i = 0; i < in.n_hit; i++) if (in.hit[i] == key) return 1;
    return 0;
}

static int take(int key)                  /* removes this key from the picture's keys: 1 when it was there */
{
    int i;
    for (i = 0; i < in.n_hit; i++) {
        if (in.hit[i] == key) {
            for (; i + 1 < in.n_hit; i++) in.hit[i] = in.hit[i + 1];
            in.n_hit--;
            return 1;
        }
    }
    return 0;
}

static void cursor(void)
{
    box(in.x - 3, in.y, 7, 1, MN_WHITE);
    box(in.x, in.y - 3, 1, 7, MN_WHITE);
}

static int step(int at, int dir, const u8 *ok, int n)   /* the next row that may be picked, -1 when none may */
{
    int i;
    for (i = 1; i <= n; i++) {
        int r = ((at + dir * i) % n + n) % n;
        if (ok[r] == 1) return r;
    }
    return -1;
}

/* A menu: rows of text (tails at the right when given), the picked row or -1 for Esc and a right click.
 * ok per row: 1 may be picked, 0 is locked (dim), 2 is information (plain text, never picked).
 * Left and right on a row return it with menu_dir -1 or 1. The backdrop is `back`.
 * menu_notes (set by the side screen only): a note under a row, wrapped into lines of the box, MN_NOTE dots a line. */
#define MN_NOTE 9                         /* a line of a note: 9 dots, the font is 7 high */
#define MN_NOTE_MAX 3                     /* lines at most under a row */
#define MN_NOTE_LEN 64
#define MN_ROWS 12                        /* rows of a menu at most (the title has 10) */
static const char *const *menu_notes;     /* per row: the note's text or 0 */
static char note_txt[MN_ROWS][MN_NOTE_MAX][MN_NOTE_LEN];
static int note_n[MN_ROWS];               /* the lines of each row's note */

/* the note of a row, wrapped into lines no wider than width dots; the words stay whole */
static void note_wrap(int r, const char *s, int width)
{
    char line[MN_NOTE_LEN], cand[MN_NOTE_LEN], w[MN_NOTE_LEN];
    const char *p = s;
    int n = 0, k;
    line[0] = 0;
    note_n[r] = 0;
    while (*p) {
        k = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && k < MN_NOTE_LEN - 1) w[k++] = *p++;
        w[k] = 0;
        if (!k) break;
        if (line[0]) sprintf(cand, "%s %s", line, w);
        else sprintf(cand, "%s", w);
        if (line[0] && txt_w(cand) > width) {
            if (n < MN_NOTE_MAX) sprintf(note_txt[r][n++], "%s", line);
            sprintf(line, "%s", w);
        } else {
            sprintf(line, "%s", cand);
        }
    }
    if (line[0] && n < MN_NOTE_MAX) sprintf(note_txt[r][n++], "%s", line);
    note_n[r] = n;
}

static int (*menu_idle)(void);            /* the Together pages: runs each picture; a value other than 0 ends the menu with it */
static void (*menu_paint)(void);          /* the Together pages: draws over the rows (the room's big code) */
static int menu_x0, menu_y0, menu_w;      /* the box of the menu on the screen */

static int menu(const char *head, const char *const *rows, const char *const *tails, const u8 *ok, int n, int at, int w)
{
    int px = (SCR_W - w) / 2, py = m_py, top = m_top, row = m_row, toff = row == G_ROW ? 3 : 0;
    int mark_dy = row == G_ROW ? 0 : -1;         /* the marker bar: G_ROW rows keep 2 dots free under it; the title's 9-dot rows (7-dot text) get 1 dot above and below */
    int ys[MN_ROWS + 1], hi = at, i, k, r, ph;
    menu_dir = 0;
    menu_x0 = px, menu_y0 = top, menu_w = w;
    ys[0] = top;
    for (i = 0; i < n; i++) {
        if (menu_notes && menu_notes[i]) note_wrap(i, menu_notes[i], w - 24);
        ys[i + 1] = ys[i] + (menu_notes && menu_notes[i] ? row + MN_NOTE * note_n[i] : row);
    }
    ph = ys[n] - py + 8;
    if (hi < 0 || hi >= n || ok[hi] != 1) hi = step(0, 1, ok, n);
    for (;;) {
        memcpy(scr, back, sizeof back);
        if (m_logo) view_logo(32, 10);
        box(px, py, w, ph, MN_BACK);
        frame(px, py, w, ph, MN_LINE);
        if (head && head[0]) txt(px + (w - txt_w(head)) / 2, py + 6, head, MN_TITLE);
        for (i = 0; i < n; i++) {
            int y = ys[i], on = i == hi && ok[i] == 1;
            if (on) box(px + 6, y + mark_dy, w - 12, row == G_ROW ? ys[i + 1] - y - 2 : ys[i + 1] - y, MN_HI);
            txt(px + 12, y + toff, rows[i], ok[i] == 0 ? MN_DIM : on ? MN_WHITE : MN_TEXT);
            if (tails && tails[i]) txt(px + w - 12 - txt_w(tails[i]), y + toff, tails[i], ok[i] == 0 ? MN_DIM : MN_LINE);
            if (menu_notes && menu_notes[i])
                for (k = 0; k < note_n[i]; k++) txt(px + 12, y + row - 4 + MN_NOTE * k, note_txt[i][k], ok[i] == 0 ? MN_DIM : MN_TEXT);
        }
        if (menu_paint) menu_paint();
        cursor();
        plat_frame();
        if (in.quit) return -1;
        for (k = 0; k < in.n_hit; k++) {
            int key = in.hit[k];
            if (key == K_UP || key == K_DOWN) {
                r = step(hi < 0 ? 0 : hi, key == K_UP ? -1 : 1, ok, n);
                if (r >= 0) hi = r;
            } else if (key == K_ENTER || key == K_SPACE) {
                if (hi >= 0 && ok[hi] == 1) return hi;
            } else if (key == K_ESC) {
                return -1;
            } else if ((key == K_LEFT || key == K_RIGHT) && hi >= 0 && ok[hi] == 1) {
                menu_dir = key == K_LEFT ? -1 : 1;
                return hi;
            }
        }
        if (in.x >= px && in.x < px + w && in.y >= top && in.y < ys[n]) {
            for (r = 0; r < n - 1 && in.y >= ys[r + 1]; r++) ;
            if (ok[r] == 1) {
                hi = r;
                if (in.left_hit) return r;
            }
        }
        if (in.right_hit) return -1;
        if (menu_idle) {                 /* after the player's click and keys: a page that is built again now must not lose them */
            int got = menu_idle();
            if (got) return got;
        }
    }
}

/* the title picture behind the menus: the intro's first picture as the story draws it */
static void backdrop(void)
{
    if (story_backdrop("intro", lang, 0, 2400)) box(0, 0, SCR_W, SCR_H, MN_BACK);
    memcpy(back, scr, sizeof back);
}

/* ---- the picture and the words of a story ---- */
static void story(const char *name)
{
    tune_now(0);
    story_play(name);
}

/* ---- the war ---- */
static int mine(int code)                 /* a unit or building of our slot (the core's codes; NOX_BLD for buildings) */
{
    if (code == NOX_NONE) return 0;
    if (code & NOX_BLD) {
        int k = code & 0x7F;
        return k < NOX_BLDS && NOX_BSLOT(k) == (int)me;
    }
    return code < NOX_UNITS && NOX_USLOT(code) == (int)me;
}

/* ---- saved games in a war and on the title (saves.c keeps the files) ---- */

static void save_step(Fight *f);

/* the war as it stands, into a place (SAVE_AUTO: the one the game writes by itself). 1 when it is written. */
static int save_war(Fight *f, int place)
{
    SaveInfo si;
    save_step(f);                       /* a click just before the save is in it: one step first while orders wait */
    memset(&si, 0, sizeof si);
    si.kind = f->idx >= 0;
    si.idx = f->idx >= 0 ? f->idx : 0;
    si.side = f->side;
    si.map = f->map;
    si.level = war_level;
    si.speed = speed;
    si.cam_x = cam_x;
    si.cam_y = cam_y;
    si.me = f->me;
    si.made = f->made;
    si.lost = f->lost;
    si.ticks = war_ticks;
    si.say_n = hand_say_get(si.say, SAVE_SAY);
    return save_write(place, &si, si.kind ? nox_msn_rules[si.idx] : 0) == 0;
}

/* a save's war into f and the core, after save_info has checked it. 1 when it is loaded; 0 when it is refused (a box says so). */
static int load_place(int place, Fight *f, SaveInfo *ld)
{
    const char *rows[1];
    u8 ok[1] = {1};
    int bad = save_info(place, ld);
    if (!bad && ld->kind && (ld->idx >= SAVE_MISSIONS || !mission_made(ld->idx))) bad = SAVE_BAD;
    if (!bad) {
        ld->say[ld->say_n] = 0;
        if (save_load(place, ld, ld->kind ? nox_msn_rules[ld->idx] : 0)) bad = SAVE_BAD;
    }
    if (!bad) {
        f->idx = ld->kind ? ld->idx : -1;
        f->side = ld->side;
        f->map = ld->map;
        f->me = ld->me;
        f->made = ld->made;
        f->lost = ld->lost;
        war_ticks = ld->ticks;
        war_level = ld->level;
        return 1;
    }
    rows[0] = word(W_M_BACK);
    menu(word(W_SAVE_BAD), rows, 0, ok, 1, 0, 300);
    return 0;
}

/* ---- the war through net/ (docs/MULTIPLAYER.md): one engine with one seat and lead 0. The core is still written by the
 * callbacks alone: the orders go through link_do, the steps through nox_tick, the sums through nox_checksum32. ---- */
static struct net g_net;
static void wc_start(void *who, const struct net_start *s) { (void)who; (void)s; }
static nox_u8 wc_order(void *who, nox_u8 slot, const struct link_order *o) { (void)who; return link_do(slot, o); }
static void wc_tick(void *who) { (void)who; nox_tick(); }
static net_u32 wc_sum(void *who) { (void)who; return (net_u32)nox_checksum32(); }
static nox_u8 wc_over(void *who) { (void)who; return nox_winner() != NOX_NONE; }
static void wc_lost(void *who, nox_u8 slot) { (void)who; nox_end(slot); }
static void wc_computer(void *who, nox_u8 slot, nox_u8 level) { (void)who; nox_level(slot, level); nox_computer(slot); }
static void wc_send(void *who, const nox_u8 *m, nox_u16 n) { (void)who; (void)m; (void)n; }     /* alone: nothing goes to a relay */
static void wc_keep(void *who, const nox_u8 *r, nox_u16 n) { (void)who; (void)r; (void)n; }     /* alone: no journal yet */
static void wc_tell(void *who, nox_u8 news, nox_u8 seat, nox_u16 value) { (void)who; (void)news; (void)seat; (void)value; }
static void wc_done(void *who, nox_u8 seat, const struct link_order *o, nox_u8 answer) { (void)who; hand_order_done(seat, o, answer); }
static struct net_war g_war = {wc_start, wc_order, wc_tick, wc_sum, wc_over, wc_lost, wc_computer, wc_send, wc_keep, wc_tell, wc_done};

#ifdef PC_MEET
/* a war for two: the same core calls; the start comes from the relay's message (the same way web/glue.c starts it), and the sends, the
 * journal and the news go to meet.c (the line). */
static nox_u8 tog_me_slot, tog_bad;
static nox_u8 tog_slot_of[2], tog_level;      /* the slots of both seats and the computer's level, from the relay's start */
static int tog_shared;                        /* the shared side: both seats on one side, so the chosen units of the other are shown */
static nox_u8 tw_chosen[2][LINK_MASK];        /* the chosen units of each seat as they last came (LINK_CHOSEN) */
static u32 tw_chosen_at;
static nox_u8 tw_chosen_sent[LINK_MASK];
/* the war together's screen (docs/MULTIPLAYER.md, step 3): the looks of both seats, the choices after a long wait, the war menu, the end */
#define TW_WAIT_MS 1000u           /* the wait line shows after this long standing still */
#define TW_ASK_MS 10000u           /* then the three choices: go on waiting, the computer takes over, leave */
#define TW_LOOKS 8
#define TW_LOOK_MS 4000u           /* a look stays on the map this long */
static void together_ran(void);
static int tw_looks_n;
static nox_u8 tw_look_x[TW_LOOKS], tw_look_y[TW_LOOKS];
static u32 tw_look_at[TW_LOOKS];
static int tw_look_armed;          /* L was pressed: the next click on the map is a look */
static int tw_draw_of[2];          /* the draw offers of the two seats (1: offered and not taken back) */
static int tw_gave_me, tw_gave_other;
static int tw_closing, tw_computer_sent, tw_asked, tw_box;
static u32 tw_again_at;            /* the computer's ask is not made again before this time */
/* a look of either seat: kept for TW_LOOK_MS, the oldest goes when the list is full */
static void tw_look_add(nox_u8 x, nox_u8 y, u32 now)
{
    int k;
    if (tw_looks_n == TW_LOOKS) {
        for (k = 1; k < TW_LOOKS; k++) tw_look_x[k - 1] = tw_look_x[k], tw_look_y[k - 1] = tw_look_y[k], tw_look_at[k - 1] = tw_look_at[k];
        tw_looks_n--;
    }
    tw_look_x[tw_looks_n] = x, tw_look_y[tw_looks_n] = y, tw_look_at[tw_looks_n] = now;
    tw_looks_n++;
}
/* the war's orders as they are carried out (every seat): a look is shown to both; the rest goes to hand as before */
static void wc_done_together(void *who, nox_u8 seat, const struct link_order *o, nox_u8 answer)
{
    (void)who;
    if (o->code == LINK_CHOSEN && answer != LINK_NO) memcpy(tw_chosen[seat ? 1 : 0], o->mask, LINK_MASK);
    if (o->code == LINK_LOOK && answer != LINK_NO) {
        tw_look_add(o->x, o->y, plat_ms());
        printf("LOOK %d %d\n", (int)o->x, (int)o->y);     /* the head's test reads the looks of both seats */
        fflush(stdout);
    }
    hand_order_done(seat, o, answer);
}
static void wc_start_together(void *who, const struct net_start *s)
{
    static const nox_u8 main_of[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
    nox_u8 code;
    (void)who;
    if ((s->war != NET_WAR_DUEL && s->war != NET_WAR_SHARED) || s->map > 7 || s->side[0] > 2 || s->side[1] > 2) {
        tog_bad = 1;
        return;
    }
    code = nox_start(MAPS[s->map], s->side[0], s->side[1], s->front, s->seed);
    if (code) {
        tog_bad = 1;
        return;
    }
    /* as the alone war does: slot 0 in the north-west at 3, 3; slot 1 in the south-east at 26, 27 */
    nox_put_bld(main_of[s->side[0]], 3, 3);
    nox_put_bld(main_of[s->side[1]], 26, 27);
    if (s->war == NET_WAR_SHARED) {       /* two seats against the computer on slot 1 (as web/glue.c starts it) */
        nox_level(1, s->level);
        nox_computer(1);
    }
    tog_slot_of[0] = s->slot[0], tog_slot_of[1] = s->slot[1], tog_level = s->level;
    tog_shared = s->war == NET_WAR_SHARED;
    tog_me_slot = s->slot[net_me(&g_net)];
    me = tog_me_slot;
}
static const struct net_war g_war_tog = {wc_start_together, wc_order, wc_tick, wc_sum, wc_over, wc_lost, wc_computer, meet_send, meet_keep,
                                         meet_tell, wc_done_together};
#endif

/* the orders of hand.c go to the engine (pc.h): 1 when taken into the next bundle */
static long g_n_orders, g_n_shots, g_n_deaths;   /* counts for the tests (game_counts): orders taken, shots and deaths in the war */
nox_u8 game_order(const struct link_order *o)
{
    nox_u8 r = net_order(&g_net, o);
    if (r) g_n_orders++;
    return r;
}
void game_counts(long *orders, long *shots, long *deaths)
{
    *orders = g_n_orders, *shots = g_n_shots, *deaths = g_n_deaths;
}
/* tests: the orders wait this many steps before the core carries them out (alone the lead is 0 and nothing lowers it) */
void game_lead(int n) { g_net.lead = (nox_u8)n; }
/* tests: the player's slot in the free war begun next (1: our side is slot 1, the computer has slot 0); a mission is always slot 0 */
void game_me(int slot) { free_me = slot ? 1 : 0; }

/* the war has been started or loaded by the core: the engine begins it at step 0, after the core is set up. kind: NET_WAR_... */
static void war_net(int idx, int map)
{
    struct net_start s;
    s.flags = 0;
    s.seed = 0;
    s.draw = 0;
    s.pace = 10;
    s.war = (nox_u8)(idx >= 0 ? NET_WAR_MISSION_ALONE : NET_WAR_ALONE);
    s.map = (nox_u8)(idx >= 0 ? idx : map);
    s.side[0] = g_side[0];
    s.side[1] = g_side[1];
    s.slot[0] = me;                       /* our seat is our slot; the computer has the other one */
    s.slot[1] = NET_NOBODY;
    s.level = (nox_u8)war_level;
    s.front = g_front;
    s.sums = PC_NET_SUMS;
    s.bits = 0;
    net_alone(&g_net, &g_war, 0, &s);
}

/* the speed, camera and words a save brought back (after war_begin, which resets them) */
static void apply_loaded(const SaveInfo *ld)
{
    speed = ld->speed;
    cam_x = ld->cam_x;
    cam_y = ld->cam_y;
    hand_say_set(ld->say);
}

/* The places of a mission's win line (the way out, the goal) and of its lose line (the way lost): the conditions that name a
 * place are at (2 tiles round it), free and stand (b tiles round it). Read from the rules bytes here until the core gives them:
 * a condition is 6 bytes, the list ends with 0, and its offset is in the head (16 for the win, 17 for the lose). */
static int places_read(int idx, int list, u8 *x, u8 *y, u8 *r)
{
    const nox_u8 *c;
    int n = 0;
    if (idx >= 0 && idx < 18) {
        for (c = nox_msn_rules[idx] + nox_msn_rules[idx][list]; *c && n < 8; c += 6) {
            if (c[0] != NOX_MC_AT && c[0] != NOX_MC_FREE && c[0] != NOX_MC_STAND) continue;
            x[n] = c[3], y[n] = c[4], r[n] = c[0] == NOX_MC_AT ? 2 : c[2];
            n++;
        }
    }
    return n;
}
static void mission_places(int idx)
{
    u8 x[8], y[8], r[8], lx[8], ly[8], lr[8];
    int n = places_read(idx, 16, x, y, r), m = places_read(idx, 17, lx, ly, lr);
    view_goals(n, x, y, r);
    view_loses(m, lx, ly, lr);
}

/* the view and the hand for a war that begins or goes on from a save */
static void war_begin(const Fight *f, int watch)
{
    me = (u8)f->me;
    view_start();
    hand_start();
    hand_advice(f->idx < 0 && !watch && !free_done && advice_opt);
    hand_goal(f->idx >= 0 && nox_msn_goal[f->idx] ? nox_msn_goal[f->idx][lang] : 0);
    /* a goal to hold: the clock says "hold out". Byte 9 of the rules is the looks of the hold, and 1 for a mission with none (core/missions.py) */
    hand_hold(f->idx >= 0 && f->idx < 18 && nox_msn_rules[f->idx][9] > 1);
    mission_places(f->idx);
}

/* the places in a list: a row per place with its side, mission or free war, game time and date. Loading lists the auto place too.
 * Returns the place picked, or -1 for Back and Esc. */
static int place_menu(const char *head, int loading)
{
    static char text[SAVE_PLACES][48], tail[SAVE_PLACES][32];
    const char *rows[SAVE_PLACES + 1], *tails[SAVE_PLACES + 1];
    u8 ok[SAVE_PLACES + 1];
    SaveInfo si;
    int p, n = loading ? SAVE_PLACES : SAVE_AUTO, r, code;
    for (p = 0; p < n; p++) {
        const char *label = p == SAVE_AUTO ? word(W_SAVE_AUTO) : NULL;
        char num[4];
        if (!label) {
            sprintf(num, "%d", p + 1);
            label = num;
        }
        code = save_info(p, &si);
        if (code) {
            sprintf(text[p], "%-4s  %s", label, word(code == SAVE_BAD ? W_SAVE_BROKEN : W_SAVE_EMPTY));
            tails[p] = "";
            ok[p] = (u8)(loading && code == SAVE_NONE ? 0 : 1);   /* a damaged place can be picked: load_place then says why it is not loaded */
        } else {
            char what[32];
            time_t t = (time_t)si.when;
            struct tm *tm = localtime(&t);
            char date[16];
            if (si.kind) sprintf(what, word(W_SAVE_MISSION), si.idx + 1);
            else sprintf(what, "%s", word(W_SAVE_FREE));
            sprintf(text[p], "%-4s  %s %s", label, sname(si.side), what);   /* the label is four wide: the names line up */
            if (tm && strftime(date, sizeof date, "%d.%m.%y", tm)) sprintf(tail[p], "%u:%02u  %s", (unsigned)(si.ticks / 600), (unsigned)(si.ticks / 10 % 60), date);
            else sprintf(tail[p], "%u:%02u", (unsigned)(si.ticks / 600), (unsigned)(si.ticks / 10 % 60));
            tails[p] = tail[p];
            ok[p] = 1;
        }
        rows[p] = text[p];
    }
    rows[n] = word(W_M_BACK);
    tails[n] = 0;
    ok[n] = 1;
    r = menu(head, rows, tails, ok, n + 1, 0, 300);
    if (r < 0 || r == n) return -1;
    return r;
}

/* the menu of the war (Esc): 0 go on, 1 the task, 2 give up, 3 save, 4 load, 5 leave the war (a watch has neither save, load nor leave) */
static int war_menu(int idx, int watch)
{
    const char *rows[6];
    u8 ok[6];
    int n = 0, task = -1, save = -1, load = -1, leave = -1, give, r, i;
    rows[n++] = word(W_M_GO_ON);
    if (idx >= 0) { task = n; rows[n++] = word(W_M_TASK); }
    if (!watch) {
        save = n; rows[n++] = word(W_M_SAVE);
        load = n; rows[n++] = word(W_M_LOAD);
        leave = n; rows[n++] = word(W_M_LEAVE);
    }
    give = n;
    rows[n++] = word(W_M_GIVE_UP);
    for (i = 0; i < n; i++) ok[i] = 1;
    r = menu(word(W_M_MENU), rows, 0, ok, n, 0, 160);
    if (r == give) return 2;
    if (task >= 0 && r == task) return 1;
    if (save >= 0 && r == save) return 3;
    if (load >= 0 && r == load) return 4;
    if (leave >= 0 && r == leave) return 5;
    return 0;
}

/* The question before a war is left (the window's close, or the war menu's Leave the war): 0 save and leave, 1 leave without
 * saving, 2 go on. Esc is Go on; the highlighted row is Go on at first, so a single Enter does not leave. The backdrop is in back.
 * The box does not look at in.quit: when the window is closed, the picture of the box is the one --shot takes at exit. */
#define LB_W 136
#define LB_ROWS 3
static int leave_box(void)
{
    const char *rows[LB_ROWS];
    const char *head = word(W_LEAVE_HEAD);
    int px = (SCR_W - LB_W) / 2, py = 62, ph = 24 + 16 * LB_ROWS, hi = 2, i, k, r;
    rows[0] = word(W_LEAVE_SAVE), rows[1] = word(W_LEAVE_LEAVE), rows[2] = word(W_M_GO_ON);
    for (;;) {
        memcpy(scr, back, sizeof back);
        box(px, py, LB_W, ph, MN_BACK);
        frame(px, py, LB_W, ph, MN_LINE);
        txt(px + (LB_W - txt_w(head)) / 2, py + 6, head, MN_TITLE);
        for (i = 0; i < LB_ROWS; i++) {
            int y = py + 20 + 16 * i, on = i == hi;
            if (on) box(px + 6, y, LB_W - 12, 14, MN_HI);
            txt(px + 12, y + 3, rows[i], on ? MN_WHITE : MN_TEXT);
        }
        cursor();
        plat_frame();
        for (k = 0; k < in.n_hit; k++) {
            int key = in.hit[k];
            if (key == K_UP && hi > 0) hi--;
            else if (key == K_DOWN && hi < LB_ROWS - 1) hi++;
            else if (key == K_ENTER || key == K_SPACE) return hi;
            else if (key == K_ESC) return 2;
        }
        if (in.left_hit && in.x >= px && in.x < px + LB_W && in.y >= py + 20 && in.y < py + 20 + 16 * LB_ROWS) {
            r = (in.y - (py + 20)) / 16;
            return r;
        }
    }
}

/* Which of our unit numbers live, for the counts of the end screen: a death's event names the kind, not whose it was, so
 * after a tick with a death the numbers are looked through. A unit that comes up from under is one that lives already. */
static u8 ours[NOX_UPS];                   /* the live ones of our slot: ours[k] is unit me * NOX_UPS + k */

static void ours_begin(void)
{
    int u, lo = (int)me * NOX_UPS;
    for (u = 0; u < NOX_UPS; u++) ours[u] = u_kind[lo + u] != NOX_NONE;
}

static int ours_gone(void)
{
    int u, n = 0, lo = (int)me * NOX_UPS;
    for (u = 0; u < NOX_UPS; u++) {
        if (ours[u] && u_kind[lo + u] == NOX_NONE) ours[u] = 0, n++;
    }
    return n;
}

/* what the core's events of the last tick mean for the player: words, sounds, the tune, our counts */
static void after_tick(Fight *f)
{
    int i, a, b, c, k, shot = 0, died = 0;
    const char *s;
    for (i = 0; i < g_nev && i < NOX_EVENTS; i++) {
        a = g_ev[i][1];
        b = g_ev[i][2];
        c = g_ev[i][3];
        switch (g_ev[i][0]) {
        case NOX_EV_SAY:
            s = say_of(f->idx, a);
            if (s) hand_say(s);
            break;
        case NOX_EV_SHOT:
            g_n_shots++;
            if (mine(a) || mine(b)) shot = 1;
            if (a & NOX_BLD) {
                if ((a & 0x7F) < NOX_BLDS && b_kind[a & 0x7F] != NOX_NONE) effect(SFX_SHOT0 + 18, view_near(b_x[a & 0x7F], b_y[a & 0x7F]));
            } else if (a < NOX_UNITS && u_kind[a] != NOX_NONE) {
                effect(SFX_SHOT0 + u_kind[a], view_near(u_x[a], u_y[a]));
            }
            break;
        case NOX_EV_DIE:
            g_n_deaths++;
            died = 1;
            effect(a & NOX_BLD ? SFX_BIGBOOM : SFX_BOOM, view_near(b, c));
            break;
        case NOX_EV_BORN:
            /* a new unit that takes the number of one that died in this tick (ours_gone runs after the loop): that one is lost */
            k = a - (int)me * NOX_UPS;                          /* the index in ours[]: not ours when outside 0 .. NOX_UPS - 1 */
            if (k >= 0 && k < NOX_UPS && !view_came_up(a) && ours[k]) ours[k] = 0, f->lost++;
            if (k >= 0 && k < NOX_UPS && !ours[k]) ours[k] = 1, f->made++;      /* up from under is not a new unit */
            break;
        case NOX_EV_BLOW:                                    /* a blow on a boulder: a dull knock, quieter when far */
            effect(SFX_HIT, view_near(b, c) / 2);
            break;
        case NOX_EV_MINE:
            effect(SFX_BOOM, view_near(b, c));
            break;
        case NOX_EV_BLD:
            if (a < NOX_BLDS && NOX_BSLOT(a) == (int)me && b_left[a] == 0) effect(SFX_DONE, view_near(b, c));
            break;
        case NOX_EV_BIG:
            effect(SFX_BIGBOOM, view_near(b, c));
            break;
        default:
            break;
        }
    }
    if (died) f->lost += ours_gone();
    if (shot) {
        f->wait = G_BATTLE;
        if (!f->battle) {
            f->battle = 1;
            tune_now(side_tune(f->side, "battle"));
        }
    } else if (f->battle && f->wait > 0 && --f->wait == 0) {
        f->battle = 0;
        tune_now(side_tune(f->side, "calm"));
    }
}

/* one step of the engine has run and the game goes on: the clock, the view's events, the hand, the rules of the words.
 * 1 when the war has a winner now (res and end_at are set then); the loop and the save step both use it */
static int war_tick(Fight *f, int idx, u32 now, int *res, u32 *end_at)
{
    int k;
    war_ticks++;
    view_events();
    hand_tick();
    after_tick(f);
    k = nox_winner();
    if (k == NOX_NONE) return 0;
    *res = k == g_side[me] ? WAR_WON : WAR_LOST;
    *end_at = now + G_END_MS;
    if (idx >= 0) hand_say(say_of(idx, *res == WAR_WON ? 1 : 2));
    return 1;
}

/* a save while orders wait: one engine step runs first, so that a click just before the save is in the saved war. A war that
 * has a winner is not stepped (the loop ends it). The tick's result is left to the loop, which looks at the winner again. */
static void save_step(Fight *f)
{
    u32 now = plat_ms(), end_at = 0;
    int res = 0;
    if (!hand_waiting() || nox_winner() != NOX_NONE) return;
    if (net_step(&g_net, now) == NET_RAN && !net_paused(&g_net)) war_tick(f, f->idx, now, &res, &end_at);
}

/* How far a lost mission was: the first goal of its win list that is not met, in numbers (the helium banked, the things still to destroy,
 * the time missing). Returns 0 when no such goal stands in the rules. */
static int goal_progress(int idx, char *out)
{
    const u8 *c;
    u32 secs = war_ticks / 10;
    int i, gone;
    if (idx < 0 || !nox_msn_rules[idx]) return 0;
    for (c = nox_msn_rules[idx] + nox_msn_rules[idx][16]; *c; c += 6) {
        u16 v = (u16)(c[1] | (c[2] << 8));
        if (c[0] == NOX_MC_HELIUM && (u16)(g_he4[me] >> 2) < v) {
            sprintf(out, word(W_M_HE_OF), (int)(g_he4[me] >> 2), (int)v);
            return 1;
        }
        if (c[0] == NOX_MC_GONE) {
            for (gone = 0, i = 0; i < 8; i++) if ((c[1] & (1 << i)) && g_tag[i] == NOX_GONE) gone++;
            if (gone < c[2]) {
                sprintf(out, word(W_M_TO_DESTROY), (int)(c[2] - gone));
                return 1;
            }
        }
        if (c[0] == NOX_MC_TIME && secs < v) {
            sprintf(out, word(W_M_TIME_MISSING), (int)((v - secs) / 60), (int)((v - secs) % 60));
            return 1;
        }
    }
    return 0;
}

/* our main building (the core, the landing or the minehead) stands */
static int main_stands(int side)
{
    int k, lo = (int)me * NOX_BPS;
    for (k = lo; k < lo + NOX_BPS; k++) if (b_kind[k] == MAIN[side]) return 1;
    return 0;
}

/* the mission puts a main building of our side in its timetable (a mission without one, such as the Quorum's rim or masts, has none) */
static int main_in_timetable(int side, int idx)
{
    const nox_u8 *t;
    if (idx < 0 || !nox_msn_rules[idx]) return 0;
    for (t = nox_msn_rules[idx] + nox_msn_rules[idx][18]; t[1] != NOX_MO_END; t += 6)
        if ((t[1] == NOX_MO_HOUSE || t[1] == NOX_MO_RAISE) && t[2] == MAIN[side]) return 1;
    return 0;
}

/* The reason a mission was lost, in rows of the end box (one, or up to two of the mission's own lines): a give up, the clock, the
 * main building, or else the words of the mission's loss without the last line (We count again). The text is kept in why. */
static int lost_reasons(int side, int idx, int give, char *why, const char **rows)
{
    const char *w = say_of(idx, 2);
    char *q = why;
    int n = 0, parts = 1, keep, i;
    u32 secs = war_ticks / 10;
    if (give) { rows[0] = word(W_M_WHY_GIVE); return 1; }
    if (g_limit && secs >= g_limit) { rows[0] = word(W_M_WHY_TIME); return 1; }
    if (!w || (main_in_timetable(side, idx) && !main_stands(side))) {   /* the main building: the core, the landing or the minehead */
        rows[0] = word(side == 1 ? W_M_WHY_LANDING : side == 2 ? W_M_WHY_MINEHEAD : W_M_WHY_CORE);
        return 1;
    }
    strncpy(why, w, 159);
    why[159] = 0;
    for (; *q; q++) if (*q == '|') parts++;
    keep = parts > 1 ? parts - 1 : 1;            /* the last part says to count again */
    if (keep > 2) keep = 2;
    q = why;
    for (i = 0; i < keep; i++) {
        rows[n++] = q;
        while (*q && *q != '|') q++;
        if (*q == '|') *q++ = 0;
    }
    return n;
}

/* The end: the stats of the war on a screen. A lost mission gives the reason and Try again or To missions (WAR_AGAIN, or
 * WAR_LOST); the other wars end with Go on. Returns res when the war goes on to the next thing. */
static int end_screen(Fight *f, int res, int watch, int idx, int give)
{
    static char t_time[40], t_made[40], t_lost[40], t_next[40], t_goal[40], t_why[160];
    const char *rows[8], *head, *why[2];    /* a lost one: time, made, lost, the reason (one or two), the goal, Try again, To missions */
    u8 ok[8];
    u32 secs = war_ticks / 10;
    int n = 0, r, m, k, out = res != WAR_WON && !watch && idx >= 0;
    int draw = !watch && idx < 0 && nox_winner() == NOX_DRAW;     /* a free war that both sides lost in one tick; a mission's draw is a defeat */
    if (res == WAR_WON) tune_now(side_tune(f->side, "victory"));
    else tune_now("defeat");
    head = watch ? word(W_M_OVER) : res == WAR_WON ? word(W_M_VICTORY) : draw ? word(W_M_DRAW) : word(W_M_DEFEAT);
    sprintf(t_time, word(W_M_TIME), (int)(secs / 60), (int)(secs % 60));
    sprintf(t_made, word(W_M_MADE), f->made);
    sprintf(t_lost, word(W_M_LOST), f->lost);
    rows[n] = t_time, ok[n++] = 2;
    rows[n] = t_made, ok[n++] = 2;
    rows[n] = t_lost, ok[n++] = 2;
    if (res == WAR_WON && idx >= 0 && idx % 6 < 5 && mission_made(idx + 1)) {    /* the next one of this side, before the cards */
        sprintf(t_next, word(W_M_NEXT_MISSION), idx % 6 + 2);
        rows[n] = t_next, ok[n++] = 2;
    }
    if (draw) rows[n] = word(W_M_DRAW_LINE), ok[n++] = 2;
    if (res != WAR_WON && !watch) {                  /* a lost free war gives its reason too (the words of a mission have none) */
        m = lost_reasons(f->side, idx, give, t_why, why);   /* the one reason that happened */
        for (k = 0; k < m; k++) rows[n] = why[k], ok[n++] = 2;
    }
    if (out) {
        if (goal_progress(idx, t_goal)) rows[n] = t_goal, ok[n++] = 2;
        rows[n] = word(W_M_RETRY), ok[n++] = 1;
        rows[n] = word(W_M_TO_MISSIONS), ok[n++] = 1;
    } else {
        rows[n] = word(W_M_GO_ON), ok[n++] = 1;
    }
    r = menu(head, rows, 0, ok, n, 0, out ? 240 : 160);     /* a lost mission's lines of words are up to 36 signs: 216 dots; a free war's box stays off the panel (x 240) */
    if (!out) return res;
    return r == n - 2 ? WAR_AGAIN : WAR_LOST;     /* Esc and To missions: back to the list */
}

static int in_war;                  /* 1 while war() plays: game_in_war, for the scripts' expect */
int game_in_war(void) { return in_war; }

/* a war that is over is kept: the autosave is cleared (not when it is watched) and a won campaign mission is recorded */
static void war_kept(int idx, int res, int watch)
{
    if (!watch) save_clear(SAVE_AUTO);
    if (idx >= 0 && res == WAR_WON) {
        won[idx / 6][idx % 6] = 1;
        save_game();
    }
}

#ifdef PC_MEET
/* a war for two (docs/MULTIPLAYER.md, step 0.3.0): the room, then the war. Steps are due by meet.c's clock; each step that ran goes through
 * here (the core's events, the sums, the end). The picture stays as the alone war draws it; no new screen yet. */
static Fight tog_f;
static int tog_ended, tog_res, tog_started;
static net_u32 tog_end_at;

static void together_ran(void)
{
    u32 now = plat_ms();
    net_u32 k;
    if (net_paused(&g_net)) return;
    if (war_tick(&tog_f, -1, now, &tog_res, &tog_end_at)) tog_ended = 1;
    k = net_steps(&g_net) - 1;
    meet_trace_sum(k, (net_u32)nox_checksum32());
}

static void tw_news(void);
/* the picture of the war behind a choice box: the war as it stands, no words on it */
static void tw_back_picture(void)
{
    view_draw(0);
    hand_draw_clean();
    memcpy(back, scr, sizeof back);
}
/* the war's clock in the menus: the engine's steps go on while a box is up (meet_frame), and the box closes when the war has ended or the
 * other's line came back after the wait (the wait box only). The values are not rows: 100 the war has ended, 101 the room is over, 102 no wait */
static int tw_pump(void)
{
    meet_frame(together_ran);
    tw_news();
    if (tog_ended) return 100;
    if (meet_state() != MEET_WAR) return 101;
    if (tw_box && meet_waited() < TW_WAIT_MS) return 102;
    return 0;
}
/* a question with Yes and No (No is the highlighted one): 1 for Yes. The war goes on under it. */
static int tw_ask(const char *head)
{
    const char *rows[2];
    u8 ok[2];
    int r;
    rows[0] = word(W_TW_YES), rows[1] = word(W_TW_NO);
    ok[0] = ok[1] = 1;
    tw_back_picture();
    menu_idle = tw_pump;
    r = menu(head, rows, 0, ok, 2, 1, 288);
    menu_idle = 0;
    return r == 0;
}
/* the seat leaves the war: the relay keeps its place for five minutes (meet.c); the war's loop ends at once */
static void tw_leave(void)
{
    meet_stop();
}
/* the window's close in a war together: a question first; Yes leaves and the program ends, No goes on */
static int tw_close_ask(void)
{
    in.quit = 0;
    in.closed = 0;
    if (tw_ask(word(W_TW_LEAVE_ASK))) {
        tw_leave();
        in.quit = in.closed = 1;
        return 1;
    }
    return 0;
}
/* the news of the engine that the screen says: the other's doings as lines; the draw offers; the gave-up; the computer for a closed seat
 * (ordered by this seat, the one that asked: the slot of the closed seat, at the level of the start) */
static void tw_news(void)
{
    nox_u8 news, seat;
    nox_u16 v;
    int me = net_me(&g_net);
    while (meet_news_next(&news, &seat, &v)) {
        int theirs = seat != me;
        struct link_order o;
        switch (news) {
        case NET_NEWS_GONE:
            if (theirs) printf("OTHER gone\n"), fflush(stdout), hand_message(word(W_TW_OTHER_GONE));
            break;
        case NET_NEWS_BACK:
            if (theirs) printf("OTHER back\n"), fflush(stdout), hand_message(word(W_TW_OTHER_BACK));
            break;
        case NET_NEWS_CAUGHT_UP:
            hand_message(word(W_TW_CAUGHT_UP));
            break;
        case NET_NEWS_PAUSE:
            if (theirs) {
                printf("OTHER %s\n", v ? "paused" : "resumed");
                fflush(stdout);
                hand_message(word(v ? W_TW_OTHER_PAUSED : W_TW_OTHER_RESUMED));
            }
            break;
        case NET_NEWS_SPEED:
            if (theirs) hand_message(word(W_TW_OTHER_SPEED));
            break;
        case NET_NEWS_GAVE_UP:
            if (theirs) tw_gave_other = 1, printf("OTHER gave up\n"), fflush(stdout), hand_message(word(W_TW_OTHER_GAVE_UP));
            else tw_gave_me = 1;
            break;
        case NET_NEWS_DRAW:
            tw_draw_of[seat ? 1 : 0] = v == 1;
            if (theirs) hand_message(word(v == 1 ? W_TW_OTHER_OFFERS_DRAW : W_TW_OTHER_TAKES_BACK_DRAW));
            break;
        case NET_NEWS_CLOSED:
            if (theirs) hand_message(word(W_TW_OTHER_CLOSED));
            /* the computer takes the closed seat's slot, unless the other seat of ours is on that slot (a shared side goes on alone) */
            if (theirs && tw_closing && !tw_computer_sent && tog_slot_of[seat] != tog_slot_of[me]) {
                memset(&o, 0, sizeof o);
                o.code = LINK_COMPUTER;
                o.what = tog_slot_of[seat];
                o.kind = tog_level;
                link_mask_none(o.mask);
                game_order(&o);
                tw_computer_sent = 1;
                hand_message(word(W_TW_COMPUTER_HAS));
            }
            break;
        default:
            break;
        }
    }
}
/* the wait line: the words of a lost line, of coming back (the steps left), or of the other's silence (from one second on) */
static void tw_wait_line(void)
{
    static char buf[80], num[24];
    net_u32 waited = meet_waited();
    const char *s = NULL;
    int x;
    if (meet_lost()) {
        s = word(W_TW_MY_LOST);
    } else if (meet_behind() > 0) {
        sprintf(buf, word(W_TW_COMING_BACK), meet_behind());
        s = buf;
    } else if (waited >= TW_WAIT_MS) {
        sprintf(num, word(W_TW_WAIT_SECS), (int)(waited / 1000));
        sprintf(buf, "%s - %s", word(W_TW_WAIT), num);
        s = buf;
    }
    if (!s) return;
    x = (SCR_W - txt_w(s)) / 2;
    box(x - 4, 1, txt_w(s) + 8, 11, MN_BACK);
    txt(x, 3, s, P_WHITE);
}
/* the choices after a long wait: go on waiting (the box goes when the other is back), let the computer take over (the relay closes the
 * seat when it has been silent for 10 s; then the computer is ordered), leave */
static void tw_wait_box(void)
{
    const char *rows[3];
    u8 ok[3];
    int r;
    rows[0] = word(W_TW_GO_ON), rows[1] = word(W_TW_COMPUTER), rows[2] = word(W_TW_LEAVE);
    ok[0] = ok[1] = ok[2] = 1;
    tw_asked = 1;
    tw_box = 1;
    tw_back_picture();
    menu_idle = tw_pump;
    printf("WAIT box\n");
    fflush(stdout);
    r = menu(word(W_TW_WAIT), rows, 0, ok, 3, 0, 288);
    menu_idle = 0;
    tw_box = 0;
    printf("WAIT %s\n", r == 0 ? "go_on" : r == 1 ? "computer" : r == 2 ? "leave" : "over");
    fflush(stdout);
    if (r == 1) {
        if (meet_close_seat(1 - net_me(&g_net))) {
            tw_closing = 1;
        } else {
            hand_message(word(W_TW_NOT_SILENT));
            tw_asked = 0;
            tw_again_at = plat_ms() + 1500u;
        }
    } else if (r == 2) {
        tw_leave();
    }
}
static void tw_wait_check(void)
{
    net_u32 waited = meet_waited();
    if (waited < TW_WAIT_MS) {
        tw_asked = 0;
        return;
    }
    if (tw_asked || tw_closing || plat_ms() < tw_again_at) return;
    if (waited >= TW_ASK_MS) tw_wait_box();
}
/* the war menu (Esc, with nothing to let go of): pause or go on, offer / take back / accept a draw, speed (the one who made the room
 * only), give up (asks), leave (asks), back. No save, no load, no Again: a war together is not kept on this machine. */
static void tw_menu(void)
{
    const char *rows[8];
    u8 ok[8];
    int n = 0, r, i, me = net_me(&g_net), paused = net_paused(&g_net);
    int r_pause, r_draw, r_sp1, r_sp2, r_give, r_leave;
    struct link_order o;
    r_pause = n; rows[n++] = word(paused ? W_TW_RESUME : W_TW_PAUSE);
    r_draw = n;  rows[n++] = word(tw_draw_of[me] ? W_TW_TAKE_BACK : tw_draw_of[1 - me] ? W_TW_ACCEPT : W_TW_OFFER_DRAW);
    r_sp1 = n;   rows[n++] = word(W_TW_SPEED1);
    r_sp2 = n;   rows[n++] = word(W_TW_SPEED2);
    r_give = n;  rows[n++] = word(W_TW_GIVE_UP);
    r_leave = n; rows[n++] = word(W_TW_LEAVE);
    rows[n] = word(W_M_BACK);
    for (i = 0; i <= n; i++) ok[i] = 1;
    n++;
    tw_back_picture();
    menu_idle = tw_pump;
    r = menu(word(W_TW_MENU), rows, 0, ok, n, 0, 288);
    menu_idle = 0;
    if (tog_ended || meet_state() != MEET_WAR) return;
    if (r == r_pause) {
        memset(&o, 0, sizeof o);
        o.code = LINK_PAUSE;
        o.what = paused ? 0 : 1;
        link_mask_none(o.mask);
        game_order(&o);
    } else if (r == r_draw) {
        memset(&o, 0, sizeof o);
        o.code = LINK_DRAW;
        o.what = tw_draw_of[me] ? 0 : 1;
        link_mask_none(o.mask);
        game_order(&o);
    } else if (r == r_sp1 || r == r_sp2) {
        if (me != 0) {
            hand_message(word(W_TW_SPEED_HOST));
            return;
        }
        memset(&o, 0, sizeof o);
        o.code = LINK_SPEED;
        o.what = r == r_sp1 ? 1 : 2;
        link_mask_none(o.mask);
        game_order(&o);
    } else if (r == r_give) {
        if (tw_ask(word(W_TW_GIVE_UP_ASK))) {
            memset(&o, 0, sizeof o);
            o.code = LINK_GIVE_UP;
            link_mask_none(o.mask);
            game_order(&o);
        }
    } else if (r == r_leave) {
        if (tw_ask(word(W_TW_LEAVE_ASK))) tw_leave();
    }
}
/* a click with L pressed (or Alt held) on the map is a look: the place goes to the other as an order; the click is not the hand's */
static void tw_look_click(void)
{
    int tx, ty;
    struct link_order o;
    if (!in.left_hit || !(tw_look_armed || in.held[K_ALT])) return;
    if (!view_tile(in.x, in.y, &tx, &ty)) return;
    in.left_hit = 0;
    tw_look_armed = 0;
    memset(&o, 0, sizeof o);
    o.code = LINK_LOOK;
    o.x = (nox_u8)tx;
    o.y = (nox_u8)ty;
    link_mask_none(o.mask);
    game_order(&o);
}
/* my chosen units go to the other seat twice a second at most, and only when they changed (the shared side only: the partner's chosen
 * units are shown there, a thin frame each, and nowhere else) */
static void tw_chosen_send(void)
{
    struct link_order o;
    nox_u8 m[LINK_MASK];
    int k, u, me_seat = net_me(&g_net), same = 1;
    u32 now = plat_ms();
    if (!tog_shared) return;
    link_mask_none(m);
    for (k = 0; k < NOX_UPS; k++) {
        u = (int)tog_slot_of[me_seat] * NOX_UPS + k;
        if (hand_sel_unit(u)) m[k >> 3] |= (nox_u8)(1 << (k & 7));
    }
    for (k = 0; k < LINK_MASK; k++) if (m[k] != tw_chosen_sent[k]) same = 0;
    if (same || now - tw_chosen_at < 500u) return;
    memcpy(tw_chosen_sent, m, LINK_MASK);
    tw_chosen_at = now;
    memset(&o, 0, sizeof o);
    o.code = LINK_CHOSEN;
    memcpy(o.mask, m, LINK_MASK);
    game_order(&o);
}
/* the partner's chosen units on the same side: a thin frame round each of them that is alive */
static void tw_chosen_draw(void)
{
    int k, me_seat = net_me(&g_net), u;
    if (!tog_shared) return;
    for (k = 0; k < NOX_UPS; k++) {
        if (!(tw_chosen[1 - me_seat][k >> 3] & (1 << (k & 7)))) continue;
        u = (int)tog_slot_of[me_seat] * NOX_UPS + k;
        if (u_kind[u] != NOX_NONE) view_partner(u, P_AMBER2);
    }
}
int game_partner_chosen(void)             /* how many units the partner on our side has chosen, as told over the line */
{
    int k, n = 0;
    for (k = 0; k < NOX_UPS; k++) n += tw_chosen[1 - net_me(&g_net)][k >> 3] >> (k & 7) & 1;
    return n;
}
/* the looks still on the map (both seats), drawn after the picture of the war */
static void tw_marks_draw(void)
{
    nox_u8 x[TW_LOOKS], y[TW_LOOKS];
    int k, n = 0;
    u32 now = plat_ms();
    for (k = 0; k < tw_looks_n; k++) {
        if (now - tw_look_at[k] >= TW_LOOK_MS) continue;
        x[n] = tw_look_x[k], y[n] = tw_look_y[k], n++;
    }
    view_looks(n, x, y, P_WHITE);
}
/* the words of the end of a war together: won, lost, a draw, the other gave up, this seat gave up; one button, back to the title */
static void tw_end_box(void)
{
    const char *rows[1];
    const char *head;
    u8 ok[1];
    if (nox_winner() == NOX_DRAW) head = word(W_TW_END_DRAW);
    else if (tog_res == WAR_WON) head = word(tw_gave_other ? W_TW_END_OTHER_GAVE_UP : W_TW_END_WON);
    else head = word(tw_gave_me ? W_TW_END_I_GAVE_UP : W_TW_END_LOST);
    rows[0] = word(W_TW_END_BACK);
    ok[0] = 1;
    printf("RESULT %s\n", head == word(W_TW_END_DRAW) ? "draw" : head == word(W_TW_END_WON) ? "won" : head == word(W_TW_END_LOST) ? "lost" :
           head == word(W_TW_END_OTHER_GAVE_UP) ? "other_gave_up" : "i_gave_up");
    fflush(stdout);
    tw_back_picture();
    menu(head, rows, 0, ok, 1, 0, 288);
}
/* the head's test: the choice box after a long wait is up (until waitbox) */
int game_wait_box(void) { return tw_box; }
static void tw_reset(void)
{
    tw_looks_n = 0;
    tw_look_armed = 0;
    tw_draw_of[0] = tw_draw_of[1] = 0;
    tw_gave_me = tw_gave_other = 0;
    tw_closing = tw_computer_sent = tw_asked = tw_box = 0;
    tw_again_at = 0;
    memset(tw_chosen, 0, sizeof tw_chosen);
    memset(tw_chosen_sent, 0, sizeof tw_chosen_sent);
    tw_chosen_at = 0;
}

static int together_war(void)
{
    int speed_top = hand_speed_top;
    tog_ended = tog_started = tog_bad = 0;
    tw_reset();
    hand_speed_top = 2;                  /* double speed is the most a war for two runs (the engine's pace) */
    for (;;) {
        plat_frame();
        if (!tog_started && meet_state() == MEET_WAR && !tog_bad) {
            tog_started = 1;
            in_war = 1;
            tog_f.idx = -1, tog_f.side = g_side[me], tog_f.map = 0, tog_f.battle = 0, tog_f.wait = 0, tog_f.made = 0, tog_f.lost = 0;
            tog_f.me = me;
            war_begin(&tog_f, 0);
            ours_begin();
            if (b_kind[(int)me * NOX_BPS] != NOX_NONE) view_look(b_x[(int)me * NOX_BPS], b_y[(int)me * NOX_BPS]);
            tune_now(side_tune(tog_f.side, "calm"));
        }
        if (in.quit) {                   /* the window's close: a question first, once the war is on */
            if (tog_started && !tog_ended && in.closed && tw_close_ask()) break;
            if (in.quit) break;
        }
        if (tog_bad) {
            meet_end(W_TG_START_FAILED);
            printf("OVER the war could not start\n");
            fflush(stdout);
            break;
        }
        if (meet_state() == MEET_OVER) {
            printf("OVER %s\n", meet_reason());
            fflush(stdout);
            break;
        }
        meet_frame(together_ran);
        tw_news();
        if (tog_ended) {
            printf("END %lu\n", (unsigned long)net_steps(&g_net));
            fflush(stdout);
            tw_end_box();
            meet_end(-1);                /* the box has said how it ended: no page of words after it */
            break;
        }
        if (tog_started) {
            tw_look_click();
            if (take('L')) tw_look_armed = 1;
            if (has(K_ESC) && !hand_chosen() && take(K_ESC)) tw_menu();    /* Esc with nothing chosen: the war menu */
            tw_wait_check();
            tw_chosen_send();
            hand_frame();
            view_draw(0);
            tw_marks_draw();
            tw_chosen_draw();
            hand_draw();
            tw_wait_line();
        }
    }
    in_war = 0;
    hand_speed_top = speed_top;
    menu_idle = 0;
    if (meet_state() != MEET_OVER) meet_stop();
    return tog_ended ? WAR_WON : WAR_QUIT;
}
#endif

#ifdef PC_MEET
/* the head's war for two (pc/head.c make or join command line): no page, the room waits for the relay and the war runs */
static void together_head(void)
{
    static const char *no_room = "The relay could not be reached.";
    memset(&g_net, 0, sizeof g_net);
    if (!meet_open(&g_net, &g_war_tog)) {
        printf("OVER %s\n", meet_reason()[0] ? meet_reason() : no_room);
        fflush(stdout);
        return;
    }
    together_war();
}

#ifdef PC_MEET
/* ---- Together: the pages of a war for two (docs/MULTIPLAYER.md, step 2): the title's row, the code's page, the join page, the room
 * (code large, who is here and ready, the host's choices, start), the end's page. The relay's words are in meet.c; the pages only show
 * them. Every page is a menu (menu() above) with the hooks below: menu_idle runs the line each picture, menu_paint draws the big code. */
#define TG_REBUILD (-2)                   /* the page's words changed: build the rows again */
#define TG_LEAVE (-3)                     /* the room is over: a war starts, or the seat ended */
#define TG_ROWS 18
#define TG_CODE_BAD "01IO"                /* letters the code never has (relay/proto.js CODE_CHARS) */

static int tg_act[TG_ROWS], tg_last, tg_rev_seen = -1, tg_mode, tg_jnote = -1, tg_jlen;
static const char *tg_rows[TG_ROWS];
static u8 tg_ok[TG_ROWS];
static char tg_txt[TG_ROWS][72], tg_typed[8], tg_bad[2];
static int tg_n;
enum { A_INFO, A_READY, A_KIND, A_MAP, A_SIDE0, A_SIDE1, A_LEVEL, A_START, A_BACK };
static struct { int kind, map, side0, side1, level; } tg_choice = {0, 0, 0, 1, 0};   /* kind 0 against each other, 1 side by side vs computer */

static void tg_layout(int on)             /* the room's pages: the rows of 9 dots, the box higher up; off restores the title's layout */
{
    static int py, top, row, logo;
    if (on) {
        py = m_py, top = m_top, row = m_row, logo = m_logo;
        m_py = 4, m_top = 24, m_row = 9, m_logo = 0;     /* the head at py + 6 sits above the first row */
    } else {
        m_py = py, m_top = top, m_row = row, m_logo = logo;
    }
}

static int tg_add(int n, int act, int ok, const char *text)
{
    tg_act[n] = act, tg_ok[n] = ok, tg_rows[n] = text;
    return n + 1;
}

static void tg_nothing(void) { }

static void tg_send_war(void)            /* the host's choices go to the relay with the room (meet.c keeps them until the start) */
{
    if (tg_mode != NET_MAKE) return;
    meet_set_war(tg_choice.kind ? NET_WAR_SHARED : NET_WAR_DUEL, (nox_u8)tg_choice.map, (nox_u8)tg_choice.side0, (nox_u8)tg_choice.side1,
                 (nox_u8)tg_choice.level);
}

/* the side of a row goes to the next one. Two sides differ, so the one picked is taken from the other row (as web/room.mjs setSide) */
static void tg_side_next(int *mine, int *other)
{
    int was = *mine;
    *mine = (was + (menu_dir < 0 ? 2 : 1)) % 3;
    if (*other == *mine) *other = was;
    tg_send_war();
}

static void tg_room_paint(void)          /* the room's code, twice as large, over the first two rows */
{
    char s[8];
    const char *c = meet_code();
    strcpy(s, c[0] ? c : "......");
    txt_big(menu_x0 + (menu_w - 2 * txt_w(s)) / 2, menu_y0 + 2, s, MN_WHITE);
}

static int tg_dark(int map)              /* 1 when the map has dark sand (the letter d of core/maps): without it no helium can be had */
{
    int i;
    for (i = 0; i < 256; i++) if (MAPS[map][i] == 'd') return 1;
    return 0;
}

static int tg_room_build(void)           /* the rows of the room for what the relay has told now; the picks go by tg_act */
{
    int s = meet_seat(), n = 0, host, can, other;
    char *t;
    tg_rev_seen = meet_rev();
    if (!meet_seated()) {
        n = tg_add(n, A_INFO, 2, "");
        n = tg_add(n, A_INFO, 2, "");
        n = tg_add(n, A_INFO, 2, word(W_TG_WAIT));
        return tg_add(n, A_BACK, 1, word(W_M_BACK));
    }
    host = s == 0, other = 1 - s;
    can = host && meet_both_ready() && meet_here(1) && !meet_lost();
    n = tg_add(n, A_INFO, 2, "");
    n = tg_add(n, A_INFO, 2, "");
    n = tg_add(n, A_INFO, 2, word(W_TG_COPY_HINT));
    t = tg_txt[n];
    sprintf(t, word(W_TG_YOU_STATE), word(W_TG_HERE), word(meet_readied(s) ? W_TG_IS_READY : W_TG_NOT_READY));
    n = tg_add(n, A_INFO, 2, t);
    t = tg_txt[n];
    sprintf(t, word(W_TG_OTHER_STATE), word(meet_here(other) ? W_TG_HERE : W_TG_AWAY), word(meet_readied(other) ? W_TG_IS_READY : W_TG_NOT_READY));
    n = tg_add(n, A_INFO, 2, t);
    n = tg_add(n, A_READY, 1, word(meet_readied(s) ? W_TG_READY_OFF : W_TG_READY_ON));
    if (host) {
        t = tg_txt[n];
        sprintf(t, word(W_TG_KIND), word(tg_choice.kind ? W_TG_KIND1 : W_TG_KIND0));
        n = tg_add(n, A_KIND, 1, t);
        t = tg_txt[n];
        sprintf(t, word(W_TG_MAP), word(W_MAP_0 + tg_choice.map));
        n = tg_add(n, A_MAP, 1, t);
        t = tg_txt[n];
        sprintf(t, word(tg_choice.kind ? W_TG_YOUR_SIDE : W_TG_YOUR_SIDE_ONE), sname(tg_choice.side0));
        n = tg_add(n, A_SIDE0, 1, t);
        t = tg_txt[n];
        sprintf(t, word(tg_choice.kind ? W_TG_COMP_SIDE : W_TG_SECOND_SIDE), sname(tg_choice.side1));
        n = tg_add(n, A_SIDE1, 1, t);
        if (tg_choice.kind) {
            t = tg_txt[n];
            sprintf(t, word(W_M_LEVEL), word(W_LVL_0 + tg_choice.level));
            n = tg_add(n, A_LEVEL, 1, t);
        }
    }
    n = tg_add(n, A_START, host && can ? 1 : 0, word(W_M_START));
    if (!host) n = tg_add(n, A_INFO, 2, word(W_TG_GUEST_NOTE));
    else if (!can)
        n = tg_add(n, A_INFO, 2, word(meet_lost() ? W_TG_WHY_LOST : !meet_here(1) ? W_TG_WHY_WAIT : !meet_readied(0) ? W_TG_WHY_READY_FIRST : W_TG_WHY_OTHER_READY));
    else n = tg_add(n, A_INFO, 2, word(!tg_dark(tg_choice.map) ? W_TG_NO_DARK : tg_choice.kind ? W_TG_CORNERS_SHARED : W_TG_CORNERS));
    n = tg_add(n, A_INFO, 2, word(W_TG_LEAVE_NOTE));
    t = tg_txt[n];
    t[0] = 0;
    if (meet_note() >= 0) strcpy(t, word(meet_note()));
    n = tg_add(n, A_INFO, 2, t);
    return tg_add(n, A_BACK, 1, word(W_M_BACK));
}

static int tg_idle(void)                 /* each picture of the room: the line runs, the state and the rows follow; C copies the code */
{
    int k;
    for (k = 0; k < in.n_hit; k++)
        if (in.hit[k] == 'C' && meet_code()[0]) plat_copy(meet_code());
    meet_frame(tg_nothing);
    if (meet_state() == MEET_WAR || meet_state() == MEET_OVER) return TG_LEAVE;
    if (meet_rev() != tg_rev_seen) return TG_REBUILD;
    return 0;
}

static void tg_over_page(void)           /* the end's words (both languages) and the technical detail under them */
{
    static const char *rows[3];
    static const char *notes[3];
    static const u8 ok[3] = {2, 2, 1};
    const char *det = meet_detail();
    int r;
    printf("PAGE over %s\n", meet_reason());       /* the tests read it: a war that ended well has no such page */
    fflush(stdout);
    tg_layout(1);
    for (;;) {
        rows[0] = rows[1] = "", rows[2] = word(W_M_BACK);
        notes[0] = meet_reason(), notes[1] = det[0] ? det : 0, notes[2] = 0;
        menu_notes = notes;
        r = menu(word(W_M_TOGETHER), rows, 0, ok, 3, 2, 300);
        menu_notes = 0;
        if (r < 0 || r == 2) break;
    }
    tg_layout(0);
}

static int tg_run(nox_u8 mode, const char *code)   /* a room: made (NET_MAKE) or joined with the code; the room's pages until the war or the end */
{
    int r, act, n, left = 0;
    tg_mode = mode;
    memset(&g_net, 0, sizeof g_net);
    if (mode == NET_MAKE) meet_ask(NET_MAKE, 0);
    else meet_ask(NET_JOIN, code);
    if (!meet_open(&g_net, &g_war_tog)) {
        tg_over_page();
        return 0;
    }
    meet_hold(1);
    tg_send_war();
    tg_layout(1);
    for (;;) {
        n = tg_room_build();
        menu_idle = tg_idle, menu_paint = tg_room_paint;
        r = menu(word(W_M_TOGETHER), tg_rows, 0, tg_ok, n, tg_last, 300);
        menu_idle = 0, menu_paint = 0;
        if (r == TG_REBUILD) continue;
        if (r == TG_LEAVE) break;
        if (r < 0) {
            meet_stop();
            left = 1;
            break;
        }
        tg_last = r;
        act = tg_act[r];
        if (act == A_READY) meet_ready_set(!meet_readied(meet_seat()));
        else if (act == A_KIND) tg_choice.kind = !tg_choice.kind, tg_send_war();
        else if (act == A_MAP) tg_choice.map = (tg_choice.map + (menu_dir < 0 ? 7 : 1)) % 8, tg_send_war();
        else if (act == A_SIDE0) tg_side_next(&tg_choice.side0, &tg_choice.side1);
        else if (act == A_SIDE1) tg_side_next(&tg_choice.side1, &tg_choice.side0);
        else if (act == A_LEVEL) tg_choice.level = (tg_choice.level + (menu_dir < 0 ? 2 : 1)) % 3, tg_send_war();
        else if (act == A_START) meet_start_asked();
        else if (act == A_BACK) {
            meet_stop();
            left = 1;
            break;
        }
    }
    tg_layout(0);
    if (meet_state() == MEET_WAR) {
        meet_hold(0);
        together_war();
        if (meet_state() == MEET_OVER && meet_why() >= 0) tg_over_page();
    } else if (meet_state() == MEET_OVER && !left) {
        tg_over_page();                  /* the relay ended the room or refused it; a Back or Esc goes straight back */
    }
    return 0;
}

static const char *tg_join_note(void)    /* the join page's note: the words of the letter or the length, or "" */
{
    static char buf[80];
    if (tg_jnote < 0) return "";
    if (tg_jnote == W_TG_CODE_BAD) {
        sprintf(buf, word(W_TG_CODE_BAD), tg_bad);
        return buf;
    }
    if (tg_jnote == W_TG_CODE_LEN) {
        sprintf(buf, word(W_TG_CODE_LEN), tg_jlen);
        return buf;
    }
    return word(tg_jnote);
}

static void tg_join_paint(void)          /* the letters typed so far, large; a dot for each letter still to type */
{
    char s[8];
    int i;
    for (i = 0; i < 6; i++) s[i] = i < tg_n ? tg_typed[i] : '.';
    s[6] = 0;
    txt_big(menu_x0 + (menu_w - 2 * txt_w(s)) / 2, menu_y0 + 11, s, MN_WHITE);
}

static int tg_paste(void)                /* Ctrl+V: the code from the clipboard, alone, with spaces or dashes in it, or at the end of a room's link */
{
    char s[400];
    int i, n = 0;
    if (!plat_paste(s, sizeof s)) return 0;
    for (i = 0; s[i]; i++) {
        int c = s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i];
        if (c == ' ' || c == '-' || c == '\r' || c == '\n' || c == '\t') continue;
        if (!strchr(MEET_CODE_CHARS, c)) n = 0;             /* the link's part before the code ends at its = */
        else {
            if (n < 6) tg_typed[n] = (char)c;
            n++;
        }
    }
    tg_n = n < 6 ? n : 6;
    tg_jnote = -1;
    if (n != 6) tg_jnote = n ? W_TG_CODE_LEN : W_TG_CODE_EMPTY, tg_jlen = n, tg_n = 0;
    return 1;
}

static int tg_join_idle(void)            /* letters: capitals only; 0, 1, I and O are not in a code and are told; K_BACK takes the last one */
{
    int k, key, changed = 0;
    for (k = 0; k < in.n_hit; k++) {
        key = in.hit[k];
        if (key >= 'a' && key <= 'z') key -= 32;
        if (in.held[K_CTRL]) {
            if (key == 'V' && tg_paste()) changed = 1;
            continue;
        }
        if (key == K_BACK && tg_n > 0) tg_n--, tg_jnote = -1, changed = 1;
        else if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) {
            if (strchr(TG_CODE_BAD, key)) {
                tg_bad[0] = (char)key, tg_bad[1] = 0;
                tg_jnote = W_TG_CODE_BAD;
            } else if (tg_n < 6 && strchr(MEET_CODE_CHARS, key)) {
                tg_typed[tg_n++] = (char)key;
                tg_jnote = -1;
            }
            changed = 1;
        }
    }
    return changed ? TG_REBUILD : 0;
}

static void tg_join_page(void)           /* the code's letters and the join */
{
    static const char *rows[7];
    static const u8 ok[7] = {2, 2, 2, 2, 2, 1, 1};
    int r;
    tg_n = 0, tg_jnote = -1, tg_last = 5;
    tg_layout(1);
    for (;;) {
        rows[0] = word(W_TG_CODE_LABEL), rows[1] = rows[2] = "", rows[3] = word(W_TG_CODE_HINT);
        rows[4] = tg_join_note(), rows[5] = word(W_TG_JOIN_GO), rows[6] = word(W_M_BACK);
        menu_idle = tg_join_idle, menu_paint = tg_join_paint;
        r = menu(word(W_M_TOGETHER), rows, 0, ok, 7, tg_last, 300);
        menu_idle = 0, menu_paint = 0;
        if (r == TG_REBUILD) continue;
        if (r < 0 || r == 6) break;
        tg_last = r;
        if (tg_n == 0) tg_jnote = W_TG_CODE_EMPTY;
        else if (tg_n < 6) tg_jnote = W_TG_CODE_LEN, tg_jlen = tg_n;
        else {
            tg_typed[6] = 0;
            tg_layout(0);
            tg_run(NET_JOIN, tg_typed);
            return;
        }
    }
    tg_layout(0);
}

static void together_page(void)          /* the title's Together: make a room, join with a code, back */
{
    static const char *rows[3];
    static const u8 ok[3] = {1, 1, 1};
    int r;
    for (;;) {
        rows[0] = word(W_TG_MAKE), rows[1] = word(W_TG_JOIN), rows[2] = word(W_M_BACK);
        r = menu(word(W_M_TOGETHER), rows, 0, ok, 3, 0, 230);
        if (r == 0) {
            tg_run(NET_MAKE, 0);
        } else if (r == 1) {
            tg_join_page();
        } else {
            return;
        }
    }
}

#endif

#endif

/* One war: a mission (idx >= 0), a free war (sides, map, seed), or the war of a save (place >= 0; the other numbers are not used).
 * Returns WAR_WON, WAR_LOST, WAR_QUIT, or WAR_NONE when the save was refused. */
static int war(int idx, int side, int foe, int watch, int map, u16 seed, int place)
{
    Fight f;
    SaveInfo ld;
    int res = 0, acc = 0, ended = 0, give = 0, alpha, k, cut, p, loaded = 0;
    u32 last, now, dt, end_at = 0, next_auto;
    f.idx = idx, f.side = side, f.map = map, f.battle = 0, f.wait = 0, f.made = 0, f.lost = 0;
    f.me = idx < 0 && !watch ? free_me : 0;             /* a free war's player may be slot 1; a mission and a watch are slot 0 */
    war_ticks = 0;                                       /* a save's war sets it in load_place */
    if (place >= 0) {
        if (!load_place(place, &f, &ld)) return WAR_NONE;
        idx = f.idx, side = f.side, map = f.map;
        loaded = 1;
    } else if (idx >= 0) {
        if (nox_mission(nox_msn_rules[idx], nox_msn_map[idx], seed)) return WAR_LOST;
    } else {
        /* our slot is f.me: its side is slot f.me, its core in its own corner (3, 3 for slot 0; 26, 27 for slot 1) */
        if (f.me) {
            nox_start(MAPS[map], (nox_u8)foe, (nox_u8)side, (nox_u8)(seed % NOX_SUN_LOOP), seed);
            nox_put_bld(MAIN[side], 26, 27);
            nox_put_bld(MAIN[foe], 3, 3);
        } else {
            nox_start(MAPS[map], (nox_u8)side, (nox_u8)foe, (nox_u8)(seed % NOX_SUN_LOOP), seed);
            nox_put_bld(MAIN[side], 3, 3);
            nox_put_bld(MAIN[foe], 26, 27);
        }
        nox_computer((nox_u8)(1 - f.me));
        nox_level((nox_u8)(1 - f.me), (nox_u8)war_level);
        if (watch) {
            nox_computer(0);
            nox_level(0, (nox_u8)war_level);
        }
    }
    war_begin(&f, watch);
    ours_begin();
    if (loaded) {
        apply_loaded(&ld);
    } else {
        if (b_kind[(int)me * NOX_BPS] != NOX_NONE) view_look(b_x[(int)me * NOX_BPS], b_y[(int)me * NOX_BPS]);      /* the camera on our core */
        else if (u_kind[(int)me * NOX_UPS] != NOX_NONE) view_look(u_x[(int)me * NOX_UPS], u_y[(int)me * NOX_UPS]);
        if (idx >= 0) hand_say(say_of(idx, 0));
    }
    war_net(idx, map);
    hand_pace_sync();
    tune_now(side_tune(side, "calm"));
    last = plat_ms();
    next_auto = last + G_AUTO_MS;
    in_war = 1;
    for (;;) {
        plat_frame();
        if (in.quit) {
            if (ended) {                                       /* the war is over and its words are up: the result is kept, as the end keeps it */
                in_war = 0;
                war_kept(idx, res, watch);
                if (idx < 0 && !watch && !free_done) {         /* a first free war counts as played to its end, as on the normal path below */
                    free_done = 1;
                    save_game();
                }
                return WAR_QUIT;
            }
            if (!watch && in.closed) {                         /* the window's close: a question first */
                view_draw(0);
                hand_draw_clean();
                memcpy(back, scr, sizeof back);
                k = leave_box();
                if (k == 2) {
                    in.quit = 0, in.closed = 0;
                    last = plat_ms();
                    next_auto = last + G_AUTO_MS;
                    acc = 0;
                    continue;
                }
                in.closed = 0;                                 /* the program ends: the box's picture is the exit picture */
                if (k == 0) save_war(&f, SAVE_AUTO);
                else save_clear(SAVE_AUTO);
                plat_frame();
                in_war = 0;
                return WAR_QUIT;
            }
            if (!ended && !watch) save_war(&f, SAVE_AUTO);     /* closed in a war: the war is kept */
            in_war = 0;
            return WAR_QUIT;
        }
        if (!ended && has(K_ESC) && !hand_chosen() && take(K_ESC)) {   /* Esc with something chosen: hand lets go of it */
            view_draw(0);                     /* the battle as it stands, with no words or messages on it */
            hand_draw_clean();
            memcpy(back, scr, sizeof back);   /* the backdrop of the war menu and of the save and load places */
            k = war_menu(idx, watch);
            if (k == 5) {                                      /* Leave the war: a question, then back to the title */
                int j = leave_box();
                if (j != 2) {
                    if (j == 0) save_war(&f, SAVE_AUTO);
                    else save_clear(SAVE_AUTO);
                    in_war = 0;
                    backdrop();                        /* the menu behind comes next: not the battle's last picture */
                    return WAR_QUIT;
                }
            }
            if (k == 1) hand_say(say_of(idx, 0));
            if (k == 2) give = 1;
            if (k == 3) {
                p = place_menu(word(W_M_SAVE_HEAD), 0);
                if (p >= 0) {
                    char msg[64];
                    if (save_war(&f, p)) sprintf(msg, word(W_SAVE_DONE), p + 1);
                    else sprintf(msg, "%s", word(W_SAVE_FAIL));
                    hand_message(msg);
                }
            }
            if (k == 4) {
                p = place_menu(word(W_M_LOAD_HEAD), 1);
                if (p >= 0 && load_place(p, &f, &ld)) {
                    idx = f.idx, side = f.side, map = f.map;
                    war_begin(&f, watch);
                    ours_begin();
                    apply_loaded(&ld);
                    war_net(idx, map);
                    hand_pace_sync();
                    f.battle = 0;
                    tune_now(side_tune(side, "calm"));
                }
            }
            last = plat_ms();
            next_auto = last + G_AUTO_MS;
            acc = 0;
        }
        hand_frame();
        now = plat_ms();
        if (!ended && !watch && now >= next_auto) {
            save_war(&f, SAVE_AUTO);
            next_auto = now + G_AUTO_MS;
        }
        dt = now - last;
        last = now;
        if (dt > 400) dt = 400;
        if (!ended) {
            if (give) {
                hand_give_up();
                ended = 1, res = WAR_LOST, end_at = now;
            } else {
                /* the steps go on in a pause too: the engine runs them without the tick, so an order is carried out at once */
                acc = acc + (int)dt * (speed ? speed : 1);
                if (acc > G_LAG) acc = G_LAG;
                for (cut = 0; acc >= G_TICK && cut < 8 && !ended; cut++) {
                    if (net_step(&g_net, now) != NET_RAN) break;
                    acc -= G_TICK;
                    if (net_paused(&g_net)) continue;
                    if (war_tick(&f, idx, now, &res, &end_at)) ended = 1;
                }
            }
        }
        /* the words of the end stay up until they are read: the battle is frozen then, so the clock does not close them */
        if (ended && ((now >= end_at && !hand_saying()) || in.left_hit || in.right_hit || in.n_hit)) break;
        alpha = speed && !ended ? acc * 255 / G_TICK : 0;
        view_draw(alpha);
        hand_draw();
    }
    in_war = 0;
    war_kept(idx, res, watch);                               /* the war is over: nothing is left to go on from */
    hand_over();    /* the end box is up: no choice, placing, aim or hint stays under it */
    view_draw(0);   /* the battle without the words: the end box is drawn over this */
    hand_draw();
    memcpy(back, scr, sizeof back);
    hand_advice(0);
    if (idx < 0 && !watch && !free_done) {
        free_done = 1;
        save_game();
    }
    res = end_screen(&f, res, watch, idx, give);
    if (in.quit) return WAR_QUIT;
    return res;
}

/* The war's own sides: the free war's setup (sides, map, computer level, start), and watch. */
static void free_game(int watch)
{
    int a = 0, b = 1, map = 0, r, at = 0;
    for (;;) {
        char t0[48], t1[48], t2[48], t3[48];
        const char *rows[6];
        u8 ok[6] = {1, 1, 1, 1, 1, 1};
        sprintf(t0, word(watch ? W_M_FIRST : W_M_YOU), sname(a));
        sprintf(t1, word(watch ? W_M_SECOND : W_M_ENEMY), sname(b));
        sprintf(t2, word(W_M_MAP), word(W_MAP_0 + map));
        sprintf(t3, word(W_M_LEVEL), word(W_LVL_0 + war_level));
        rows[0] = t0, rows[1] = t1, rows[2] = t2, rows[3] = t3, rows[4] = word(W_M_START), rows[5] = word(W_M_BACK);
        r = menu(word(watch ? W_M_WATCH : W_M_FREE), rows, 0, ok, 6, at, 230);
        if (in.quit || r < 0 || r == 5) return;
        at = r;
        if (r == 0) {
            a = (a + 1) % 3;
            if (a == b) b = (b + 1) % 3;
        } else if (r == 1) {
            b = (b + 1) % 3;
            if (b == a) b = (b + 1) % 3;
        } else if (r == 2) {
            map = (map + 1) % 8;
        } else if (r == 3) {
            war_level = (war_level + 1) % 3;
        } else {
            r = war(-1, a, b, watch, map, (u16)(plat_ms() & 0xFFFF), -1);
            if (r == WAR_QUIT || in.quit) return;
            backdrop();
            tune_now("title");
        }
    }
}

/* One campaign mission from its briefing on: the next one follows a win; a loss goes back to the list. */
static void play_from(int side, int k)
{
    int r;
    for (;;) {
        char scene[24];
        if (!intro_seen) {
            intro_seen = 1;
            story("intro");
            save_game();
            if (in.quit) return;
        }
        sprintf(scene, "%s-%d", SIDE_KEY[side], k + 1);
        story(scene);
        if (in.quit) return;
        do r = war(side * 6 + k, side, 0, 0, 0, (u16)(plat_ms() & 0xFFFF), -1);
        while (r == WAR_AGAIN && !in.quit);
        if (r == WAR_QUIT || in.quit) return;
        if (r != WAR_WON) {
            story("defeat");
            return;
        }
        won[side][k] = 1;
        save_game();
        sprintf(scene, "win-%s", SIDE_KEY[side]);
        story(scene);
        if (in.quit) return;
        if (k == 5) {
            sprintf(scene, "end-%s", SIDE_KEY[side]);
            story(scene);
            if (won[0][5] && won[1][5] && won[2][5]) story("end-hidden");
            return;
        }
        if (!mission_made(side * 6 + k + 1)) return;
        k++;
    }
}

static void campaign(void)
{
    int side = 0, r, k;
    for (;;) {
        const char *rows[4], *notes[4];
        u8 ok[4] = {1, 1, 1, 1};
        rows[0] = sname(0), rows[1] = sname(1), rows[2] = sname(2), rows[3] = word(W_M_BACK);
        notes[0] = word(W_SIDE_QUORUM_NOTE), notes[1] = word(W_SIDE_MANDATE_NOTE), notes[2] = word(W_SIDE_REMNANT_NOTE), notes[3] = 0;
        menu_notes = notes;                         /* a line under each side: what it is */
        r = menu(word(W_M_PICK), rows, 0, ok, 4, side, 304);
        menu_notes = 0;
        if (in.quit || r < 0 || r == 3) return;
        side = r;
        for (;;) {
            char text[6][24], head[48];
            const char *lines[7], *tails[7];
            u8 on[7];
            int reached;
            for (k = 0; k < 6; k++) {
                sprintf(text[k], word(W_M_MISSION), k + 1);
                lines[k] = text[k];
                reached = k == 0 || won[side][k - 1] || won[side][k];
                on[k] = mission_made(side * 6 + k) && reached;
                if (!mission_made(side * 6 + k)) tails[k] = word(W_M_NOTYET);
                else if (won[side][k]) tails[k] = word(W_M_WON);
                else if (reached) tails[k] = word(W_M_TODO);
                else tails[k] = word(W_M_LOCKED);
            }
            lines[6] = word(W_M_BACK), tails[6] = 0, on[6] = 1;
            sprintf(head, word(W_M_MISSIONS_OF), sname(side));      /* the heading names the side: "The Quorum: missions" */
            k = menu(head, lines, tails, on, 7, 0, 230);
            if (in.quit || k < 0 || k == 6) break;
            play_from(side, k);
            if (in.quit) return;
        }
    }
}

/* words in a box of width maxw, from y down; returns the y after the last line */
static int wrap_show(int x, int y, int maxw, const char *s, u8 col)
{
    char line[200], cand[200], w[96];
    const char *p = s;
    int k;
    line[0] = 0;
    for (;;) {
        while (*p == ' ') p++;
        k = 0;
        while (*p && *p != ' ' && k < 90) w[k++] = *p++;
        w[k] = 0;
        if (!k) break;
        if (line[0]) sprintf(cand, "%s %s", line, w);
        else sprintf(cand, "%s", w);
        if (line[0] && txt_w(cand) > maxw) {
            txt(x, y, line, col);
            y += 9;
            sprintf(line, "%s", w);
        } else {
            sprintf(line, "%s", cand);
        }
    }
    if (line[0]) {
        txt(x, y, line, col);
        y += 9;
    }
    return y;
}

#define HOW_PAGES 7                         /* the pages of How to play (words.toml how_1 .. how_7) */

/* How to play: seven pages. Each page's words: the title, then paragraphs, '|' between them. Left and right turn the pages. */
static void how_to(void)
{
    static const int PAGE[HOW_PAGES] = {W_HOW_1, W_HOW_2, W_HOW_3, W_HOW_4, W_HOW_5, W_HOW_6, W_HOW_7};
    static char para[1024];
    int page = 0, k, y, i, j;
    const char *src, *q;
    for (;;) {
        memcpy(scr, back, sizeof back);
        box(10, 20, 300, 166, MN_BACK);
        frame(10, 20, 300, 166, MN_LINE);
        src = word(PAGE[page]);
        y = 28;
        for (k = 0; *src; k++) {                           /* the title first, then the paragraphs */
            i = 0;
            while (*src && *src != '|' && i < 1000) para[i++] = *src++;
            para[i] = 0;
            if (*src == '|') src++;
            if (k == 0) {
                txt(10 + (300 - txt_w(para)) / 2, y, para, MN_TITLE);
                y += 14;
            } else {
                y = wrap_show(22, y, 276, para, MN_TEXT) + 5;
            }
        }
        q = word(W_HOW_KEYS);
        txt(10 + (300 - txt_w(q)) / 2, 176, q, MN_DIM);
        for (j = 0; j < HOW_PAGES; j++) box(150 - 4 * HOW_PAGES + 4 + 8 * j, 190, 5, 3, j == page ? MN_WHITE : MN_LINE);
        cursor();
        plat_frame();
        if (in.quit) return;
        if (take(K_ESC) || in.right_hit) return;
        if (take(K_LEFT)) {
            if (page > 0) page--;
        }
        if (take(K_RIGHT) || take(K_ENTER) || take(K_SPACE) || in.left_hit) {
            if (page == HOW_PAGES - 1) return;
            page++;
        }
    }
}

/* the newest place that holds a whole save, or -1 */
static int newest_place(void)
{
    SaveInfo si;
    int p, best = -1;
    u32 when = 0;
    for (p = 0; p < SAVE_PLACES; p++) {
        if (save_info(p, &si) == 0 && (best < 0 || si.when > when)) {
            best = p;
            when = si.when;
        }
    }
    return best;
}

/* the title's Continue and Load: the war of that place, then the title again */
static void resume_war(int place)
{
    war(-1, 0, 0, 0, 0, 0, place);
    if (in.quit) return;
    backdrop();
    tune_now("title");
}

/* the rows of the title */
enum { T_CONT, T_CAMP, T_FREE, T_WATCH, T_LOAD, T_HOWTO, T_LANG, T_SOUND, T_ADVICE, T_TOGETHER, T_QUIT, T_ROWS };
#ifdef PC_MEET
#define TG_SHOWN 1                       /* the Together row: Windows and Linux only (DOS has no wire) */
#else
#define TG_SHOWN 0
static void together_page(void) { }
#endif

/* the title: continue, campaign, free war, watch, load, how to play, language, sound, advice, quit */
static void title(void)
{
    for (;;) {
        char sound[32], advice[48];
        const char *rows[T_ROWS];
        u8 ok[T_ROWS];
        const char *vr[T_ROWS];
        u8 vok[T_ROWS];
        int vis[T_ROWS], nv;
        int r, i, newest = newest_place(), p;
        for (i = 0; i < T_ROWS; i++) ok[i] = 1;
        ok[T_CONT] = ok[T_LOAD] = newest >= 0;
        sprintf(sound, word(W_M_SOUND), volume);
        sprintf(advice, word(W_M_ADVICE), word(advice_opt ? W_ON : W_OFF));
        rows[T_CONT] = word(W_M_CONTINUE), rows[T_CAMP] = word(W_M_CAMPAIGN), rows[T_FREE] = word(W_M_FREE);
        rows[T_WATCH] = word(W_M_WATCH), rows[T_LOAD] = word(W_M_LOAD), rows[T_HOWTO] = word(W_M_HOWTO);
        rows[T_LANG] = word(W_M_LANG), rows[T_SOUND] = sound, rows[T_ADVICE] = advice, rows[T_QUIT] = word(W_M_QUIT);
        rows[T_TOGETHER] = word(W_M_TOGETHER);
        for (i = 0, nv = 0; i < T_ROWS; i++)
            if (i != T_TOGETHER || TG_SHOWN) vr[nv] = rows[i], vok[nv] = ok[i], vis[nv++] = i;
        m_py = TG_SHOWN ? 88 : 96, m_top = TG_SHOWN ? 92 : 100, m_row = 9, m_logo = 1;   /* the logo over the top; the rows under it */
        r = menu("", vr, 0, vok, nv, 0, 230);
        m_py = 12, m_top = G_TOP, m_row = G_ROW, m_logo = 0;
        if (r >= 0) r = vis[r];
        if (in.quit || r < 0) {
            if (in.quit) return;
            continue;
        }
        if (r == T_CONT) {
            resume_war(newest);
        } else if (r == T_LOAD) {
            p = place_menu(word(W_M_LOAD_HEAD), 1);
            if (p >= 0) resume_war(p);
        } else if (r == T_HOWTO) {
            how_to();
            backdrop();
        } else if (r == T_LANG) {
            lang = lang ? 0 : 1;
            backdrop();
            save_game();
        } else if (r == T_SOUND) {
            set_volume(volume + (menu_dir < 0 ? -1 : 1));
            save_game();
        } else if (r == T_ADVICE) {
            advice_opt = !advice_opt;
            save_game();
        } else if (r == T_TOGETHER) {
            together_page();
        } else if (r == T_QUIT) {
            return;
        } else {
            if (r == T_CAMP) campaign();
            else if (r == T_FREE) free_game(0);
            else free_game(1);
            if (in.quit) return;
            tune_now("title");
        }
    }
}

void game_run(void)
{
#ifdef PC_MEET
    if (meet_wanted()) {                 /* the head's war for two: no title, the room and the war (pc/head.c) */
        together_head();
        return;
    }
#endif
    backdrop();
    tune_now("title");
    title();
    tune_now(0);
}

int main(int argc, char **argv)
{
    int pak_code;
    if (plat_start(argc, argv)) return 1;
    pak_code = pak_start();
    if (pak_code) {                       /* the window is up: the reason is a box, since a -mwindows program has no console */
        plat_alert(pak_code == 1 ? "MARENOX.DAT is missing: it must lie beside the program.\nMARENOX.DAT mangler: den skal ligge ved programmet."
                   : pak_code == 2 ? "MARENOX.DAT is not a Mare Nox data file: copy the program again.\nMARENOX.DAT er ikke en Mare Nox-fil: kopier programmet igen."
                   : "MARENOX.DAT is damaged: copy the program again.\nMARENOX.DAT er beskadiget: kopier programmet igen.");
        plat_end();
        return 1;
    }
    save_recover();
    base_palette();
    plat_palette(MENU_RGB, MN_BACK, 8);
    load_game();
    set_volume(volume);
    game_run();
    save_game();
    pak_end();
    plat_end();
    return 0;
}
