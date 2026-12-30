/* Mare Nox for Windows, Linux and DOS: one program, 320 x 200 dots in 256 colours. This is the contract between its
 * parts; docs/PC.md says who writes what. C89, no floats, no allocation outside pak_start and the platform. */
#ifndef PC_H
#define PC_H
#include "../core/nox.h"
#include "../core/mission.h"
#include "../core/link.h"                /* the orders as bytes: hand.c makes them, game.c gives them to the engine (net/) */
#include "gen/words.h"                    /* W_*: made by pc/words.py from pc/words.toml and rules/roster.toml */

typedef nox_u8 u8;
typedef nox_u16 u16;
typedef signed short i16;
typedef unsigned int u32;                 /* 32 bits on all three */

/* ---- the platform: sdl.c, dos.c or head.c (no window: a script plays, tests use it) ---- */
#define SCR_W 320
#define SCR_H 200
extern u8 scr[SCR_W * SCR_H];             /* the picture; whoever draws writes here */
typedef struct {
    int x, y;                             /* the pointer, 0..319, 0..199 */
    u8 left, right, middle;               /* held now */
    u8 left_hit, right_hit;               /* pressed since the last plat_frame */
    u8 left_up;                           /* let go since the last plat_frame */
    int wheel;
    u8 held[128];                         /* by K_* or a capital letter or a digit: held now */
    u8 hit[16], n_hit;                    /* keys pressed since the last plat_frame, in order */
    u8 quit;                              /* the window was closed: every loop ends at once */
    u8 closed;                            /* the close was asked (the window's X, or the script's close): a war asks first, Leave the war? */
} Input;
extern Input in;
#define K_ESC 27
#define K_ENTER 13
#define K_SPACE 32
#define K_LEFT 1
#define K_RIGHT 2
#define K_UP 3
#define K_DOWN 4
#define K_CTRL 5
#define K_SHIFT 6
#define K_TAB 9
#define K_PGUP 7                    /* Page Up, Page Down: the panel's list by a page */
#define K_PGDN 8
#define K_ALT 15                    /* Alt: held with a click on the map, the war together's look (docs/MULTIPLAYER.md) */
#define K_BACK 14                   /* Backspace: the join box's last letter (Together, docs/MULTIPLAYER.md) */

int plat_start(int argc, char **argv);    /* 0 when all is well */
void plat_alert(const char *text);        /* a message for the player (a box in the window; printed on a console, head.c, dos.c) */
void plat_end(void);
void plat_palette(const u8 *rgb, int first, int n);        /* 3 bytes of 0..255 a colour */
void plat_frame(void);                    /* shows scr, waits for the next picture (50 to 70 a second), reads the input */
u32 plat_ms(void);                        /* a clock; in head.c it goes 20 ms a plat_frame, so tests are the same every time */
void plat_sound(int on);                  /* 0: the sound's interrupt or thread stands still (while snd.c changes its state) */
const char *plat_file(const char *name);  /* where a file of the game lies */
void plat_full(int on);                  /* the window full screen (1) or not (0); F11 and Alt+Enter in sdl.c, kept in the settings */
int plat_is_full(void);                  /* 1 when the window is full screen; DOS and the headless program have no window: 0 */
const char *plat_save_file(const char *name);   /* where a file of the user lies: saves, settings (sdl.c: the preferences folder) */
int plat_paste(char *to, int size);       /* the clipboard's text (UTF-8, cut to size - 1 bytes); 0 when there is none */
void plat_copy(const char *utf8);         /* puts this text on the system's clipboard (sdl.c); head.c keeps it and prints COPIED for its tests */

