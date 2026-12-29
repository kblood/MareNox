/* The panel of the war on the Amiga (panel.h). The rules are the core's: this file asks it (core/nox.h), shows what it answers
   and keeps the choice of the player. The look, the words and the keys follow pc/hand.c. C89, whole numbers, no library.

   Panel layout, in dots from the panel's corner (PNL_X, PNL_Y):
     0..63 x 0..63     the small map (minimap.c)
     66..74            the head: the name of the chosen thing (two lines), or of what the pointer is on
     84..103           the chosen thing's picture (up to 24 x 20), its hit points, its state
     108               a progress bar (building, making)
     111..119          three tabs: BUILD, MAKE, ORDERS (26 dots each)
     124..223          the cells: two columns (x 0 and 42, 38 wide), three rows (33 high): a picture, its price */
#include "../../core/mission.h"
#include "panel.h"
#include "profile.h"
#include "minimap.h"
#include "words_ids.h"
#ifdef PLAY_TEST
#include "../bench/tell.h"
#include "play.h"
#endif

/* ---- the numbers of the panel ---- */
#define PN_NAME_Y 66
#define PN_PIC_X 0
#define PN_PIC_Y 84
#define PN_STAT_X 28
#define PN_BAR_Y 93
#define PN_STAT_Y 100
#define PN_PROG_Y 108
#define PN_TAB_Y 111
#define PN_TAB_H 9
#define PN_TAB_W 26
#define PN_TAB_STEP 27
#define PN_CELL_Y 124
#define PN_CELL_STEP 33
#define PN_CELL_W 38
#define PN_CELL_H 32
#define PN_CELL_STEP_X 42
#define PN_CHOSEN_H 45              /* the chosen block: y 66 .. 110 */
#define PN_CHOSEN_ROWS 3            /* kind rows of a choice of several kinds: at most three, the last one "+N" when more */
#define PN_PLUS 11                  /* the glyph of '+' (the font's order is ASCII from 32) */
#define PN_MINI 64
#define PN_TOP_TEXT_Y 4
#define PN_MSG_KEEP 60              /* ticks a message stays on the line */
#define PN_MSG_N 4
#define PN_MSG_LEN 48

#define PN_BOX_MAX_W 24
#define PN_BOX_MAX_H 20

#define G_SLASH_ 15                 /* '/' */
#define PN_ZERO 16                  /* the glyph of '0'; the digits follow */
#define PN_SPACE 0
#define PN_PERCENT 5
#define PN_CHAR_D 68                /* 'd' */
#define PN_CHAR_S 83                /* 's' */
#define PN_CHAR_0 16
#define PN_CHAR_2 18
#define PN_GLYPHS 101
#define PN_GLYPH_W 8
#define PN_GLYPH_H 8

/* the core's rule numbers, as pc/hand.c has them (core/nox_int.h) */
#define PN_NEAR 6                   /* a building stands this near one of ours: the core's NEAR_BASE */
#define PN_SHUT_WALK 0x80           /* ground bit: closed to walkers */
#define PN_GLASS_CHG 225
#define PN_DRIVER_CHG 75
#define PN_HAMMER_CHG 150

#define PN_ABS(v) ((v) < 0 ? -(v) : (v))
#define PN_TRANSPARENT 255          /* a picture's dot with no colour */

/* the picture records of the side (panel-<side>.bin): the kinds 0..41 and the order icons from PNL_ICON */
#define PN_ICON 100
#define PN_RECS 128
#define PN_ORDERS 7

/* what a choice of the list is */
enum { ACT_PLACE, ACT_MAKE, ACT_AIM, ACT_ORDER };
/* why a thing cannot be done now (0: it can) */
enum { RS_NONE, RS_SAND, RS_HELIUM, RS_NEEDS, RS_SIGNAL, RS_FAR, RS_SAND_BELOW, RS_BLOCKED, RS_MAX, RS_BUILDING,
       RS_QUEUE_FULL, RS_QUEUE_OTHER, RS_CHARGING, RS_CANT };
/* the order buttons, in the order of ORDER_ICONS in convert.py */
enum { ORD_STOP, ORD_ATTACK, ORD_FIGHTERS, ORD_MINE, ORD_SHAFT, ORD_AIM, ORD_FIELD };

typedef struct {
    int act, kind, rec, bld, reason, arg;
} pn_item;

/* the memory helpers: no C library on the Amiga (the program is freestanding) */
static void zero_bytes(void *p, unsigned long n)
{
    nox_u8 *b = (nox_u8 *)p;
    while (n--)
        *b++ = 0;
}

static void copy_bytes(void *d, const void *s, unsigned long n)
{
    nox_u8 *a = (nox_u8 *)d;
    const nox_u8 *b = (const nox_u8 *)s;
    while (n--)
        *a++ = *b++;
}

/* ---- state ---- */
static struct pnl_setup st;
static int ready;
static const nox_u8 *rec_dots[PN_RECS];
static int rec_w[PN_RECS], rec_h[PN_RECS];
static const nox_u8 *rec_name[PN_RECS][2];
static int rec_len[PN_RECS][2];
static int me, lang;
static int tab = PNL_TAB_BUILD;
static int sel_bld = -1, placing = -1, aiming = -1;
static int attack_on, shaft_on, field_on;
static int list_top;
static int cam_x, cam_y;
static int speed = 1, paused_speed;
static long left_ticks = -1;
static int point_x = -1, point_y = -1;      /* the pointer, for the hover line (pnl_point) */
/* The list (list_build) is built again only when the panel was used (pnl_do, pnl_box, pnl_key) or the core ticked since it
   was built: a pointer move alone does not build it. */
static int list_dirty = 1;
static nox_u16 list_tick;
static nox_u8 sel[NOX_UNITS];
static nox_u8 group[10][NOX_UNITS];
static int n_items;
static pn_item items[NOX_NKINDS + PN_ORDERS];
static int hover_item = -1;
static nox_u8 msg_txt[PN_MSG_N][PN_MSG_LEN];
static int msg_len[PN_MSG_N];
static nox_u16 msg_t[PN_MSG_N];
static nox_u8 goal_txt[PNL_MSG_CHARS];   /* the mission's goal: the line above the messages (pnl_goal) */
static int goal_len;
static int msg_n;
/* the last drawn state of each region: a hash; 0 means not drawn yet */
static unsigned long sig_top, sig_msg, sig_chosen, sig_tabs, sig_cell[PNL_CELLS];

/* ---- the canvas ---- */
/* the dots x0 .. x0 + n - 1 of screen line y, in colour: each word touched in each plane is one write */
static void span(pnl_canvas *cv, int x0, int y, int n, int colour)
{
    int x1, first, last, wi, lo, hi, p;
    nox_u16 mask;
    if (y < 0 || y >= PNL_SCR_H || n <= 0) return;
    if (x0 < 0) { n += x0; x0 = 0; }
    if (x0 + n > PNL_SCR_W) n = PNL_SCR_W - x0;
    if (n <= 0) return;
    x1 = x0 + n - 1;
    first = x0 >> 4;
    last = x1 >> 4;
    for (wi = first; wi <= last; wi++) {
        lo = wi == first ? x0 & 15 : 0;
        hi = wi == last ? x1 & 15 : 15;
        mask = (nox_u16)((0xFFFFu >> lo) & (0xFFFFu << (15 - hi)));
        for (p = 0; p < PNL_PLANES; p++) {
            nox_u16 *w = &cv->bits[p][y * cv->row + wi];
            if ((colour >> p) & 1) *w |= mask;
            else *w &= (nox_u16)~mask;
            cv->writes++;
        }
    }
}

/* A panel draw is slow on a 68000: the input is sampled between its pieces (a row, a glyph), so that a click made during a
   long redraw is not lost. */
static void pnl_tick(pnl_canvas *cv)
{
    if (cv && cv->poll) cv->poll();
}

void pnl_fill(pnl_canvas *cv, int x, int y, int w, int h, int colour)
{
    int j;
    for (j = 0; j < h; j++) {
        span(cv, x, y + j, w, colour);
        pnl_tick(cv);
    }
}

void pnl_glyph(pnl_canvas *cv, int x, int y, int g, int colour)
{
    const nox_u8 *rows;
    int j, i, run, start;
    if (g < 0 || g >= PN_GLYPHS || !st.font) return;
    rows = st.font + 8 * g;
    for (j = 0; j < PN_GLYPH_H; j++) {
        run = 0;
        start = 0;
        for (i = 0; i <= 8; i++) {
            if (i < 8 && (rows[j] & (0x80 >> i))) {
                if (!run) start = i;
                run = 1;
            } else if (run) {
                span(cv, x + start, y + j, i - start, colour);
                run = 0;
            }
        }
    }
}

int pnl_text(pnl_canvas *cv, int x, int y, const nox_u8 *s, int n, int colour)
{
    int i;
    for (i = 0; i < n; i++) {
        pnl_glyph(cv, x, y, s[i], colour);
        pnl_tick(cv);
        x += PN_GLYPH_W;
    }
    return x;
}

/* a picture: dots a byte each, 255 transparent; runs of one colour are written as spans */
static void put_picture(pnl_canvas *cv, int x, int y, const nox_u8 *dots, int w, int h)
{
    int i, j, run, start, c;
    for (j = 0; j < h; j++) {
        run = 0;
        start = 0;
        c = -1;
        for (i = 0; i <= w; i++) {
            int d = i < w ? dots[j * w + i] : PN_TRANSPARENT;
            if (run && d != c) {
                span(cv, x + start, y + j, i - start, c);
                run = 0;
            }
            if (!run && d != PN_TRANSPARENT) {
                run = 1;
                start = i;
                c = d;
            }
        }
        pnl_tick(cv);
    }
}

