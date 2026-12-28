/* Mare Nox rules core: state, start, orders, tick, checksum, questions.
 * Movement is in move.c, sight and shadow in see.c. C89, no library. */
#include "nox_int.h"

/* ---- state ---- */
nox_u8 u_kind[NOX_MAX_UNITS];
nox_u8 u_slot[NOX_MAX_UNITS];
nox_u8 u_x[NOX_MAX_UNITS];
nox_u8 u_y[NOX_MAX_UNITS];
nox_u8 u_fx[NOX_MAX_UNITS];
nox_u8 u_fy[NOX_MAX_UNITS];
nox_u8 u_tx[NOX_MAX_UNITS];
nox_u8 u_ty[NOX_MAX_UNITS];
nox_u8 u_cool[NOX_MAX_UNITS];
nox_u8 u_dir[NOX_MAX_UNITS];
nox_u8 u_hand[NOX_MAX_UNITS];
nox_u8 u_blk[NOX_MAX_UNITS];
nox_u8 u_flags[NOX_MAX_UNITS];
nox_u8 u_hp[NOX_MAX_UNITS];

nox_u8 b_kind[NOX_MAX_BLDS];
nox_u8 b_slot[NOX_MAX_BLDS];
nox_u8 b_x[NOX_MAX_BLDS];
nox_u8 b_y[NOX_MAX_BLDS];
nox_u8 b_hp[NOX_MAX_BLDS];
nox_u8 b_flags[NOX_MAX_BLDS];

nox_u8 m_ground[NOX_TILES / 2];
nox_u8 m_amount[NOX_TILES];
nox_u8 m_occ[NOX_TILES];
nox_u8 m_rowboulder[NOX_H];
const nox_u8 *m_route[2];

nox_u8 s_vis[2][NOX_H][NOX_ROWBYTES];
nox_u8 s_seen[2][NOX_H][NOX_ROWBYTES];

nox_u16 g_tick;
nox_u8 g_sun_t;
nox_u8 g_band;
nox_u16 g_rng;
nox_u8 g_ready;
nox_u8 g_side_slot[3];
nox_u8 g_slot_side[2];
nox_u16 g_dirty[NOX_DIRTY_MAX];
nox_u8 g_ndirty;
nox_u8 g_dirty_all;

/* ---- helpers ---- */
nox_u8 ground_at(nox_u16 t)
{
    nox_u8 b = m_ground[t >> 1];
    if (t & 1) {
        return (nox_u8)(b >> 4);
    }
    return (nox_u8)(b & 15);
}

void dirty_add(nox_u16 t)
{
    if (g_ndirty < NOX_DIRTY_MAX) {
        g_dirty[g_ndirty] = t;
        g_ndirty++;
    } else {
        g_dirty_all = 1;
    }
}

