/* The map on the screen: the letter store, the cells, the units, and the scroll of one letter in three pictures.
   A cell shows a letter slot. A store group (4 letters, one 2 x 2 record) is shown by the cells that hold its slots;
   a group with no cell on the screen may be given to another record, oldest first. */
#include "view.h"
#include <string.h>

extern const u8 pics_prg[];                  /* pics_prg.c, from pack.py: REC_SIZE bytes in each 64 */

u8 vx, vy;
u8 slot_col[256];

static u8 g_refs[GROUPS];                    /* cells that show the group */
static u16 g_key[GROUPS];                    /* record number plus one; 0 is free */
static u16 g_stamp[GROUPS];                  /* when it was last used: the oldest free one goes first */
static u16 clock_;
static u16 last_key;                         /* the last record found, so that a tile's cells need one search */
static u8 last_group;

/* What is on the screen for each unit: where, and which record. */
/* Separate arrays: indexing a struct array of 6 bytes would multiply. */
static u8 sh_x[WORLD_UNITS], sh_y[WORLD_UNITS], sh_on[WORLD_UNITS];
static u16 sh_rec[WORLD_UNITS];
static u16 unit_rec_base[18];                /* type * 12: the first of its records */
static const u8 dir3[4] = {0, 3, 6, 9};     /* dir * 3: the records of a direction */

static u16 unit_rec(const Unit *u) {
    return unit_rec_base[u->type] + dir3[u->dir] + u->frame;
}

/* The scroll: pictures 1 to 3 of a letter step; 0 when idle. */
static u8 sc_phase;
static i8 sc_dx, sc_dy;
static u8 sc_force;

#define CELL(c, r) ((u16)(r) * MAP_COLS + (c))

static u8 is_store(u8 slot) { return slot >= SLOT_STORE && slot < SLOT_FONT; }

static void ref_add(u8 slot, i8 n) {
    if (is_store(slot)) g_refs[(slot - SLOT_STORE) >> 2] += n;
}

void fetch(u8 *to, u16 rec) {
    memcpy(to, pics_prg + (u16)rec * 64, REC_SIZE);
}

/* The group of record rec: found, or made from its record in the oldest group that no cell shows. NONE if all are shown. */
static u8 tmp[REC_SIZE];                    /* static: the stack is short */

static u8 acquire(u16 rec) {
    u16 key = rec + 1;
    u8 g, best = NONE;
    if (key == last_key) return last_group;
    for (g = 0; g < GROUPS; g++) {
        if (g_key[g] == key) {
            g_stamp[g] = ++clock_;
            last_key = key;
            last_group = g;
            return g;
        }
    }
    for (g = 0; g < GROUPS; g++) {
        if (g_refs[g] == 0 && (best == NONE || g_stamp[g] < g_stamp[best])) best = g;
    }
    if (best == NONE) return NONE;
    fetch(tmp, rec);
    memcpy(CHARSET + (u16)(SLOT_STORE + 4 * best) * 8, tmp, 32);
    for (g = 0; g < 4; g++) slot_col[SLOT_STORE + 4 * best + g] = tmp[32 + g];
    g_key[best] = key;
    g_stamp[best] = ++clock_;
    last_key = key;                          /* the cache: the group of this record */
    last_group = best;
    return best;
}

/* The slot of letter (mx, my) on the map without units: ground, or the picture of a building's tile. */
static u8 base_slot(u8 mx, u8 my) {
    u8 tx = mx >> 1, ty = my >> 1;
    u8 k = (my & 1) * 2 + (mx & 1);
    u8 b = world_building_at(tx, ty);
    if (b) {
        Building bl;
        u8 bi = b - 1, w, h, dx, dy;
        u8 g;
        u16 idx;
        world_building(bi, &bl);
        w = gen_bld_w[bi];
        h = gen_bld_h[bi];
        dx = tx - bl.tx;
        dy = ty - bl.ty;
        idx = gen_prg_bld_off[bi] + (u8)((u8)(4 * h + dy) * w + dx);   /* stage 4: done */
        g = acquire(gen_prg_rec[idx]);
        if (g != NONE) return SLOT_STORE + 4 * g + k;
    }
    return (u8)(world_ground(tx, ty) * 4 + k);
}