/* ---- the side's file ---- */
static int rec_index_ok(int k) { return k >= 0 && k < PN_RECS; }

int pnl_start(const struct pnl_setup *s)
{
    unsigned long at = 0;
    int n, i, kind, w, h, l, j;
    if (!s || !s->word) return 1;
    list_dirty = 1;
    st.font = s->font;
    st.word = s->word;
    st.side = s->side;
    st.side_n = s->side_n;
    st.slot = s->slot;
    st.lang = s->lang;
    goal_len = 0;
    if (!st.font) return 2;
    me = s->slot ? 1 : 0;
    lang = s->lang ? 1 : 0;
    for (i = 0; i < PN_RECS; i++) {
        rec_dots[i] = 0;
        rec_name[i][0] = rec_name[i][1] = 0;
        rec_len[i][0] = rec_len[i][1] = 0;
    }
    if (!s->side || s->side_n < 1) return 1;
    n = s->side[at++];
    for (i = 0; i < n; i++) {
        if (at + 3 > s->side_n) return 1;
        kind = s->side[at];
        w = s->side[at + 1];
        h = s->side[at + 2];
        at += 3;
        if (!rec_index_ok(kind) || w < 1 || h < 1) return 1;
        if (at + (unsigned long)w * h > s->side_n) return 1;
        rec_dots[kind] = s->side + at;
        rec_w[kind] = w;
        rec_h[kind] = h;
        at += (unsigned long)w * h;
        for (j = 0; j < 2; j++) {
            if (at >= s->side_n) return 1;
            l = s->side[at++];
            if (at + l > s->side_n) return 1;
            rec_name[kind][j] = s->side + at;
            rec_len[kind][j] = l;
            at += l;
        }
    }
    ready = 1;
    tab = PNL_TAB_BUILD;
    sel_bld = placing = aiming = -1;
    attack_on = shaft_on = field_on = 0;
    list_top = 0;
    speed = 1;
    paused_speed = 0;
    zero_bytes(sel, sizeof sel);
    zero_bytes(group, sizeof group);
    msg_n = 0;
    sig_top = sig_msg = sig_chosen = sig_tabs = 0;
    for (i = 0; i < PNL_CELLS; i++) sig_cell[i] = 0;
    cam_x = cam_y = 0;
    return 0;
}

const nox_u8 *pnl_picture(int kind, int *w, int *h)
{
    if (!rec_index_ok(kind) || !rec_dots[kind]) return 0;
    if (w) *w = rec_w[kind];
    if (h) *h = rec_h[kind];
    return rec_dots[kind];
}

/* ---- glyph text helpers ---- */
static int num_glyphs(nox_u8 *out, int v)
{
    nox_u8 tmp[12];
    int n = 0, k = 0, neg = v < 0;
    unsigned long u = neg ? (unsigned long)(-v) : (unsigned long)v;
    do {
        tmp[n++] = (nox_u8)(PN_ZERO + (int)(u % 10));
        u /= 10;
    } while (u && n < 11);
    if (neg) out[k++] = 13;               /* '-' */
    while (n) out[k++] = tmp[--n];
    return k;
}

/* a word with its first %d (or %02d) and %s put in: out gets at most cap glyphs; returns the length */
static int fmt(nox_u8 *out, int cap, const nox_u8 *s, int n, int num, const nox_u8 *name, int nn)
{
    int i = 0, k = 0, done = 0;
    nox_u8 digits[12];
    while (i < n && k < cap) {
        if (!done && s[i] == PN_PERCENT && i + 1 < n && s[i + 1] == PN_CHAR_D) {
            int d = num_glyphs(digits, num), j;
            for (j = 0; j < d && k < cap; j++) out[k++] = digits[j];
            i += 2;
            done = 1;
        } else if (!done && s[i] == PN_PERCENT && i + 3 < n && s[i + 1] == PN_CHAR_0 && s[i + 2] == PN_CHAR_2 && s[i + 3] == PN_CHAR_D) {
            int d = num_glyphs(digits, num), j;
            for (j = d; j < 2; j++) if (k < cap) out[k++] = PN_ZERO;
            for (j = 0; j < d && k < cap; j++) out[k++] = digits[j];
            i += 4;
            done = 1;
        } else if (!done && name && s[i] == PN_PERCENT && i + 1 < n && s[i + 1] == PN_CHAR_S) {
            int j;
            for (j = 0; j < nn && k < cap; j++) out[k++] = name[j];
            i += 2;
            done = 1;
        } else {
            out[k++] = s[i++];
        }
    }
    return k;
}

/* the name of a record, in the language */
static const nox_u8 *name_of(int rec, int *len)
{
    *len = 0;
    if (!rec_index_ok(rec)) return 0;
    *len = rec_len[rec][lang];
    return rec_name[rec][lang];
}

/* ---- the message line ---- */
static void msg_put(const nox_u8 *g, int n)
{
    int i;
    if (n > PN_MSG_LEN) n = PN_MSG_LEN;
    if (msg_n < PN_MSG_N) {
        i = msg_n++;
    } else {
        for (i = 0; i < PN_MSG_N - 1; i++) {
            copy_bytes(msg_txt[i], msg_txt[i + 1], PN_MSG_LEN);
            msg_len[i] = msg_len[i + 1];
            msg_t[i] = msg_t[i + 1];
        }
        i = PN_MSG_N - 1;
    }
    copy_bytes(msg_txt[i], g, n);
    msg_len[i] = n;
    msg_t[i] = nox_ticks();
}

static void msg_word(int id) { int n = 0; const nox_u8 *g = st.word(id, lang, &n); if (g && n) msg_put(g, n); }

static void msg_fmt(int id, int num, const nox_u8 *name, int nn)
{
    nox_u8 buf[PN_MSG_LEN];
    int n = 0;
    const nox_u8 *g = st.word(id, lang, &n);
    if (!g || !n) return;
    msg_put(buf, fmt(buf, PN_MSG_LEN, g, n, num, name, nn));
}

/* the line of a reason, with the name of a building it needs (arg); returns its length */
static int reason_line(nox_u8 *buf, int cap, int reason, int arg)
{
    int id, n = 0, nn = 0;
    const nox_u8 *g, *name = 0;
    switch (reason) {
    case RS_SAND: id = AW_R_SAND; break;
    case RS_HELIUM: id = AW_R_HELIUM; break;
    case RS_NEEDS: id = AW_R_NEEDS; name = name_of(NOX_NUNITS + arg, &nn); break;
    case RS_SIGNAL: id = AW_R_SIGNAL; break;
    case RS_FAR: id = AW_R_FAR; break;
    case RS_SAND_BELOW: id = AW_R_SAND_BELOW; break;
    case RS_BLOCKED: id = AW_R_BLOCKED; break;
    case RS_MAX: id = AW_R_MAX; break;
    case RS_BUILDING: id = AW_R_BUILDING; break;
    case RS_QUEUE_FULL: id = AW_R_QUEUE_FULL; break;
    case RS_QUEUE_OTHER: id = AW_R_QUEUE_OTHER; break;
    case RS_CHARGING: id = AW_R_CHARGING; break;
    default: id = AW_R_CANT; break;
    }
    g = st.word(id, lang, &n);
    if (!g || !n) return 0;
    return fmt(buf, cap, g, n, 0, name, nn);
}

void pnl_msg(const nox_u8 *s, int n) { if (ready && s && n > 0) msg_put(s, n); }

/* The goal of the mission (up to 40 letters): the top line of the message area, under the map, until it is set again. n 0:
   none (a free war). */
void pnl_goal(const nox_u8 *s, int n)
{
    int i;
    if (n > PNL_MSG_CHARS) n = PNL_MSG_CHARS;
    if (n < 0) n = 0;
    for (i = 0; i < n; i++) goal_txt[i] = s[i];
    goal_len = n;
    sig_msg = (unsigned long)-1;
}
void pnl_msg_word(int id) { if (ready) msg_word(id); }


/* ---- the core's state, read ---- */
static int own_u(int u) { return u >= 0 && u < NOX_UNITS && u_kind[u] != NOX_NONE && NOX_USLOT(u) == me; }
static int own_b(int b) { return b >= 0 && b < NOX_BLDS && b_kind[b] != NOX_NONE && NOX_BSLOT(b) == me; }

/* ---- a free war's tip (the PC's advice): the first thing not yet done, on the message line; one tip every PN_TIP_GAP ticks
   for the first PN_TIP_TICKS, and only while the last message is gone ---- */
#define PN_TIP_TICKS 1200           /* 2 minutes */
#define PN_TIP_GAP 300              /* 30 seconds */
static int tip_on;
static nox_u16 tip_t;

void pnl_tip(int on)
{
    tip_on = on;
    tip_t = nox_ticks();
}

#ifdef PLAY_TEST
/* The play test's words (tell.h, 90 to 95), written at each tick of the rules (war.c's tick calls this after the events of the
   tick, so g_ev holds the tick's events): the tick, the power buildings and the producers standing, the own troopers alive
   and the ones with the attack order, and 1 once an own unit has fired (kept). Not in the player's build. */