/* ---- life ---- */
int nox_start(const nox_u8 *map, nox_u8 side_a, nox_u8 side_b, nox_u16 seed)
{
    int x, y, i;
    nox_u16 t;
    nox_u8 letter, g;

    g_ready = 0;
    if (map == 0 || side_a > 2 || side_b > 2 || side_a == side_b) {
        return 1;
    }
    for (i = 0; i < 3; i++) {
        g_side_slot[i] = NOX_NONE;
    }
    g_side_slot[side_a] = 0;
    g_side_slot[side_b] = 1;
    g_slot_side[0] = side_a;
    g_slot_side[1] = side_b;

    /* letters: one per 2 x 2 tiles, 32 to a row */
    for (y = 0; y < NOX_H; y++) {
        m_rowboulder[y] = 0;
        for (x = 0; x < NOX_W; x++) {
            t = TILE(x, y);
            letter = map[((y >> 1) << (NOX_WS - 1)) | (x >> 1)];
            g = nox_letter_ground[letter];
            if (g == 255) {
                g = NOX_G_DUST;
            }
            if (x & 1) {
                m_ground[t >> 1] = (nox_u8)((m_ground[t >> 1] & 0x0F) | (g << 4));
            } else {
                m_ground[t >> 1] = (nox_u8)((m_ground[t >> 1] & 0xF0) | g);
            }
            if (g == NOX_G_SAND || g == NOX_G_DARK) {
                m_amount[t] = NOX_SAND_LOADS;
            } else if (g == NOX_G_BOULDER) {
                m_amount[t] = NOX_BOULDER_HP;
                m_rowboulder[y]++;
            } else {
                m_amount[t] = 0;
            }
            m_occ[t] = 0;
        }
    }
    m_route[0] = map + NOX_MAP_LETTERS;
    m_route[1] = map + NOX_MAP_LETTERS + NOX_AREAS * NOX_AREAS;

    for (i = 0; i < NOX_MAX_UNITS; i++) {
        u_kind[i] = NOX_NONE;
        u_flags[i] = 0;
    }
    for (i = 0; i < NOX_MAX_BLDS; i++) {
        b_kind[i] = NOX_NONE;
        b_flags[i] = 0;
    }
    for (i = 0; i < 2 * NOX_H * NOX_ROWBYTES; i++) {
        ((nox_u8 *)s_vis)[i] = 0;
        ((nox_u8 *)s_seen)[i] = 0;
    }
    g_tick = 0;
    g_sun_t = 0;
    g_band = (nox_u8)(seed & (NOX_H - 1));
    g_rng = (nox_u16)(seed ^ 0x5A3C);
    g_ndirty = 0;
    g_dirty_all = 0;
    see_refresh(0);
    see_refresh(1);
    g_ready = 1;
    return 0;
}

nox_u8 nox_spawn(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    nox_u8 u, slot, mv;
    nox_u16 t;

    if (!g_ready || kind >= NOX_NUNITS || x >= NOX_W || y >= NOX_H) {
        return NOX_NONE;
    }
    slot = g_side_slot[nox_u_side[kind]];
    if (slot == NOX_NONE) {
        return NOX_NONE;
    }
    mv = nox_u_move[kind];
    t = TILE(x, y);
    if (!move_class_ok(mv, t)) {
        return NOX_NONE;
    }
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE) {
            break;
        }
    }
    if (u == NOX_MAX_UNITS) {
        return NOX_NONE;
    }
    u_kind[u] = kind;
    u_slot[u] = slot;
    u_x[u] = x;
    u_y[u] = y;
    u_fx[u] = x;
    u_fy[u] = y;
    u_tx[u] = x;
    u_ty[u] = y;
    u_cool[u] = 0;
    u_dir[u] = 0;
    u_hand[u] = 0;
    u_blk[u] = 0;
    u_flags[u] = 0;
    u_hp[u] = nox_u_hp[kind];
    m_occ[t] = (nox_u8)(u + 1);
    return u;
}

nox_u8 nox_spawn_building(nox_u8 kind, nox_u8 x, nox_u8 y)
{
    nox_u8 b, slot, w, h, i, j;
    nox_u16 t;

    if (!g_ready || kind >= NOX_NBLDS || x >= NOX_W || y >= NOX_H) {
        return NOX_NONE;
    }
    slot = g_side_slot[nox_b_side[kind]];
    if (slot == NOX_NONE) {
        return NOX_NONE;
    }
    w = nox_b_w[kind];
    h = nox_b_h[kind];
    if (x + w > NOX_W || y + h > NOX_H) {
        return NOX_NONE;
    }
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            t = TILE(x + i, y + j);
            if (m_occ[t] != 0 || ground_at(t) == NOX_G_BOULDER) {
                return NOX_NONE;
            }
        }
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE) {
            break;
        }
    }
    if (b == NOX_MAX_BLDS) {
        return NOX_NONE;
    }
    b_kind[b] = kind;
    b_slot[b] = slot;
    b_x[b] = x;
    b_y[b] = y;
    b_hp[b] = nox_b_hp[kind];
    b_flags[b] = 1;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            m_occ[TILE(x + i, y + j)] = (nox_u8)(0x80 | b);
        }
    }
    return b;
}

