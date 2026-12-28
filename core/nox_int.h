/* Internal state of the rules core. Only the core's own .c files include this.
 * Sizes are for the C64 build: 80 units, 48 buildings, 64 x 64 map. */
#ifndef NOX_INT_H
#define NOX_INT_H

#include "nox.h"

#define NOX_ROWBYTES (NOX_W / 8)       /* one row of sight bits */

/* unit flags */
#define UF_ORDER 1                     /* has a move order */

/* building flags */
#define BF_DONE 1                      /* finished: works, sees, gives power */

/* unit jobs (collectors: mote, hauler) */
#define JOB_NONE 0
#define JOB_OUT 1                      /* going to the field */
#define JOB_LOAD 2                     /* loading sand at the field */
#define JOB_HOME 3                     /* going to the dock of the home building */
#define JOB_UNLOAD 4                   /* unloading at the dock */

/* target codes: a unit number (0..79), or TGT_BLD | building number, or NOX_NONE */
#define TGT_BLD 0x80

/* ---- tuning of the rules that are not in the roster (see core/README.md) ---- */
#define NOX_SEEK_PER_TICK 8            /* target seeks a tick, all sides */
#define NOX_SEEK_WAIT 3                /* ticks before a unit seeks again after none was found */
#define NOX_SIG_MAX 16                 /* signal sources a side can have (cores, masts, relays) */
#define NOX_QMAX 3                     /* queued packs a building can hold */
#define NOX_HIVE_MOTES 4               /* motes a hive keeps */
#define NOX_GLASS_TICKS 1800           /* 180 s between two charges of the Burning Glass */
#define NOX_DRIVER_TICKS 600           /* 60 s between two shots of the Mass Driver */
#define NOX_GLASS_FIRE 40              /* the glass fires after 4 s */
#define NOX_GLASS_DMG 160
#define NOX_DRIVER_DMG 90
#define NOX_DRIVER_SAND 100
#define NOX_POD_EVERY 2                /* pad: one heal every 2 ticks */
#define NOX_POD_PER_SAND 5             /* pad: 5 hp for 1 sand */
#define NOX_MEND_EVERY 10              /* mender: 4 hp every 10 ticks */
#define NOX_VET_EVERY 20               /* veteran after 5 kills: 1 hp every 20 ticks */
#define NOX_TRIP_MAX 200               /* collectors: ticks a trip may take before it is given up (20 s) */

/* ---- units: one array per field, index = unit number ---- */
extern nox_u8 u_kind[NOX_MAX_UNITS];   /* NOX_NONE: empty */
extern nox_u8 u_slot[NOX_MAX_UNITS];   /* 0 or 1 */
extern nox_u8 u_x[NOX_MAX_UNITS];
extern nox_u8 u_y[NOX_MAX_UNITS];
extern nox_u8 u_fx[NOX_MAX_UNITS];     /* tile it came from */
extern nox_u8 u_fy[NOX_MAX_UNITS];
extern nox_u8 u_tx[NOX_MAX_UNITS];     /* order: target */
extern nox_u8 u_ty[NOX_MAX_UNITS];
extern nox_u8 u_cool[NOX_MAX_UNITS];   /* ticks until the next step / job step */
extern nox_u8 u_dir[NOX_MAX_UNITS];    /* heading: 0 E, 1 SE, 2 S ... 7 NE */
extern nox_u8 u_hand[NOX_MAX_UNITS];   /* wall following: 0 none, 1 right, 2 left */
extern nox_u8 u_blk[NOX_MAX_UNITS];    /* ticks without a direct step */
extern nox_u8 u_flags[NOX_MAX_UNITS];
extern nox_u8 u_hp[NOX_MAX_UNITS];
extern nox_u8 u_rel[NOX_MAX_UNITS];    /* ticks until the next shot */
extern nox_u8 u_tgt[NOX_MAX_UNITS];    /* target code */
extern nox_u8 u_kills[NOX_MAX_UNITS];
extern nox_u8 u_job[NOX_MAX_UNITS];    /* collectors: JOB_* */
extern nox_u8 u_load[NOX_MAX_UNITS];   /* collectors: sand carried */
extern nox_u8 u_dark[NOX_MAX_UNITS];   /* collectors: dark sand carried (part of load) */
extern nox_u8 u_home[NOX_MAX_UNITS];   /* collectors: home building; crew: none */
extern nox_u8 u_seek[NOX_MAX_UNITS];   /* ticks before the next seek */
extern nox_u8 u_aux[NOX_MAX_UNITS];    /* mender and veteran heal timer */
extern nox_u8 u_carry[NOX_MAX_UNITS];  /* crew: vehicle sand to give back at a landing or bay */
extern nox_u8 u_try[NOX_MAX_UNITS];    /* collectors: failed trips to the field; the next sand tile is tried */
extern nox_u8 u_trip[NOX_MAX_UNITS];   /* collectors: ticks on the current trip */

