/* The stand-in world for the C64 view: a made-up ground, 24 buildings on a grid, and 80 units that walk about between free tiles.
   It keeps no rules: no sand, no fights, no sides at war. The real core will replace it behind world.h. */
#include "world.h"

#define MAP 64
#define BLD_COL_STEP 10
#define BLD_ROW_STEP 18

typedef struct {
    u8 x, y;         /* letters, as the unit is drawn */
    u8 hx, hy;       /* the tile it stands on (and reserves) */
    u8 tx, ty;       /* the tile it walks to, if moving */
    u8 moving;
    u8 timer;        /* ticks until its next letter step */
    u8 dir, frame;
    u8 type;
    u8 pad[5];                       /* 16 bytes: indexing by shift, not by multiply */
} Mover;

/* tile flags: bits 0-4 the building plus one, bit 7 a unit stands on or walks to it */
static u8 tiles[MAP * MAP];
static const u8 bit_of[8] = {1, 2, 4, 8, 16, 32, 64, 128};
static u8 moved[(WORLD_UNITS + 7) / 8];     /* bit i: unit i walked since it was last asked */
static Mover mv[WORLD_UNITS];
static u8 bx[WORLD_BUILDINGS], by[WORLD_BUILDINGS];
static u16 rng = 0xACE1;

#define TILE(x, y) tiles[(u16)(y) * MAP + (x)]

static u8 rnd(void) {
    rng ^= rng << 7;
    rng ^= rng >> 9;
    rng ^= rng << 8;
    return (u8)rng;
}

static u8 hash(u8 a, u8 b) {
    u16 v = (u16)a * 31u + (u16)b * 17u + 7u;
    v ^= v << 3;
    v ^= v >> 5;
    return (u8)v;
}

u8 world_ground(u8 tx, u8 ty) {
    u8 region = hash(tx >> 3, ty >> 3) & 15;
    u8 h = hash(tx, ty);
    if ((h & 15) == 0) return 10;                   /* a boulder now and then */
    if (region < 6) return h & 3;                   /* dust 0 to 3 */
    if (region < 9) return (h & 3) == 3 ? 4 : 4 + (h & 3);   /* sand 4 to 6 */
    if (region == 9) return 7;                      /* dark sand */
    if (region < 13) return (h & 1) ? 9 : 8;        /* rock, alone or among rock */
    if (region == 13) return 13;                    /* crater rim */
    if (region == 14) return 11;                    /* ice */
    return 12;                                      /* scorch */
}

static u8 free_tile(u8 tx, u8 ty) {
    return tx < MAP && ty < MAP && (TILE(tx, ty) & 0x9F) == 0;
}

void world_init(void) {
    for (u8 i = 0; i < WORLD_BUILDINGS; i++) {
        bx[i] = 4 + (i % 6) * BLD_COL_STEP;
        by[i] = 6 + (i / 6) * BLD_ROW_STEP;
        u8 w = gen_bld_w[i], h = gen_bld_h[i];
        for (u8 dy = 0; dy < h; dy++)
            for (u8 dx = 0; dx < w; dx++) TILE(bx[i] + dx, by[i] + dy) = (u8)(i + 1);
    }
    for (u8 i = 0; i < WORLD_UNITS; i++) {
        Mover *m = &mv[i];
        u8 tx, ty;
        do {
            tx = rnd() & 63;
            ty = rnd() & 63;
        } while (!free_tile(tx, ty));
        TILE(tx, ty) |= 0x80;
        m->hx = m->tx = tx;
        m->hy = m->ty = ty;
        m->x = tx * 2;
        m->y = ty * 2;
        m->type = (u8)((i % 3) * 6 + (i / 3) % 6);
        m->timer = 1 + rnd() % gen_unit_pace[m->type];
        m->dir = rnd() & 3;
    }
}

static void walk(Mover *m) {
    if (m->moving) {
        /* One letter step toward the tile it walks to; the frame alternates with each step. */
        u8 gx = m->tx * 2, gy = m->ty * 2;
        if (m->x != gx) {
            if (m->x < gx) { m->x++; m->dir = 1; } else { m->x--; m->dir = 3; }
        } else if (m->y != gy) {
            if (m->y < gy) { m->y++; m->dir = 2; } else { m->y--; m->dir = 0; }
        }
        m->frame ^= 1;
        if (m->x == gx && m->y == gy) {
            TILE(m->hx, m->hy) &= 0x7F;             /* the tile it left is free */
            m->hx = m->tx;
            m->hy = m->ty;
            m->moving = 0;
        }
        return;
    }
    /* Idle: choose a free neighbour tile to walk to. */
    u8 d = rnd() & 3;
    u8 nx = m->hx, ny = m->hy;
    if (d == 0 && ny > 0) ny--;
    else if (d == 1) nx++;
    else if (d == 2) ny++;
    else if (d == 3 && nx > 0) nx--;
    else return;
    if (!free_tile(nx, ny)) return;
    TILE(nx, ny) |= 0x80;
    m->tx = nx;
    m->ty = ny;
    m->moving = 1;
}

void world_tick(void) {
    for (u8 i = 0; i < WORLD_UNITS; i++) {
        Mover *m = &mv[i];
        if (--m->timer) continue;
        m->timer = gen_unit_pace[m->type];
        walk(m);
        moved[i >> 3] |= bit_of[i & 7];
    }
}

u8 world_moved(u8 byte) {
    u8 bits = moved[byte];
    moved[byte] = 0;
    return bits;
}

void world_unit(u8 i, Unit *u) {
    const Mover *m = &mv[i];
    u->x = m->x;
    u->y = m->y;
    u->type = m->type;
    u->dir = m->dir;
    u->frame = m->frame;
}

void world_building(u8 i, Building *b) {
    b->tx = bx[i];
    b->ty = by[i];
    b->type = i;
    b->stage = 4;
}

u8 world_building_at(u8 tx, u8 ty) {
    if (tx >= MAP || ty >= MAP) return 0;
    return TILE(tx, ty) & 0x1F;
}
