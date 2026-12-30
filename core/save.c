/* Saved games: the file is described in save.h. The state is handed over by nox_state, way_state, ai_state and mission_state, the
 * same calls for saving and for loading: so a variable that is not listed there is not saved, and no list is kept twice. */
#include "nox_int.h"
#include "save.h"
#ifdef NOX_MISSIONS
#include "mission.h"
#endif

#define VERSION 1
#define HEAD_LEN (NOX_SAVE_OVERHEAD - 2)

static nox_u8 ck1, ck2;                    /* the check of the bytes so far */
static nox_u16 total;                      /* bytes saved so far */
static void (*s_put)(const void *bytes, nox_u16 n);
static nox_u16 (*s_get)(void *bytes, nox_u16 n);
static nox_u8 fault;                       /* a code of save.h: the state read so far went wrong; nothing more is read */

static void sum(const nox_u8 *b, nox_u16 n)
{
    nox_u8 a = ck1, c = ck2;
    while (n) {
        a = (nox_u8)(a + *b++);
        c = (nox_u8)(c + a);
        n--;
    }
    ck1 = a;
    ck2 = c;
}

/* ---- saving ---- */

static void put_bytes(const nox_u8 *b, nox_u16 n)
{
    sum(b, n);
    total = (nox_u16)(total + n);
    s_put(b, n);
}

static void put_items(void *p, nox_u16 n, nox_u8 w)
{
#ifdef NOX_SAVE_FIELDS
    (void)w;
    put_bytes(p, n);
#else
    nox_u8 buf[2];
    nox_u16 i, v;
    if (w == 1) {
        put_bytes(p, n);
        return;
    }
    for (i = 0; i < n; i++) {
        v = ((nox_u16 *)p)[i];
        buf[0] = (nox_u8)v;
        buf[1] = (nox_u8)(v >> 8);
        put_bytes(buf, 2);
    }
#endif
}

/* ---- loading: the bytes go straight into the war; a fault ends the reading ---- */

static void get_bytes(nox_u8 *b, nox_u16 n)
{
    if (!fault) {
        if (s_get(b, n) != n) {
            fault = NOX_SAVE_SHORT;
        } else {
            sum(b, n);
        }
    }
}

static void get_items(void *p, nox_u16 n, nox_u8 w)
{
#ifdef NOX_SAVE_FIELDS
    (void)w;
    get_bytes(p, n);
#else
    nox_u8 buf[2];
    nox_u16 i;
    if (w == 1) {
        get_bytes(p, n);
        return;
    }
    for (i = 0; i < n && !fault; i++) {
        get_bytes(buf, 2);
        if (!fault) {
            ((nox_u16 *)p)[i] = (nox_u16)(buf[0] | ((nox_u16)buf[1] << 8));
        }
    }
#endif
}

static void all_state(save_fn h)
{
    nox_state(h);
#ifndef NOX_SAVE_FIELDS
    way_state(h);
    ai_state(h);
#ifdef NOX_MISSIONS
    mission_state(h);
#endif
#endif
}

/* The war after a fault: plain ground, nothing on it. */
#ifndef NOX_SAVE_RESTART_ON_FAULT
NOX_LATE static void empty_war(void)
{
    static nox_u8 plain[(NOX_W / 2) * (NOX_W / 2)];
    nox_u16 i;
    for (i = 0; i < (NOX_W / 2) * (NOX_W / 2); i++) {
        plain[i] = '.';
    }
    nox_start(plain, 0, 1, 0, 1);
}
#endif

NOX_LATE nox_u16 nox_save(void (*put)(const void *bytes, nox_u16 n))
{
    nox_u8 head[HEAD_LEN], chk[2], mission = 0;
#ifdef NOX_MISSIONS
    if (g_mission) {
        if (mission_nr() == NOX_NONE) {
            return 0;                      /* the caller did not say which mission: nothing can be saved */
        }
        mission = (nox_u8)(mission_nr() + 1);
    }
#endif
    head[0] = 'M';
    head[1] = 'N';
    head[2] = 'O';
    head[3] = 'X';
    head[4] = VERSION;
    head[5] = NOX_WS;
    head[6] = NOX_UPS;
    head[7] = NOX_BPS;
    head[8] = mission;
    s_put = put;
    ck1 = 1;
    ck2 = 0;
    total = 0;
    put_bytes(head, HEAD_LEN);
    all_state(put_items);
    chk[0] = ck1;
    chk[1] = ck2;
    s_put(chk, 2);
    return (nox_u16)(total + 2);
}

