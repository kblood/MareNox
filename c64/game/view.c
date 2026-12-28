/* The map on the screen: letters. Every picture (a tile of a unit or a building) is a record in the cartridge; those in
 * sight lie in the store, 4 letters a group. The screen itself says which groups are in use: when no group is free, sweep()
 * looks through it. A unit is drawn 2 x 2 letters large and walks a letter at a time, after the rules have moved it. */
#include "game.h"
#include "banks.h"

#define DROP 0xFFFF
#define SLOT_MINE 57                      /* a letter of the black ones (56..59) that no cell shows: our mine's dot */

u8 vx, vy;
u8 sel[NOX_UPS];
u8 all_seen;
u8 v_on[NOX_UNITS], v_x[NOX_UNITS], v_y[NOX_UNITS];
static u8 v_rec[NOX_UNITS];               /* its record, 0 to 215 */
static u8 v_mid[NOX_UNITS];               /* 1: between two tiles */
static u8 v_due[NOX_UNITS];               /* the tick of its next letter */
static u8 v_foot[NOX_UNITS];              /* 0, 1: which of the two pictures of walking */
static u8 v_fire[NOX_UNITS];              /* ticks left of the picture of shooting */
static u8 v_base[NOX_UNITS];              /* its kind's first record */
static u8 v_lift[NOX_UNITS];              /* 1: a hopper in the air is drawn one letter higher */

static u8 vb_stage[NOX_BLDS];             /* NOX_NONE: not drawn */
static u16 vb_rec[NOX_BLDS];              /* where the records of its stage begin in the cartridge's list, row by row */
static u8 vb_x[NOX_BLDS], vb_y[NOX_BLDS], vb_w[NOX_BLDS], vb_h[NOX_BLDS];

static u8 rec_group[N_RECS];              /* where a record is in the store, NOX_NONE: nowhere */
static u16 g_rec[GROUPS];
static u8 g_free[GROUPS];                 /* 1: no cell shows it; its picture is still good */
static u8 g_next, g_full;
static u8 slot_col[256];                  /* the colour of a letter, with the bit for multicolour */
static u8 tile_base[NOX_TILES];           /* the ground's first letter */
#define SEEN_WAS ((volatile u8 *)0xD500)   /* cells of fog as they were drawn: 1 seen; under the chips, behind the panel's letters */
#define UNDER(on) (*(volatile u8 *)1 = (on) ? 0x34 : 0x35)
#define USED ((volatile u8 *)0xD600)       /* sweep's own, under the chips too: letters that some cell shows */
static u8 edge[COLS], edge_col[COLS];
static u8 edge_n;
static u8 now, sun16, big_flash;

#define R10(a) a(0) a(1) a(2) a(3) a(4) a(5) a(6) a(7) a(8) a(9)
#define ROW40(r) SCREEN + 40 * (r),
#define ROW40B(r) SCREEN + 400 + 40 * (r),
static u8 *const row_at[ROWS] = {R10(ROW40) R10(ROW40B)};
static const u16 tile_row[NOX_W] = {
#define TR4(r) NOX_W * (r), NOX_W * ((r) + 1), NOX_W * ((r) + 2), NOX_W * ((r) + 3)
    TR4(0), TR4(4), TR4(8), TR4(12), TR4(16), TR4(20), TR4(24), TR4(28)};
static const u8 dir_rec[8] = {3, 3, 6, 9, 9, 9, 0, 3};   /* east first in the rules, north first in the art */
static const u8 kind_rec[NOX_NUNITS] = {0, 12, 24, 36, 48, 60, 72, 84, 96, 108, 120, 132, 144, 156, 168, 180, 192, 204};
static const u8 by[4][4] = {{0, 0, 0, 0}, {0, 1, 2, 3}, {0, 2, 4, 6}, {0, 3, 6, 9}};

#define COL_OF(p) ((p) + (COLOUR - SCREEN))
#define FOG_CELL(mx, my) ((u8)((((my) & 0xFC) << 2) | ((mx) >> 2)))
#define SEEN(cell) (all_seen || s_fog[ME][cell])
#define SEEN_NOW(cell) (all_seen || s_fog[ME][cell] > 1)

/* ---------------------------------------------------------------- the store of pictures */

