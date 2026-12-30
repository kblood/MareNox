/* What the core's own files share. */
#ifndef NOX_INT_H
#define NOX_INT_H
#include "nox.h"

typedef nox_u8 u8;
typedef nox_u16 u16;

/* the tests count the cycles of each part of a tick */
#ifdef NOX_PROF
extern void nox_mark(nox_u8 part);
#define MARK(n) nox_mark(n)
#else
#define MARK(n)
#endif

/* what runs only at the start of a war: the C64 keeps it in the cartridge until then */
#ifndef NOX_COLD
#define NOX_COLD
#endif
/* what never runs at the start of a war: on the C64 it lies where the start was */
#ifndef NOX_LATE
#define NOX_LATE
#endif
/* NOX_HIGH: code the computer player's decisions never call directly. The C64 puts it above $A000, where those decisions,
 * which run from the cartridge, cannot see it: what they read must lie below. */
#ifndef NOX_HIGH
#define NOX_HIGH
#endif

#define SHUT_AIR 0x40
#define SHUT_WALK 0x80
#define GROUND(t) (m_ground[t] & 7)
/* a goal: inside the wall (the outermost ring of tiles is never a place to stand or drive to) */
#define NOX_INNER(x, y) ((nox_u8)((x) - 1) < NOX_W - 2 && (nox_u8)((y) - 1) < NOX_W - 2)

/* ---- numbers of the rules that are not in the roster ---- */
#define SEEKS 3                /* target searches a side, a tick */
#define ACTS 6                 /* units of a side that act in one tick; the rest wait for the next */
#define NODES 20               /* tiles of a way field worked out in a quiet tick, one less for each act */
#define FIELDS 6               /* way fields kept */
#define IDLE 8                 /* ticks between two looks of a unit that stands */
#define HELP_NEAR 7            /* tiles: so near idle fighters come to help */
#define HELP_TICKS 12          /* so long a call for help is heard: every idle one looks once in 8 */
#define FOG_FRESH 3            /* a seen cell stays seen 16 to 32 ticks */
#define HIVE_MOTES 4
/* a radius of t tiles, in cells of fog (rounded to the nearest cell): 10 is 5 cells on the 32 x 32 map */
#define SIG_CELLS(t) ((u8)(((t) + ((1 << NOX_FS) / 2)) >> NOX_FS))
#define NEAR_BASE 6            /* Mandate and Remnant build within so many tiles of their own */
#define GLASS_CHG 225          /* x 8 ticks = 180 s */
#define DRIVER_CHG 75          /* 60 s */
#define HAMMER_CHG 150         /* 120 s */
#define GLASS_DMG 160
#define DRIVER_DMG 90
#define DRIVER_SAND 100
#define HAMMER_DMG 120
#define MOLE_DMG 20
#define MINE_DMG 30
#define REST 10                /* looks of 8 ticks a hopper stands before it flies again; a pad: a third */

/* jobs of a collector */
#define JOB_NONE 0
#define JOB_OUT 1
#define JOB_LOAD 2
#define JOB_HOME 3
#define JOB_UNLOAD 4
/* and of others */
#define JOB_SHAFT 5            /* on its way to a shaft, or in the tunnel; u_home: where it comes up */
#define JOB_RIDE 6             /* under: taken along by u_home */

/* units: more fields */
extern u8 u_tx[NOX_UNITS], u_ty[NOX_UNITS];  /* where the order goes */
extern u8 u_shot[NOX_UNITS];                 /* low byte of the tick when it may shoot again */
extern u8 u_prey[NOX_UNITS];                 /* the one it was told to attack */
extern u8 u_stuck[NOX_UNITS];
extern u8 u_way[NOX_UNITS];                  /* its way field, NOX_NONE: straight on */
extern u8 u_job[NOX_UNITS];
extern u8 u_home[NOX_UNITS];

extern u8 b_fx[NOX_BLDS], b_fy[NOX_BLDS];    /* where its collectors gather */
extern u8 b_dx[NOX_BLDS], b_dy[NOX_BLDS];    /* its door: a free tile beside it */
extern u8 b_tgt[NOX_BLDS], b_wake[NOX_BLDS];
extern u8 b_ax[NOX_BLDS], b_ay[NOX_BLDS], b_aim[NOX_BLDS];

extern u8 c_unit[NOX_NUNITS];                /* how many there are of each kind; a kind has one side */
extern u8 c_bld[NOX_NBLDS];                  /* finished ones */
extern u8 g_nb[2];
extern u8 g_now;                             /* low byte of the tick */
extern u16 g_tick;
extern u8 g_seeks, g_busy;
extern u8 g_power;                           /* 1: count the power again */
extern u8 g_lack[2];
extern u8 g_ai[2];
extern u8 g_utop[2], g_btop[2];              /* one past the last used number */
extern u8 g_alarm[2], g_alx[2], g_aly[2];    /* a building of the side was hit, and by whom */
extern u8 g_help[2], g_hx[2], g_hy[2];       /* ticks left of a call for help, and where the one who shoots is */
extern u16 g_rng;
extern u8 g_third;                           /* the enemy's slot takes things of the third side too */
extern u8 g_won, g_live;