static void play_tell(void)
{
    int b, u, i, power = 0, producer = 0, made = 0, attack = 0;
    told[TELL_PLAY_TICK] = nox_ticks();
    for (b = 0; b < NOX_BLDS; b++) {
        if (!own_b(b) || b_left[b]) continue;
        if (b_kind[b] == PLAY_POWER) power++;
        if (b_kind[b] == PLAY_PRODUCER) producer++;
    }
    for (u = 0; u < NOX_UNITS; u++) {
        if (!own_u(u) || u_kind[u] != PLAY_UNIT) continue;
        made++;
        if (u_mode[u] == NOX_ATTACK) attack++;
    }
    told[TELL_PLAY_POWER] = (nox_u16)power;
    told[TELL_PLAY_PRODUCER] = (nox_u16)producer;
    /* the made and the attack counts keep their highest value: a trooper that dies after it is made, or reaches the enemy, does
       not take the told word back, so the orders' equal-value waits see it */
    if (made > told[TELL_PLAY_MADE]) told[TELL_PLAY_MADE] = (nox_u16)made;
    if (attack > told[TELL_PLAY_ATTACK]) told[TELL_PLAY_ATTACK] = (nox_u16)attack;
    for (i = 0; i < g_nev && i < NOX_EVENTS; i++)
        if (g_ev[i][0] == NOX_EV_SHOT && !(g_ev[i][1] & NOX_BLD) && own_u(g_ev[i][1]))
            told[TELL_PLAY_SHOT] = 1;
}
#endif

void pnl_tip_tick(void)
{
    nox_u16 now = nox_ticks();
    int u, k, nn = 0, own_col = 0, own_fight = 0, fight = -1;
    const nox_u8 *name;

#ifdef PLAY_TEST
    if (ready) play_tell();
#endif
    if (!ready || !tip_on || now >= PN_TIP_TICKS || (nox_u16)(now - tip_t) < PN_TIP_GAP) return;
    if (msg_n && (nox_u16)(now - msg_t[msg_n - 1]) <= PN_MSG_KEEP) return;
    tip_t = now;
    for (u = 0; u < NOX_UNITS; u++) {
        int r;
        if (!own_u(u)) continue;
        r = nox_u_role[u_kind[u]];
        if (r == NOX_ROLE_COLLECTOR) own_col++;
        else if (r == NOX_ROLE_FAST || r == NOX_ROLE_HEAVY || r == NOX_ROLE_LONG) own_fight++;
    }
    for (k = 0; k < NOX_NUNITS && fight < 0; k++) {
        int r = nox_u_role[k];
        if (nox_u_side[k] == g_side[me] && (r == NOX_ROLE_FAST || r == NOX_ROLE_HEAVY || r == NOX_ROLE_LONG)) fight = k;
    }
    if (own_col < 2) msg_word(AW_ADV_COLLECT);
    else if (!g_made[me]) msg_word(AW_ADV_POWER);
    else if (own_fight < 2 && fight >= 0) {
        name = name_of(fight, &nn);
        msg_fmt(AW_ADV_FIGHT, 0, name, nn);
    }
}
static int is_auto(int u) { return u_kind[u] == NOX_U_MOTE || u_kind[u] == NOX_U_HAULER; }
static int takes_order(int u) { return u_mode[u] != NOX_UNDER && u_mode[u] != NOX_FLY; }
static int orderable(int u) { return u >= 0 && u < NOX_UNITS && sel[u] && own_u(u) && !is_auto(u) && takes_order(u); }
static int is_host(int b) { return b_kind[b] == NOX_B_HIVE || b_kind[b] == NOX_B_REFINERY; }
static int is_shaft(int b) { return (b_kind[b] == NOX_B_SHAFT || b_kind[b] == NOX_B_MINEHEAD) && !b_left[b]; }
static int boulder_at(int x, int y) { return (m_ground[NOX_TILE(x, y)] & 7) == NOX_G_BOULDER; }
static int mine_at(int x, int y) { return (m_ground[NOX_TILE(x, y)] & NOX_MINE) && (m_ground[NOX_TILE(x, y)] & 7) != NOX_G_BOULDER; }

static int n_sel(void)
{
    int u, n = 0;
    for (u = 0; u < NOX_UNITS; u++) if (sel[u] && own_u(u)) n++;
    return n;
}

static int n_orderable(void)
{
    int u, n = 0;
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u)) n++;
    return n;
}

static void clear_sel(void) { zero_bytes(sel, sizeof sel); }

static int count_blds(void)
{
    int b, n = 0, lo = me * NOX_BPS;
    for (b = lo; b < lo + NOX_BPS; b++) if (b_kind[b] != NOX_NONE) n++;
    return n;
}

static int finished(int k)
{
    int b, lo = me * NOX_BPS;
    for (b = lo; b < lo + NOX_BPS; b++) if (b_kind[b] == k && b_left[b] == 0) return 1;
    return 0;
}

/* a unit of ours at a tile, or of the enemy seen now; -1 for none */
static int unit_at(int x, int y, int enemy)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE || u_x[u] != x || u_y[u] != y || u_mode[u] == NOX_UNDER) continue;
        if (!enemy && own_u(u)) return u;
        if (enemy && NOX_USLOT(u) != me && s_fog[me][NOX_CELL(x, y)] == 2 && !NOX_HIDDEN(u)) return u;
    }
    return -1;
}

/* a building covering a tile, ours or the enemy's; -1 for none */
static int bld_at(int x, int y, int enemy)
{
    int b, lo = enemy ? (1 - me) * NOX_BPS : me * NOX_BPS;
    for (b = lo; b < lo + NOX_BPS; b++) {
        if (b_kind[b] == NOX_NONE) continue;
        if (x >= b_x[b] && x < b_x[b] + nox_b_w[b_kind[b]] && y >= b_y[b] && y < b_y[b] + nox_b_h[b_kind[b]]) {
            if (enemy && s_fog[me][NOX_CELL(b_x[b], b_y[b])] != 2) continue;
            return b;
        }
    }
    return -1;
}

/* ---- the reasons: why a thing cannot be done now, as the core checks it ---- */
static int price_reason(nox_u16 sand, nox_u16 helium)
{
    if ((int)g_sand[me] < (int)sand) return RS_SAND;
    if ((int)g_he4[me] < (int)helium * 4) return RS_HELIUM;
    return RS_NONE;
}

static int build_reason(int k, int *arg)
{
    if (count_blds() >= NOX_BPS) return RS_MAX;
    if (nox_b_needs[k] != NOX_NONE && !finished(nox_b_needs[k])) {
        *arg = nox_b_needs[k];
        return RS_NEEDS;
    }
    return price_reason(nox_b_sand[k], nox_b_helium[k]);
}

static int place_reason(int k, int x, int y)
{
    int w = nox_b_w[k], h = nox_b_h[k], i, j, t, g;
    if (x < 1 || y < 1 || x + w >= NOX_W || y + h >= NOX_W) return RS_BLOCKED;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            t = (y + j) * NOX_W + x + i;
            g = m_ground[t];
            if (m_occ[t] || (g & PN_SHUT_WALK)) return RS_BLOCKED;
            if ((g & 7) == NOX_G_SAND || (g & 7) == NOX_G_DARK) return RS_SAND_BELOW;
        }
    }
    if (nox_b_side[k] == NOX_SIDE_QUORUM && k != NOX_B_CORE) return s_sig[NOX_CELL(x, y)] ? RS_NONE : RS_SIGNAL;
    for (i = me * NOX_BPS; i < me * NOX_BPS + NOX_BPS; i++) {
        if (b_kind[i] == NOX_NONE) continue;
        if (PN_ABS(b_x[i] - x) <= PN_NEAR && PN_ABS(b_y[i] - y) <= PN_NEAR) return RS_NONE;
    }
    return RS_FAR;
}

/* all of it for a place on the map: RS_NONE when the core will build there */
static int place_check(int k, int x, int y, int *arg)
{
    int r = build_reason(k, arg);
    if (r == RS_NONE) r = place_reason(k, x, y);
    if (r == RS_NONE && !nox_can_build((nox_u8)k, (nox_u8)x, (nox_u8)y)) r = RS_CANT;
    return r;
}

static int make_reason(int bn, int k, int *arg)
{
    if (b_left[bn]) return RS_BUILDING;
    if (nox_u_needs[k] != NOX_NONE && !finished(nox_u_needs[k])) {
        *arg = nox_u_needs[k];
        return RS_NEEDS;
    }
    if (b_qn[bn] >= NOX_QUEUE) return RS_QUEUE_FULL;
    if (b_qn[bn] && b_qk[bn] != k) return RS_QUEUE_OTHER;
    return price_reason(nox_u_sand[k], nox_u_helium[k]);
}

/* the Deep Hammer's lines: 8 tiles straight from one of our finished shafts, as the core counts them */
static int hammer_in_line(int x, int y)
{
    int b, w, h, lo;
    for (b = me * NOX_BPS; b < me * NOX_BPS + NOX_BPS; b++) {
        if (b_kind[b] == NOX_NONE || !is_shaft(b)) continue;
        w = nox_b_w[b_kind[b]], h = nox_b_h[b_kind[b]];
        if (y >= b_y[b] && y < b_y[b] + h) {
            lo = x < b_x[b] ? b_x[b] - 8 : b_x[b] + w;
            if (x >= lo && x < lo + 8) return 1;
        } else if (x >= b_x[b] && x < b_x[b] + w) {
            lo = y < b_y[b] ? b_y[b] - 8 : b_y[b] + h;
            if (y >= lo && y < lo + 8) return 1;
        }
    }
    return 0;
}

/* ---- the list: what can be built, what a chosen building makes, the orders ---- */
static void add_item(int act, int kind, int rec, int bld, int reason, int arg)
{
    if (n_items >= NOX_NKINDS + PN_ORDERS) return;
    items[n_items].act = act;
    items[n_items].kind = kind;
    items[n_items].rec = rec;
    items[n_items].bld = bld;
    items[n_items].reason = reason;
    items[n_items].arg = arg;
    n_items++;
}