/* The record of a building's tile: the list lies in the cartridge. */
static u16 listed(u16 at)
{
    static u16 rec;
    cart_get(&rec, BANK_MISC, 0xB800 + (at << 1), 2);
    return rec;
}

static void sweep(void)
{
    u8 i, g;
    volatile u8 *u;
    i = 0;
    UNDER(1);                              /* no chip is needed until the end */
    do {
        USED[i] = 0;
    } while (++i);
    i = 200;
    do {
        i--;
        USED[SCREEN[i]] = 1;
        USED[(SCREEN + 200)[i]] = 1;
        USED[(SCREEN + 400)[i]] = 1;
        USED[(SCREEN + 600)[i]] = 1;
    } while (i);
    for (i = 0; i < edge_n; i++) {         /* what is about to come in */
        USED[edge[i]] = 1;
    }
    u = USED + SLOT_STORE;
    for (g = 0; g < GROUPS; g++) {
        g_free[g] = !(u[0] | u[1] | u[2] | u[3]);
        u += 4;
    }
    UNDER(0);
}

/* The first letter of record rec, or 0 when the store is full of what is in sight. */
static u8 slot_of(u16 rec)
{
    u8 g = rec_group[rec], n;
    if (g != NOX_NONE) {
        g_free[g] = 0;
        return (u8)(SLOT_STORE + (u8)(g << 2));
    }
    if (g_full) {
        return 0;
    }
    for (;;) {
        for (n = GROUPS; n; n--) {
            if (++g_next >= GROUPS) {
                g_next = 0;
            }
            if (g_free[g_next]) {
                goto found;
            }
        }
        if (g_full) {
            return 0;
        }
        sweep();
        g_full = 1;                        /* once a tick: until then others do without */
    }
found:
    g_full = 0;
    g = g_next;
    if (g_rec[g] != DROP) {
        rec_group[g_rec[g]] = NOX_NONE;
    }
    g_rec[g] = rec;
    rec_group[rec] = g;
    g_free[g] = 0;
    n = (u8)(SLOT_STORE + (u8)(g << 2));
    {
        u8 bank = (u8)(BANK_PICS + (u8)(rec >> 8));
        u16 at = 0x8000 + ((u16)(u8)rec << 6);
        cart_get(CHARSET + ((u16)n << 3), bank, at, 32);
        cart_get(slot_col + n, bank, at + 32, 4);
    }
    return n;
}

static u8 unit_slot(u8 u)
{
    u8 r = v_rec[u], s = slot_of(r);
    if (!s) {                              /* full: any picture of its kind that is there */
        u8 i, b = v_base[u];
        for (i = 0; i < 12; i++) {
            if (rec_group[(u8)(b + i)] != NOX_NONE) {
                return slot_of((u8)(b + i));
            }
        }
    }
    return s;
}

/* ---------------------------------------------------------------- cells */

static u8 cc;                             /* the colour of the letter that cell_at gave */

/* The letter of the map's cell mx, my: the ground, a building, or a unit that stands still there. */
static u8 cell_at(u8 mx, u8 my)
{
    u8 tx = mx >> 1, ty = my >> 1, k = (u8)((mx & 1) | ((my & 1) << 1)), o, s, u;
    u16 t;
    if (!SEEN(FOG_CELL(mx, my))) {
        cc = MC;
        return SLOT_BLACK;
    }
    t = tile_row[ty] + tx;
    o = m_occ[t];
    if (o & NOX_BLD) {
        u = o & 0x7F;
        if (vb_stage[u] != NOX_NONE) {
            s = slot_of(listed(vb_rec[u] + (u8)(by[vb_w[u]][(u8)(ty - vb_y[u])] + (u8)(tx - vb_x[u]))));
            if (s) {
                s += k;
                cc = slot_col[s];
                return s;
            }
        }
    } else if (o) {
        u = o - 1;
        if (v_on[u] && !v_mid[u]) {
            s = unit_slot(u);
            if (s) {
                s += k;
                cc = u < NOX_UPS && sel[u] ? MC | 1 : u < NOX_UPS && u_dark[u] >= 4 && NOX_HIDDEN(u) ? MC | 6 : slot_col[s];
                return s;
            }
        }
    }
    s = tile_base[t] + k;
    if (!k && g_side[ME] == NOX_SIDE_REMNANT && (m_ground[t] & NOX_MINE) && (m_ground[t] & 7) != NOX_G_BOULDER) {
        s = SLOT_MINE;                     /* a mine of ours: the mark on the ground */
    }
    cc = slot_col[s];
    return s;
}

