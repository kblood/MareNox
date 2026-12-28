/* Armies of the same price against each other, with the real rules.
 * Arguments: worth, then sideA, sideB, then unit kind and share (in tenths) for A, "-", the same for B.
 * Prints the mean of what is left (A minus B) in percent of the worth, over 8 battles: the two sides change
 * places, the Quorum has its signal in half of them. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../nox_int.h"

static u8 map[256];
static const u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
static int kind[2][6], part[2][6], parts[2];

/* helium comes on top of the sand from the dark fields: one is worth two of sand */
static int price(int k) { return (nox_u_sand[k] + 2 * nox_u_helium[k]) / nox_u_pack[k]; }

static int worth(int slot)
{
    int u, sum = 0;
    for (u = slot * NOX_UPS; u < (slot + 1) * NOX_UPS; u++) if (u_kind[u] != NOX_NONE)
        sum += u_load[u] ? u_load[u] : price(u_kind[u]) / 2 + price(u_kind[u]) * u_hp[u] / nox_u_hp[u_kind[u]] / 2;
    return sum;
}

static void army(int slot, int who, int money)
{
    int i, n, row = 0, x, y, want;
    /* the slow and strong first, in rows seen from the enemy */
    for (i = 0; i < parts[who]; i++) {
        want = money * part[who][i] / 10;
        for (n = (want + price(kind[who][i]) / 2) / price(kind[who][i]); n > 0; n--) {
            y = 10 + row * 5 % 12;
            x = slot ? 22 + row / 12 : 9 - row / 12;
            row++;
            if (x < 3 || x > 28) return;
            nox_put_unit((u8)kind[who][i], (u8)x, (u8)y);
        }
    }
}

/* the mean of eight battles; low and high: the worst and the best of them */
#ifdef _WIN32
__declspec(dllexport)
#endif
int arena(int money, int side_a, int side_b, int first, int *low, int *high)
{
    int side[2], i, t, turn, sum = 0, start, u, r;
    side[0] = side_a;
    side[1] = side_b;
    *low = 1000;
    *high = -1000;
    memset(map, '.', 256);
    for (turn = 0; turn < 8; turn++) {
        int a = turn & 1;
        nox_start(map, (u8)side[a], (u8)side[!a], 0, (u16)((turn + first) * 771 + 5));
        nox_put_bld(MAIN[side[a]], 1, 1);
        nox_put_bld(MAIN[side[!a]], 28, 28);
        for (i = 0; i < 256; i++) s_sig[i] = (u8)((turn >> 1) & 1);
        army(0, a, money);
        army(1, !a, money);
        start = worth(0) > worth(1) ? worth(0) : worth(1);
        for (t = 0; t < 1500; t++) {
            if (t % 60 == 0) for (u = 0; u < NOX_UNITS; u++) if (u_kind[u] != NOX_NONE && u_mode[u] == NOX_STOP && u_tgt[u] == NOX_NONE)
                nox_order((u8)u, NOX_ATTACK, (u8)((t / 60 + (u >= NOX_UPS)) & 1 ? 9 : 22), (u8)(13 + u % 6));
            nox_tick();
            g_front = 0;
            if (!worth(0) || !worth(1)) break;
        }
        r = 100 * (worth(a) - worth(!a)) / start;
        sum += r;
        if (r < *low) *low = r;
        if (r > *high) *high = r;
    }
    return sum / 8;
}

/* n: how many kinds the army of who has; then kind, share, kind, share ... */
#ifdef _WIN32
__declspec(dllexport)
#endif
void arena_army(int who, int n, const int *kinds)
{
    int i;
    parts[who] = n;
    for (i = 0; i < n; i++) {
        kind[who][i] = kinds[2 * i];
        part[who][i] = kinds[2 * i + 1];
    }
}

int main(int c, char **v)
{
    int i, who = 0, low, high, mean;
    for (i = 4; i < c; i++) {
        if (!strcmp(v[i], "-")) { who = 1; continue; }
        kind[who][parts[who]] = atoi(v[i]);
        part[who][parts[who]++] = atoi(v[++i]);
    }
    mean = arena(atoi(v[1]), atoi(v[2]), atoi(v[3]), 0, &low, &high);
    printf("%d %d %d\n", mean, low, high);
    return 0;
}