/* Changes a cell: the groups of the old and the new slot count its cell. */
static void cell_put(u16 i, u8 slot) {
    u8 old = SCREEN[i];
    if (old == slot) return;
    ref_add(old, -1);
    ref_add(slot, 1);
    SCREEN[i] = slot;
    COLOUR[i] = 8 | slot_col[slot];
}

/* A cell that a shift has moved (or lost): the count is kept as it is. */
static void cell_move(u16 i, u8 slot) {
    SCREEN[i] = slot;
    COLOUR[i] = 8 | slot_col[slot];
}

static u8 in_view(i16 mx, i16 my) {
    return mx >= vx && mx < vx + MAP_COLS && my >= vy && my < vy + MAP_ROWS;
}

/* The unit's footprint: 2 x 2 letters from its top left one. */
static void unit_show(u8 x, u8 y, u16 rec, u8 on) {
    u8 g = NONE;
    u8 j, k;
    if (!on) {
        for (j = 0; j < 2; j++)
            for (k = 0; k < 2; k++) {
                i16 mx = x + j, my = y + k;
                if (in_view(mx, my)) cell_put(CELL(mx - vx, my - vy), base_slot(mx, my));
            }
        return;
    }
    for (j = 0; j < 2; j++)
        for (k = 0; k < 2; k++) {
            i16 mx = x + j, my = y + k;
            if (!in_view(mx, my)) continue;
            if (g == NONE) g = acquire(rec);
            if (g == NONE) return;
            cell_put(CELL(mx - vx, my - vy), SLOT_STORE + 4 * g + (k * 2 + j));
        }
}

void draw_init(void) {
    u16 i;
    u8 r, c;
    for (i = 0; i < 1000; i++) {
        SCREEN[i] = SLOT_SPACE;
        COLOUR[i] = 8;
    }
    for (i = 0; i < GROUPS; i++) {
        g_key[i] = 0;
        g_refs[i] = 0;
        g_stamp[i] = 0;
    }
    for (i = 0; i < 56 * 8; i++) CHARSET[i] = gen_ground_bits[i];
    for (i = 0; i < 56; i++) slot_col[i] = gen_ground_col[i];
    for (i = 0; i < WORLD_UNITS; i++) sh_on[i] = 0;
    for (i = 0; i < 18; i++) unit_rec_base[i] = (u16)(i * 12);
    last_key = 0;
    for (r = 0; r < MAP_ROWS; r++)
        for (c = 0; c < MAP_COLS; c++) cell_put(CELL(c, r), base_slot(vx + c, vy + r));
}

void draw_units(u8 force) {
    static u8 list[WORLD_UNITS];
    u8 n = 0;
    u8 i, b, bits, k;
    Unit u;
    u16 rec;
    if (sc_phase) return;
    force |= sc_force;
    sc_force = 0;
    if (force) {
        for (i = 0; i < WORLD_UNITS; i++) list[n++] = i;
    } else {
        for (b = 0; b < (WORLD_UNITS + 7) / 8; b++) {
            bits = world_moved(b);
            for (k = 0; k < 8 && bits; k++, bits >>= 1)
                if (bits & 1) list[n++] = (u8)(b * 8 + k);
        }
    }
    for (k = 0; k < n; k++) {                 /* erase first: a tile given up may be the next unit's */
        i = list[k];
        if (!sh_on[i]) continue;
        world_unit(i, &u);
        rec = unit_rec(&u);
        if (!force && sh_x[i] == u.x && sh_y[i] == u.y && sh_rec[i] == rec) continue;
        unit_show(sh_x[i], sh_y[i], 0, 0);
        sh_on[i] = 0;
    }
    for (k = 0; k < n; k++) {
        i = list[k];
        if (sh_on[i]) continue;
        world_unit(i, &u);
        rec = unit_rec(&u);
        unit_show(u.x, u.y, gen_prg_rec[rec], 1);
        sh_x[i] = u.x;
        sh_y[i] = u.y;
        sh_rec[i] = rec;
        sh_on[i] = 1;
    }
}