static void put(u8 mx, u8 my, u8 slot, u8 col)
{
    u8 c = (u8)(mx - vx), r = (u8)(my - vy), *p;
    if (c < COLS && r < ROWS) {
        p = row_at[r] + c;
        p[0] = slot;
        COL_OF(p)[0] = col;
    }
}

static void restore(u8 mx, u8 my)
{
    u8 s;
    if ((u8)(mx - vx) < COLS && (u8)(my - vy) < ROWS) {
        s = cell_at(mx, my);
        put(mx, my, s, cc);
    }
}

static void restore4(u8 x, u8 y)
{
    restore(x, y);
    restore((u8)(x + 1), y);
    restore(x, (u8)(y + 1));
    restore((u8)(x + 1), (u8)(y + 1));
}

/* 2 x 2 letters of the store at mx, my; own: their colours, or this one for all. */
static void put4(u8 mx, u8 my, u8 s, u8 col)
{
    u8 c = (u8)(mx - vx), r = (u8)(my - vy), *p;
    if (c < COLS - 1 && r < ROWS - 1) {
        p = row_at[r] + c;
        p[0] = s;
        p[1] = (u8)(s + 1);
        p[40] = (u8)(s + 2);
        p[41] = (u8)(s + 3);
        p = COL_OF(p);
        if (col) {
            p[0] = p[1] = p[40] = p[41] = col;
        } else {
            const u8 *q = slot_col + s;
            p[0] = q[0];
            p[1] = q[1];
            p[40] = q[2];
            p[41] = q[3];
        }
    } else if ((u8)(c + 1) < COLS + 1 && (u8)(r + 1) < ROWS + 1) {
        put(mx, my, s, col ? col : slot_col[s]);
        s++;
        put((u8)(mx + 1), my, s, col ? col : slot_col[s]);
        s++;
        put(mx, (u8)(my + 1), s, col ? col : slot_col[s]);
        s++;
        put((u8)(mx + 1), (u8)(my + 1), s, col ? col : slot_col[s]);
    }
}

static u8 near(u8 mx, u8 my)              /* some of its 2 x 2 letters are in the window */
{
    return (u8)(mx + 1 - vx) < COLS + 1 && (u8)(my + 1 - vy) < ROWS + 1;
}

static void unit_draw(u8 u)
{
    u8 s, y = (u8)(v_y[u] - v_lift[u]);
    if (near(v_x[u], y)) {
        s = unit_slot(u);
        if (s) {
            put4(v_x[u], y, s, u < NOX_UPS && sel[u] ? MC | 1 : u < NOX_UPS && u_dark[u] >= 4 && NOX_HIDDEN(u) ? MC | 6 : 0);   /* ours hidden: blue */
        }
    }
}

/* the letters of a unit go back to the ground, where they were drawn */
static void unit_off(u8 u)
{
    restore4(v_x[u], (u8)(v_y[u] - v_lift[u]));
    v_lift[u] = 0;
}

void view_repaint(u8 u)
{
    if (v_on[u]) {
        unit_draw(u);
    }
}

void view_all(void)
{
    u8 r, c, s, *p;
    g_full = 0;
    for (r = 0; r < ROWS; r++) {
        p = row_at[r];
        for (c = 0; c < COLS; c++) {
            s = cell_at((u8)(vx + c), (u8)(vy + r));
            p[c] = s;
            COL_OF(p)[c] = cc;
        }
    }
    for (s = 0; s < NOX_UNITS; s++) {
        if (v_on[s] && v_mid[s]) {
            unit_draw(s);
        }
    }
}

/* ---------------------------------------------------------------- the ground */

