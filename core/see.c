/* Sight of the sides and the shadow band. The sight of one side is rebuilt from
 * scratch every NOX_VIS_EVERY ticks (one side per half of that period): rows of
 * bits, a disc per unit and building, cut at boulders in its own row. */
#include "nox_int.h"

nox_u8 in_shadow_row(int y)
{
    return (nox_u8)(((y + NOX_H - g_band) & (NOX_H - 1)) < NOX_SUN_ROWS);
}

/* Bits from bit i up (LMASK) and bits 0 .. i (RMASK): tables, so that no variable
 * shift runs on the 6502. */
static const nox_u8 LMASK[8] = {0xFF, 0xFE, 0xFC, 0xF8, 0xF0, 0xE0, 0xC0, 0x80};
static const nox_u8 RMASK[8] = {0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xFF};

/* Sets bits l..r of one row (both the seen-now and the ever-seen rows). */
static void span(nox_u8 *v, nox_u8 *s, int l, int r)
{
    int bl = l >> 3;
    int br = r >> 3;
    int b;

    if (bl == br) {
        v[bl] |= LMASK[l & 7] & RMASK[r & 7];
        s[bl] |= LMASK[l & 7] & RMASK[r & 7];
        return;
    }
    v[bl] |= LMASK[l & 7];
    s[bl] |= LMASK[l & 7];
    for (b = bl + 1; b < br; b++) {
        v[b] = 0xFF;
        s[b] = 0xFF;
    }
    v[br] |= RMASK[r & 7];
    s[br] |= RMASK[r & 7];
}

/* A disc of radius r around cx, cy. A boulder in a row ends the sight in that row
 * (the boulder itself is seen). Coordinates fit in 8 bits: the loops use them so. */
static void disc(nox_u8 slot, nox_u8 cx, nox_u8 cy, nox_u8 r)
{
    signed char dy;
    nox_u8 row, w, l, rr, xx;
    const nox_u8 *circ;
    nox_u8 (*vis)[NOX_ROWBYTES];
    nox_u8 (*seen)[NOX_ROWBYTES];

    if (r < 1) {
        r = 1;
    }
    if (r > NOX_CIRC_MAX) {
        r = NOX_CIRC_MAX;
    }
    circ = nox_circ[r];
    vis = s_vis[slot];
    seen = s_seen[slot];
    for (dy = -(signed char)r; dy <= (signed char)r; dy++) {
        signed char ady = dy < 0 ? (signed char)-dy : dy;
        int ry = (int)cy + dy;
        if (ry < 0 || ry >= NOX_H) {
            continue;
        }
        row = (nox_u8)ry;
        w = circ[ady];
        l = (nox_u8)(cx >= w ? cx - w : 0);
        rr = (nox_u8)(cx + w >= NOX_W ? NOX_W - 1 : cx + w);
        if (m_rowboulder[row] != 0) {
            nox_u16 base = (nox_u16)row << NOX_WS;
            for (xx = cx; xx > l; xx--) {
                if (ground_at(base + xx - 1) == NOX_G_BOULDER) {
                    l = xx - 1;
                    break;
                }
            }
            for (xx = cx; xx < rr; xx++) {
                if (ground_at(base + xx + 1) == NOX_G_BOULDER) {
                    rr = xx + 1;
                    break;
                }
            }
        }
        span(vis[row], seen[row], l, rr);
    }
}

void see_refresh(nox_u8 slot)
{
    int u, b, r, y;
    nox_u8 kind, row, k;

    for (row = 0; row < NOX_H; row++) {
        for (k = 0; k < NOX_ROWBYTES; k++) {
            s_vis[slot][row][k] = 0;
        }
    }
    for (u = 0; u < NOX_MAX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || u_slot[u] != slot) {
            continue;
        }
        kind = u_kind[u];
        y = u_y[u];
        /* in the shadow everybody sees one tile less, Mandate units two */
        r = nox_u_sight[kind];
        if (in_shadow_row(y)) {
            r -= (nox_u_side[kind] == NOX_SIDE_MANDATE) ? 2 : 1;
        }
        disc(slot, u_x[u], y, r);
    }
    for (b = 0; b < NOX_MAX_BLDS; b++) {
        if (b_kind[b] == NOX_NONE || b_slot[b] != slot || !(b_flags[b] & BF_DONE)) {
            continue;
        }
        kind = b_kind[b];
        r = nox_b_sight[kind];
        if (in_shadow_row(b_y[b])) {
            r -= 1;
        }
        disc(slot, b_x[b] + nox_b_w[kind] / 2, b_y[b] + nox_b_h[kind] / 2, r);
    }
}