/* ---- buildings ---- */
extern nox_u8 b_kind[NOX_MAX_BLDS];
extern nox_u8 b_slot[NOX_MAX_BLDS];
extern nox_u8 b_x[NOX_MAX_BLDS];
extern nox_u8 b_y[NOX_MAX_BLDS];
extern nox_u8 b_hp[NOX_MAX_BLDS];
extern nox_u8 b_flags[NOX_MAX_BLDS];   /* BF_DONE */
extern nox_u16 b_left[NOX_MAX_BLDS];   /* ticks of construction left */
extern nox_u8 b_qn[NOX_MAX_BLDS];      /* packs queued */
extern nox_u8 b_qk[NOX_MAX_BLDS * NOX_QMAX];  /* queued kinds, head first */
extern nox_u16 b_pl[NOX_MAX_BLDS];     /* ticks left on the head pack */
extern nox_u8 b_pn[NOX_MAX_BLDS];      /* units of the head pack still to come out */
extern nox_u8 b_fx[NOX_MAX_BLDS];      /* collectors: field tile */
extern nox_u8 b_fy[NOX_MAX_BLDS];
extern nox_u16 b_chg[NOX_MAX_BLDS];    /* big weapons: charge ticks */
extern nox_u8 b_bt[NOX_MAX_BLDS];      /* glass: ticks until it fires, 0 none */
extern nox_u8 b_bx[NOX_MAX_BLDS];      /* glass: target */
extern nox_u8 b_by[NOX_MAX_BLDS];
extern nox_u8 b_rel[NOX_MAX_BLDS];     /* turrets: ticks until the next shot */
extern nox_u8 b_tgt[NOX_MAX_BLDS];     /* turrets: target code */
extern nox_u8 b_seek[NOX_MAX_BLDS];    /* turrets: ticks before the next seek */
extern nox_u8 b_pad[NOX_MAX_BLDS];     /* pads: heals since the last sand paid */

/* ---- the map ---- */
extern nox_u8 m_ground[NOX_TILES / 2]; /* 4 bits a tile: low nibble first */
extern nox_u8 m_amount[NOX_TILES];     /* sand loads left, or boulder hp */
extern nox_u8 m_occ[NOX_TILES];        /* 0, unit + 1, or 0x80 | building */
extern nox_u8 m_rowboulder[NOX_H];     /* boulders in each row */
extern const nox_u8 *m_route[2];       /* [0] walkers (legs, wheels), [1] air and dig */

/* ---- sight, per slot: rows of bits ---- */
extern nox_u8 s_vis[2][NOX_H][NOX_ROWBYTES];   /* seen now */
extern nox_u8 s_seen[2][NOX_H][NOX_ROWBYTES];  /* ever seen */

/* ---- sides (slots) ---- */
extern nox_u16 g_sand[2];              /* bank: sand */
extern nox_u16 g_he4[2];               /* bank: helium in quarters (1 per dark sand) */
extern nox_u16 g_made[2];              /* power made, this tick */
extern nox_u16 g_used[2];              /* power used, this tick */
extern nox_u8 g_lack[2];               /* 1 when used > made: half pace */
extern nox_u8 g_nb[2];                 /* buildings standing or building */
extern nox_u8 g_had[2];                /* the side has had a building (the game can end) */
extern nox_u8 g_ai[2];                 /* computer player on */
extern nox_u8 g_sig_n[2];              /* signal sources, rebuilt when g_sig_dirty */
extern nox_u8 g_sig_x[2][NOX_SIG_MAX];
extern nox_u8 g_sig_y[2][NOX_SIG_MAX];
extern nox_u8 g_sig_r[2][NOX_SIG_MAX];
extern nox_u8 g_sig_dirty;

/* ---- time, sun, rng, slots, changes, end ---- */
extern nox_u16 g_tick;
extern nox_u8 g_sun_t;                 /* ticks into the current sun step */
extern nox_u8 g_band;                  /* top row of the shadow band */
extern nox_u16 g_rng;
extern nox_u8 g_ready;
extern nox_u8 g_side_slot[3];          /* side id -> slot, NOX_NONE when not playing */
extern nox_u8 g_slot_side[2];
extern nox_u16 g_dirty[NOX_DIRTY_MAX];
extern nox_u8 g_ndirty;
extern nox_u8 g_dirty_all;
extern nox_u8 g_seeks;                 /* seeks left this tick */
extern nox_u8 g_over;
extern nox_u8 g_winner;

/* ---- helpers, in nox.c ---- */
nox_u8 ground_at(nox_u16 t);
void set_ground(nox_u16 t, nox_u8 g);
void dirty_add(nox_u16 t);
nox_u8 unit_make(nox_u8 kind, nox_u8 slot, nox_u8 x, nox_u8 y);
nox_u8 find_done(nox_u8 kind, nox_u8 slot);
nox_u8 find_near_done(nox_u8 kind, nox_u8 slot, int x, int y);
nox_u8 home_for(nox_u8 kind, nox_u8 slot, nox_u8 x, nox_u8 y);
int ring_free(nox_u8 mv, int x0, int y0, int w, int h, int rmin, int rmax, int *ox, int *oy);

/* ---- movement, move.c ---- */
nox_u8 move_class_ok(nox_u8 mv, nox_u16 t);
void unit_step(nox_u8 u);
nox_u8 in_signal(nox_u8 slot, int x, int y);

/* ---- sight and shadow, see.c ---- */
nox_u8 in_shadow_row(int y);
void see_refresh(nox_u8 slot);

/* ---- economy, econ.c ---- */
void power_tick(void);
void sig_build(void);
void bld_tick(void);
nox_u8 bld_place(nox_u8 slot, nox_u8 kind, nox_u8 x, nox_u8 y, nox_u8 done);
void bld_finish(nox_u8 b);
void job_step(nox_u8 u);
nox_u8 place_ok(int x, int y, int w, int h);

/* ---- fighting, fight.c ---- */
void fight_tick(void);
void heal_tick(void);
void kill_unit(nox_u8 j, nox_u8 killer);
void kill_bld(nox_u8 b);
void area_hit(int x0, int y0, int w, int h, nox_u8 dmg);

/* ---- computer player, ai.c ---- */
void ai_tick(void);

#define TILE(x, y) ((nox_u16)(((y) << NOX_WS) | (x)))
#define AREA(x, y) ((nox_u8)((((y) >> 3) << NOX_AWS) | ((x) >> 3)))

#endif