static void list_build(void)
{
    int k, kk, bn, arg = 0, r;
    n_items = 0;
    hover_item = -1;
    if (tab == PNL_TAB_ORDERS) {
        int have_bld = sel_bld >= 0 && own_b(sel_bld), kb = have_bld ? b_kind[sel_bld] : -1;
        add_item(ACT_ORDER, ORD_STOP, PN_ICON + ORD_STOP, -1, RS_NONE, 0);
        add_item(ACT_ORDER, ORD_ATTACK, PN_ICON + ORD_ATTACK, -1, RS_NONE, 0);
        r = n_sel() ? RS_NONE : RS_CANT;
        add_item(ACT_ORDER, ORD_FIGHTERS, PN_ICON + ORD_FIGHTERS, -1, r, 0);
        r = n_sel() ? RS_NONE : RS_CANT;
        add_item(ACT_ORDER, ORD_MINE, PN_ICON + ORD_MINE, -1, r, 0);
        add_item(ACT_ORDER, ORD_SHAFT, PN_ICON + ORD_SHAFT, -1, RS_NONE, 0);
        if (kb == NOX_B_GLASS || kb == NOX_B_DRIVER || kb == NOX_B_HAMMER) {
            bn = sel_bld;
            r = (int)b_chg[bn] >= (kb == NOX_B_GLASS ? PN_GLASS_CHG : kb == NOX_B_DRIVER ? PN_DRIVER_CHG : PN_HAMMER_CHG)
                ? RS_NONE : RS_CHARGING;
            add_item(ACT_AIM, kb, PN_ICON + ORD_AIM, bn, r, 0);
        }
        if (have_bld && is_host(sel_bld)) add_item(ACT_ORDER, ORD_FIELD, PN_ICON + ORD_FIELD, sel_bld, RS_NONE, 0);
        return;
    }
    if (tab == PNL_TAB_MAKE && sel_bld >= 0 && own_b(sel_bld)) {
        bn = sel_bld;
        k = b_kind[bn];
        for (kk = 0; kk < NOX_NUNITS && n_items < NOX_NKINDS; kk++) {
            if (nox_u_made_at[kk] != k || !nox_may_make((nox_u8)kk)) continue;
            add_item(ACT_MAKE, kk, kk, bn, make_reason(bn, kk, &arg), arg);
            arg = 0;
        }
        return;
    }
    /* BUILD (or MAKE with nothing chosen: the buildings) */
    for (k = 0; k < NOX_NBLDS && n_items < NOX_NKINDS; k++) {
        if (nox_b_side[k] != g_side[me] || !nox_may_build((nox_u8)k)) continue;
        add_item(ACT_PLACE, k, NOX_NUNITS + k, -1, build_reason(k, &arg), arg);
        arg = 0;
    }
}

static void list_clamp(void)
{
    int top = (n_items + 1) / 2 - 3;
    if (top < 0) top = 0;
    if (list_top > top) list_top = top;
    if (list_top < 0) list_top = 0;
}

/* the cell of the list at a panel dot, as a visible index 0 .. PNL_CELLS-1, or -1 */
static int cell_at(int px, int py)
{
    int col, row, rx, ry;
    if (px < 0 || px >= PNL_W || py < PN_CELL_Y) return -1;
    col = px >= PN_CELL_STEP_X ? 1 : 0;
    rx = px - PN_CELL_STEP_X * col;
    if (rx < 0 || rx >= PN_CELL_W) return -1;
    ry = py - PN_CELL_Y;
    row = ry / PN_CELL_STEP;
    ry %= PN_CELL_STEP;
    if (row >= 3 || ry >= PN_CELL_H) return -1;
    return row * 2 + col;
}

/* ---- orders (the core's calls) ---- */
static int order_mode(void) { return attack_on ? NOX_ATTACK : NOX_MOVE; }

static void order_ground(int x, int y)
{
    int u, mode = order_mode(), m, boulder = boulder_at(x, y);
    for (u = 0; u < NOX_UNITS; u++) {
        if (!orderable(u)) continue;
        m = boulder && (u_kind[u] == NOX_U_TROOPER || u_kind[u] == NOX_U_OX) ? NOX_ATTACK : mode;
        nox_order((nox_u8)u, (nox_u8)m, (nox_u8)x, (nox_u8)y);
    }
}

static void order_hit(int eu, int eb)
{
    int u, code = eu >= 0 ? eu : (eb | NOX_BLD);
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u)) nox_hit((nox_u8)u, (nox_u8)code);
}

static void order_stop(void)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u)) nox_order((nox_u8)u, NOX_STOP, 0, 0);
}

static void lay_mines(void)
{
    int u, n = 0, full = 0;
    for (u = 0; u < NOX_UNITS; u++) {
        if (!orderable(u) || u_kind[u] != NOX_U_RIDER) continue;
        n++;
        if (u_load[u] >= 2) full = 1;
        else if (mine_at(u_x[u], u_y[u])) msg_word(AW_MINE_HERE);
        else nox_order((nox_u8)u, NOX_MOVE, u_x[u], u_y[u]);
    }
    if (full) msg_word(AW_MINE_NONE);
    else if (!n) msg_word(AW_LAY_MINE);
}

/* Remnant units sent to one of our finished shafts go down there: the core makes the tunnel */
static int shaft_go(int b)
{
    int u, n = 0;
    if (!is_shaft(b)) return 0;
    for (u = 0; u < NOX_UNITS; u++) {
        if (orderable(u) && nox_u_side[u_kind[u]] == NOX_SIDE_REMNANT) {
            nox_order((nox_u8)u, NOX_MOVE, (nox_u8)b_x[b], (nox_u8)b_y[b]);
            n++;
        }
    }
    if (n) msg_word(AW_TO_SHAFT);
    return n > 0;
}

static void place_at(int x, int y)
{
    int arg = 0, r = place_check(placing, x, y, &arg);
    if (r == RS_NONE && nox_build((nox_u8)placing, (nox_u8)x, (nox_u8)y) != NOX_NONE) {
        msg_word(AW_STARTED);
        placing = -1;
        return;
    }
    {
        nox_u8 buf[PN_MSG_LEN];
        int n = reason_line(buf, PN_MSG_LEN, r, arg);
        if (n) msg_put(buf, n);
    }
}

static void fire_at(int x, int y)
{
    int b = aiming;
    if (nox_fire((nox_u8)b, (nox_u8)x, (nox_u8)y)) {
        aiming = -1;
        return;
    }
    if (b_kind[b] == NOX_B_HAMMER && b_chg[b] >= PN_HAMMER_CHG && !hammer_in_line(x, y)) {
        msg_word(AW_R_NO_LINE);               /* the hammer stays aimed */
    } else {
        aiming = -1;
        msg_word(AW_R_CHARGING);
    }
}

/* the chosen units: all of ours that are not collectors */
static void choose_fighters(void)
{
    int u, n = 0;
    clear_sel();
    for (u = 0; u < NOX_UNITS; u++) {
        if (own_u(u) && !is_auto(u) && u_mode[u] != NOX_UNDER && nox_u_role[u_kind[u]] != NOX_ROLE_COLLECTOR) {
            sel[u] = 1;
            n++;
        }
    }
    sel_bld = -1;
    if (!n) msg_word(AW_R_CANT);
}

/* the orders of the ORDERS tab and their clicks */
static void order_button(int kind, int bld)
{
    switch (kind) {
    case ORD_STOP:
        order_stop();
        break;
    case ORD_ATTACK:
        attack_on = !attack_on;
        msg_word(attack_on ? AW_ATTACK_MODE : AW_HINT_ORDERS);
        break;
    case ORD_FIGHTERS:
        choose_fighters();
        break;
    case ORD_MINE:
        lay_mines();
        break;
    case ORD_SHAFT:
        shaft_on = !shaft_on;
        msg_word(shaft_on ? AW_HINT_SHAFT : AW_HINT_ORDERS);
        break;
    case ORD_AIM:
        aiming = bld;
        break;
    case ORD_FIELD:
        field_on = 1;
        msg_word(AW_HINT_FIELD);
        break;
    default:
        break;
    }
}

static void item_click(const pn_item *it)
{
    if (it->reason != RS_NONE) {
        nox_u8 buf[PN_MSG_LEN];
        int n = reason_line(buf, PN_MSG_LEN, it->reason, it->arg);
        if (n) msg_put(buf, n);
        return;
    }
    if (it->act == ACT_PLACE) {
        placing = placing == it->kind ? -1 : it->kind;
        aiming = -1;
    } else if (it->act == ACT_AIM) {
        aiming = it->bld;
    } else if (it->act == ACT_MAKE) {
        if (nox_make((nox_u8)it->bld, (nox_u8)it->kind)) {
            nox_u8 buf[PN_MSG_LEN];
            int n = 0, nn = rec_len[it->kind][lang];
            const nox_u8 *g = st.word(AW_QUEUED, lang, &n);
            if (g && n) msg_put(buf, fmt(buf, PN_MSG_LEN, g, n, 0, rec_name[it->kind][lang], nn));
        }
    } else if (it->act == ACT_ORDER) {
        order_button(it->kind, it->bld);
    }
}

/* ---- the map: clicks on tiles (the picture's window) ---- */
static int tile_of(int x, int y, int *tx, int *ty)
{
    int cx = x - PNL_WIN_X, cy = y - PNL_WIN_Y;
    if (cx < 0 || cy < 0 || cx >= PNL_WIN_W * PNL_TILE || cy >= PNL_WIN_H * PNL_TILE) return 0;
    *tx = cam_x + cx / PNL_TILE;
    *ty = cam_y + cy / PNL_TILE;
    return 1;
}

