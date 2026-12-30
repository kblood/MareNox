/* The way round what stands still. A way field says for every tile which way to go to one goal; all
 * units with the same goal share it. It is worked out from the goal outwards, NODES tiles a tick, one
 * field at a time. Until then, and wherever nothing is in the way, a unit goes straight on. */
#include "nox_int.h"
#ifdef NOX_MISSIONS
#include "mission.h"
#endif

/* Half a byte a tile, the south half of the map in the high ones. 0: not reached; 1 2 3 4: go east, south, west, north; 5: the goal */
#define HALF (NOX_TILES / 2)
static u8 f_dir[FIELDS][HALF];
static u8 f_tx[FIELDS], f_ty[FIELDS];
static u8 f_shut[FIELDS];               /* the shut ground (SHUT_AIR or SHUT_WALK, bits 6 and 7); bit 0: REV, the field's order (see way_tick) */
static u8 f_state[FIELDS];              /* 0 empty, 1 waiting, 2 being made, 3 ready */
static u8 f_used[FIELDS];               /* low byte of tick / 8 of its last use */

static u16 q_t[256];                    /* tiles whose neighbours are still to be looked at */
static u8 q_head, q_tail;
static u8 g_run, g_wipe;                /* the field being made; pages wiped so far */
#define REV 1                           /* in f_shut: 1 the field looks at its neighbours in the other order (see way_tick) */

void way_reset(void)
{
    u8 f;
    g_seeks = 0;                             /* scratch of the tick, but in the sum: a war must not begin with the last one's */
    g_busy = 0;
    for (f = 0; f < FIELDS; f++) {
        f_state[f] = 0;
        f_used[f] = 0;
        f_tx[f] = f_ty[f] = f_shut[f] = 0;
    }
    g_run = NOX_NONE;
    g_wipe = 0;
    q_head = q_tail = 0;
}

/* A building came or went: every field is made again. */
void way_changed(void)
{
    u8 f;
    for (f = 0; f < FIELDS; f++) {
        if (f_state[f] > 1) {
            f_state[f] = 1;
        }
    }
    g_run = NOX_NONE;
}

u8 way_ask(u8 tx, u8 ty, u8 shut)
{
    u8 f, old = NOX_NONE, age, most = 2, clock = (u8)(g_tick >> 3);
    for (f = 0; f < FIELDS; f++) {
        if (f_state[f]) {
            if (f_tx[f] == tx && f_ty[f] == ty && (f_shut[f] & ~REV) == shut) {
                f_used[f] = clock;
                return f;
            }
            age = (u8)(clock - f_used[f]);
        } else {
            age = 255;
        }
        if (age > most) {
            most = age;
            old = f;
        }
    }
    if (old != NOX_NONE) {
        if (g_run == old) {
            g_run = NOX_NONE;
        }
        f_tx[old] = tx;
        f_ty[old] = ty;
        f_shut[old] = (u8)(shut | (f_shut[old] & REV));
        f_state[old] = 1;
        f_used[old] = clock;
    }
    return old;
}

u8 way_dir(u8 f, u16 t)
{
    u8 d;
    f_used[f] = (u8)(g_tick >> 3);
    if (f_state[f] < 2) {
        return 0xFE;
    }
    d = f_dir[f][t & (HALF - 1)];
    d = t & HALF ? (u8)(d >> 4) : (u8)(d & 15);
    if (!d) {
        return f_state[f] == 3 ? 0xFF : 0xFE;
    }
    return (u8)((u8)(d - 1) << 1);
}

static void seed(u8 *dir, u16 t)
{
    dir[t & (HALF - 1)] |= t & HALF ? 0x50 : 5;
    q_t[q_tail++] = t;
}

/* The four looks at a tile's neighbours, as k in D8 (nox.c): order 0 is E, S, W, N (k = 0, 2, 4, 6); order 1 (REV) is N, W, S, E,
 * which is the same k taken as 2j ^ 6. A tile reached from two of them at once takes the first one looked at, so the ties go the way
 * of the first look. The way back from the neighbour is the opposite look, 1 to 4 as f_dir has it: (k ^ 4) / 2 + 1 (E 3, S 4, W 1,
 * N 2 in order 0). */

/* In a free war each field turns the order over, in the slot it is made in, so the ties go each way in turn. A mission keeps the
 * old order in every field (g_mission): its wars are the same as before. */
void way_tick(void)
{
    u8 n, shut, j, w, h, b;
    u8 rv3, k;
    u16 t, m;
    u8 *dir, *p;

    if (g_run == NOX_NONE) {
        for (n = 0; n < FIELDS; n++) {
            if (f_state[n] == 1) {
                break;
            }
        }
        if (n == FIELDS) {
            return;
        }
        g_run = n;
        g_wipe = 0;
#ifndef NOX_WAY_OLD                  /* a build define for tools/same_war.py only: the order of v0.2.0 */
#ifdef NOX_MISSIONS
        if (!g_mission)
#endif
            f_shut[n] ^= REV;            /* a free war: this slot's order turns over */
#endif
    }
    dir = f_dir[g_run];
    if (g_wipe < HALF / 256) {
        p = dir + ((u16)g_wipe << 8);
        n = 0;
        do {
            p[n] = 0;
        } while (++n);
        g_wipe++;
        if (g_wipe == HALF / 256) {
            q_head = q_tail = 0;
            t = NOX_TILE(f_tx[g_run], f_ty[g_run]);
            b = m_occ[t];
            if (b & NOX_BLD) {
                /* to a building: from every tile of it */
                b &= 0x7F;
                t = NOX_TILE(b_x[b], b_y[b]);
                for (h = nox_b_h[b_kind[b]]; h; h--) {
                    for (w = 0; w < nox_b_w[b_kind[b]]; w++) {
                        seed(dir, (u16)(t + w));
                    }
                    t += NOX_W;
                }
            } else {
                seed(dir, t);
            }
            f_state[g_run] = 2;
        }
        return;
    }
    shut = f_shut[g_run] & ~REV;
    rv3 = (f_shut[g_run] & REV) ? 3 : 0;
    for (n = (u8)(NODES - g_busy); n; n--) {
        if (q_head == q_tail) {
            f_state[g_run] = 3;
            g_run = NOX_NONE;
            return;
        }
        t = q_t[q_head++];
        for (j = 0; j < 4; j++) {
            k = (u8)(j ^ rv3);                   /* k / 2 */
            m = (u16)(t + D8[k << 1]);
            if (!(m_ground[m] & shut)) {
                p = dir + (m & (HALF - 1));
                b = (u8)((k ^ 2) + 1);
                if (m & HALF) {
                    if (*p & 0xF0) {
                        continue;
                    }
                    *p |= (u8)(b << 4);
                } else {
                    if (*p & 0x0F) {
                        continue;
                    }
                    *p |= b;
                }
                q_t[q_tail++] = m;
            }
        }
    }
}

#if defined(NOX_SAVE) || defined(NOX_SAVE_FIELDS)
/* The way fields and the queue of the one being made. See save.c. */
STATE_BEGIN(way_state)
    SV8(f_dir) SV8(f_tx) SV8(f_ty) SV8(f_shut) SV8(f_state) SV8(f_used)
    SV16(q_t) SV8(q_head) SV8(q_tail) SV8(g_run) SV8(g_wipe)
STATE_END
#endif