static u8 ground_of(u8 x, u8 y, u16 t)
{
    u8 g = m_ground[t] & 7, n;
    if (x == 0 || y == 0 || x == NOX_W - 1 || y == NOX_W - 1) {
        return 13;
    }
    switch (g) {
    case NOX_G_SAND:
        n = (u8)(x + y + (y >> 1)) & 3;
        return (u8)(4 + (n == 3 ? 0 : n));
    case NOX_G_DARK:
        return 7;
    case NOX_G_ROCK:
        n = (u8)((m_ground[t - 1] & 7) == g) + (u8)((m_ground[t + 1] & 7) == g)
            + (u8)((m_ground[t - NOX_W] & 7) == g) + (u8)((m_ground[t + NOX_W] & 7) == g);
        return n > 1 ? 9 : 8;
    case NOX_G_BOULDER:
        return 10;
    case NOX_G_RIM:
        return 13;
    case NOX_G_ICE:
        return 11;
    default:
        return (u8)((x * 5) ^ (y * 3) ^ (x >> 2)) & 3;
    }
}

/* ---------------------------------------------------------------- sprites: 1 to 5 are flashes */

#define FX 5
static u8 fx_x[FX], fx_y[FX], fx_t[FX], fx_first[FX], fx_n[FX];   /* place in letters; frames gone and all */

__attribute__((noinline)) void sprite_put(u8 nr, u16 x, u8 y, u8 on)
{
    static const u8 bit[8] = {1, 2, 4, 8, 16, 32, 64, 128};
    volatile u8 *vic = (volatile u8 *)0xD000;
    u8 b = bit[nr];
    if (on) {
        vic[(u8)(nr << 1)] = (u8)x;
        vic[(u8)(nr << 1) + 1] = y;
        if (x >> 8) {
            spr_hi |= b;
        } else {
            spr_hi &= (u8)~b;
        }
        vic[0x15] |= b;
    } else {
        vic[0x15] &= (u8)~b;
    }
}

u8 goal_on, goal_x, goal_y;

/* A frame round the task's place, when it is in the window: sprite 6, which a drag takes for its corner. */
void view_goal(void)
{
    u8 c = (u8)((goal_x << 1) - vx), r = (u8)((goal_y << 1) - vy), y = (u8)(37 + (r << 3));
    if (!dragging) {
        SPRITE_PTR[6] = SPRITE_0 + SPR_GOAL;
        sprite_put(6, (u16)(8 + (c << 3)), y > 166 ? 166 : y, goal_on && c < COLS && r < ROWS);   /* it ends before the panel: low.s */
    }
}

static void fx_show(void)
{
    u8 i, c, r;
    for (i = 0; i < FX; i++) {
        if (fx_n[i]) {
            c = (u8)(fx_x[i] - vx);
            r = (u8)(fx_y[i] - vy);
            SPRITE_PTR[(u8)(i + 1)] = (u8)(SPRITE_0 + fx_first[i] + fx_t[i]);
            sprite_put((u8)(i + 1), (u16)(24 + (c << 3)), (u8)(50 + (r << 3)), c < COLS && r < ROWS - 2);   /* none where the panel begins: low.s needs the time */
        }
    }
}

static void fx_new(u8 x, u8 y, u8 first, u8 n)
{
    u8 i, best = NOX_NONE;
    if (!SEEN_NOW(FOG_CELL(x, y)) || !near(x, y)) {
        return;
    }
    for (i = 0; i < FX; i++) {
        if (!fx_n[i]) {
            best = i;
            break;
        }
        if (n > 4 && fx_n[i] <= 4) {       /* a blast before a spark */
            best = i;
        }
    }
    if (best != NOX_NONE) {
        fx_x[best] = x;
        fx_y[best] = y;
        fx_t[best] = 0;
        fx_n[best] = n;
        fx_first[best] = first;
        ((volatile u8 *)0xD028)[best] = first == SPR_SPARK ? 7 : 1;
    }
}

static void fx_tick(void)
{
    u8 i;
    for (i = 0; i < FX; i++) {
        if (fx_n[i] && ++fx_t[i] >= fx_n[i]) {
            fx_n[i] = 0;
            sprite_put((u8)(i + 1), 0, 0, 0);
        }
    }
}

/* ---------------------------------------------------------------- buildings */

static u8 stage_of(u8 b)
{
    u8 k = b_kind[b], all, left = b_left[b];
    if (left) {
        all = (u8)(nox_b_seconds[k] >> 1);              /* a quarter of its time, in fours of ticks */
        all = (u8)(all + (nox_b_seconds[k] >> 3));
        return left > (u8)(all + all + all) ? 0 : left > (u8)(all + all) ? 1 : left > all ? 2 : 3;
    }
    if (b_hp[b] < (nox_b_hp[k] >> 1)) {
        return 6;
    }
    return (u8)(4 + ((u8)((now >> 3) + b) & 1));
}