static void map_left(int tx, int ty, int shift, int dbl)
{
    int u, b, eu, eb;
    if (placing >= 0) { place_at(tx, ty); return; }
    if (aiming >= 0) { fire_at(tx, ty); return; }
    u = unit_at(tx, ty, 0);
    if (u >= 0) {
        if (dbl) {
            int kind = u_kind[u], x0 = cam_x, y0 = cam_y, x1 = cam_x + PNL_WIN_W - 1, y1 = cam_y + PNL_WIN_H - 1, v;
            clear_sel();
            for (v = 0; v < NOX_UNITS; v++) {
                if (own_u(v) && u_kind[v] == kind && u_mode[v] != NOX_UNDER && u_x[v] >= x0 && u_x[v] <= x1 && u_y[v] >= y0 && u_y[v] <= y1)
                    sel[v] = 1;
            }
            sel_bld = -1;
            return;
        }
        if (shift) sel[u] = !sel[u];
        else { clear_sel(); sel[u] = 1; }
        sel_bld = -1;
        return;
    }
    b = bld_at(tx, ty, 0);
    if (b >= 0) {
        if (shaft_on || n_sel()) {
            if (shaft_go(b)) { shaft_on = 0; return; }
        }
        clear_sel();
        sel_bld = b;
        return;
    }
    eu = unit_at(tx, ty, 1);
    eb = bld_at(tx, ty, 1);
    if (eu >= 0 || eb >= 0) {
        if (n_orderable()) order_hit(eu, eb);
        return;
    }
    if (n_sel()) {
        if (n_orderable()) order_ground(tx, ty);
        return;
    }
    if (sel_bld >= 0 && is_host(sel_bld)) {
        nox_field((nox_u8)sel_bld, (nox_u8)tx, (nox_u8)ty);
        field_on = 0;
        msg_word(AW_FIELD_SET);
        return;
    }
    sel_bld = -1;
}

static void map_right(int tx, int ty)
{
    int eu, eb;
    if (placing >= 0 || aiming >= 0) { placing = -1; aiming = -1; return; }
    if (n_orderable()) {
        eu = unit_at(tx, ty, 1);
        eb = bld_at(tx, ty, 1);
        if (eu >= 0 || eb >= 0) order_hit(eu, eb);
        else order_ground(tx, ty);
        return;
    }
    clear_sel();
    sel_bld = -1;
}

/* ---- the public calls ---- */
void pnl_set_cam(int x, int y)
{
    int mx = NOX_W - PNL_WIN_W, my = NOX_W - PNL_WIN_H;
    if (x > mx) x = mx;
    if (y > my) y = my;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    cam_x = x;
    cam_y = y;
}

void pnl_cam(int *x, int *y) { *x = cam_x; *y = cam_y; }

int pnl_placing(void) { return placing; }

void pnl_place_size(int *w, int *h)
{
    if (placing < 0) { *w = 0; *h = 0; return; }
    *w = nox_b_w[placing];
    *h = nox_b_h[placing];
}

int pnl_place_ok(int x, int y)
{
    int arg = 0;
    if (placing < 0) return 0;
    return place_check(placing, x, y, &arg) == RS_NONE;
}

int pnl_speed(void) { return paused_speed ? 0 : speed; }

#ifdef NOX_SAVE
int pnl_running_speed(void) { return paused_speed ? paused_speed : speed; }

void pnl_restore_speed(int running, int paused)
{
    speed = running;
    paused_speed = paused ? running : 0;
}
#endif

void pnl_time_left(long ticks) { left_ticks = ticks; }

int pnl_chosen_count(void) { return n_sel(); }
int pnl_has_choice(void) { return n_sel() > 0 || sel_bld >= 0 || placing >= 0 || aiming >= 0 || attack_on; }
int pnl_chosen_building(void) { return sel_bld >= 0 && own_b(sel_bld) ? sel_bld : -1; }
nox_u8 pnl_chosen_unit(int u) { return (nox_u8)(u >= 0 && u < NOX_UNITS && sel[u] && own_u(u)); }

void pnl_point(int x, int y) { point_x = x; point_y = y; }

int pnl_hit(int x, int y)
{
    int px, py, i, t;
    if (y < PNL_Y) return PNL_HIT_TOP;
    if (y >= PNL_MSG_Y) return PNL_HIT_MSG;
    if (x < PNL_X) {
        if (y < PNL_WIN_Y + PNL_WIN_H * PNL_TILE && x < PNL_WIN_W * PNL_TILE) return PNL_HIT_MAP;
        return PNL_HIT_NONE;
    }
    px = x - PNL_X;
    py = y - PNL_Y;
    if (px >= PNL_W || py >= PNL_H) return PNL_HIT_NONE;
    if (px < PN_MINI && py < PN_MINI) return PNL_HIT_MINI;
    if (py >= PN_NAME_Y && py < PN_NAME_Y + PN_CHOSEN_H) return PNL_HIT_CHOSEN;
    if (py >= PN_TAB_Y && py < PN_TAB_Y + PN_TAB_H) {
        t = px / PN_TAB_STEP;
        if (t > 2 || px - t * PN_TAB_STEP >= PN_TAB_W) return PNL_HIT_NONE;
        return t == 0 ? PNL_HIT_TAB_BUILD : t == 1 ? PNL_HIT_TAB_MAKE : PNL_HIT_TAB_ORDERS;
    }
    i = cell_at(px, py);
    if (i >= 0) return PNL_HIT_CELL + i;
    return PNL_HIT_NONE;
}

/* the place of a hit: the centre, on the screen */
int pnl_cell_xy(int code, int *x, int *y)
{
    int i;
    if (code == PNL_HIT_MINI) { *x = PNL_X + PN_MINI / 2; *y = PNL_Y + PN_MINI / 2; return 1; }
    if (code == PNL_HIT_CHOSEN) { *x = PNL_X + PNL_W / 2; *y = PNL_Y + PN_NAME_Y + 20; return 1; }
    if (code == PNL_HIT_TAB_BUILD || code == PNL_HIT_TAB_MAKE || code == PNL_HIT_TAB_ORDERS) {
        i = code - PNL_HIT_TAB_BUILD;
        *x = PNL_X + i * PN_TAB_STEP + PN_TAB_W / 2;
        *y = PNL_Y + PN_TAB_Y + PN_TAB_H / 2;
        return 1;
    }
    if (code >= PNL_HIT_CELL && code < PNL_HIT_CELL + PNL_CELLS) {
        i = code - PNL_HIT_CELL;
        *x = PNL_X + PN_CELL_STEP_X * (i & 1) + PN_CELL_W / 2;
        *y = PNL_Y + PN_CELL_Y + PN_CELL_STEP * (i / 2) + PN_CELL_H / 2;
        return 1;
    }
    return 0;
}

void pnl_do(int x, int y, int buttons)
{
    int code = pnl_hit(x, y), tx, ty, i, idx;
    int shift = (buttons & PNL_SHIFT) != 0, dbl = (buttons & PNL_DBL) != 0;
    if (!ready) return;
    list_dirty = 1;
    if (code == PNL_HIT_MAP) {
        if (!tile_of(x, y, &tx, &ty)) return;
        if (buttons & PNL_RIGHT) map_right(tx, ty);
        else map_left(tx, ty, shift, dbl);
        return;
    }
    if (code == PNL_HIT_MINI) {
        mm_tile_at(x - PNL_X, y - PNL_Y, &tx, &ty);
        if (buttons & PNL_RIGHT) { placing = -1; aiming = -1; return; }
        pnl_set_cam(tx - PNL_WIN_W / 2, ty - PNL_WIN_H / 2);
        return;
    }
    if (code == PNL_HIT_TAB_BUILD || code == PNL_HIT_TAB_MAKE || code == PNL_HIT_TAB_ORDERS) {
        tab = code - PNL_HIT_TAB_BUILD;
        list_build();
        list_clamp();
        return;
    }
    if (code >= PNL_HIT_CELL && code < PNL_HIT_CELL + PNL_CELLS) {
        i = code - PNL_HIT_CELL;
        if (buttons & PNL_RIGHT) { placing = -1; aiming = -1; return; }
        list_build();
        idx = list_top * 2 + i;
        if (idx >= 0 && idx < n_items) item_click(&items[idx]);
        return;
    }
    if (code == PNL_HIT_CHOSEN && (buttons & PNL_RIGHT)) {
        clear_sel();
        sel_bld = -1;
    }
}

void pnl_box(int x0, int y0, int x1, int y1, int add)
{
    int u, ax, ay, bx, by, lo_x, lo_y, hi_x, hi_y, found = 0;
    if (!ready || placing >= 0 || aiming >= 0) return;
    list_dirty = 1;
    {
        int cx0 = x0 - PNL_WIN_X, cy0 = y0 - PNL_WIN_Y, cx1 = x1 - PNL_WIN_X, cy1 = y1 - PNL_WIN_Y;
        if (cx0 < 0) cx0 = 0;
        if (cy0 < 0) cy0 = 0;
        if (cx1 < 0) cx1 = 0;
        if (cy1 < 0) cy1 = 0;
        if (cx0 > PNL_WIN_W * PNL_TILE - 1) cx0 = PNL_WIN_W * PNL_TILE - 1;
        if (cx1 > PNL_WIN_W * PNL_TILE - 1) cx1 = PNL_WIN_W * PNL_TILE - 1;
        if (cy0 > PNL_WIN_H * PNL_TILE - 1) cy0 = PNL_WIN_H * PNL_TILE - 1;
        if (cy1 > PNL_WIN_H * PNL_TILE - 1) cy1 = PNL_WIN_H * PNL_TILE - 1;
        ax = cam_x + cx0 / PNL_TILE;
        ay = cam_y + cy0 / PNL_TILE;
        bx = cam_x + cx1 / PNL_TILE;
        by = cam_y + cy1 / PNL_TILE;
    }
    lo_x = ax < bx ? ax : bx;
    hi_x = ax < bx ? bx : ax;
    lo_y = ay < by ? ay : by;
    hi_y = ay < by ? by : ay;
    for (u = 0; u < NOX_UNITS; u++) {
        if (own_u(u) && !is_auto(u) && u_mode[u] != NOX_UNDER && u_x[u] >= lo_x && u_x[u] <= hi_x && u_y[u] >= lo_y && u_y[u] <= hi_y) {
            if (!found && !add) clear_sel();
            sel[u] = 1;
            found = 1;
        }
    }
    if (found) sel_bld = -1;
    else if (!add) clear_sel();
}