NOX_LATE nox_u8 nox_load(nox_u16 (*get)(void *bytes, nox_u16 n))
{
    nox_u8 head[HEAD_LEN], chk[2], one[1], given = 0;
    s_get = get;
    ck1 = 1;
    ck2 = 0;
    fault = NOX_SAVE_OK;
#ifdef NOX_MISSIONS
    if (mission_nr() != NOX_NONE) {
        given = (nox_u8)(mission_nr() + 1);
    }
#endif
    if (s_get(head, HEAD_LEN) != HEAD_LEN) {
        return NOX_SAVE_SHORT;             /* the war is not touched */
    }
    if (head[0] != 'M' || head[1] != 'N' || head[2] != 'O' || head[3] != 'X') {
        return NOX_SAVE_NOT;
    }
    if (head[4] != VERSION) {
        return NOX_SAVE_VERSION;
    }
    if (head[5] != NOX_WS || head[6] != NOX_UPS || head[7] != NOX_BPS) {
        return NOX_SAVE_SIZE;
    }
    if (head[8] && head[8] != given) {
        return NOX_SAVE_MISSION;
    }
    sum(head, HEAD_LEN);
    all_state(get_items);
    if (!fault) {
        if (s_get(chk, 2) != 2) {
            fault = NOX_SAVE_SHORT;
        } else if (chk[0] != ck1 || chk[1] != ck2) {
            fault = NOX_SAVE_CHECK;
        } else if (s_get(one, 1) != 0) {
            fault = NOX_SAVE_LONG;
        }
    }
    if (fault) {
#ifndef NOX_SAVE_RESTART_ON_FAULT
        empty_war();
#endif
        return fault;
    }
    return NOX_SAVE_OK;
}

/* ---- the sum for playing together (docs/MULTIPLAYER.md, "Checksums") ----
 * The same list as a save, without the events of the last tick (g_nev, g_ev: the view's, not the war's). Two sums, each only adding:
 * a adds every byte, b adds a after every byte; so a single byte that changes moves b by its change times the bytes after it, which
 * is never 0 mod 2^32 here. Only addition and shifts: a 68000 has no quick multiply. A 16-bit number goes in low byte first.
 * The sums are carried in unsigned long; only their low 32 bits are kept, which addition keeps exact on every machine. */
#if defined(NOX_SAVE) && !defined(NOX_SAVE_FIELDS)
static unsigned long s32_a, s32_b;

static void sum32_byte(nox_u8 c)
{
    s32_a += c;
    s32_b += s32_a;
}

static void sum32_item(void *p, nox_u16 n, nox_u8 w)
{
    nox_u16 i, v;
    const nox_u8 *b = (const nox_u8 *)p;
    if (p == (void *)&g_nev || p == (void *)&g_ev[0][0]) {
        return;
    }
    if (w == 1) {
        for (i = 0; i < n; i++) {
            sum32_byte(b[i]);
        }
        return;
    }
    for (i = 0; i < n; i++) {
        v = ((const nox_u16 *)p)[i];
        sum32_byte((nox_u8)v);
        sum32_byte((nox_u8)(v >> 8));
    }
}

void save_list(save_fn h)
{
    all_state(h);
}

unsigned long nox_checksum32(void)
{
    unsigned long a, b;
    s32_a = 1;
    s32_b = 0;
    all_state(sum32_item);
    a = s32_a & 0xFFFFFFFFUL;
    b = s32_b & 0xFFFFFFFFUL;
    return (a ^ (((b << 16) | (b >> 16)) & 0xFFFFFFFFUL)) & 0xFFFFFFFFUL;
}
#endif