static void bld_look(u8 b)
{
    u8 k = b_kind[b], st, was = vb_stage[b], x, y, w, h, s, i;
    u16 r, old, rec;
    if (k == NOX_NONE) {
        if (was != NOX_NONE) {
            vb_stage[b] = NOX_NONE;
            for (y = 0; y < vb_h[b]; y++) {
                for (x = 0; x < vb_w[b]; x++) {
                    restore4((u8)((vb_x[b] + x) << 1), (u8)((vb_y[b] + y) << 1));
                }
            }
        }
        return;
    }
    st = stage_of(b);
    if (st == was && vb_x[b] == b_x[b] && vb_y[b] == b_y[b]) {
        return;
    }
    w = vb_w[b] = nox_b_w[k];
    h = vb_h[b] = nox_b_h[k];
    vb_x[b] = b_x[b];
    vb_y[b] = b_y[b];
    r = gen_bld_off[k];
    s = by[w][h];
    for (i = st; i; i--) {
        r += s;
    }
    old = was == NOX_NONE ? DROP : vb_rec[b];
    vb_rec[b] = r;
    vb_stage[b] = st;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            u8 mx = (u8)((vb_x[b] + x) << 1), my = (u8)((vb_y[b] + y) << 1);
            if (near(mx, my) && SEEN(FOG_CELL(mx, my)) && ((rec = listed(r)), old == DROP || listed(old) != rec)) {
                s = slot_of(rec);
                if (s) {
                    put4(mx, my, s, 0);
                }
            }
            r++;
            if (old != DROP) {
                old++;
            }
        }
    }
}

/* ---------------------------------------------------------------- the tick */

static void events(void)
{
    u8 i, w, a, x, y;
    const u8 *e = g_ev[0];
    for (i = g_nev; i; i--, e += 4) {
        w = e[0];
        a = e[1];
        if (w == NOX_EV_SHOT) {
            if (!(a & NOX_BLD)) {
                v_fire[a] = 3;
            }
            a = e[2];
            if (a & NOX_BLD) {
                a &= 0x7F;
                if (b_kind[a] == NOX_NONE) {
                    continue;
                }
                x = (u8)((b_x[a] << 1) + (now & 1));
                y = (u8)((b_y[a] << 1) + (now >> 1 & 1));
            } else {
                x = v_x[a];
                y = v_y[a];
            }
            fx_new(x, y, SPR_SPARK, 3);
            if (!sfx && near(x, y)) {
                sfx = SFX_SHOT;
            }
        } else if (w == NOX_EV_DIE || w == NOX_EV_MINE) {    /* a mine is gone after its boom */
            x = (u8)(e[2] << 1);
            y = (u8)(e[3] << 1);
            fx_new(x, y, SPR_BOOM, 6);
            if (near(x, y)) {
                sfx = SFX_BOOM;
            }
            if (w == NOX_EV_MINE) {
                restore4(x, y);             /* the ground under it, back; a unit that died is taken off by units() */
            }
        } else if (w == NOX_EV_DOWN || w == NOX_EV_BLOW) {   /* under or up: a puff; a blow on a boulder: a spark */
            fx_new((u8)(e[2] << 1), (u8)(e[3] << 1), w == NOX_EV_BLOW ? SPR_SPARK : SPR_BOOM, 3);
        } else if (w == NOX_EV_BLD) {
            if (b_kind[a] == NOX_NONE) {
                x = (u8)((e[2] << 1) + 1);
                y = (u8)((e[3] << 1) + 1);
                fx_new(x, y, SPR_BIGBOOM, 8);
                sfx = SFX_BOOM;
            }
            bld_look(a);
        } else if (w == NOX_EV_GROUND) {
            u16 t = tile_row[e[3]] + e[2];
            tile_base[t] = (u8)(ground_of(e[2], e[3], t) << 2);
            restore4((u8)(e[2] << 1), (u8)(e[3] << 1));
        } else if (w == NOX_EV_BIG) {
            fx_new((u8)(e[2] << 1), (u8)(e[3] << 1), SPR_BIGBOOM, 8);
            sfx = SFX_BOOM;
            big_flash = 2;
        }
    }
}

