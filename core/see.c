/* Sight and signal, in cells of 2^NOX_FS tiles: 16 x 16 cells, so a cell's number is one byte. */
#include "nox_int.h"

/* half widths of a round spot: radius in cells, rows from the middle */
static const u8 HW[7][7] = {
    {0, 0, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0, 0}, {2, 2, 1, 0, 0, 0, 0}, {3, 3, 2, 1, 0, 0, 0},
    {4, 4, 3, 3, 1, 0, 0}, {5, 5, 4, 4, 3, 2, 0}, {6, 6, 5, 5, 4, 3, 2}};

/* What stands in this cell sees so far. In the night everybody sees a tile less, the Mandate two. */
void see_mark(u8 slot, u8 cell, u8 sight, u8 y)
{
    u8 *fog = s_fog[slot];
    u8 cx = cell & 15, cy = cell >> 4, r, k, w, l, n, row;
    const u8 *hw;
    if (NOX_DARK(y)) {
        r = g_side[slot] == NOX_SIDE_MANDATE ? 2 : 1;
        sight = sight > r ? (u8)(sight - r) : 1;
    }
    r = (u8)((sight + (1 << (NOX_FS - 1))) >> NOX_FS);
    hw = HW[r];
    for (k = 0; k <= r; k++) {
        w = hw[k];
        l = cx >= w ? (u8)(cx - w) : 0;
        n = (u8)(cx + w);
        if (n > 15) {
            n = 15;
        }
        n = (u8)(n - l);
        if (cy >= k) {
            u8 i = n, c;
            row = (u8)(cell - cx - (k << 4) + l);
            c = row;
            do {
                fog[c] = FOG_FRESH;
                c++;
            } while (i--);
        }
        if (k && cy + k < 16) {
            u8 i = n, c;
            row = (u8)(cell - cx + (k << 4) + l);
            c = row;
            do {
                fog[c] = FOG_FRESH;
                c++;
            } while (i--);
        }
    }
}

/* The Quorum's signal: how many cores, masts and relays reach a cell. add: 1 or 0xFF. */
void sig_disc(u8 cell, u8 r, u8 add)
{
    u8 cx = cell & 15, cy = cell >> 4, k, w, l, n, c, i;
    const u8 *hw = HW[r];
    for (k = 0; k <= r; k++) {
        w = hw[k];
        l = cx >= w ? (u8)(cx - w) : 0;
        n = (u8)(cx + w);
        if (n > 15) {
            n = 15;
        }
        n = (u8)(n - l);
        if (cy >= k) {
            c = (u8)(cell - cx - (k << 4) + l);
            i = n;
            do {
                s_sig[c] = (u8)(s_sig[c] + add);
                c++;
            } while (i--);
        }
        if (k && cy + k < 16) {
            c = (u8)(cell - cx + (k << 4) + l);
            i = n;
            do {
                s_sig[c] = (u8)(s_sig[c] + add);
                c++;
            } while (i--);
        }
    }
}

/* Whether a slot has seen a cell at all, now or before: 0 never. */
u8 see_ever(u8 slot, u8 cell)
{
    return s_fog[slot][cell];
}

/* Every tick: a sixteenth of the fog fades one step, a sixteenth of all eyes look again. */
void see_tick(void)
{
    u8 i, c = (u8)(g_now << 4), v, u, k;
    for (i = 16; i; i--) {
        v = s_fog[0][c];
        if (v > 1) {
            s_fog[0][c] = (u8)(v - 1);
        }
        v = s_fog[1][c];
        if (v > 1) {
            s_fog[1][c] = (u8)(v - 1);
        }
        c++;
    }
    for (u = g_now & 15; u < NOX_UNITS; u += 16) {
        k = u_kind[u];
        if (k != NOX_NONE && u_mode[u] != NOX_UNDER) {
            see_mark(NOX_USLOT(u), u_cell[u], nox_u_sight[k], u_y[u]);
            /* old hands of the Mandate mend themselves */
            if (u_kills[u] >= 5 && u_hp[u] < nox_u_hp[k] && nox_u_side[k] == NOX_SIDE_MANDATE) {
                u_hp[u]++;
            }
        }
    }
    for (u = g_now & 15; u < NOX_BLDS; u += 16) {
        k = b_kind[u];
        if (k != NOX_NONE && b_left[u] == 0) {
            see_mark(NOX_BSLOT(u), NOX_CELL(b_x[u] + 1, b_y[u] + 1), nox_b_sight[k], b_y[u]);
        }
    }
}
