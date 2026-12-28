/* Internal state of the rules core. Only the core's own .c files include this. */
#ifndef NOX_INT_H
#define NOX_INT_H

#include "nox.h"

#define NOX_ROWBYTES (NOX_W / 8)       /* one row of sight bits */

/* unit flags */
#define UF_ORDER 1                     /* has a move order */

/* ground numbers (tables.h) */
#define NOX_G_NONE 255

/* ---- units: one array per field, index = unit number ---- */
extern nox_u8 u_kind[NOX_MAX_UNITS];   /* NOX_NONE: empty */
extern nox_u8 u_slot[NOX_MAX_UNITS];   /* 0 or 1 */
extern nox_u8 u_x[NOX_MAX_UNITS];
extern nox_u8 u_y[NOX_MAX_UNITS];
extern nox_u8 u_fx[NOX_MAX_UNITS];     /* tile it came from */
extern nox_u8 u_fy[NOX_MAX_UNITS];
extern nox_u8 u_tx[NOX_MAX_UNITS];     /* order: target */
extern nox_u8 u_ty[NOX_MAX_UNITS];
extern nox_u8 u_cool[NOX_MAX_UNITS];   /* ticks until the next step */
extern nox_u8 u_dir[NOX_MAX_UNITS];    /* heading: 0 E, 1 SE, 2 S ... 7 NE */
extern nox_u8 u_hand[NOX_MAX_UNITS];   /* wall following: 0 none, 1 right, 2 left */
extern nox_u8 u_blk[NOX_MAX_UNITS];    /* ticks without a direct step */
extern nox_u8 u_flags[NOX_MAX_UNITS];
extern nox_u8 u_hp[NOX_MAX_UNITS];

/* ---- buildings ---- */
extern nox_u8 b_kind[NOX_MAX_BLDS];
extern nox_u8 b_slot[NOX_MAX_BLDS];
extern nox_u8 b_x[NOX_MAX_BLDS];
extern nox_u8 b_y[NOX_MAX_BLDS];
extern nox_u8 b_hp[NOX_MAX_BLDS];
extern nox_u8 b_flags[NOX_MAX_BLDS];   /* bit 0: standing */

/* ---- the map ---- */
extern nox_u8 m_ground[NOX_TILES / 2]; /* 4 bits a tile: low nibble first */
extern nox_u8 m_amount[NOX_TILES];     /* sand loads left, or boulder hp */
extern nox_u8 m_occ[NOX_TILES];        /* 0, unit + 1, or 0x80 | building */
extern nox_u8 m_rowboulder[NOX_H];     /* boulders in each row */
extern const nox_u8 *m_route[2];       /* [0] walkers (legs, wheels), [1] air and dig */

/* ---- sight, per slot: rows of bits ---- */
extern nox_u8 s_vis[2][NOX_H][NOX_ROWBYTES];   /* seen now */
extern nox_u8 s_seen[2][NOX_H][NOX_ROWBYTES];  /* ever seen */

/* ---- time, sun, rng, slots, changes ---- */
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

/* ---- helpers, in nox.c ---- */
nox_u8 ground_at(nox_u16 t);
void dirty_add(nox_u16 t);

/* ---- movement, move.c ---- */
nox_u8 move_class_ok(nox_u8 mv, nox_u16 t);
void unit_step(nox_u8 u);

/* ---- sight and shadow, see.c ---- */
nox_u8 in_shadow_row(int y);
void see_refresh(nox_u8 slot);

#define TILE(x, y) ((nox_u16)(((y) << NOX_WS) | (x)))
#define AREA(x, y) ((nox_u8)((((y) >> 3) << NOX_AWS) | ((x) >> 3)))

#endif