static u8 mids[NOX_UNITS];

static void units(void)
{
    u8 u, k, tx, ty, x, y, n = 0, r, changed, i;
    for (u = 0; u < NOX_UNITS; u++) {
        k = u_kind[u];
        if (k == NOX_NONE || u_mode[u] == NOX_UNDER || (u >= NOX_UPS && u_dark[u] >= 4 && NOX_HIDDEN(u))) {   /* not there: none, under, an enemy's hidden */
            if (v_on[u]) {
                v_on[u] = 0;
                unit_off(u);
            }
            v_mid[u] = 0;
            if (k == NOX_NONE) {
                v_base[u] = NOX_NONE;
            }
            continue;
        }
        tx = (u8)(u_x[u] << 1);
        ty = (u8)(u_y[u] << 1);
        x = v_x[u];
        y = v_y[u];
        changed = 0;
        if (v_base[u] != kind_rec[k]) {                  /* a new one */
            if (v_on[u]) {
                v_on[u] = 0;
                unit_off(u);
            }
            v_base[u] = kind_rec[k];
            v_x[u] = x = tx;
            v_y[u] = y = ty;
            v_mid[u] = 0;
            v_fire[u] = 0;
            v_rec[u] = NOX_NONE;
        } else if (v_mid[u] | (tx ^ x) | (ty ^ y) | v_fire[u]) {
            ;
        } else if (((u ^ now) & 3) || u < NOX_UPS) {
            if (v_on[u] && v_lift[u] == (u8)(u_mode[u] == NOX_FLY)) {
                continue;                                /* stands still, seen and drawn, not taking off or landing */
            }
        }
        /* seen? */
        if (u >= NOX_UPS && !SEEN_NOW(FOG_CELL(tx, ty))) {
            if (v_on[u]) {
                v_on[u] = 0;
                v_mid[u] = 0;
                unit_off(u);
            }
            v_x[u] = tx;
            v_y[u] = ty;
            continue;
        }
        if (!v_on[u]) {
            v_x[u] = x = tx;
            v_y[u] = y = ty;
            v_mid[u] = 0;
            v_on[u] = 1;
            changed = 1;
        }
        if (v_lift[u] != (u8)(u_mode[u] == NOX_FLY)) {      /* takes off or lands: the letters move */
            restore4(x, (u8)(y - v_lift[u]));
            v_lift[u] = (u8)(u_mode[u] == NOX_FLY);
            changed = 1;
        }
        if ((tx ^ x) | (ty ^ y)) {
            if (!v_mid[u]) {
                v_mid[u] = 1;
                v_due[u] = now;
            }
            r = (u8)(tx - x + 2) > 4 || (u8)(ty - y + 2) > 4;    /* late: hurry */
            if (v_due[u] == now || r) {
                u8 nx = x, ny = y, c;
                if (v_lift[u]) {                     /* in the air: the letters one row up go too */
                    restore4(x, (u8)(y - 1));
                }
                if (tx != x) {
                    nx = tx > x ? (u8)(x + 1) : (u8)(x - 1);
                }
                if (ty != y) {
                    ny = ty > y ? (u8)(y + 1) : (u8)(y - 1);
                }
                v_x[u] = nx;
                v_y[u] = ny;
                v_foot[u] ^= 1;
                v_due[u] = (u8)(now + (nox_u_pace[(u8)((k << 2) + (u_dir[u] & 1))] >> 1));
                if (nx == tx && ny == ty) {
                    v_mid[u] = 0;
                }
                /* the cells it leaves */
                c = (u8)(nx > x ? x : x + 1);
                if (nx != x) {
                    restore(c, y);
                    restore(c, (u8)(y + 1));
                }
                if (ny != y) {
                    u8 q = (u8)(ny > y ? y : y + 1);
                    if (nx != x) {
                        restore((u8)(x + x + 1 - c), q);
                    } else {
                        restore(x, q);
                        restore((u8)(x + 1), q);
                    }
                }
                changed = 1;
            }
        } else {
            v_mid[u] = 0;
        }
        r = (u8)(v_base[u] + dir_rec[u_dir[u]]);
        if (v_fire[u]) {
            v_fire[u]--;
            if (v_fire[u]) {
                r += 2;
            }
        } else if (v_mid[u]) {
            r += v_foot[u];
        }
        if (r != v_rec[u]) {
            v_rec[u] = r;
            changed = 1;
        }
        if (changed || v_mid[u]) {
            mids[n++] = u;
        }
    }
    for (i = 0; i < n; i++) {
        unit_draw(mids[i]);
    }
}