void nox_order(nox_u8 side, nox_u8 kind, nox_u8 who, nox_u8 x, nox_u8 y)
{
    nox_u8 slot, mv, i;
    int dx, dy, r, tx, ty, nx, ny, found;

    if (!g_ready || who >= NOX_MAX_UNITS || u_kind[who] == NOX_NONE || side > 2) {
        return;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE || slot != u_slot[who] || x >= NOX_W || y >= NOX_H) {
        return;
    }
    if (kind == NOX_ORDER_STOP) {
        u_flags[who] = (nox_u8)(u_flags[who] & ~UF_ORDER);
        return;
    }
    if (kind != NOX_ORDER_MOVE) {
        return;
    }
    /* the target: the tile, or else the nearest free tile within 2 (no search: a ring) */
    mv = nox_u_move[u_kind[who]];
    tx = x;
    ty = y;
    if (!move_class_ok(mv, TILE(x, y))) {
        found = 0;
        for (r = 1; r <= 2 && !found; r++) {
            for (dy = -r; dy <= r && !found; dy++) {
                for (dx = -r; dx <= r && !found; dx++) {
                    nx = x + dx;
                    ny = y + dy;
                    if (nx >= 0 && ny >= 0 && nx < NOX_W && ny < NOX_H &&
                        move_class_ok(mv, TILE(nx, ny))) {
                        tx = nx;
                        ty = ny;
                        found = 1;
                    }
                }
            }
        }
        if (!found) {
            return;
        }
    }
    i = who;
    u_tx[i] = (nox_u8)tx;
    u_ty[i] = (nox_u8)ty;
    u_flags[i] = (nox_u8)(u_flags[i] | UF_ORDER);
    u_blk[i] = 0;
    u_hand[i] = 0;
}

/* ---- tick ---- */
void nox_tick(void)
{
    nox_u8 u;

    if (!g_ready) {
        return;
    }
    g_tick++;
    g_sun_t++;
    if (g_sun_t >= NOX_SUN_TILE_TICKS) {
        g_sun_t = 0;
        g_band = (nox_u8)((g_band + NOX_H - 1) & (NOX_H - 1));  /* north, one tile */
    }
    g_ndirty = 0;
    g_dirty_all = 0;
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || !(u_flags[u] & UF_ORDER)) {
            continue;
        }
        if (u_cool[u] != 0) {
            u_cool[u]--;
            continue;
        }
        unit_step(u);
    }
    if ((g_tick & (NOX_VIS_EVERY - 1)) == 0) {
        see_refresh(0);
    } else if ((g_tick & (NOX_VIS_EVERY - 1)) == NOX_VIS_EVERY / 2) {
        see_refresh(1);
    }
    g_rng = (nox_u16)(((unsigned long)g_rng * 25173UL + 13849UL) & 0xFFFFUL);
}

nox_u16 nox_ticks(void)
{
    return g_tick;
}

/* ---- checksum: 16 bits over everything that is state (Fletcher-16 on 8-bit sums) ---- */
static nox_u8 ck_s1;
static nox_u8 ck_s2;

static void ck_byte(nox_u8 b)
{
    ck_s1 = (nox_u8)(ck_s1 + b);
    ck_s2 = (nox_u8)(ck_s2 + ck_s1);
}

static void ck_bytes(const nox_u8 *p, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        ck_byte(p[i]);
    }
}