u8 draw_scroll_begin(i8 dx, i8 dy) {
    i16 nx, ny;
    if (sc_phase || (dx && dy) || (!dx && !dy)) return 0;
    nx = (i16)vx + dx;
    ny = (i16)vy + dy;
    if (nx < 0 || ny < 0 || nx > MAP_LETTERS - MAP_COLS || ny > MAP_LETTERS - MAP_ROWS) return 0;
    vx = (u8)nx;
    vy = (u8)ny;
    sc_dx = dx;
    sc_dy = dy;
    sc_phase = 1;
    return 1;
}

u8 draw_scroll_busy(void) { return sc_phase != 0; }

/* The rows of picture p (1 to 3): 0 to 6, 7 to 13, 14 to 19 for a step down or sideways; the reverse for a step up. */
static void scroll_rows(u8 p, u8 *from, u8 *to) {
    if (sc_dy < 0) {                         /* p = 1 is rows 14 to 19, p = 2 is 7 to 13, p = 3 is 0 to 6 */
        *from = (p == 1) ? 14 : (p == 2) ? 7 : 0;
        *to = (p == 1) ? 19 : (p == 2) ? 13 : 6;
    } else {                                 /* p = 1 is rows 0 to 6, p = 2 is 7 to 13, p = 3 is 14 to 19 */
        *from = (p == 1) ? 0 : (p == 2) ? 7 : 14;
        *to = (p == 1) ? 6 : (p == 2) ? 13 : 19;
    }
}

/* A cell that a shift brings in: it is new, so it counts. */
static void cell_enter(u16 i, u8 slot) {
    cell_move(i, slot);
    ref_add(slot, 1);
}

void draw_scroll_step(void) {
    u8 from, to, r, c;
    u16 o;
    if (!sc_phase) return;
    if (sc_dx) {
        for (r = 0; r < MAP_ROWS; r++) {
            u8 in_slice = sc_phase == 1 ? r <= 6 : sc_phase == 2 ? (r >= 7 && r <= 13) : r >= 14;
            if (!in_slice) continue;
            o = (u16)r * MAP_COLS;
            if (sc_dx > 0) {                 /* the content moves left; the column on the right is new */
                ref_add(SCREEN[o], -1);
                for (c = 0; c < MAP_COLS - 1; c++) cell_move(o + c, SCREEN[o + c + 1]);
                cell_enter(o + MAP_COLS - 1, base_slot(vx + MAP_COLS - 1, vy + r));
            } else {                         /* the content moves right; the column on the left is new */
                ref_add(SCREEN[o + MAP_COLS - 1], -1);
                for (c = MAP_COLS - 1; c > 0; c--) cell_move(o + c, SCREEN[o + c - 1]);
                cell_enter(o, base_slot(vx, vy + r));
            }
        }
    } else {
        scroll_rows(sc_phase, &from, &to);
        if (sc_dy > 0) {                     /* the content moves up: rows ascending, so each is read before it changes */
            for (r = from; r <= to; r++) {
                o = (u16)r * MAP_COLS;
                if (r == 0)
                    for (c = 0; c < MAP_COLS; c++) ref_add(SCREEN[c], -1);
                if (r < MAP_ROWS - 1) {
                    for (c = 0; c < MAP_COLS; c++) cell_move(o + c, SCREEN[o + MAP_COLS + c]);
                } else {
                    for (c = 0; c < MAP_COLS; c++) cell_enter(o + c, base_slot(vx + c, vy + r));
                }
            }
        } else {                             /* the content moves down: rows descending */
            for (r = to + 1; r-- > from;) {
                o = (u16)r * MAP_COLS;
                if (r == MAP_ROWS - 1)
                    for (c = 0; c < MAP_COLS; c++) ref_add(SCREEN[o + c], -1);
                if (r > 0) {
                    for (c = 0; c < MAP_COLS; c++) cell_move(o + c, SCREEN[o - MAP_COLS + c]);
                } else {
                    for (c = 0; c < MAP_COLS; c++) cell_enter(o + c, base_slot(vx + c, vy + r));
                }
            }
        }
    }
    sc_phase++;
    if (sc_phase > 3) {
        sc_phase = 0;
        sc_force = 1;                        /* the units whose art came along with the shift are drawn again */
    }
}