/* Cells of fog in the window that have been seen for the first time. */
static void fog(void)
{
    u8 r = vy >> 2, r1 = (u8)((u8)(vy + ROWS - 1) >> 2), c0 = vx >> 2, c1 = (u8)((u8)(vx + COLS - 1) >> 2), c, i, x, y;
    for (; r <= r1; r++) {
        i = (u8)((u8)(r << 4) + c0);
        for (c = c0; c <= c1; c++, i++) {
            UNDER(1);
            x = SEEN_WAS[i];
            UNDER(0);
            if (!x && SEEN(i)) {
                UNDER(1);
                SEEN_WAS[i] = 1;
                UNDER(0);
                for (y = 0; y < 4; y++) {
                    for (x = 0; x < 4; x++) {
                        restore((u8)((c << 2) + x), (u8)((r << 2) + y));
                    }
                }
            }
        }
    }
}

/* The night: NOX_SUN_ROWS tiles high, from row W - front on, a tile in 80 ticks. It never lies wholly inside
 * the window, so one line in the picture is enough. Dark grey with blue marks: the best contrast of three looks. */
#define DAY_BG 12
#define DAY_MC 15
#define NIGHT_BG 11
#define NIGHT_MC 6
void view_night(void)
{
    i16 top = (i16)((i16)(NOX_W - g_front) * 16) - sun16 - (i16)(vy * 8), low = top + NOX_SUN_ROWS * 16;
    u8 dark = top <= 0 && low > 0, line = 0;
    i16 at = dark ? low : top;
    if (at > 0 && at < ROWS * 8 - 6) {
        line = (u8)(51 + at);
        /* low.s waits for the line before and may be late by the sprites' memory: neither of the two reads letters */
        if ((line & 7) == 3) {
            line--;
        } else if ((line & 7) == 4) {
            line++;
        }
        if (line < 55) {
            line = 55;
        }
    }
    new_ready = 0;
    new_line = line;
    new_top_bg = dark ? NIGHT_BG : DAY_BG;
    new_top_mc = dark ? NIGHT_MC : DAY_MC;
    if (big_flash) {
        new_top_bg = 1;
    }
    new_low_bg = dark ? DAY_BG : NIGHT_BG;
    new_low_mc = dark ? DAY_MC : NIGHT_MC;
    new_ready = 1;
}

void view_tick(void)
{
    u8 b;
    now = (u8)nox_ticks();
    g_full = 0;
    fx_tick();
    events();
    for (b = now & 3; b < NOX_BLDS; b += 4) {
        bld_look(b);
    }
    units();
    fog();
    fx_show();
    if (big_flash) {
        big_flash--;
    }
    {
        static u8 fifth, front;
        if (front != g_front) {
            front = g_front;
            fifth = 0;
            sun16 = 0;
        } else if (++fifth == NOX_SUN_TILE_TICKS / 16) {
            fifth = 0;
            if (sun16 < 15) {
                sun16++;
            }
        }
    }
    view_night();
}

__attribute__((noinline)) void view_ground(void)
{
    u16 t = 0;
    u8 x, y;
    for (y = 0; y < NOX_W; y++) {
        for (x = 0; x < NOX_W; x++) {
            tile_base[t] = (u8)(ground_of(x, y, t) << 2);
            t++;
        }
    }
}