int pnl_key(int c, int ctrl)
{
    int d;
    if (!ready) return 0;
    list_dirty = 1;
    if (c == PNL_KEY_ESC) { clear_sel(); sel_bld = -1; placing = -1; aiming = -1; attack_on = 0; return 1; }
    if (c == PNL_KEY_UP) { list_top--; list_clamp(); return 1; }
    if (c == PNL_KEY_DOWN) { list_top++; list_clamp(); return 1; }
    if (c == 'p') {
        if (paused_speed) { speed = paused_speed; paused_speed = 0; }
        else { paused_speed = speed; }
        return 1;
    }
    if (c == 'a' && !ctrl) { attack_on = !attack_on; return 1; }
    if (c == 's') { order_stop(); return 1; }
    if (c == 'm') { lay_mines(); return 1; }
    if (c >= '1' && c <= '9') {
        d = c - '0';
        if (ctrl) {
            int u;
            for (u = 0; u < NOX_UNITS; u++) group[d][u] = (nox_u8)(sel[u] && own_u(u));
            msg_fmt(AW_GROUP_SET, d, 0, 0);
        } else {
            int u, first = -1;
            for (u = 0; u < NOX_UNITS; u++) if (group[d][u] && own_u(u) && first < 0) first = u;
            if (first < 0) return 1;
            clear_sel();
            for (u = 0; u < NOX_UNITS; u++) if (group[d][u] && own_u(u)) sel[u] = 1;
            sel_bld = -1;
        }
        return 1;
    }
    if (c == '+' || c == '=') {
        if (paused_speed) { paused_speed = 0; }
        if (speed < 4) speed *= 2;
        msg_fmt(AW_SPEED, speed, 0, 0);
        return 1;
    }
    if (c == '-') {
        if (speed > 1) speed /= 2;
        if (speed) msg_fmt(AW_SPEED, speed, 0, 0);
        return 1;
    }
    return 0;
}

int pnl_cell_item(int cell, int *act, int *kind, int *reason)
{
    int idx;
    if (!ready || cell < 0 || cell >= PNL_CELLS) return 0;
    list_build();
    list_clamp();
    idx = list_top * 2 + cell;
    if (idx < 0 || idx >= n_items) return 0;
    *act = items[idx].act;
    *kind = items[idx].kind;
    *reason = items[idx].reason;
    return 1;
}

/* ---- drawing: only the regions whose state changed are drawn (a hash of the state is kept per region) ---- */
static unsigned long mix(unsigned long h, unsigned long v) { return (h * 1000003UL) ^ (v + 0x9E37UL); }

static int fresh(unsigned long sig, unsigned long *last)
{
    if (sig == *last) return 0;
    *last = sig;
    return 1;
}

/* a bar of n of of: a width w, a height h, at screen x, y */
static void bar(pnl_canvas *cv, int x, int y, int w, int h, long n, long of, int colour)
{
    long f = of > 0 ? n * w / of : 0;
    if (f > w) f = w;
    if (f < 0) f = 0;
    pnl_fill(cv, x, y, w, h, PC_DUST1);
    if (f > 0) pnl_fill(cv, x, y, (int)f, h, colour);
}

/* the text wrapped at spaces: at most lines lines of chars letters; returns the lines used */
static int wrap(pnl_canvas *cv, int x, int y, const nox_u8 *s, int n, int chars, int lines, int colour)
{
    int i = 0, l = 0, take, k;
    while (i < n && l < lines) {
        take = n - i > chars ? chars : n - i;
        if (take < n - i) {
            for (k = take; k > 1; k--) {
                if (s[i + k] == PN_SPACE) { take = k; break; }
            }
        }
        pnl_text(cv, x, y + 8 * l, s + i, take, colour);
        i += take;
        while (i < n && s[i] == PN_SPACE) i++;
        l++;
    }
    return l;
}

/* "HP" and the number at x, on the stat line */
static void hp_line(pnl_canvas *cv, int x, int hp)
{
    nox_u8 num[12];
    int w = 0, nn;
    const nox_u8 *g = st.word(AW_HP, lang, &w);
    if (g) x = pnl_text(cv, x, PNL_Y + PN_PIC_Y, g, w, PC_WHITE);
    nn = num_glyphs(num, hp);
    pnl_text(cv, x + 8, PNL_Y + PN_PIC_Y, num, nn, PC_WHITE);
}

/* The top bar: four parts, each in its own column, a letter's step apart: sand at TOP_SAND_X, power at TOP_POWER_X, the
   clock at TOP_TIME_X, the speed (or Paused) right aligned. The bar's letters step TOP_STEP dots, not PN_GLYPH_W: the glyphs
   are 5 dots wide, so 7 leaves two dots between letters and the widest values fit: "Sand 9999", "Strøm 120/120" (or
   "Power 120/120"), "19:59" (no word: there is no room for one), "Spilfart 4" (or "Game speed 4"); the test is top_bar in
   layout_test.py. */
#define TOP_STEP 7
#define TOP_SAND_X 2
#define TOP_POWER_X 76
#define TOP_TIME_X 180
#define TOP_EDGE 2

/* The bar's letters, by their places: each part has places of its own in the table, so a longer number moves nothing of another
   part. Only the letters that are not as they were are cleared and drawn: the clock changes each second and the sand most
   pictures, and a bar cleared whole and written again, a letter at a time, is seen to flicker. */
#define TOP_SAND 0                              /* the first place of each part */
#define TOP_POWER 16
#define TOP_TIME 36
#define TOP_SPEED 44
#define TOP_PLACES 64
#define TOP_NO 0xFF                             /* no letter in the place (no glyph has the number) */

struct top_letter {
    short x;
    nox_u8 glyph, colour;
};
static struct top_letter top_was[TOP_PLACES], top_now[TOP_PLACES];
static int top_helium;                          /* 1 when the helium's swatch stands in the clock's place */

/* n letters into the places from at (up to end), the first at x; returns the dot after the last letter */
static int top_text(int at, int end, int x, const nox_u8 *s, int n, int colour)
{
    int i;
    while (at < end && top_now[at].glyph != TOP_NO)
        at++;
    for (i = 0; i < n; i++) {
        if (at < end) {
            top_now[at].x = (short)x;
            top_now[at].glyph = s[i];
            top_now[at++].colour = (nox_u8)colour;
        }
        x += TOP_STEP;
    }
    return x;
}