extern const int D8[8];
extern const u8 SQ[12];                      /* squares */
extern const u8 R2[12];                      /* r * r + r */

/* nox.c */
void event(u8 what, u8 a, u8 b, u8 c);
u8 unit_new(u8 kind, u8 x, u8 y);
u8 unit_put(u8 slot, u8 kind, u8 x, u8 y);
void unit_stand(u8 u, u8 x, u8 y);           /* it is on the map there and rests */
u16 room_near(u8 kind, u8 x, u8 y);          /* the nearest tile where one can stand, 0: none within 6 */
u8 far(u8 a, u8 b);
u8 steps(u8 u, u8 x, u8 y);                  /* tiles from a unit to there */
void unit_gone(u8 u);
u8 random8(void);

u8 slot_of(u8 side);

/* mission.c */
#ifdef NOX_MISSIONS
void mission_tick(void);
void mission_gone(u8 code);
void mission_reset(void);
u16 mission_sum(void);
#endif

/* way.c */
void way_reset(void);
void way_tick(void);
void way_changed(void);
u8 way_ask(u8 tx, u8 ty, u8 shut);           /* shut may have way_turn's bit added */
u8 way_turn(u8 slot);                        /* the bit to ask with: slot 1 in a free war */
u8 way_dir(u8 f, u16 t);                     /* 0..7, 8: there, 0xFE: not known yet, 0xFF: no way */

/* move.c */
void unit_step(u8 u);
void unit_goto(u8 u, u8 mode, u8 x, u8 y);
void unit_send(u8 u, u8 mode, u8 x, u8 y);   /* a player's order: with tunnels and mines */
u8 unit_leaves(u8 u);                        /* 1: it went under or took off instead of a step */
void unit_away(u8 u);                        /* the next step of one who is under or in the air */
u8 shaft_near(u8 slot, u8 x, u8 y);

/* see.c */
void see_mark(u8 slot, u8 cell, u8 sight, u8 y);
void see_tick(void);
void sig_disc(u8 cell, u8 r, u8 add);
u8 see_ever(u8 slot, u8 cell);

/* fight.c */
void unit_act(u8 u);
void turret_act(u8 b);
void hurt(u8 target, u8 dmg, u8 by);
void area_hit(u8 x, u8 y, u8 w, u8 h, u8 dmg);
void house_hit(u8 j, u8 end, u8 x, u8 y, u8 w, u8 h, u8 dmg);

/* work.c */
void job_act(u8 u);
u8 beside(u8 u, u8 b);
u8 sand_near(u8 x, u8 y, u8 from, u8 r, u8 *ox, u8 *oy);
void bld_tick(void);
void bld_gone(u8 b);
u8 bld_put(u8 kind, u8 x, u8 y, u8 left);    /* free; left: building time, 4 ticks each */
void power_count(void);

/* ai.c */
void ai_tick(u8 slot);
void ai_reset(void);
u16 ai_pay(u8 slot, u16 n);                  /* the sand a load of n brings home for the slot's level */
u8 ai_dig(u8 slot);                         /* ticks a Remnant digger waits between two grains it digs home, for the slot's level */

/* Saved games (save.c, -DNOX_SAVE): a state hands its variables over, one call of h for each: n items at p, each w bytes (1: bytes;
 * 2: whole numbers, written low byte first). Saving and loading go through the same calls. */
#if defined(NOX_SAVE) || defined(NOX_SAVE_FIELDS)
typedef void (*save_fn)(void *p, nox_u16 n, nox_u8 w);
#ifdef NOX_SAVE_FIELDS
/* The C64 binds these addresses in the game link, then puts the lists in its save overlay.
 * The 6502 is little-endian, so the byte count is sufficient for both kinds of field. */
struct save_field { void *p; nox_u16 bytes; };
#define STATE_BEGIN(name) __attribute__((used, section(".savefields." #name))) \
    const struct save_field name##_fields[] = {
#define SV8(x) { &(x), sizeof(x) },
#define SV16(x) SV8(x)
#define STATE_END { 0, 0 } };
#else
#define STATE_BEGIN(name) NOX_LATE void name(save_fn h) {
#define SV8(x) h((void *)&(x), (nox_u16)sizeof(x), 1);
#define SV16(x) h((void *)&(x), (nox_u16)(sizeof(x) / 2), 2);
#define STATE_END }
#endif
#ifdef NOX_SAVE
void save_list(save_fn h);                   /* save.c: the whole list of a save, in its order (the sum and the tests use it) */
void nox_state(save_fn h);                   /* nox.c: units, buildings, ground, fog, sides, the clock */
void way_state(save_fn h);                   /* way.c */
void ai_state(save_fn h);                    /* ai.c */
#ifdef NOX_MISSIONS
void mission_state(save_fn h);               /* mission.c */
nox_u8 mission_nr(void);                     /* mission.c: the number the caller gave for this war, NOX_NONE: none */
#endif
#endif
#endif

#endif