COLD void view_start(void)
{
    u16 i;
    u8 x, y;
    volatile u8 *vic = (volatile u8 *)0xD000;
    for (x = 0; x < 14; x++) {
        cart_get(CHARSET + ((u16)x << 5), BANK_MISC, 0xA400 + ((u16)x << 5), 32);
    }
    cart_get(slot_col, BANK_MISC, 0xA5C0, 56);
    for (x = 0; x < 32; x++) {
        CHARSET[(u16)(SLOT_BLACK * 8) + x] = 0x55;
        slot_col[(u8)(SLOT_BLACK + (x & 3))] = MC;
    }
    for (x = 0; x < 8; x++) {              /* our mine: the letter after the black ones, its dot red */
        CHARSET[(u16)(SLOT_MINE * 8) + x] = x > 5 ? 0x0F : 0;
    }
    slot_col[SLOT_MINE] = MC | 2;
    for (i = 0; i < N_RECS; i++) {
        rec_group[i] = NOX_NONE;
    }
    for (x = 0; x < GROUPS; x++) {
        g_rec[x] = DROP;
        g_free[x] = 1;
    }
    g_next = 0;
    view_ground();
    for (x = 0; x < NOX_UNITS; x++) {
        v_on[x] = v_mid[x] = v_fire[x] = v_foot[x] = v_lift[x] = 0;
        v_base[x] = NOX_NONE;
    }
    for (x = 0; x < NOX_UPS; x++) {
        sel[x] = 0;
    }
    for (x = 0; x < NOX_BLDS; x++) {
        vb_stage[x] = NOX_NONE;
    }
    x = 0;
    UNDER(1);
    do {
        SEEN_WAS[x] = 0;
    } while (++x);
    UNDER(0);
    for (x = 0; x < FX; x++) {
        fx_n[x] = 0;
    }
    edge_n = 0;
    sun16 = 0;
    big_flash = 0;
    for (x = 0; x < COLS; x++) {
        for (y = 0; y < ROWS; y++) {
            row_at[y][x] = SLOT_BLACK;
        }
    }
    vic[0x15] = 1;
    vic[0x1C] = 0x3F;                      /* 0 to 5 in multicolour: black, grey and one more */
    vic[0x25] = 0;
    vic[0x26] = 15;
    vic[0x1B] = 0;
    vic[0x1D] = 0xC0;                      /* 7, the window on the small map, twice as wide; 6 twice as wide and high */
    vic[0x17] = 0x40;
    vic[0x27] = 1;
    vic[0x2E] = 1;
    vic[0x2D] = 13;                        /* light green: the task's place, or where a drag began */
    SPRITE_PTR[0] = SPRITE_0 + SPR_CURSOR;
    SPRITE_PTR[7] = SPRITE_0 + SPR_FRAME;
}

/* ---------------------------------------------------------------- the window moves a letter */

static void wait_line(void)
{
    panel_seen = 0;
    while (!panel_seen) {
    }
}

static void edge_row(u8 r)
{
    u8 c, *p = row_at[r];
    for (c = 0; c < COLS; c++) {
        edge[c] = cell_at((u8)(vx + c), (u8)(vy + r));
        edge_col[c] = cc;
        edge_n++;
    }
    wait_line();
    if (r) {
        shift(SHIFT_UP);
    } else {
        shift(SHIFT_DOWN);
    }
    for (c = 0; c < COLS; c++) {
        p[c] = edge[c];
        COL_OF(p)[c] = edge_col[c];
    }
}

static void edge_col_in(u8 c)
{
    u8 r, *p;
    for (r = 0; r < ROWS; r++) {
        edge[r] = cell_at((u8)(vx + c), (u8)(vy + r));
        edge_col[r] = cc;
        edge_n++;
    }
    wait_line();
    if (c) {
        shift(SHIFT_LEFT);
    } else {
        shift(SHIFT_RIGHT);
    }
    for (r = 0; r < ROWS; r++) {
        p = row_at[r];
        p[c] = edge[r];
        COL_OF(p)[c] = edge_col[r];
    }
}

u8 view_scroll(u8 want)
{
    u8 x = vx, y = vy;
    edge_n = 0;
    g_full = 0;
    if ((want & 4) && vx) {
        vx--;
        edge_col_in(0);
    } else if ((want & 8) && vx < VX_MAX) {
        vx++;
        edge_col_in(COLS - 1);
    } else if ((want & 1) && vy) {
        vy--;
        edge_row(0);
    } else if ((want & 2) && vy < VY_MAX) {
        vy++;
        edge_row(ROWS - 1);
    }
    edge_n = 0;
    if (x == vx && y == vy) {
        return 0;
    }
    fx_show();
    view_night();
    return 1;
}
