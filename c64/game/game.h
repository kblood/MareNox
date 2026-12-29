/* The C64 game: what its parts share. The rules are core/ (nox.h); this is the picture, the hand and the sound.
 *
 * Memory: see link.ld. Screen (VIC bank 3): $C000 the soft stack, $C400 the screen, $C800 the map's letters,
 * $D000 the panel's letters and $D800 the sprites (memory under the chips: the VIC sees it, the program must
 * set $01 to $34 to write there). */
#ifndef GAME_H
#define GAME_H
#include "nox.h"
#include "gen.h"

typedef nox_u8 u8;
typedef nox_u16 u16;
typedef signed char i8;
typedef int i16;

/* What runs only at the start of a war lies in the cartridge and is copied to $E000, where the rules' ways lie afterwards:
 * they are empty then. Call it through war_new (main.c), after cold(). */
#define COLD __attribute__((noinline, section(".cold")))
/* The same, but it stays while a saved war is read into the ways' place ($F000 on); late() lies over it afterwards. */
#define COLD2 __attribute__((noinline, section(".resume")))
/* What never runs at the start of a war: it lies behind the ways and is copied there when the start is done. */
#define LATE __attribute__((noinline, section(".late")))

#define ME 0                              /* the player's slot; the computer has the other */

/* Remainders with no division: the compiler turns a loop of subtractions into a call of the library's division (about 100
 * bytes each, and the C64 has little room). Each is exact for every byte it is given. */
__attribute__((noinline, unused)) static u8 mod3_small(u8 x)    /* 4 is 1 mod 3: three folds leave at most 7 */
{
    x = (u8)((x & 3) + (x >> 2));
    x = (u8)((x & 3) + (x >> 2));
    x = (u8)((x & 3) + (x >> 2));
    if (x >= 3) {
        x = (u8)(x - 3);
    }
    if (x >= 3) {
        x = (u8)(x - 3);
    }
    return x;
}
__attribute__((noinline, unused)) static u8 mod6_small(u8 x)    /* the residue mod 3, and the parity picks 0-2 or 3-5 */
{
    u8 c = mod3_small(x);
    if ((c & 1) != (x & 1)) {
        c = (u8)(c + 3);
    }
    return c;
}
#if NOX_SUN_LOOP < 32 || NOX_SUN_LOOP > 63
#error "mod_wide: needs 8 times the divisor above 255 (n from 32 to 63)"
#endif
__attribute__((noinline, unused)) static u8 mod_wide(u8 x, u8 n) /* n from 32 to 63: restoring division, three steps */
{
    u16 r = x, d = n;
    if (r >= 4 * d) {
        r -= 4 * d;
    }
    if (r >= 2 * d) {
        r -= 2 * d;
    }
    if (r >= d) {
        r -= d;
    }
    return (u8)r;
}

/* ---- the screen ---- */
#define SCREEN ((u8 *)0xC400)
#define COLOUR ((u8 *)0xD800)
#define CHARSET ((u8 *)0xC800)
#define PANEL_LETTERS ((u8 *)0xD000)
#define SPRITES ((u8 *)0xD800)
#define SPRITE_0 0x60                     /* the pointer of the first sprite picture */
#define SPRITE_PTR ((volatile u8 *)0xC7F8)
#define COLS 40
#define ROWS 20                           /* of the map; the panel has the five below */
#define MAPL (2 * NOX_W)                  /* letters across the map */
#define VX_MAX (MAPL - COLS)
#define VY_MAX (MAPL - ROWS)
#define MC 8                              /* this bit of a colour: the cell is multicolour */

/* the map's letters: 14 grounds of 4, the unseen, then the store of pictures, 4 letters a group */
#define SLOT_BLACK 56
#define SLOT_STORE 60
#define GROUPS 49