/* ---- base.c: the data file, letters, simple drawing ---- */
int pak_start(void);                      /* reads MARENOX.DAT; 0 when all is well, 1 missing, 2 not a data file, 3 damaged (base.c) */
int pak_load(const char *path);           /* the same for the file at path (pak_start gives it the data file's own path) */
void pak_end(void);                       /* gives it back: the last thing the program does */
const u8 *pak(const char *name, u32 *size);                /* 0 when it is not there; size may be 0 */
void box(int x, int y, int w, int h, u8 colour);           /* all of these clip at the edges of the screen */
void frame(int x, int y, int w, int h, u8 colour);
int txt(int x, int y, const char *utf8, u8 colour);        /* the letters' own advance (6 dots, the ae 8: base.c), 8 high; returns the x after it */
int txt_w(const char *utf8);
int txt_big(int x, int y, const char *utf8, u8 colour);     /* the same letters twice as large (16 high): the room code */
int num(int x, int y, long n, u8 colour);
void base_palette(void);                  /* sets colours 0..239 as below */

/* ---- the colours ---- */
#define C_DAY 1                           /* 1..32: art/palette.json in its order: P_* + C_DAY */
#define C_NIGHT 33                        /* the same at night: only the ground's own colours differ */
#define C_SEEN 65                         /* the same where nobody looks now: darker */
#define C_SEEN_NIGHT 97
#define C_TEAM 129                        /* 129..140: four a side, for team0..team3 */
#define C_FREE 144                        /* 144..239: 144-175 the view's, 176-207 the panel's, 208-239 the menu's */
#define C_STORY 240                       /* 240..255: the C64's colours, set by story.c */
enum { P_BLACK, P_INK, P_NIGHT, P_STEEL0, P_STEEL1, P_STEEL2, P_STEEL3, P_WHITE, P_DUST0, P_DUST1, P_DUST2, P_DUST3, P_DUST4,
       P_CYAN0, P_CYAN1, P_CYAN2, P_AMBER0, P_AMBER1, P_AMBER2, P_RED0, P_RED1, P_RUST0, P_RUST1, P_RUST2, P_GREEN0, P_GREEN1,
       P_HELIUM0, P_HELIUM1, P_TEAM0, P_TEAM1, P_TEAM2, P_TEAM3 };
#define COL(p) ((u8)(C_DAY + (p)))

/* ---- the words ---- */
extern u8 lang;                           /* 0 English, 1 Danish */
const char *word(int w);                  /* W_* in the language */
#define NAME_UNIT(k) word(W_UNIT0 + (k))
#define NAME_BLD(k) word(W_BLD0 + (k))
#define SHORT_UNIT(k) word(W_SHORT_U0 + (k))     /* the short names of pc/words.toml (short_KIND), for a cell too narrow for the full one */
#define SHORT_BLD(k) word(W_SHORT_B0 + (k))
#define CELL_NAME_DOTS 36                       /* the name in a war panel cell: at most this many dots wide */
const char *cell_name(int bld, int k);          /* the name a cell shows: the full name when it fits, else the short one */

/* ---- where things stand on the screen ---- */
#define MAP_X 0
#define MAP_Y 8
#define MAP_WW 240                        /* 15 x 12 tiles of 16 dots */
#define MAP_HH 192
#define TILE 16
#define PANEL_X 240                       /* 80 wide, from line 8 down; line 0..7 is the strip with sand, helium, power, clock */
#define SMALL_X 248                       /* the small map: 64 x 64, two dots a tile */
#define SMALL_Y 10