static void draw_top(pnl_canvas *cv)
{
    nox_u8 buf[40];
    int n = 0, x, y = PN_TOP_TEXT_Y, w = 0, i, helium = 0;
    const nox_u8 *g;
    int secs = left_ticks < 0 ? -1 : (int)(left_ticks / 10);
    unsigned long sig = mix(0, g_sand[me]);
    sig = mix(mix(mix(sig, g_made[me] * 256UL + g_used[me]), (unsigned long)(secs + 1)), (unsigned long)speed);
    sig = mix(sig, (unsigned long)paused_speed);
    sig = mix(sig, (unsigned long)(g_he4[me] / 4));
    if (sig == sig_top) return;
    for (i = 0; i < TOP_PLACES; i++)
        top_now[i].glyph = TOP_NO;
    if (!sig_top) {                             /* nothing of the bar stands yet */
        pnl_fill(cv, 0, 0, PNL_SCR_W, PNL_TOP_H, PC_NIGHT);
        for (i = 0; i < TOP_PLACES; i++)
            top_was[i].glyph = TOP_NO;
        top_helium = 0;
    }
    g = st.word(AW_SAND, lang, &w);
    x = g ? top_text(TOP_SAND, TOP_POWER, TOP_SAND_X, g, w, PC_WHITE) : TOP_SAND_X;
    n = num_glyphs(buf, (int)g_sand[me]);
    top_text(TOP_SAND, TOP_POWER, x + 4, buf, n, PC_AMBER2);
    g = st.word(AW_POWER, lang, &w);
    x = g ? top_text(TOP_POWER, TOP_TIME, TOP_POWER_X, g, w, PC_WHITE) : TOP_POWER_X;
    n = num_glyphs(buf, g_made[me]);
    x = top_text(TOP_POWER, TOP_TIME, x + 4, buf, n, PC_GREEN1);
    buf[0] = G_SLASH_;
    n = num_glyphs(buf + 1, g_used[me]);
    top_text(TOP_POWER, TOP_TIME, x + 2, buf, n + 1, g_used[me] > g_made[me] ? PC_RED1 : PC_WHITE);
    if (secs >= 0) {
        int mins = secs / 60, tn;
        nox_u8 t[12];
        tn = num_glyphs(t, mins);
        t[tn++] = 26;                               /* ':' */
        tn += num_glyphs(t + tn, (secs % 60) / 10);
        tn += num_glyphs(t + tn, (secs % 60) % 10);
        top_text(TOP_TIME, TOP_SPEED, TOP_TIME_X, t, tn, PC_WHITE);
    } else {
        /* no time limit: the clock's place is helium, a swatch in its colour (as the cells mark it) and the number. The word
           does not fit beside "Game speed 4" in English. */
        nox_u8 hb[12];
        int hn = num_glyphs(hb, (int)(g_he4[me] / 4));
        helium = 1;
        top_text(TOP_TIME, TOP_SPEED, TOP_TIME_X + 10, hb, hn, PC_WHITE);
    }
    if (speed == 0 || paused_speed) {
        g = st.word(AW_PAUSED, lang, &w);
        if (g) top_text(TOP_SPEED, TOP_PLACES, PNL_SCR_W - TOP_EDGE - TOP_STEP * w, g, w, PC_RED1);
    } else {
        const nox_u8 *sp = st.word(AW_SPEED, lang, &w);
        if (sp) {
            n = fmt(buf, 40, sp, w, speed, 0, 0);
            top_text(TOP_SPEED, TOP_PLACES, PNL_SCR_W - TOP_EDGE - TOP_STEP * n, buf, n, PC_WHITE);
        }
    }
    /* what goes is cleared first: an old letter may lie over the place of a new one when its part has moved */
    for (i = 0; i < TOP_PLACES; i++) {
        struct top_letter *o = &top_was[i], *t = &top_now[i];
        if (o->glyph == t->glyph && o->x == t->x && o->colour == t->colour)
            t->glyph = TOP_NO;                  /* it stands */
        else if (o->glyph != TOP_NO) {
            if (t->glyph == TOP_NO || o->x != t->x)
                pnl_fill(cv, o->x, y, TOP_STEP, 8, PC_NIGHT);
            o->glyph = TOP_NO;
        }
    }
    if (helium != top_helium)
        pnl_fill(cv, TOP_TIME_X, y, 8, 8, helium ? PC_HELIUM1 : PC_NIGHT);
    top_helium = helium;
    for (i = 0; i < TOP_PLACES; i++) {
        if (top_now[i].glyph == TOP_NO)
            continue;
        pnl_fill(cv, top_now[i].x, y, TOP_STEP, 8, PC_NIGHT);
        pnl_glyph(cv, top_now[i].x, y, top_now[i].glyph, top_now[i].colour);
        pnl_tick(cv);
        top_was[i] = top_now[i];
    }
    sig_top = sig;
}

static void draw_msgs(pnl_canvas *cv)
{
    int i, newest = -1, n = 0, colour = PC_WHITE;
    unsigned long sig = 0;
    const nox_u8 *words = 0;
    nox_u8 reason[PN_MSG_LEN];

    for (i = msg_n - 1; i >= 0; i--)
        if ((nox_u16)(nox_ticks() - msg_t[i]) <= PN_MSG_KEEP) {
            newest = i;
            break;
        }
    if (newest >= 0) {
        words = msg_txt[newest];
        n = msg_len[newest];
    } else if (hover_item >= 0 && hover_item < n_items) {
        const pn_item *it = &items[hover_item];
        if (it->reason != RS_NONE) {
            n = reason_line(reason, PN_MSG_LEN, it->reason, it->arg);
            words = reason;
            colour = PC_RED1;
        } else if (it->act == ACT_MAKE || it->act == ACT_PLACE) {
            int id = it->act == ACT_MAKE ? AW_WHAT_MOTE + it->kind : AW_WHAT_CORE + it->kind;
            words = st.word(id, lang, &n);
        }
    }
    /* the power that is short shows in red when nothing else is on the line (the PC's band) */
    if (!words && g_used[me] > g_made[me]) {
        words = st.word(AW_POWER_SHORT, lang, &n);
        colour = PC_RED1;
    }
    if (words && n) {
        sig = (unsigned long)colour;
        for (i = 0; i < n; i++)
            sig = (sig << 5) - sig + words[i];
    }
    if (!fresh(sig, &sig_msg)) return;
    pnl_fill(cv, 0, PNL_MSG_Y, PNL_SCR_W, 16, PC_BLACK);
    if (goal_len) {
        /* the goal stays on the top line of the message area; one line of messages under it */
        pnl_text(cv, 4, PNL_MSG_Y, goal_txt, goal_len, PC_WHITE);
        if (words && n)
            wrap(cv, 4, PNL_MSG_Y + 8, words, n, PNL_MSG_CHARS - 1, 1, colour);
    } else if (words && n) {
        wrap(cv, 4, PNL_MSG_Y, words, n, PNL_MSG_CHARS - 1, PNL_MSG_LINES, colour);
    }
}

/* The state's words (Ready, Kills 2) end at the panel's right edge, beside the picture and not over it. n letters. */
static int state_x(int n)
{
    return n < 10 ? PNL_X + PNL_W - 8 * n : PNL_X;
}

/* the kind rows must stay inside the chosen block (it ends above the tabs at PN_TAB_Y) */
typedef char pn_chosen_rows_fit[(PN_PIC_Y + 8 * PN_CHOSEN_ROWS <= PN_NAME_Y + PN_CHOSEN_H && PN_PIC_Y + 8 * PN_CHOSEN_ROWS <= PN_TAB_Y) ? 1 : -1];

static void draw_chosen(pnl_canvas *cv)
{
    int u, n = 0, first = -1, b = pnl_chosen_building(), k, nn, j;
    const nox_u8 *name;
    unsigned long sig = mix(mix(0, (unsigned long)(b + 1)), (unsigned long)(hover_item + 1));
    nox_u8 buf[40];
    int cnt[NOX_NUNITS], tot, kinds, shown, rest;
    for (j = 0; j < NOX_UNITS; j++) {
        if (sel[j] && own_u(j)) {
            n++;
            if (first < 0) first = j;
            sig = mix(sig, (unsigned long)(u_hp[j] + 256 * u_kind[j] + 65536UL * u_kills[j]));
        }
    }
    sig = mix(sig, (unsigned long)n);
    if (b >= 0) sig = mix(mix(sig, (unsigned long)b_hp[b] + 1000UL * b_left[b] + 1000000UL * b_qn[b]), (unsigned long)(b_ql[b] + 17 * b_kind[b] + 4096 * (b_qn[b] ? b_qk[b] : 0)));
    if (hover_item >= 0 && hover_item < n_items) sig = mix(sig, (unsigned long)items[hover_item].reason * 64UL + (unsigned long)items[hover_item].kind);
    if (!fresh(sig, &sig_chosen)) return;
    pnl_fill(cv, PNL_X, PNL_Y + PN_NAME_Y, PNL_W, PN_CHOSEN_H, PC_NIGHT);
    if (n == 1) {
        u = first;
        k = u_kind[u];
        name = name_of(k, &nn);
        if (name) wrap(cv, PNL_X, PNL_Y + PN_NAME_Y, name, nn, 10, 2, PC_WHITE);
        {
            int pw = 0, ph = 0;
            const nox_u8 *dots = pnl_picture(k, &pw, &ph);
            if (dots) put_picture(cv, PNL_X + PN_PIC_X, PNL_Y + PN_PIC_Y, dots, pw, ph);
        }
        hp_line(cv, PNL_X + PN_STAT_X, u_hp[u]);
        bar(cv, PNL_X + PN_STAT_X, PNL_Y + PN_BAR_Y, 52, 3, u_hp[u], nox_u_hp[k], PC_GREEN1);
        {
            int w2 = 0, kn;
            const nox_u8 *g = st.word(AW_KILLS, lang, &w2);
            kn = num_glyphs(buf, u_kills[u]);
            if (g) pnl_text(cv, state_x(w2 + 1 + kn), PNL_Y + PN_STAT_Y, g, w2, PC_WHITE);
            pnl_text(cv, state_x(kn), PNL_Y + PN_STAT_Y, buf, kn, PC_WHITE);
        }
    } else if (n > 1) {
        const nox_u8 *g;
        int w2 = 0;
        for (j = 0; j < NOX_NUNITS; j++) cnt[j] = 0;
        for (j = 0; j < NOX_UNITS; j++) if (sel[j] && own_u(j)) cnt[u_kind[j]]++;
        g = st.word(AW_CHOSEN, lang, &w2);
        if (g) {
            nox_u8 t2[40];
            int l2 = fmt(t2, 40, g, w2, n, 0, 0);
            pnl_text(cv, PNL_X + PN_PIC_X, PNL_Y + PN_NAME_Y, t2, l2, PC_WHITE);
        }
        /* with more kinds than rows, the last row is "+N": N units of the kinds not named */
        kinds = 0;
        for (j = 0; j < NOX_NUNITS; j++) if (cnt[j]) kinds++;
        shown = kinds > PN_CHOSEN_ROWS ? PN_CHOSEN_ROWS - 1 : kinds;
        tot = 0;
        for (j = 0; j < NOX_NUNITS && tot < shown; j++) {
            if (!cnt[j]) continue;
            name = name_of(j, &nn);
            k = num_glyphs(buf, cnt[j]);                     /* "2 Trooper": the number first, so that the name has most room */
            pnl_text(cv, PNL_X, PNL_Y + PN_PIC_Y + 8 * tot, buf, k, PC_WHITE);
            if (name) pnl_text(cv, PNL_X + 8 * (k + 1), PNL_Y + PN_PIC_Y + 8 * tot, name, nn > 9 - k ? 9 - k : nn, PC_WHITE);
            tot++;
        }
        if (shown < kinds) {
            nox_u8 more[12];
            for (rest = 0; j < NOX_NUNITS; j++) rest += cnt[j];
            more[0] = PN_PLUS;
            k = num_glyphs(more + 1, rest);
            pnl_text(cv, PNL_X, PNL_Y + PN_PIC_Y + 8 * tot, more, k + 1, PC_WHITE);
        }
    } else if (b >= 0) {
        int bk = b_kind[b], total, w2 = 0;
        k = NOX_NUNITS + bk;
        name = name_of(k, &nn);
        if (name) wrap(cv, PNL_X, PNL_Y + PN_NAME_Y, name, nn, 10, 2, PC_WHITE);
        {
            int pw = 0, ph = 0;
            const nox_u8 *dots = pnl_picture(k, &pw, &ph);
            if (dots) put_picture(cv, PNL_X + PN_PIC_X, PNL_Y + PN_PIC_Y, dots, pw, ph);
        }
        hp_line(cv, PNL_X + PN_STAT_X, b_hp[b]);
        bar(cv, PNL_X + PN_STAT_X, PNL_Y + PN_BAR_Y, 52, 3, b_hp[b], nox_b_hp[bk], PC_GREEN1);
        if (b_left[b]) {
            const nox_u8 *g;
            total = (nox_b_seconds[bk] * 5) >> 1;
            g = st.word(AW_BUILDING, lang, &w2);
            if (g) pnl_text(cv, state_x(w2), PNL_Y + PN_STAT_Y, g, w2, PC_WHITE);
            bar(cv, PNL_X, PNL_Y + PN_PROG_Y, PNL_W, 3, total - b_left[b], total, PC_CYAN2);
        } else if (b_qn[b]) {
            const nox_u8 *g;
            total = (nox_u_seconds[b_qk[b]] * 5) >> 1;
            g = st.word(AW_MAKING, lang, &w2);
            if (g) pnl_text(cv, state_x(w2), PNL_Y + PN_STAT_Y, g, w2, PC_WHITE);
            bar(cv, PNL_X, PNL_Y + PN_PROG_Y, PNL_W, 3, total - b_ql[b], total, PC_CYAN2);
        } else {
            const nox_u8 *g = st.word(AW_READY, lang, &w2);
            if (g) pnl_text(cv, state_x(w2), PNL_Y + PN_STAT_Y, g, w2, PC_WHITE);
        }
    } else if (hover_item >= 0 && hover_item < n_items) {
        const pn_item *it = &items[hover_item];
        if (it->act != ACT_ORDER) {
            name = name_of(it->rec, &nn);
            if (name) wrap(cv, PNL_X, PNL_Y + PN_NAME_Y, name, nn, 10, 2, it->reason != RS_NONE ? PC_RED1 : PC_WHITE);
        }
    } else {
        int w2 = 0;
        const nox_u8 *g = st.word(tab == PNL_TAB_ORDERS ? AW_HINT_ORDERS : AW_BUILD, lang, &w2);
        if (g) wrap(cv, PNL_X, PNL_Y + PN_NAME_Y, g, w2, 10, 2, PC_WHITE);
    }
}