nox_u16 nox_checksum(void)
{
    ck_s1 = 0x1D;
    ck_s2 = 0x0F;
    ck_bytes(u_kind, NOX_MAX_UNITS);
    ck_bytes(u_slot, NOX_MAX_UNITS);
    ck_bytes(u_x, NOX_MAX_UNITS);
    ck_bytes(u_y, NOX_MAX_UNITS);
    ck_bytes(u_fx, NOX_MAX_UNITS);
    ck_bytes(u_fy, NOX_MAX_UNITS);
    ck_bytes(u_tx, NOX_MAX_UNITS);
    ck_bytes(u_ty, NOX_MAX_UNITS);
    ck_bytes(u_cool, NOX_MAX_UNITS);
    ck_bytes(u_dir, NOX_MAX_UNITS);
    ck_bytes(u_hand, NOX_MAX_UNITS);
    ck_bytes(u_blk, NOX_MAX_UNITS);
    ck_bytes(u_flags, NOX_MAX_UNITS);
    ck_bytes(u_hp, NOX_MAX_UNITS);
    ck_bytes(b_kind, NOX_MAX_BLDS);
    ck_bytes(b_slot, NOX_MAX_BLDS);
    ck_bytes(b_x, NOX_MAX_BLDS);
    ck_bytes(b_y, NOX_MAX_BLDS);
    ck_bytes(b_hp, NOX_MAX_BLDS);
    ck_bytes(b_flags, NOX_MAX_BLDS);
    ck_bytes(m_ground, NOX_TILES / 2);
    ck_bytes(m_amount, NOX_TILES);
    ck_bytes(m_occ, NOX_TILES);
    ck_bytes((const nox_u8 *)s_vis, 2 * NOX_H * NOX_ROWBYTES);
    ck_bytes((const nox_u8 *)s_seen, 2 * NOX_H * NOX_ROWBYTES);
    ck_byte((nox_u8)(g_tick & 0xFF));
    ck_byte((nox_u8)(g_tick >> 8));
    ck_byte(g_sun_t);
    ck_byte(g_band);
    ck_byte((nox_u8)(g_rng & 0xFF));
    ck_byte((nox_u8)(g_rng >> 8));
    return (nox_u16)((ck_s2 << 8) | ck_s1);
}

/* ---- questions for a view ---- */
nox_u8 nox_changed_count(void)
{
    return g_ndirty;
}

nox_u16 nox_changed_tile(nox_u8 i)
{
    if (i >= g_ndirty) {
        return 0xFFFF;
    }
    return g_dirty[i];
}

nox_u8 nox_changed_all(void)
{
    return g_dirty_all;
}

nox_u8 nox_visible(nox_u8 side, nox_u8 x, nox_u8 y)
{
    nox_u8 slot;
    if (side > 2 || x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE) {
        return 0;
    }
    return (nox_u8)((s_vis[slot][y][x >> 3] >> (x & 7)) & 1);
}

nox_u8 nox_explored(nox_u8 side, nox_u8 x, nox_u8 y)
{
    nox_u8 slot;
    if (side > 2 || x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    slot = g_side_slot[side];
    if (slot == NOX_NONE) {
        return 0;
    }
    return (nox_u8)((s_seen[slot][y][x >> 3] >> (x & 7)) & 1);
}

nox_u8 nox_ground(nox_u8 x, nox_u8 y)
{
    if (x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    return ground_at(TILE(x, y));
}

nox_u8 nox_amount(nox_u8 x, nox_u8 y)
{
    if (x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    return m_amount[TILE(x, y)];
}

nox_u8 nox_occupant(nox_u8 x, nox_u8 y)
{
    if (x >= NOX_W || y >= NOX_H) {
        return 0;
    }
    return m_occ[TILE(x, y)];
}

nox_u8 nox_unit_pos(nox_u8 u, nox_u8 *x, nox_u8 *y, nox_u8 *fx, nox_u8 *fy, nox_u8 *left)
{
    if (u >= NOX_MAX_UNITS || u_kind[u] == NOX_NONE) {
        return 0;
    }
    *x = u_x[u];
    *y = u_y[u];
    *fx = u_fx[u];
    *fy = u_fy[u];
    *left = u_cool[u];
    return 1;
}

nox_u8 nox_unit_kind(nox_u8 u)
{
    if (u >= NOX_MAX_UNITS) {
        return NOX_NONE;
    }
    return u_kind[u];
}

nox_u8 nox_unit_slot(nox_u8 u)
{
    if (u >= NOX_MAX_UNITS || u_kind[u] == NOX_NONE) {
        return NOX_NONE;
    }
    return u_slot[u];
}

void nox_shadow(nox_u8 *top, nox_u8 *rows)
{
    *top = g_band;
    *rows = NOX_SUN_ROWS;
}

nox_u8 nox_in_shadow(nox_u8 y)
{
    return in_shadow_row(y);
}