/* ---- low.s ---- */
/* n bytes (1 to 255) from the cartridge: bank, address $8000 to $BFFF */
void cart_get(void *to, u8 bank, u16 at, u8 n);
/* n bytes into the memory under the chips */
void under_put(void *to, const void *from, u8 n);
void irq_start(void);
__attribute__((noreturn)) void leave(void);
extern volatile u8 frames;                /* pictures shown, by the raster interrupt */
extern volatile u8 panel_seen;            /* 1: the raster has passed the map's last line since it was cleared */
/* the pointer: x in dots of 2 (0 to 159), y in lines (0 to 199) */
extern volatile u8 hand_x, hand_y;
extern volatile u8 hand_want;             /* bits as the joystick: up 1, down 2, left 4, right 8: pushes at the edge */
extern volatile u8 hand_ev;               /* bit 0: fire went down (at down_x, down_y); bit 1: it came up (at up_x, up_y); bit 2: let go */
extern volatile u8 down_x, down_y, up_x, up_y;
extern volatile u8 hand_fire;             /* 1: fire is held */
extern volatile u8 hand_still;            /* pictures since anybody touched joystick, mouse or keys, stops at 255 */
/* the night: the map's colours at the top, and from line sh_line (0: the same all the way) */
extern volatile u8 new_ready, new_line, new_top_bg, new_top_mc, new_low_bg, new_low_mc;
extern volatile u8 tune_bank;             /* the tune's bank; 0: silence */
extern volatile u8 tune_start;            /* 1: begin it */
extern volatile u8 spr_hi;                /* bits 1 to 7: the ninth bit of the sprites' x */
extern volatile u8 sfx;                   /* 1 to SFX_N: make this sound now */
#define SFX_SHOT 1
#define SFX_BOOM 2
#define SFX_CLICK 3
#define SFX_READY 4
#define SFX_NO 5

/* the map's cells one letter to a side; the edge that comes in is not touched */
void shift(u8 where);
#define SHIFT_LEFT 0
#define SHIFT_RIGHT 3
#define SHIFT_UP 6
#define SHIFT_DOWN 9

/* ---- view.c ---- */
extern u8 vx, vy;                         /* the map's letter in the screen's upper left */
extern u8 sel[NOX_UPS];                   /* 1: the unit is chosen */
extern u8 v_on[NOX_UNITS], v_x[NOX_UNITS], v_y[NOX_UNITS];  /* what is drawn, in letters */
extern u8 all_seen;                       /* 1: a demo: no fog */
void view_start(void);                    /* a new game: everything from nothing */
void view_ground(void);                   /* rebuild cached ground letters after a load */
void view_all(void);                      /* the whole map again */
void view_tick(void);                     /* after nox_tick */
u8 view_scroll(u8 want);                  /* one letter; 1 when it moved */
void view_repaint(u8 unit);               /* its colour changed */
void view_night(void);
void view_goal(void);
void goal_start(void);
void sprite_put(u8 nr, u16 x, u8 y, u8 on);
extern u8 tips;                          /* a free war's tips that have been said */
extern u8 goal_on, goal_x, goal_y, dragging;      /* the task's place, in tiles */
void ghost(u8 on);

/* ---- panel.c ---- */
void panel_start(void);
void panel_mini(void);                    /* one row of the small map */
void panel_words(void);                   /* the words that changed */
void say(u8 row, u8 col, u8 wide, u8 colour, const char *text);
void say_text(u8 row, u8 col, u8 wide, u8 colour, u8 id);
void say_number(u8 row, u8 col, u8 wide, u8 colour, u16 n);

/* ---- hand.c ---- */
void hand_start(void);
void hand_do(void);                       /* what the player has pressed */
void hand_tick(void);
extern u8 bld_now;                        /* the chosen building, NOX_NONE */
extern u8 n_sel;
void radio(u8 nr, u8 ticks);              /* words of the mission, for so long or until the button is pressed on them */

/* ---- main.c ---- */
extern u8 demo;
extern u8 comp_level;                     /* the free war's computer: 0 easy (the first choice), 1 normal, 2 hard */
extern u8 war;                            /* which of the side's six, 0 to 5; from FREE_WAR on a war without a task on map war - FREE_WAR */
#define FREE_WAR 6
void war_new(u8 me, u8 other, u8 is_demo);   /* a war of nobody's: the demo; else mission `war` of side me */
extern u8 msn_bank;                       /* where the mission lies: bank, page */
extern u16 msn_at;
void war_story(u8 side, u8 nr);           /* the film before a war; the war comes after it */
void war_over(void);                      /* somebody has won: the film after it, and what comes then */
#endif