/* ---- view.c: the map ---- */
extern u8 me;                             /* our slot: 0, or 1 in a free war that a test begins with game_me (base.c defines it) */
extern int cam_x, cam_y;                  /* the dot of the map in the window's corner: 0 .. 32 * 16 - MAP_WW (or MAP_HH) */
void view_start(void);                    /* a war begins: the core has been started */
void view_events(void);                   /* once after every nox_tick */
void view_draw(int alpha);                /* the whole map window; alpha 0..255: how far we are into the next tick */
void view_small(void);                    /* the small map with the window's frame */
void view_goals(int n, const u8 *x, const u8 *y, const u8 *r); /* the places of the win line: a blinking frame of 2 r + 1 tiles each */
void view_loses(int n, const u8 *x, const u8 *y, const u8 *r); /* the places of the lose line: the same frames, in red */
void view_look(int tx, int ty);           /* the camera so that this tile is in the middle, kept on the map */
void view_looks(int n, const u8 *x, const u8 *y, u8 colour);   /* a 3 x 3 frame round each tile of the list (the war together's looks) */
void view_partner(int u, u8 colour);   /* a thin frame round a unit that is on the screen */
int view_tile(int sx, int sy, int *tx, int *ty);   /* 1 and the tile when the dot is in the window and inside the wall ring */
int view_unit(int sx, int sy, int slot);  /* the unit of that slot drawn under this dot of the screen, or -1 */
int view_bld(int sx, int sy);             /* the building seen there, or -1 */
void view_icon(int is_bld, int kind, int x, int y, int w, int h, int grey);    /* its picture in a box of the panel */
int view_near(int tx, int ty);            /* 0..255: how near the window's middle: for how loud a thing is */
int view_came_up(int u);
void view_pale(int kind, int x, int y);     /* a house that waits for its answer: the picture of it, pale, where it will stand */
void view_logo(int x, int y);             /* the title's wordmark at x, y (the title menu only) */                /* 1 when a unit's BORN this tick came up from under: it is not a new unit */

/* ---- hand.c: pointer, keys, orders, panel ---- */
extern u8 sel[NOX_UNITS];                 /* 1: chosen; the view marks them */
extern int sel_bld, placing, aiming;      /* a building's number, a kind to place, a building about to fire; -1: none */
extern int drag_on, drag_x0, drag_y0, drag_x1, drag_y1;    /* the box being pulled, in dots of the screen */
extern int want_end;                      /* the player gives up */
extern int speed;                         /* 0 stands still, 1, 2 or 4 */
extern int hand_speed_top;                /* the fastest speed the + key gives: 4 alone, 2 in a war for two (game.c) */
/* Every order of the game leaves hand.c by order_give and nowhere else (docs/MULTIPLAYER.md): the engine takes it into the
 * next bundle, the core carries it out at the next step, and the answer comes to hand_order_done. 1: taken; 0: refused now. */
nox_u8 order_give(const struct link_order *o);
void hand_order_done(nox_u8 seat, const struct link_order *o, nox_u8 answer);   /* the engine's answer (game.c calls it) */
void hand_give_up(void);                  /* the player gives up: order 10 */
void hand_pace_sync(void);                /* a war begins or a save brings it back: pause and speed are ordered as they stand */
void hand_start(void);
int hand_sel_n(void);                   /* tests: how many of our units are chosen */
int hand_chosen(void);                   /* something is chosen or being placed: Esc lets go of it before it opens the war menu */
int hand_saying(void);                   /* a story box is up: the end of a war waits for it to be read */
void hand_frame(void);                    /* once a picture, after plat_frame: input, scrolling */
void hand_tick(void);                     /* once after every nox_tick: messages, alarms, the dead leave the choice */
void hand_draw(void);                     /* strip, panel, messages, pointer; after view_draw */
void hand_goal(const char *utf8);          /* the goal of the mission, on the top line of the map; 0 for none (a free war) */
void hand_over(void);                    /* the war is over: nothing stays chosen or placed, no hint or tag is drawn */
void hand_hold(int on);                  /* the mission must be held: its clock says "hold out" */
void hand_draw_clean(void);               /* the same without the words, messages, hints and pointer: the backdrop of a menu */
void hand_say(const char *utf8);          /* words of a mission: up to 4 rows, "|" ends a row; over the map until pressed or 12 s */
void hand_message(const char *utf8);      /* a short line */
void hand_advice(int on);                /* the advice line in a first free war: on while the war's first 2 minutes last */
int hand_say_get(char *utf8, int n);      /* the words on the map now, copied into utf8 (n bytes); the length, 0 when none */
void hand_say_set(const char *utf8);      /* the words on the map as given, "" for none (a save brings them back) */
/* The waits: our orders that the engine has not answered yet. The sand and helium shown are the core's less what the waits hold. */
int hand_sand_shown(void);
long hand_he4_shown(void);
int hand_waiting(void);                   /* how many orders wait for an answer */
int hand_pale(void);                      /* how many of them are houses (drawn pale) */
int hand_says(const char *word_part);     /* tests: a message on the map has this word in it */