static void draw_tabs(pnl_canvas *cv)
{
    int t, x, w = 0;
    const nox_u8 *g;
    nox_u8 letter[1];
    unsigned long sig = (unsigned long)(tab + 1 + 8 * lang);
    if (!fresh(sig, &sig_tabs)) return;
    for (t = 0; t < 3; t++) {
        x = PNL_X + PN_TAB_STEP * t;
        pnl_fill(cv, x, PNL_Y + PN_TAB_Y, PN_TAB_W, PN_TAB_H, t == tab ? PC_CYAN0 : PC_DUST2);
        if (t == 0) { g = st.word(AW_BUILD, lang, &w); letter[0] = w ? g[0] : 47; }
        else if (t == 1) { g = st.word(AW_MAKING, lang, &w); letter[0] = w ? g[0] : 47; }
        else letter[0] = 47;                          /* 'O' */
        pnl_text(cv, x + (PN_TAB_W - PN_GLYPH_W) / 2, PNL_Y + PN_TAB_Y, letter, 1, t == tab ? PC_WHITE : PC_STEEL3);
    }
}

/* one cell: its picture (16 x 16 or the building's, up to 24 x 20), its price below, the frame of the pointer or of a choice */
static void draw_cell(pnl_canvas *cv, int i, int idx)
{
    int cx = PNL_X + PN_CELL_STEP_X * (i & 1), cy = PNL_Y + PN_CELL_Y + PN_CELL_STEP * (i / 2);
    const pn_item *it;
    int pw = 0, ph = 0, active = 0, sand = 0, he = 0, n, tx;
    const nox_u8 *dots;
    nox_u8 buf[8];
    pnl_fill(cv, cx, cy, PN_CELL_W, PN_CELL_H, PC_NIGHT);
    if (idx < 0 || idx >= n_items) return;
    it = &items[idx];
    if (idx == hover_item) {
        pnl_fill(cv, cx, cy, PN_CELL_W, 1, PC_CYAN2);
        pnl_fill(cv, cx, cy + PN_CELL_H - 1, PN_CELL_W, 1, PC_CYAN2);
        pnl_fill(cv, cx, cy, 1, PN_CELL_H, PC_CYAN2);
        pnl_fill(cv, cx + PN_CELL_W - 1, cy, 1, PN_CELL_H, PC_CYAN2);
    }
    if (it->act == ACT_PLACE) active = placing == it->kind;
    else if (it->act == ACT_AIM) active = aiming == it->bld;
    else if (it->act == ACT_ORDER) active = (it->kind == ORD_ATTACK && attack_on) || (it->kind == ORD_SHAFT && shaft_on)
                                            || (it->kind == ORD_FIELD && field_on);
    if (active) {
        pnl_fill(cv, cx, cy, PN_CELL_W, 1, PC_AMBER2);
        pnl_fill(cv, cx, cy + PN_CELL_H - 1, PN_CELL_W, 1, PC_AMBER2);
    }
    dots = pnl_picture(it->rec, &pw, &ph);
    if (dots) put_picture(cv, cx + (PN_CELL_W - pw) / 2, cy + (PN_BOX_MAX_H - ph) / 2, dots, pw, ph);
    if (it->act == ACT_MAKE) { sand = nox_u_sand[it->kind]; he = nox_u_helium[it->kind]; }
    else if (it->act == ACT_PLACE) { sand = nox_b_sand[it->kind]; he = nox_b_helium[it->kind]; }
    if (it->act == ACT_MAKE || it->act == ACT_PLACE) {
        n = num_glyphs(buf, sand);
        tx = cx + (PN_CELL_W - 8 * n) / 2;
        pnl_text(cv, tx, cy + 21, buf, n, it->reason == RS_NONE ? PC_AMBER2 : (it->reason == RS_SAND || it->reason == RS_HELIUM ? PC_RED1 : PC_STEEL3));
        if (he) {
            int hw = he / 2 > PN_CELL_W ? PN_CELL_W : he / 2;
            pnl_fill(cv, cx, cy + 30, hw, 2, PC_HELIUM1);
        }
    }
}

static void draw_cells(pnl_canvas *cv)
{
    int i, idx;
    for (i = 0; i < PNL_CELLS; i++) {
        unsigned long sig;
        idx = list_top * 2 + i;
        if (idx >= n_items) idx = -1;
        if (idx >= 0) {
            const pn_item *it = &items[idx];
            sig = mix(mix(mix(mix(0, (unsigned long)it->act), (unsigned long)it->rec * 256UL + (unsigned long)it->kind),
                          (unsigned long)it->reason * 256UL + (unsigned long)it->arg), (unsigned long)it->bld + 1);
            sig = mix(sig, (unsigned long)(idx == hover_item) * 2 + (unsigned long)(placing == it->kind) + 4UL * (unsigned long)(aiming == it->bld)
                      + 8UL * (unsigned long)attack_on + 16UL * (unsigned long)shaft_on + 32UL * (unsigned long)field_on);
            if (it->act == ACT_MAKE || it->act == ACT_PLACE)
                sig = mix(sig, (unsigned long)(it->act == ACT_MAKE ? nox_u_sand[it->kind] : nox_b_sand[it->kind]) + 65536UL * 0);
        } else {
            sig = 1;
        }
        if (!fresh(sig, &sig_cell[i])) continue;
        draw_cell(cv, i, idx);
        if (cv->poll) cv->poll();
    }
}

/* What is drawn now: the top line, the message line, the chosen thing, the tabs and the cells. The pointer (pnl_point) gives
   the hover; the list is built from the state each time. */
void pnl_draw(pnl_canvas *cv)
{
    int h;
    if (!ready || !cv) return;
    if (list_dirty || list_tick != nox_ticks()) {
        list_build();
        list_tick = nox_ticks();
        list_dirty = 0;
    }
    list_clamp();
    /* the hover is the pointer's now: it is cleared here too, since the list is not built again for a pointer move */
    hover_item = -1;
    if (point_x >= 0) {
        h = pnl_hit(point_x, point_y);
        if (h >= PNL_HIT_CELL && h < PNL_HIT_CELL + PNL_CELLS) {
            int idx = list_top * 2 + (h - PNL_HIT_CELL);
            if (idx < n_items) hover_item = idx;
        }
    }
    {
        unsigned long before = PROFILE_CLOCK();
        draw_top(cv);
        PROFILE_ADD(PROFILE_TOP, before);
    }
    if (cv->poll) cv->poll();
    draw_msgs(cv);
    if (cv->poll) cv->poll();
    draw_chosen(cv);
    if (cv->poll) cv->poll();
    draw_tabs(cv);
    if (cv->poll) cv->poll();
    draw_cells(cv);
}