/* ---- snd.c: tunes and effects ---- */
enum { SFX_CHOOSE, SFX_ORDER, SFX_NO, SFX_PLACE, SFX_DONE, SFX_READY, SFX_ALARM, SFX_HIT, SFX_BOOM, SFX_BIGBOOM, SFX_SAND_HOME, SFX_NIGHT,
       SFX_GLASS, SFX_DRIVER, SFX_HAMMER, SFX_SHOT0 };     /* SFX_SHOT0 + kind of unit; SFX_SHOT0 + 18: a turret */
void snd_start(int rate);                 /* called by the platform when it has sound */
void snd_mix(i16 *out, int n);            /* n samples, one channel; called by the platform's sound thread or interrupt */
void snd_tune(const char *name);          /* a file of music/ without .mus; 0: silence. The same tune again: goes on */
void snd_effect(int sfx, int near);       /* near 0..255 */
extern int vol_tune, vol_effect;          /* 0..8 */

/* ---- story.c ---- */
int story_play(const char *name);         /* plays scenes/<name>.scene to its end; returns the last answer (1, 2) or 0 */
int story_still(const char *name, int l, u32 combo, u32 t);   /* one frame of a scene as story_play draws it at that time, key line included (tests) */
int story_backdrop(const char *name, int l, u32 combo, u32 t); /* the same frame without the key line: the title and the setups stand on it */

/* ---- saves.c: saved games: three places by hand, and one the game writes by itself (SAVE_AUTO) ---- */
#define SAVE_PLACES 4
#define SAVE_AUTO 3
#define SAVE_SAY 400                      /* most bytes of the words on the map, with the end */
#define SAVE_MISSIONS 18                  /* the missions in core/missions.h */
#define SAVE_NONE 1                       /* save_info: no file in that place */
#define SAVE_BAD 2                        /* save_info: the file is damaged, cut, longer, or not ours */
#define SAVE_FAIL 3                       /* save_write: the file could not be written; the old save is still there */
typedef struct {
    int kind;                             /* 0 free war, 1 mission */
    int idx, side, map, level, speed, cam_x, cam_y, made, lost;
    int me;                               /* our slot: 0, or 1 in a free war; a save of 0.2 has 0 */
    u32 ticks;                            /* the game time in ticks (a tenth of a second): the war's clock in game.c */
    u32 when;                             /* seconds since 1970 */
    int say_n;
    char say[SAVE_SAY];                   /* the words on the map */
    long core_at;                         /* where the core's bytes begin in the file: set by save_info */
} SaveInfo;
int save_info(int place, SaveInfo *in);   /* 0 when the place holds a whole save (in is filled in) */
int save_write(int place, SaveInfo *in, const u8 *row);   /* the war as it stands; row: the mission's row, or 0 in a free war */
int save_load(int place, const SaveInfo *in, const u8 *row);   /* the war of a save that save_info checked; 0 when all is well */
void save_recover(void);                  /* at the start: a whole NOXn.NEW with no NOXn.SAV is taken as the save */
void save_clear(int place);               /* the place is empty */

/* ---- game.c: main, menus, the war's clock, campaign ---- */
void game_run(void);
int game_in_war(void);                /* 1 while a war is played (a script checks it with expect war) */
nox_u8 game_order(const struct link_order *o);   /* hand.c's orders reach the engine here: 1 taken into the bundle, 0 not now */
void game_counts(long *orders, long *shots, long *deaths);   /* tests: the orders this program gave and the shots and deaths in the war */
void game_lead(int n);                /* tests: the steps an order waits before it is carried out (the engine's lead; alone it is 0) */
int game_wait_box(void);          /* tests: the war together's choice box after a long wait is up */
int game_partner_chosen(void);    /* tests: how many units the partner on our side has chosen */
int hand_sel_unit(int u);           /* 1 when this unit of ours is chosen (the war together sends the chosen ones to the other seat) */
void game_me(int slot);               /* tests: our slot (0 or 1) in the free war begun next; missions are always 0 */

#endif
