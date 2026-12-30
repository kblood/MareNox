/* The hand of the PC version: pointer, keys, orders, the panel, the strip, the messages and the words of a
 * mission. The rules are the core's: this file asks it (core/nox.h), shows what it answered and keeps the
 * choice of the player. Look and keys follow web/ui.js. C89, whole numbers. Sounds are named here; snd.c plays. */
#include <stdio.h>
#include <string.h>
#include "pc.h"

/* ---- the hand's numbers ---- */
#define HAND_NEAR 6                 /* a building stands this near one of ours: the core's NEAR_BASE */
#define HAND_SHUT_WALK 0x80         /* ground bit: closed to walkers (core/nox_int.h) */
#define HAND_GLASS_CHG 225          /* the core's GLASS_CHG: charge in steps of 8 ticks (core/nox_int.h) */
#define HAND_DRIVER_CHG 75          /* the core's DRIVER_CHG */
#define HAND_DRIVER_SAND 100        /* the core's DRIVER_SAND: the sand a driver shot costs */
#define HAND_DRAG 4                 /* dots a press may move before it is a box */
#define HAND_SCROLL 3               /* dots the map moves a frame for a key or the edge */
#define HAND_EDGE 8                 /* dots from the edge of the map where it scrolls */
#define HAND_DOUBLE_MS 350
#define HAND_GROUP_MS 500
#define HAND_ALARM_GAP 30           /* ticks between two lines "under attack" */
#define HAND_MSG_TICKS 60           /* ticks a line stays */
#define HAND_MSG_N 4
#define HAND_MSG_LEN 48
#define HAND_SAY_TICKS 120          /* 12 s */
#define HAND_SAY_MAX 400
#define HAND_SAY_PX 222             /* the width of a row of the words, in dots: the box is MAP_WW - 4 less a frame of 14 */
#define HAND_SAY_LINES 12
#define HAND_LIST_Y 116             /* the list: two columns, rows of 42 dots, two rows shown (the last row ends on the last line) */
#define HAND_CELL0 241              /* x of the first column; the second starts HAND_COLW dots on */
#define HAND_COLW 40
#define HAND_CELL 38                /* a cell is this wide: the name (at most CELL_NAME_DOTS dots, a short one when the full is wider), the picture 24 high, then the price */
#define HAND_ROW 42                 /* a row: the name 7 high, 1 gap, the picture at 8..31, the price at 33..40 */
#define HAND_NAME_Y 0
#define HAND_ICON_Y 8
#define HAND_PRICE_Y 33
#define HAND_ROWS 2
#define HAND_BAND_Y 191             /* the hint line, over the bottom of the map */
#define HAND_ADVICE_Y 182           /* the advice line, just above it */
#define HAND_TIP_TICKS 100          /* 10 s: a tip of a first free war stays this long */
#define HAND_TIP_GAP 200            /* 20 s: no two tips start nearer than this */
#define HAND_TIP_GOAL 50            /* 5 s: the goal */
#define HAND_TIP_COLLECT 200        /* 20 s: the first collector */
#define HAND_TIP_FIGHT 1000         /* 100 s: the first fighter */
#define HAND_TIP_SCOUT 3000         /* 5 minutes: an enemy building to be found */
#define HAND_SAND_TIP 400           /* sand in the bank above this, and nothing made or built for HAND_SAND_IDLE: a tip */
#define HAND_SAND_IDLE 300          /* 30 s */
#define HAND_DARK_R 4               /* the collectors' field: the tiles this near the field (the core's sand_near reach) */
#define HAND_LINES_TICKS 60         /* 6 s: the goal line goes off the map until the pointer moves or T is pressed */
#define HAND_ARROW_X 313            /* the list's two arrow buttons: x of their left edge, up at the top of the list, down under it */
#define HAND_UP_Y 77
#define HAND_DOWN_Y 112
#define HAND_POWER_X0 138           /* the top bar's power: the pointer there names it in full */
#define HAND_POWER_X1 200
#define HAND_HAMMER_CHG 150         /* the core's HAMMER_CHG: charge in steps of 8 ticks */
#define HAND_BTN_X 268              /* the rider's button "Lay mine" in the panel, under the hit bar */
#define HAND_BTN_Y 101
#define HAND_BTN_W 49
#define HAND_SMALL 64               /* the small map is 64 x 64 dots */
/* the colours of the panel, 176..207, set from the side's team colours by panel_look */
#define PN_BACK 176
#define PN_LINE 180
#define PN_BAR 184
#define PN_HI 200

#define HAND_ABS(v) ((v) < 0 ? -(v) : (v))

/* the core's build and make rules in words: why a thing cannot be done now */
enum { RS_NONE, RS_SAND, RS_HELIUM, RS_NEEDS, RS_SIGNAL, RS_FAR, RS_SAND_BELOW, RS_BLOCKED, RS_MAX, RS_BUILDING,
       RS_QUEUE_FULL, RS_QUEUE_OTHER, RS_CHARGING, RS_CANT, RS_NIGHT };
enum { ACT_PLACE, ACT_MAKE, ACT_AIM };

typedef struct { int act, kind, bld, reason, arg; } Item;

/* ---- the state a view reads or the game sets ---- */
u8 sel[NOX_UNITS];
int sel_bld = -1, placing = -1, aiming = -1;
static int hints_off;                    /* the war is over (hand_over): no hint, what-line or tag is drawn */
static int hold_on;                      /* the mission must be held (hand_hold): its clock says so */
int drag_on, drag_x0, drag_y0, drag_x1, drag_y1;
int want_end;
int speed = 1;
int hand_speed_top = 4;                  /* the fastest the + key goes: 4 alone; a war for two sets 2 (game.c) */

/* ---- the hand's own state ---- */
static Item items[NOX_NKINDS];
static int n_items, hover_item = -1;
static u8 group[10][NOX_UNITS];
static u32 click_ms, group_ms;
static int click_x = -1, click_y = -1, group_n = -1;
static int attack_on, list_top, paused_speed;
static nox_u16 sand_idle_t;               /* the tick the sand was last found quiet: no sand over the tip's line, or something made or built */

/* ---- the waits: our orders that the engine has not answered yet (docs/MULTIPLAYER.md, "The orders"). A house in the list is
 * drawn pale where it will stand; its price, and the price of a unit in a queue, is held back from the sand and helium shown,
 * so the number never jumps when the answer comes: the core has taken the price in the same step. Answers come oldest first. */
#define HAND_WAITS 32
struct hand_wait {
    struct link_order o;
    nox_u8 used;
    u32 seq;
};
static struct hand_wait waits[HAND_WAITS];
static u32 wait_seq;

/* the sand and the helium (in quarters, as g_he4 keeps it) that an order holds back: a house's price, a unit's price */
static void held_price(const struct link_order *o, long *sand, long *he4)
{
    *sand = 0, *he4 = 0;
    if (o->code == LINK_BUILD && o->kind < NOX_NBLDS) {
        *sand = nox_b_sand[o->kind];
        *he4 = (long)nox_b_helium[o->kind] * 4;
    } else if (o->code == LINK_MAKE && o->made < NOX_NUNITS) {
        *sand = nox_u_sand[o->made];
        *he4 = (long)nox_u_helium[o->made] * 4;
    }
}

static void held_sum(long *sand, long *he4)
{
    int i;
    *sand = 0, *he4 = 0;
    for (i = 0; i < HAND_WAITS; i++) {
        long s, h;
        if (!waits[i].used) continue;
        held_price(&waits[i].o, &s, &h);
        *sand += s, *he4 += h;
    }
}

/* what the player has to spend: the core's sand and helium less what the waits hold */
static long shown_sand(void)
{
    long s, h;
    held_sum(&s, &h);
    s = (long)g_sand[me] - s;
    return s < 0 ? 0 : s;
}

static long shown_he4(void)
{
    long s, h;
    held_sum(&s, &h);
    h = (long)g_he4[me] - h;
    return h < 0 ? 0 : h;
}

/* the oldest wait that is this order, or -1 */
static int wait_find(const struct link_order *o)
{
    int i, best = -1;
    for (i = 0; i < HAND_WAITS; i++) {
        if (!waits[i].used || waits[i].o.code != o->code || waits[i].o.what != o->what || waits[i].o.kind != o->kind) continue;
        if (waits[i].o.made != o->made || waits[i].o.x != o->x || waits[i].o.y != o->y) continue;
        if (memcmp(waits[i].o.mask, o->mask, LINK_MASK)) continue;
        if (best < 0 || waits[i].seq < waits[best].seq) best = i;
    }
    return best;
}

/* the units ordered at building bn and not answered: their number, and the kind of the first (-1: none) */
static int wait_queue(int bn, int *kind)
{
    int i, n = 0;
    *kind = -1;
    for (i = 0; i < HAND_WAITS; i++) {
        if (!waits[i].used || waits[i].o.code != LINK_MAKE || waits[i].o.what != bn) continue;
        if (!n) *kind = waits[i].o.made;
        n++;
    }
    return n;
}

/* a place under a house that waits for its answer is taken: the footprints overlap */
static int wait_under(int k, int x, int y)
{
    int i;
    for (i = 0; i < HAND_WAITS; i++) {
        int q, bx, by;
        if (!waits[i].used || waits[i].o.code != LINK_BUILD) continue;
        q = waits[i].o.kind, bx = waits[i].o.x, by = waits[i].o.y;
        if (x < bx + nox_b_w[q] && bx < x + nox_b_w[k] && y < by + nox_b_h[q] && by < y + nox_b_h[k]) return 1;
    }
    return 0;
}

int hand_sand_shown(void) { return (int)shown_sand(); }
long hand_he4_shown(void) { return shown_he4(); }
int hand_waiting(void)
{
    int i, n = 0;
    for (i = 0; i < HAND_WAITS; i++) n += waits[i].used ? 1 : 0;
    return n;
}
static int night_said;                    /* the night has touched our houses this war: one line for the war */
static nox_u16 war_t0;                    /* the tick the war began */
static int tip_now = -1, tip_done[8];     /* the tip on the line (-1: none); the tips shown this war */
static nox_u16 tip_t0, tip_last;          /* the tick the tip on the line began, and the last one began */
static int tip_has_last;
static int enemy_seen, borer_sent;        /* an enemy building has been seen this war; a borer has been sent somewhere */
static nox_u16 lines_t;                   /* the tick the goal line was last shown (the pointer moving or T brings it back) */
static int lines_px = -1, lines_py = -1;  /* the pointer where the lines were last looked at */
static int press_on, press_moved, press_x, press_y;
static int pan_on, pan_x, pan_y;
static int say_on;
static nox_u16 say_t0;
static char say_text[HAND_SAY_MAX];
static char msg_text[HAND_MSG_N][HAND_MSG_LEN];
static nox_u16 msg_t[HAND_MSG_N];
static int msg_n;
static int alarm_on, alarm_x, alarm_y;
static nox_u16 attack_t;
static int field_x[NOX_BLDS], field_y[NOX_BLDS];    /* the fields we set: -1 for none */

/* ---- small things ---- */
/* a sound effect while the platform's sound is locked (pc.h: plat_sound) */
static void effect(int sfx, int near)
{
    plat_sound(0);
    snd_effect(sfx, near);
    plat_sound(1);
}

static int lower(int k) { return k >= 'A' && k <= 'Z' ? k + 32 : k; }

static int down(int c)                      /* held now: a letter in either case */
{
    if (c >= 'a' && c <= 'z') return in.held[c] || in.held[c - 32];
    return in.held[c];
}

static void cut_copy(char *to, const char *from, int max)
{
    int n = (int)strlen(from);
    if (n > max - 1) {
        n = max - 1;
        while (n > 0 && ((unsigned char)from[n] & 0xC0) == 0x80) n--;
    }
    memcpy(to, from, (size_t)n);
    to[n] = 0;
}

static void px(int x, int y, u8 colour)
{
    if (x >= 0 && x < SCR_W && y >= 0 && y < SCR_H) scr[y * SCR_W + x] = colour;
}

static int seen(int x, int y) { return s_fog[me][NOX_CELL(x, y)] >= 2; }   /* 3: looked at a moment ago, 2: a little later */
static int own_u(int u) { return u >= 0 && u < NOX_UNITS && u_kind[u] != NOX_NONE && NOX_USLOT(u) == (int)me; }
static int own_b(int b) { return b >= 0 && b < NOX_BLDS && b_kind[b] != NOX_NONE && NOX_BSLOT(b) == (int)me; }
static int is_host(int b) { return b_kind[b] == NOX_B_HIVE || b_kind[b] == NOX_B_REFINERY; }
static int is_auto(int u) { return u_kind[u] == NOX_U_MOTE || u_kind[u] == NOX_U_HAULER; }
static int is_shaft(int b) { return (b_kind[b] == NOX_B_SHAFT || b_kind[b] == NOX_B_MINEHEAD) && !b_left[b]; }
static int takes_order(int u) { return u_mode[u] != NOX_UNDER && u_mode[u] != NOX_FLY; }   /* under and in the air: no orders */
static int orderable(int u) { return u >= 0 && u < NOX_UNITS && sel[u] && own_u(u) && !is_auto(u) && takes_order(u); }
static int boulder_at(int x, int y) { return (m_ground[NOX_TILE(x, y)] & 7) == NOX_G_BOULDER; }
static int mine_at(int x, int y) { return (m_ground[NOX_TILE(x, y)] & NOX_MINE) && (m_ground[NOX_TILE(x, y)] & 7) != NOX_G_BOULDER; }
static int dot_x(int tx) { return tx * TILE - cam_x + MAP_X; }
static int dot_y(int ty) { return ty * TILE - cam_y + MAP_Y; }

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

static void clear_sel(void)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) sel[u] = 0;
}

static void clear_all(void)
{
    clear_sel();
    sel_bld = -1;
    placing = -1;
    aiming = -1;
    drag_on = 0;
}

static void clamp_cam(void)
{
    int mx = NOX_W * TILE - MAP_WW, my = NOX_W * TILE - MAP_HH;
    if (cam_x < 0) cam_x = 0;
    if (cam_x > mx) cam_x = mx;
    if (cam_y < 0) cam_y = 0;
    if (cam_y > my) cam_y = my;
}

/* a dot of the screen in the map: its tile; 0 when it is not on the map */
static int tile_at(int sx, int sy, int *tx, int *ty)
{
    if (sx < 0 || sx >= MAP_WW || sy < MAP_Y || sy >= MAP_Y + MAP_HH) return 0;
    *tx = (sx - MAP_X + cam_x) / TILE;
    *ty = (sy - MAP_Y + cam_y) / TILE;
    return *tx >= 0 && *tx < NOX_W && *ty >= 0 && *ty < NOX_W;
}

/* a dot anywhere on the map, moved in to the edge: the corners of a box */
static void tile_clamp(int sx, int sy, int *tx, int *ty)
{
    if (sx < 0) sx = 0;
    if (sx >= MAP_WW) sx = MAP_WW - 1;
    if (sy < MAP_Y) sy = MAP_Y;
    if (sy >= MAP_Y + MAP_HH) sy = MAP_Y + MAP_HH - 1;
    tile_at(sx, sy, tx, ty);
}

static int in_small(int sx, int sy) { return sx >= SMALL_X && sx < SMALL_X + HAND_SMALL && sy >= SMALL_Y && sy < SMALL_Y + HAND_SMALL; }

static int small_tile(int sx, int sy, int *tx, int *ty)
{
    *tx = (sx - SMALL_X) * NOX_W / HAND_SMALL;
    *ty = (sy - SMALL_Y) * NOX_W / HAND_SMALL;
    return 1;
}

/* a unit under the ground is not there for the hand; the enemy's hidden ones are not seen */
static int unit_at(int x, int y, int enemy)
{
    int u, lo = (enemy ? 1 - (int)me : (int)me) * NOX_UPS;
    for (u = lo; u < lo + NOX_UPS; u++) {
        if (u_kind[u] == NOX_NONE || u_mode[u] == NOX_UNDER || u_x[u] != x || u_y[u] != y) continue;
        if (enemy && (!seen(x, y) || NOX_HIDDEN(u))) continue;
        return u;
    }
    return -1;
}

static int bld_at(int x, int y, int enemy)
{
    int b, k, lo = (enemy ? 1 - (int)me : (int)me) * NOX_BPS;
    for (b = lo; b < lo + NOX_BPS; b++) {
        k = b_kind[b];
        if (k == NOX_NONE) continue;
        if (x >= b_x[b] && x < b_x[b] + nox_b_w[k] && y >= b_y[b] && y < b_y[b] + nox_b_h[k] && (!enemy || seen(x, y))) return b;
    }
    return -1;
}

static int finished(int k)
{
    int b, lo = (int)me * NOX_BPS;
    for (b = lo; b < lo + NOX_BPS; b++) if (b_kind[b] == k && b_left[b] == 0) return 1;
    return 0;
}

static int count_blds(void)
{
    int b, n = 0, lo = (int)me * NOX_BPS;
    for (b = lo; b < lo + NOX_BPS; b++) if (b_kind[b] != NOX_NONE) n++;
    return n;
}

/* ---- words with a name or a number in them ---- */
static void msg_add(const char *s)
{
    int i;
    if (msg_n < HAND_MSG_N) {
        i = msg_n++;
    } else {
        for (i = 0; i < HAND_MSG_N - 1; i++) {
            memcpy(msg_text[i], msg_text[i + 1], HAND_MSG_LEN);
            msg_t[i] = msg_t[i + 1];
        }
        i = HAND_MSG_N - 1;
    }
    cut_copy(msg_text[i], s, HAND_MSG_LEN);
    msg_t[i] = nox_ticks();
}

static void msg_plain(int w) { msg_add(word(w)); }

/* the side a shot comes from, seen from the target: 0 north, then clockwise (1 north-east .. 7 north-west), as the W_DIR_ words */
static int from_side(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int v = dy < 0 ? -1 : dy > 0 ? 1 : 0, h = dx < 0 ? -1 : dx > 0 ? 1 : 0;
    if (2 * ax < ay) h = 0;                    /* nearly straight north or south */
    if (2 * ay < ax) v = 0;                    /* nearly straight east or west */
    if (v < 0 && h == 0) return 0;
    if (v < 0 && h > 0) return 1;
    if (h > 0) return v == 0 ? 2 : 3;
    if (v > 0 && h == 0) return 4;
    if (v > 0) return h < 0 ? 5 : 4;
    if (v < 0) return 7;                       /* north-west: h is below 0 here */
    return h < 0 ? 6 : 0;                      /* west; the same tile counts as north */
}

/* the line for a shot on one of ours: where it comes from when the shooter is still there, else "Under attack" */
static void shot_line(int a, int tx, int ty)
{
    char buf[80];
    int sx, sy, k;
    if (a & NOX_BLD) {
        k = a & 0x7F;
        if (k >= NOX_NBLDS || b_kind[k] == NOX_NONE) { msg_plain(W_ATTACK); return; }
        sx = b_x[k], sy = b_y[k];
    } else if (a < NOX_UNITS && u_kind[a] != NOX_NONE) {
        sx = u_x[a], sy = u_y[a];
    } else {
        msg_plain(W_ATTACK);
        return;
    }
    sprintf(buf, word(W_ATTACK_FROM), word(W_DIR_N + from_side(sx - tx, sy - ty)));
    msg_add(buf);
}

static void msg_name(int w, const char *name)
{
    char buf[96];
    sprintf(buf, word(w), name);
    msg_add(buf);
}

static void msg_number(int w, int n)
{
    char buf[96];
    sprintf(buf, word(w), n);
    msg_add(buf);
}

void hand_message(const char *utf8)
{
    if (utf8) msg_add(utf8);
}

/* ---- the reasons ---- */
static const char *reason_text(int r, int arg)
{
    static char buf[64];
    switch (r) {
    case RS_SAND: return word(W_R_SAND);
    case RS_HELIUM: return word(W_R_HELIUM);
    case RS_NEEDS:
        sprintf(buf, word(W_R_NEEDS), NAME_BLD(arg));
        return buf;
    case RS_SIGNAL: return word(W_R_SIGNAL);
    case RS_FAR: return word(W_R_FAR);
    case RS_SAND_BELOW: return word(W_R_SAND_BELOW);
    case RS_BLOCKED: return word(W_R_BLOCKED);
    case RS_MAX: return word(W_R_MAX);
    case RS_BUILDING: return word(W_R_BUILDING);
    case RS_QUEUE_FULL: return word(W_R_QUEUE_FULL);
    case RS_QUEUE_OTHER: return word(W_R_QUEUE_OTHER);
    case RS_CHARGING: return word(W_R_CHARGING);
    case RS_NIGHT: return word(W_R_NIGHT);
    default: return word(W_R_CANT);
    }
}

static int price_reason(nox_u16 sand, nox_u16 helium)
{
    if (shown_sand() < (long)sand) return RS_SAND;
    if (shown_he4() < (long)helium * 4) return RS_HELIUM;
    return RS_NONE;
}

/* a building kind: the count, what it needs, the price (the way the panel shows it) */
static int build_reason(int k, int *arg)
{
    if (count_blds() >= NOX_BPS) return RS_MAX;
    if (nox_b_needs[k] != NOX_NONE && !finished(nox_b_needs[k])) {
        *arg = nox_b_needs[k];
        return RS_NEEDS;
    }
    return price_reason(nox_b_sand[k], nox_b_helium[k]);
}

/* the ground under a building's place, as the core checks it */
static int place_reason(int k, int x, int y)
{
    int w = nox_b_w[k], h = nox_b_h[k], i, j, t, g;
    if (x < 1 || y < 1 || x + w >= NOX_W || y + h >= NOX_W) return RS_BLOCKED;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            t = (y + j) * NOX_W + x + i;
            g = m_ground[t];
            if (m_occ[t] || (g & HAND_SHUT_WALK)) return RS_BLOCKED;
            if ((g & 7) == NOX_G_SAND || (g & 7) == NOX_G_DARK) return RS_SAND_BELOW;
        }
    }
    if (nox_b_side[k] == NOX_SIDE_QUORUM && k != NOX_B_CORE) return s_sig[NOX_CELL(x, y)] ? RS_NONE : RS_SIGNAL;
    for (i = (int)me * NOX_BPS; i < (int)me * NOX_BPS + NOX_BPS; i++) {
        if (b_kind[i] == NOX_NONE) continue;
        if (HAND_ABS(b_x[i] - x) <= HAND_NEAR && HAND_ABS(b_y[i] - y) <= HAND_NEAR) return RS_NONE;
    }
    return RS_FAR;
}

/* all of it for a place on the map: RS_NONE when the core will build there */
static int place_check(int k, int x, int y, int *arg)
{
    int r = build_reason(k, arg);
    if (r == RS_NONE) r = place_reason(k, x, y);
    if (r == RS_NONE && wait_under(k, x, y)) r = RS_BLOCKED;     /* a pale house is there already: no room here */
    if (r == RS_NONE && !nox_can_build((nox_u8)k, (nox_u8)x, (nox_u8)y)) r = RS_CANT;
    return r;
}

/* a unit made by a building: the building's state, its needs, its queue, the price */
static int make_reason(int bn, int k, int *arg)
{
    int pk, qn;
    if (b_left[bn]) return RS_BUILDING;
    if (nox_u_needs[k] != NOX_NONE && !finished(nox_u_needs[k])) {
        *arg = nox_u_needs[k];
        return RS_NEEDS;
    }
    qn = b_qn[bn] + wait_queue(bn, &pk);            /* the units ordered and not answered count in the queue too */
    if (qn >= NOX_QUEUE) return RS_QUEUE_FULL;
    if (qn && (b_qn[bn] ? b_qk[bn] : pk) != k) return RS_QUEUE_OTHER;
    return price_reason(nox_u_sand[k], nox_u_helium[k]);
}

/* why a building cannot be aimed now: its charge, the night it stands in, the sand a driver needs (the same rules as nox_fire) */
static int aim_reason(int bn)
{
    int k = b_kind[bn];
    if (k == NOX_B_GLASS) {
        if ((int)b_chg[bn] < HAND_GLASS_CHG) return RS_CHARGING;
        return NOX_DARK(b_y[bn]) ? RS_NIGHT : RS_NONE;
    }
    if (k == NOX_B_DRIVER) {
        if ((int)b_chg[bn] < HAND_DRIVER_CHG) return RS_CHARGING;
        return shown_sand() < HAND_DRIVER_SAND ? RS_SAND : RS_NONE;
    }
    return (int)b_chg[bn] >= HAND_HAMMER_CHG ? RS_NONE : RS_CHARGING;
}

/* the message for a shot nox_fire refused, by the same rules: a charged glass in the night, a charged driver with too little
 * sand; otherwise the charge (the aim is then dropped) */
static int fire_word(int b, int y)
{
    int k = b_kind[b];
    if (k == NOX_B_GLASS && (int)b_chg[b] >= HAND_GLASS_CHG && (NOX_DARK(y) || NOX_DARK(b_y[b]))) return W_R_NIGHT;
    if (k == NOX_B_DRIVER && (int)b_chg[b] >= HAND_DRIVER_CHG && shown_sand() < HAND_DRIVER_SAND) return W_R_SAND;
    return W_R_CHARGING;
}

/* ---- the list: what can be built, or what a chosen building makes ---- */
static void list_build(void)
{
    int k, kk, bn, n = 0, arg = 0;
    if (sel_bld >= 0 && own_b(sel_bld)) {
        bn = sel_bld;
        k = b_kind[bn];
        if (k == NOX_B_GLASS || k == NOX_B_DRIVER || k == NOX_B_HAMMER) {
            items[n].act = ACT_AIM;
            items[n].kind = k;
            items[n].bld = bn;
            items[n].arg = 0;
            items[n].reason = aim_reason(bn);
            n++;
        }
        for (kk = 0; kk < NOX_NUNITS && n < NOX_NKINDS; kk++) {
            if (nox_u_made_at[kk] != k || !nox_may_make((nox_u8)kk)) continue;
            items[n].act = ACT_MAKE;
            items[n].kind = kk;
            items[n].bld = bn;
            items[n].reason = make_reason(bn, kk, &arg);
            items[n].arg = arg;
            n++;
        }
    } else {
        for (k = 0; k < NOX_NBLDS && n < NOX_NKINDS; k++) {
            if (nox_b_side[k] != g_side[me] || !nox_may_build((nox_u8)k)) continue;
            items[n].act = ACT_PLACE;
            items[n].kind = k;
            items[n].bld = -1;
            items[n].reason = build_reason(k, &arg);
            items[n].arg = arg;
            n++;
        }
    }
    n_items = n;
}

static int list_index(int sx, int sy)
{
    int col, row, rx, ry, idx;
    if (sx < PANEL_X || sy < HAND_LIST_Y) return -1;
    col = sx >= HAND_CELL0 + HAND_COLW ? 1 : 0;
    rx = sx - (HAND_CELL0 + HAND_COLW * col);
    if (rx < 0 || rx >= HAND_CELL) return -1;
    ry = sy - HAND_LIST_Y;
    row = ry / HAND_ROW;
    ry %= HAND_ROW;
    if (row >= HAND_ROWS || ry >= HAND_ROW - 2) return -1;
    idx = (list_top + row) * 2 + col;
    return idx < n_items ? idx : -1;
}

/* the list's two arrow buttons: 1 for up when the list can go up, 2 for down when it can go down, else 0 */
static int list_arrow(int sx, int sy)
{
    int top = (n_items + 1) / 2 - HAND_ROWS;
    if (sx < HAND_ARROW_X || sx >= HAND_ARROW_X + 5) return 0;
    if (sy >= HAND_UP_Y && sy < HAND_UP_Y + 3 && list_top > 0) return 1;
    if (sy >= HAND_DOWN_Y && sy < HAND_DOWN_Y + 3 && list_top < top) return 2;
    return 0;
}

static void list_clamp(void)
{
    int top = (n_items + 1) / 2 - HAND_ROWS;
    if (top < 0) top = 0;
    if (list_top > top) list_top = top;
    if (list_top < 0) list_top = 0;
}

static const char *item_text(const Item *it)
{
    static char buf[96];
    const char *name = it->act == ACT_MAKE ? NAME_UNIT(it->kind) : NAME_BLD(it->kind);
    int sand, he;
    if (it->reason != RS_NONE) return reason_text(it->reason, it->arg);
    if (it->act == ACT_AIM) return name;
    sand = it->act == ACT_MAKE ? nox_u_sand[it->kind] : nox_b_sand[it->kind];
    he = it->act == ACT_MAKE ? nox_u_helium[it->kind] : nox_b_helium[it->kind];
    sprintf(buf, "%s: %d %s", name, sand, word(W_SAND));
    if (he) sprintf(buf + strlen(buf), " %d %s", he, word(W_HELIUM));
    return buf;
}

/* ---- orders ----
 * Every order leaves here by order_give, and nowhere else: the engine (net/) takes it into the next bundle, and the core
 * carries it out at the next step (game.c). The answer comes to hand_order_done at that step; a refusal is said in the bar
 * then, and its wait goes away (the held price with it). A refused order is never a wait. */
nox_u8 order_give(const struct link_order *o)
{
    int i = 0;
    while (i < HAND_WAITS && waits[i].used) i++;
    if (i == HAND_WAITS) {                  /* no room in the list: the same as a full waiting room in the engine */
        msg_plain(W_ORDER_TOO_MANY);
        return 0;
    }
    waits[i].o = *o;
    waits[i].used = 1;
    waits[i].seq = ++wait_seq;
    if (!game_order(o)) {
        waits[i].used = 0;
        msg_plain(W_ORDER_TOO_MANY);
        return 0;
    }
    return 1;
}

/* the engine's answer for an order given by order_give: LINK_NO is a refusal; the reason is said in the bar */
void hand_order_done(nox_u8 seat, const struct link_order *o, nox_u8 answer)
{
    int i = wait_find(o), r = RS_NONE, arg = 0;
    (void)seat;
    if (i < 0) return;                      /* not ours: nothing waits for it */
    waits[i].used = 0;
    if (answer != LINK_NO) return;
    if (o->code == LINK_BUILD) r = place_check(o->kind, o->x, o->y, &arg);
    else if (o->code == LINK_MAKE) r = make_reason(o->what, o->made, &arg);
    if (r != RS_NONE) msg_add(reason_text(r, arg));
    else msg_plain(W_ORDER_REFUSED);
}

/* the houses that wait, drawn pale where they will stand (after draw_base; view.c draws the picture) */
static void draw_waits(void)
{
    int i;
    for (i = 0; i < HAND_WAITS; i++)
        if (waits[i].used && waits[i].o.code == LINK_BUILD) view_pale(waits[i].o.kind, waits[i].o.x, waits[i].o.y);
}

/* an order with its code and place, and no units yet */
static void order_fill(struct link_order *o, nox_u8 code, int x, int y)
{
    memset(o, 0, sizeof *o);
    o->code = code;
    o->x = (nox_u8)x;
    o->y = (nox_u8)y;
    link_mask_none(o->mask);
}

void hand_give_up(void)
{
    struct link_order o;
    order_fill(&o, LINK_GIVE_UP, 0, 0);
    order_give(&o);
}

/* pause and speed are orders too: the war goes on in the engine at the step after it */
void hand_pace_sync(void)
{
    struct link_order o;
    order_fill(&o, LINK_PAUSE, 0, 0);
    o.what = speed ? 0 : 1;
    if (!speed || o.what != 0) order_give(&o);
    if (speed > 1) {
        order_fill(&o, LINK_SPEED, 0, 0);
        o.what = (nox_u8)speed;
        order_give(&o);
    }
}

static int order_mode(void) { return attack_on || down('a') ? NOX_ATTACK : NOX_MOVE; }

/* troopers and oxen sent to a boulder break it: NOX_ATTACK there, the rest walk as ordered (two orders: one mask each) */
static void order_ground(int x, int y)
{
    int u, boulder = boulder_at(x, y), walk_n = 0, break_n = 0;
    struct link_order walk, brk;
    order_fill(&walk, (nox_u8)order_mode(), x, y);
    order_fill(&brk, NOX_ATTACK, x, y);
    for (u = 0; u < NOX_UNITS; u++) {
        if (!orderable(u)) continue;
        if (u_kind[u] == NOX_U_BORER) borer_sent = 1;
        if (boulder && (u_kind[u] == NOX_U_TROOPER || u_kind[u] == NOX_U_OX)) {
            link_mask_add(brk.mask, (nox_u8)u);
            break_n++;
        } else {
            link_mask_add(walk.mask, (nox_u8)u);
            walk_n++;
        }
    }
    if (walk_n) order_give(&walk);
    if (break_n) order_give(&brk);
    effect(SFX_ORDER, 255);
}

/* a rider lays a mine under itself: a move to its own tile, one order each; the core keeps 2 in all */
static void lay_mines(void)
{
    int u, n = 0, none = 0;
    struct link_order o;
    for (u = 0; u < NOX_UNITS; u++) {
        if (!orderable(u) || u_kind[u] != NOX_U_RIDER) continue;
        n++;
        if (u_load[u] >= 2) none = 1;
        else if (mine_at(u_x[u], u_y[u])) msg_plain(W_MINE_HERE);
        else {
            order_fill(&o, NOX_MOVE, u_x[u], u_y[u]);
            link_mask_add(o.mask, (nox_u8)u);
            order_give(&o);
        }
    }
    if (none) msg_plain(W_MINE_NONE);
    if (n) effect(SFX_ORDER, 255);
}

/* Remnant units sent to one of our finished shafts or mineheads go down there: the core makes the tunnel */
static int shaft_go(int b)
{
    int u, n = 0;
    struct link_order o;
    if (!is_shaft(b)) return 0;
    order_fill(&o, NOX_MOVE, b_x[b], b_y[b]);
    for (u = 0; u < NOX_UNITS; u++) {
        if (orderable(u) && nox_u_side[u_kind[u]] == NOX_SIDE_REMNANT) {
            link_mask_add(o.mask, (nox_u8)u);
            n++;
        }
    }
    if (n) {
        order_give(&o);
        msg_plain(W_TO_SHAFT);
        effect(SFX_ORDER, 255);
    }
    return n > 0;
}

static void order_hit(int eu, int eb)
{
    int u, code = eu >= 0 ? eu : (eb | NOX_BLD);
    struct link_order o;
    order_fill(&o, LINK_HIT, 0, 0);
    o.what = (nox_u8)code;
    o.kind = (nox_u8)(eu >= 0 ? u_kind[eu] : b_kind[eb]);
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u)) link_mask_add(o.mask, (nox_u8)u);
    order_give(&o);
    effect(SFX_ORDER, 255);
}

static void order_stop(void)
{
    int u;
    struct link_order o;
    order_fill(&o, LINK_STOP, 0, 0);
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u)) link_mask_add(o.mask, (nox_u8)u);
    order_give(&o);
}

static void place_at(int x, int y)
{
    int arg = 0, r = place_check(placing, x, y, &arg);
    struct link_order o;
    if (r == RS_NONE) {
        order_fill(&o, LINK_BUILD, x, y);
        o.kind = (nox_u8)placing;
        if (order_give(&o)) {
            msg_plain(W_STARTED);
            placing = -1;
            effect(SFX_PLACE, 255);
            return;
        }
    } else {
        msg_add(reason_text(r, arg));                   /* said at the click too: a second house that cannot be paid says why */
    }
    effect(SFX_NO, 255);                                /* the red line at the bottom says why, as long as the pointer is there */
}

/* the Deep Hammer's lines: 8 tiles north, east, south or west from one of our finished shafts, as the core counts them */
static int hammer_in_line(int x, int y)
{
    int b, w, h, lo;
    for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS; b++) {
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

/* a shot the core will take, by the rules of the aim (aim_reason, fire_word): the same as nox_fire refuses or takes */
static int fire_ok(int b, int x, int y)
{
    int k = b_kind[b];
    if (aim_reason(b) != RS_NONE) return 0;
    if (k == NOX_B_GLASS && NOX_DARK(y)) return 0;
    if (k == NOX_B_HAMMER && !hammer_in_line(x, y)) return 0;
    return 1;
}

static void fire_at(int x, int y)
{
    int b = aiming;
    struct link_order o;
    if (fire_ok(b, x, y)) {
        order_fill(&o, LINK_FIRE, x, y);
        o.what = (nox_u8)b;
        o.kind = (nox_u8)b_kind[b];
        if (order_give(&o)) {
            aiming = -1;
            return;
        }
    }
    if (b_kind[b] == NOX_B_HAMMER && b_chg[b] >= HAND_HAMMER_CHG && !hammer_in_line(x, y)) {
        msg_plain(W_R_NO_LINE);                  /* the hammer stays aimed: the lines show where it reaches */
    } else {
        aiming = -1;
        msg_plain(fire_word(b, y));
    }
    effect(SFX_NO, 255);
}

/* ---- choosing ---- */
static void visible_tiles(int *x0, int *y0, int *x1, int *y1)
{
    *x0 = cam_x / TILE;
    *y0 = cam_y / TILE;
    *x1 = (cam_x + MAP_WW - 1) / TILE;
    *y1 = (cam_y + MAP_HH - 1) / TILE;
}

static void choose_on_screen(int kind)
{
    int u, x0, y0, x1, y1;
    visible_tiles(&x0, &y0, &x1, &y1);
    clear_sel();
    for (u = 0; u < NOX_UNITS; u++) {
        if (own_u(u) && u_kind[u] == kind && u_mode[u] != NOX_UNDER && u_x[u] >= x0 && u_x[u] <= x1 && u_y[u] >= y0 && u_y[u] <= y1) sel[u] = 1;
    }
    sel_bld = -1;
}

static void box_choose(int sx0, int sy0, int sx1, int sy1, int add)
{
    int u, ax, ay, bx, by, lo_x, lo_y, hi_x, hi_y, found = 0;
    tile_clamp(sx0, sy0, &ax, &ay);
    tile_clamp(sx1, sy1, &bx, &by);
    lo_x = ax < bx ? ax : bx;
    hi_x = ax < bx ? bx : ax;
    lo_y = ay < by ? ay : by;
    hi_y = ay < by ? by : ay;
    for (u = 0; u < NOX_UNITS; u++) {
        if (own_u(u) && !is_auto(u) && u_mode[u] != NOX_UNDER && u_x[u] >= lo_x && u_x[u] <= hi_x && u_y[u] >= lo_y && u_y[u] <= hi_y) {   /* motes and haulers run themselves */
            if (!found && !add) clear_sel();
            sel[u] = 1;
            found = 1;
        }
    }
    if (found) sel_bld = -1;
    else if (!add) clear_sel();
    if (found) effect(SFX_CHOOSE, 255);
}

/* a unit number that is not ours any more, or that a new unit takes: no selection and no recall group keeps it */
static void forget_unit(int u)
{
    int d;
    sel[u] = 0;
    for (d = 0; d < 10; d++) group[d][u] = 0;
}

static void make_group(int d)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) group[d][u] = (u8)(sel[u] && own_u(u));
    msg_number(W_GROUP_SET, d);
    effect(SFX_CHOOSE, 255);
}

static void recall_group(int d)
{
    int u, first = -1;
    for (u = 0; u < NOX_UNITS; u++) if (group[d][u] && own_u(u) && first < 0) first = u;
    if (first < 0) return;
    clear_sel();
    for (u = 0; u < NOX_UNITS; u++) if (group[d][u] && own_u(u)) sel[u] = 1;
    sel_bld = -1;
    if (group_n == d && plat_ms() - group_ms < (u32)HAND_GROUP_MS) view_look(u_x[first], u_y[first]);
    group_n = d;
    group_ms = plat_ms();
    effect(SFX_CHOOSE, 255);
}

static void map_left(int tx, int ty, int shift, int dbl)
{
    int u, b, eu, eb;
    if (placing >= 0) { place_at(tx, ty); return; }
    if (aiming >= 0) { fire_at(tx, ty); return; }
    u = unit_at(tx, ty, 0);
    if (u >= 0) {
        if (dbl) { choose_on_screen(u_kind[u]); return; }
        if (shift) sel[u] = !sel[u];
        else { clear_sel(); sel[u] = 1; }
        sel_bld = -1;
        effect(SFX_CHOOSE, 255);
        return;
    }
    b = bld_at(tx, ty, 0);
    if (b >= 0) {
        if (shaft_go(b)) return;
        clear_sel();
        sel_bld = b;
        effect(SFX_CHOOSE, 255);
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
        struct link_order o;
        order_fill(&o, LINK_FIELD, tx, ty);
        o.what = (nox_u8)sel_bld;
        o.kind = (nox_u8)b_kind[sel_bld];
        if (order_give(&o)) {
            field_x[sel_bld] = tx;
            field_y[sel_bld] = ty;
            msg_plain(W_FIELD_SET);
        }
        return;
    }
    sel_bld = -1;
}

/* right button: cancels a placing or an aim; orders the chosen units; otherwise lets go of the choice */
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

static void item_click(const Item *it)
{
    if (it->reason != RS_NONE) {
        msg_add(reason_text(it->reason, it->arg));
        effect(SFX_NO, 255);
        return;
    }
    if (it->act == ACT_PLACE) {
        placing = placing == it->kind ? -1 : it->kind;
        aiming = -1;
        effect(SFX_CHOOSE, 255);
    } else if (it->act == ACT_AIM) {
        aiming = it->bld;
        effect(SFX_CHOOSE, 255);
    } else {
        struct link_order o;
        order_fill(&o, LINK_MAKE, 0, 0);
        o.what = (nox_u8)it->bld;
        o.kind = (nox_u8)b_kind[it->bld];
        o.made = (nox_u8)it->kind;
        if (order_give(&o)) {
            msg_name(W_QUEUED, NAME_UNIT(it->kind));
            effect(SFX_READY, 255);
        }
    }
}

/* ---- speed, pause, the words of a mission ---- */
static void order_speed(void)
{
    struct link_order o;
    if (!speed) return;
    order_fill(&o, LINK_SPEED, 0, 0);
    o.what = (nox_u8)speed;
    order_give(&o);
}

static void pause_toggle(void)
{
    struct link_order o;
    if (speed) {
        paused_speed = speed;
        speed = 0;
    } else {
        speed = paused_speed ? paused_speed : 1;
        paused_speed = 0;
    }
    order_fill(&o, LINK_PAUSE, 0, 0);
    o.what = speed ? 0 : 1;
    order_give(&o);
}

static void speed_up(void)
{
    if (speed == 0) { pause_toggle(); return; }
    if (speed < hand_speed_top) speed *= 2;
    order_speed();
    msg_number(W_SPEED, speed);
}

static void speed_down(void)
{
    if (speed > 1) speed /= 2;
    order_speed();
    if (speed) msg_number(W_SPEED, speed);
}

static void say_start(void)
{
    if (!say_text[0]) return;
    say_on = 1;
    say_t0 = nox_ticks();
}

void hand_say(const char *utf8)
{
    if (!utf8) return;
    cut_copy(say_text, utf8, HAND_SAY_MAX);
    say_on = 1;
    say_t0 = nox_ticks();
}

/* the words on the map now, for a save: copied into utf8 (n bytes at most); their length, 0 when there are none */
int hand_say_get(char *utf8, int n)
{
    int k = (int)strlen(say_text);
    if (n <= 0) return 0;
    if (k > n - 1) k = n - 1;
    memcpy(utf8, say_text, (size_t)k);
    utf8[k] = 0;
    return k;
}

/* the words on the map as a save had them; "" takes them away */
void hand_say_set(const char *utf8)
{
    if (!utf8 || !utf8[0]) {
        say_on = 0;
        say_text[0] = 0;
        return;
    }
    hand_say(utf8);
}

/* 1 when the row (ll bytes) and the word w (wl bytes), with a space between, fit in HAND_SAY_PX dots as txt_w measures them */
static int row_fits(const char *row, int ll, const char *w, int wl)
{
    char t[96];
    if (ll + 1 + wl >= (int)sizeof t) return 0;
    memcpy(t, row, (size_t)ll);
    t[ll] = ' ';
    memcpy(t + ll + 1, w, (size_t)wl);
    t[ll + 1 + wl] = 0;
    return txt_w(t) <= HAND_SAY_PX;
}

/* the words in rows of at most HAND_SAY_PX dots: '|' ends a row, a word never breaks; at most HAND_SAY_LINES */
static int say_wrap(char out[HAND_SAY_LINES][96])
{
    const char *s = say_text;
    char word_buf[80];
    int n = 0, ll = 0, wl;
    while (*s && n < HAND_SAY_LINES) {
        wl = 0;
        while (*s && *s != ' ' && *s != '|' && wl < 70) word_buf[wl++] = *s++;
        if (wl) {
            if (ll && (!row_fits(out[n], ll, word_buf, wl) || ll + wl > 88)) {
                out[n][ll] = 0;
                n++;
                ll = 0;
                if (n >= HAND_SAY_LINES) break;
            }
            if (ll) out[n][ll++] = ' ';
            memcpy(out[n] + ll, word_buf, (size_t)wl);
            ll += wl;
        }
        if (*s == '|') {
            out[n][ll] = 0;
            n++;
            ll = 0;
        }
        if (*s) s++;
    }
    if (ll && n < HAND_SAY_LINES) {
        out[n][ll] = 0;
        n++;
    }
    return n;
}

/* ---- the strip: sand, helium, power, the clock ---- */
static int label(int x, int y, int w, u8 lc, long n, u8 nc)
{
    x = txt(x, y, word(w), lc);
    x = txt(x, y, " ", lc);
    return num(x, y, n, nc);
}

static void strip(void)
{
    int used = g_used[me], made = g_made[me], rem, x;
    char t[40];
    box(0, 0, SCR_W, MAP_Y, PN_BACK);
    label(2, 0, W_SAND, COL(P_AMBER2), shown_sand(), COL(P_WHITE));          /* bright on the team's dark ramp: readable on every side */
    label(72, 0, W_HELIUM, COL(P_HELIUM1), shown_he4() / 4, COL(P_WHITE));
    x = txt(140, 0, word(W_POWER), used > made ? COL(P_RED0) : COL(P_GREEN1));
    x = txt(x, 0, " ", COL(P_GREEN1));
    x = num(x, 0, made, COL(P_WHITE));
    x = txt(x, 0, "/", COL(P_WHITE));
    num(x, 0, used, used > made ? COL(P_RED1) : COL(P_WHITE));
    if (g_mission && g_limit) {
        rem = (int)g_limit - (int)(nox_ticks() / 10);
        if (rem < 0) rem = 0;
        sprintf(t, "%s %d:%02d", word(hold_on ? W_TIME_HOLD : W_TIME_LEFT), rem / 60, rem % 60);
        x = txt_w(t);
        txt(SCR_W - 2 - x, 0, t, rem <= 60 ? COL(P_RED1) : COL(P_WHITE));   /* the last minute is red */
    }
}

/* the panel's colours 176..207: the side's team colours, dark to light */
static void panel_look(void)
{
    const u8 *p = pak("palette", 0);
    u8 ramp[96];
    int k, c, dark = C_TEAM + 4 * (int)g_side[me], light = dark + 3;
    if (!p) return;
    for (k = 0; k < 32; k++) {
        for (c = 0; c < 3; c++) ramp[3 * k + c] = (u8)((p[3 * dark + c] * (31 - k) + p[3 * light + c] * k) / 31);
    }
    plat_palette(ramp, PN_BACK, 32);
}

/* words in the panel, wrapped to 74 dots, three lines at most */
static void panel_lines(int y, const char *s, u8 colour)
{
    char line[160], cand[160], w[64];
    int n = 0, k;
    const char *p = s;
    line[0] = 0;
    while (*p && n < 3) {
        k = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && k < 60) w[k++] = *p++;
        w[k] = 0;
        if (!k) break;
        if (line[0]) sprintf(cand, "%s %s", line, w);
        else sprintf(cand, "%s", w);
        if (line[0] && txt_w(cand) > 74) {
            txt(244, y + 9 * n, line, colour);
            n++;
            sprintf(line, "%s", w);
        } else {
            sprintf(line, "%s", cand);
        }
    }
    if (line[0] && n < 3) txt(244, y + 9 * n, line, colour);
}

/* ---- the chosen thing: picture, name, health, what it makes ---- */
/* the x of a name in the panel: 244, or further left when the name would run past the screen's right edge (Burning Glass in English) */
static int name_x(const char *s)
{
    int w = txt_w(s);
    return 244 + w > SCR_W - 1 ? SCR_W - 1 - w : 244;
}

static void bar(int x, int y, int w, int h, int n, int of, u8 colour)
{
    int f = of > 0 ? n * w / of : 0;
    if (f > w) f = w;
    if (f < 0) f = 0;
    box(x, y, w, h, PN_BAR);
    if (f) box(x, y, f, h, colour);
}

static void chosen_block(void)
{
    int u, n = 0, first = -1, cnt[NOX_NUNITS], k, j, b, total, y, pk = -1;
    char t[40];
    for (j = 0; j < NOX_NUNITS; j++) cnt[j] = 0;
    for (u = 0; u < NOX_UNITS; u++) {
        if (sel[u] && own_u(u)) {
            n++;
            if (first < 0) first = u;
            cnt[u_kind[u]]++;
        }
    }
    if (n == 1) {
        k = u_kind[first];
        txt(244, 77, NAME_UNIT(k), COL(P_WHITE));
        view_icon(0, k, 244, 86, 24, 24, 0);
        label(270, 86, W_HP, COL(P_WHITE), u_hp[first], COL(P_WHITE));
        bar(270, 95, 46, 3, u_hp[first], nox_u_hp[k], COL(P_GREEN1));
        if (k == NOX_U_RIDER) {                    /* the rider's button: a mine under it (the key M does the same) */
            box(HAND_BTN_X, HAND_BTN_Y, HAND_BTN_W, 10, COL(P_CYAN0));
            txt(HAND_BTN_X + 1, HAND_BTN_Y + 1, word(W_LAY_MINE), COL(P_WHITE));
        } else {
            label(270, 102, W_KILLS, COL(P_WHITE), u_kills[first], COL(P_WHITE));
        }
    } else if (n > 1) {
        sprintf(t, word(W_CHOSEN), n);
        txt(244, 77, t, COL(P_WHITE));
        y = 86;
        for (j = 0; j < NOX_NUNITS && y <= 104; j++) {
            if (!cnt[j]) continue;
            txt(244, y, NAME_UNIT(j), COL(P_WHITE));
            num(244 + txt_w(NAME_UNIT(j)) + 6, y, cnt[j], COL(P_WHITE));
            y += 9;
        }
    } else if (sel_bld >= 0 && own_b(sel_bld)) {
        b = sel_bld;
        k = b_kind[b];
        txt(name_x(NAME_BLD(k)), 77, NAME_BLD(k), COL(P_WHITE));
        view_icon(1, k, 244, 86, 24, 24, 0);
        label(270, 86, W_HP, COL(P_WHITE), b_hp[b], COL(P_WHITE));
        bar(270, 95, 46, 3, b_hp[b], nox_b_hp[k], COL(P_GREEN1));
        if (b_left[b]) {
            total = (nox_b_seconds[k] * 5) >> 1;
            txt(270, 102, word(W_BUILDING), COL(P_WHITE));
            bar(244, 111, 72, 3, total - b_left[b], total, COL(P_CYAN2));
        } else if (b_qn[b] || wait_queue(b, &pk)) {
            total = (nox_u_seconds[b_qn[b] ? b_qk[b] : pk] * 5) >> 1;
            txt(270, 102, word(W_MAKING), COL(P_WHITE));
            bar(244, 111, 72, 3, b_qn[b] ? total - b_ql[b] : 0, total, COL(P_CYAN2));
        } else {
            txt(270, 102, word(W_READY), COL(P_WHITE));
        }
    } else if (hover_item >= 0 && hover_item < n_items) {
        const Item *it = &items[hover_item];          /* the name of what the pointer is on, in the panel's head; why it cannot be done under it */
        const char *name;
        name = it->act == ACT_MAKE ? NAME_UNIT(it->kind) : NAME_BLD(it->kind);
        txt(name_x(name), 77, name, it->reason != RS_NONE ? COL(P_RED1) : COL(P_WHITE));
        if (it->reason != RS_NONE) {
            panel_lines(86, reason_text(it->reason, it->arg), COL(P_WHITE));
        } else {
            if (speed) sprintf(t, word(W_SPEED), speed);
            else sprintf(t, "%s", word(W_PAUSED));
            txt(244, 86, t, COL(P_WHITE));
        }
    } else {
        txt(244, 77, word(W_BUILD), COL(P_WHITE));
        if (speed) sprintf(t, word(W_SPEED), speed);
        else sprintf(t, "%s", word(W_PAUSED));
        txt(244, 86, t, COL(P_WHITE));
    }
}

/* ---- the list: pictures two beside each other, price below; the name on top of each cell ---- */
static void list_draw(void)
{
    int idx, row, col, x, y, sand, he, isb;
    const Item *it;
    const char *name;
    for (idx = list_top * 2; idx < n_items && idx < (list_top + HAND_ROWS) * 2; idx++) {
        it = &items[idx];
        row = idx / 2 - list_top;
        col = idx % 2;
        x = HAND_CELL0 + HAND_COLW * col;
        y = HAND_LIST_Y + HAND_ROW * row;
        isb = it->act != ACT_MAKE;
        if (idx == hover_item) frame(x - 1, y - 1, HAND_CELL + 2, HAND_ROW - 1, COL(P_WHITE));
        if (it->act == ACT_PLACE && it->kind == placing) frame(x - 1, y - 1, HAND_CELL + 2, HAND_ROW - 1, COL(P_GREEN1));
        view_icon(isb, it->kind, x + 7, y + HAND_ICON_Y, 24, 24, it->reason != RS_NONE);
        name = cell_name(isb, it->kind);                 /* every cell has a name: the full one, or the short one when it is too wide */
        txt(x + (HAND_CELL - txt_w(name)) / 2 - 1, y + HAND_NAME_Y, name, COL(P_WHITE));
        if (it->act == ACT_AIM) continue;
        sand = it->act == ACT_MAKE ? nox_u_sand[it->kind] : nox_b_sand[it->kind];
        he = it->act == ACT_MAKE ? nox_u_helium[it->kind] : nox_b_helium[it->kind];
        box(x - 1, y + HAND_PRICE_Y, HAND_COLW - 1, 9, COL(P_BLACK));   /* the bar holds both prices: 3 + 3 digits fit a column's 39 dots */
        x = num(x + 1, y + HAND_PRICE_Y + 1, sand, it->reason != RS_NONE ? COL(P_WHITE) : COL(P_AMBER2));
        if (he) num(x + 2, y + HAND_PRICE_Y + 1, he, it->reason != RS_NONE ? COL(P_WHITE) : COL(P_HELIUM1));
    }
}

/* ---- the hints: what the pointer is on, what the chosen units can do with it ---- */
static int remnant_sel(void)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u) && nox_u_side[u_kind[u]] == NOX_SIDE_REMNANT) return 1;
    return 0;
}
static int boulder_sel(void)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u) && (u_kind[u] == NOX_U_TROOPER || u_kind[u] == NOX_U_OX)) return 1;
    return 0;
}
static int rider_sel(void)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) if (orderable(u) && u_kind[u] == NOX_U_RIDER) return 1;
    return 0;
}
/* one of our finished shafts or mineheads under the pointer, or -1 */
static int shaft_under(void)
{
    int tx, ty, b;
    if (!tile_at(in.x, in.y, &tx, &ty)) return -1;
    b = bld_at(tx, ty, 0);
    return b >= 0 && is_shaft(b) ? b : -1;
}

/* ---- the hint line over the bottom of the map ---- */
static void hint_band(void)
{
    const char *s = 0;
    int red = 0, tx, ty, arg = 0, r, on_map = tile_at(in.x, in.y, &tx, &ty);
    if (hints_off) return;
    if (in.y < MAP_Y && in.x >= HAND_POWER_X0 && in.x < HAND_POWER_X1) {
        static char power_line[48];                     /* the top bar's power, named in full */
        sprintf(power_line, word(W_POWER_MADE), g_made[me], g_used[me]);
        s = power_line;
        red = g_used[me] > g_made[me];
    } else if (hover_item >= 0) {
        s = item_text(&items[hover_item]);
        red = items[hover_item].reason != RS_NONE;
    } else if (placing >= 0) {
        if (tile_at(in.x, in.y, &tx, &ty)) {
            r = place_check(placing, tx, ty, &arg);
            if (r != RS_NONE) { s = reason_text(r, arg); red = 1; }
            else s = word(W_HINT_PLACE);
        } else {
            s = word(W_HINT_PLACE);
        }
    } else if (aiming >= 0) {
        s = word(W_HINT_AIM);
    } else if (sel_bld >= 0 && own_b(sel_bld) && is_host(sel_bld) && !b_left[sel_bld] && field_x[sel_bld] < 0) {
        s = word(W_HINT_FIELD);                         /* only when it stands and no field is set yet */
    } else if (n_orderable() && shaft_under() >= 0 && remnant_sel()) {
        s = word(W_HINT_SHAFT);
    } else if (n_orderable() && on_map && boulder_at(tx, ty) && boulder_sel()) {
        s = word(W_HINT_BOULDER);
    } else if (rider_sel()) {
        s = word(W_HINT_MINE);
    } else if (n_orderable()) {
        s = attack_on ? word(W_ATTACK_MODE) : word(W_HINT_ORDERS);
    } else if (speed == 0) {
        s = word(W_PAUSED);
    } else if (g_used[me] > g_made[me]) {
        s = word(W_POWER_SHORT);
        red = 1;
    } else if (say_text[0] && !say_on) {
        s = word(W_SAY_AGAIN);
    }
    if (s) {
        box(0, HAND_BAND_Y, MAP_WW, 8, 0);
        txt(2, HAND_BAND_Y, s, red ? COL(P_RED1) : COL(P_WHITE));
    }
}

/* ---- tips: in a first free war, one line at a time over the bottom of the map. Each tip is shown once a war, at least 20 s
 * after the last one began, never while an alarm line is up, and only while its fact holds. The menu's Advice switches all off. ---- */
enum { TIP_GOAL, TIP_COLLECT, TIP_FIELD, TIP_POWER, TIP_FIGHT, TIP_SAND, TIP_DARK, TIP_SCOUT, TIP_N };
static int advice_wanted;
void hand_advice(int on) { advice_wanted = on; }

/* the host of a side: the building that gathers sand into it (a hive or a refinery); 0 for the Remnant, whose borers dig */
static int host_kind(void) { return g_side[me] == NOX_SIDE_QUORUM ? NOX_B_HIVE : g_side[me] == NOX_SIDE_MANDATE ? NOX_B_REFINERY : -1; }

/* one of our units of a role (NOX_ROLE_*) is alive */
static int own_role(int role)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) if (own_u(u) && nox_u_role[u_kind[u]] == role) return 1;
    return 0;
}

static int field_set(void)
{
    int b, host = host_kind();
    if (host < 0) return borer_sent;
    for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS; b++) {
        if (own_b(b) && b_kind[b] == host && field_x[b] >= 0) return 1;
    }
    return 0;
}

/* dark sand with something in it, within the collectors' reach of the host's field (or of the host, when no field is set) */
static int dark_near_field(void)
{
    int b, host = host_kind(), x, y, tx, ty;
    for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS; b++) {
        if (!own_b(b) || b_kind[b] != host || b_left[b]) continue;
        x = field_x[b] >= 0 ? field_x[b] : b_x[b];
        y = field_x[b] >= 0 ? field_y[b] : b_y[b];
        for (ty = y - HAND_DARK_R; ty <= y + HAND_DARK_R; ty++) {
            for (tx = x - HAND_DARK_R; tx <= x + HAND_DARK_R; tx++) {
                if (tx < 0 || ty < 0 || tx >= NOX_W || ty >= NOX_W) continue;
                if ((m_ground[NOX_TILE(tx, ty)] & 7) == NOX_G_DARK && m_amt[NOX_TILE(tx, ty)]) return 1;
            }
        }
        return 0;                       /* the first host that stands is the one that counts */
    }
    return 0;
}

/* a host of ours stands and makes helium out of dark sand (the Quorum's hive, the Mandate's refinery) */
static int host_stands(void)
{
    int b, host = host_kind();
    for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS; b++) if (own_b(b) && b_kind[b] == host && !b_left[b]) return 1;
    return 0;
}

/* the words of a tip, for our side */
static const char *tip_text(int k)
{
    int side = g_side[me];
    switch (k) {
    case TIP_GOAL: return word(W_TIP_GOAL);
    case TIP_COLLECT: return word(side == NOX_SIDE_QUORUM ? W_TIP_COL_Q : side == NOX_SIDE_MANDATE ? W_TIP_COL_M : W_TIP_COL_R);
    case TIP_FIELD: return word(side == NOX_SIDE_QUORUM ? W_TIP_FIELD_Q : side == NOX_SIDE_MANDATE ? W_TIP_FIELD_M : W_TIP_FIELD_R);
    case TIP_POWER: return word(W_ADV_POWER);
    case TIP_FIGHT: return word(side == NOX_SIDE_QUORUM ? W_TIP_FIGHT_Q : side == NOX_SIDE_MANDATE ? W_TIP_FIGHT_M : W_TIP_FIGHT_R);
    case TIP_SAND: return word(W_TIP_SAND);
    case TIP_DARK: return word(W_TIP_DARK);
    default: return word(W_TIP_SCOUT);
    }
}

/* the fact of a tip holds now. The timed ones (goal, collector, fighter, scout) are judged once, at their time; the rest wait
 * until their fact holds, so they can come later in the war */
static int tip_fact(int k)
{
    switch (k) {
    case TIP_GOAL: return 1;
    case TIP_COLLECT: return !own_role(NOX_ROLE_COLLECTOR);
    case TIP_FIELD: return own_role(NOX_ROLE_COLLECTOR) && !field_set();
    case TIP_POWER: return g_made[me] > 0 && g_used[me] + 4 >= g_made[me];
    case TIP_FIGHT: return !own_role(NOX_ROLE_FAST) && !own_role(NOX_ROLE_HEAVY) && !own_role(NOX_ROLE_LONG);
    case TIP_SAND: return g_sand[me] > HAND_SAND_TIP && (nox_u16)(nox_ticks() - sand_idle_t) >= HAND_SAND_IDLE;
    case TIP_DARK: return host_stands() && host_kind() >= 0 && !dark_near_field();
    default: return !enemy_seen;
    }
}

/* the tick a tip's time is, from the war's start; the persistent tips have none */
static nox_u16 tip_due(int k)
{
    switch (k) {
    case TIP_GOAL: return HAND_TIP_GOAL;
    case TIP_COLLECT: return HAND_TIP_COLLECT;
    case TIP_FIGHT: return HAND_TIP_FIGHT;
    case TIP_SCOUT: return HAND_TIP_SCOUT;
    default: return 0;
    }
}

static int tip_timed(int k) { return tip_due(k) != 0; }



static void tip_tick(void)
{
    nox_u16 now = nox_ticks(), el = (nox_u16)(now - war_t0);
    int k;
    if (tip_now >= 0 && (nox_u16)(now - tip_t0) >= HAND_TIP_TICKS) tip_now = -1;
    if (!advice_wanted || hints_off || tip_now >= 0 || el < HAND_TIP_GOAL) return;     /* the goal's 5 s come first */
    if ((nox_u16)(now - attack_t) < HAND_MSG_TICKS) return;             /* an alarm line is up: no tip over it */
    if (tip_has_last && (nox_u16)(now - tip_last) < HAND_TIP_GAP) return;
    for (k = 0; k < TIP_N; k++) {
        int fact;
        if (tip_done[k] || el < tip_due(k)) continue;
        fact = tip_fact(k);
        if (!fact && tip_timed(k)) { tip_done[k] = 1; continue; }     /* its time has come and its fact does not hold: not needed */
        if (!fact) continue;
        tip_done[k] = 1;
        tip_now = k;
        tip_t0 = now;
        tip_last = now;
        tip_has_last = 1;
        return;
    }
}

static void advice_band(void)
{
    if (!advice_wanted || tip_now < 0) return;
    box(0, HAND_ADVICE_Y, MAP_WW, 9, COL(P_BLACK));
    txt(0, HAND_ADVICE_Y + 1, tip_text(tip_now), COL(P_AMBER2));     /* from the map's edge: 40 letters are 239 dots, inside the map */
}

/* ---- what a thing is for: a line over the hint line, for the cell the pointer rests on or the building chosen to place ---- */
static void what_band(void)
{
    const char *s = 0;
    if (hints_off) return;
    if (hover_item >= 0) {
        const Item *it = &items[hover_item];
        s = word(it->act == ACT_MAKE ? W_WHAT_U0 + it->kind : W_WHAT_B0 + it->kind);
    } else if (placing >= 0 && placing < NOX_NBLDS) {
        s = word(W_WHAT_B0 + placing);
    }
    if (s) {
        box(0, HAND_ADVICE_Y, MAP_WW, 9, COL(P_BLACK));
        txt(2, HAND_ADVICE_Y + 1, s, COL(P_WHITE));
    }
}

/* ---- the map: what is drawn over it ---- */
/* a tile's centre, drawn as a 2 x 2 dot mark when it is on the map window */
static void tile_mark(int tx, int ty, u8 c)
{
    int i, j, x = dot_x(tx) + TILE / 2 - 1, y = dot_y(ty) + TILE / 2 - 1;
    for (j = 0; j < 2; j++) {
        for (i = 0; i < 2; i++) {
            if (x + i >= MAP_X && x + i < MAP_X + MAP_WW && y + j >= MAP_Y && y + j < MAP_Y + MAP_HH) px(x + i, y + j, c);
        }
    }
}
/* the Deep Hammer's reach from each of our finished shafts: 8 tiles north, east, south and west of it */
static void hammer_lines(void)
{
    int b, k, w, h, t;
    for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS; b++) {
        if (b_kind[b] == NOX_NONE || !is_shaft(b)) continue;
        k = b_kind[b], w = nox_b_w[k], h = nox_b_h[k];
        for (t = 1; t <= 8; t++) {
            tile_mark(b_x[b] + w / 2, b_y[b] - t, COL(P_CYAN2));
            tile_mark(b_x[b] + w / 2, b_y[b] + h - 1 + t, COL(P_CYAN2));
            tile_mark(b_x[b] - t, b_y[b] + h / 2, COL(P_CYAN2));
            tile_mark(b_x[b] + w - 1 + t, b_y[b] + h / 2, COL(P_CYAN2));
        }
    }
}
static void overlay(void)
{
    int tx, ty, arg = 0, w, h, k, c, ok = 0;
    u8 colour;
    if (sel_bld >= 0 && own_b(sel_bld)) {
        k = b_kind[sel_bld];
        frame(dot_x(b_x[sel_bld]), dot_y(b_y[sel_bld]), nox_b_w[k] * TILE, nox_b_h[k] * TILE, COL(P_WHITE));
        if (is_host(sel_bld) && field_x[sel_bld] >= 0) {
            c = COL(P_CYAN2);
            tx = dot_x(field_x[sel_bld]) + TILE / 2;
            ty = dot_y(field_y[sel_bld]) + TILE / 2;
            box(tx - 4, ty, 9, 1, c);
            box(tx, ty - 4, 1, 9, c);
        }
    }
    if (drag_on) {
        int x0 = drag_x0 < drag_x1 ? drag_x0 : drag_x1, x1 = drag_x0 < drag_x1 ? drag_x1 : drag_x0;
        int y0 = drag_y0 < drag_y1 ? drag_y0 : drag_y1, y1 = drag_y0 < drag_y1 ? drag_y1 : drag_y0;
        frame(x0, y0, x1 - x0 + 1, y1 - y0 + 1, COL(P_CYAN2));
    }
    if (aiming >= 0 && aiming < NOX_BLDS && b_kind[aiming] == NOX_B_HAMMER) hammer_lines();
    if (placing >= 0 && tile_at(in.x, in.y, &tx, &ty)) {
        k = placing;
        w = nox_b_w[k];
        h = nox_b_h[k];
        ok = place_check(k, tx, ty, &arg) == RS_NONE;
        colour = ok ? COL(P_GREEN1) : COL(P_RED1);
        frame(dot_x(tx), dot_y(ty), w * TILE, h * TILE, colour);
        frame(dot_x(tx) + 1, dot_y(ty) + 1, w * TILE - 2, h * TILE - 2, colour);
    }
}

/* ---- the goal line on the top of the map, messages over the map, and the words of a mission ---- */
static const char *goal_text;            /* the goal of the mission in our language; 0 in a free war */
void hand_goal(const char *utf8) { goal_text = utf8; }

/* the goal line and the messages are not over the map's top rows for ever: the goal line goes after 6 s, and comes back when the
 * pointer moves or T is pressed */
static int goal_shown(void)
{
    return goal_text && (nox_u16)(nox_ticks() - lines_t) < HAND_LINES_TICKS;
}

static void goal_line(void)
{
    if (!goal_shown()) return;
    box(0, MAP_Y, MAP_WW, 9, 0);
    txt(2, MAP_Y + 1, goal_text, COL(P_WHITE));
}

static void messages(void)
{
    int i, y = MAP_Y + 2 + (goal_shown() ? 9 : 0), w;
    for (i = 0; i < msg_n; i++) {
        if ((nox_u16)(nox_ticks() - msg_t[i]) >= HAND_MSG_TICKS) continue;
        w = txt_w(msg_text[i]);
        box(0, y - 1, w + 4, 9, 0);
        txt(2, y, msg_text[i], COL(P_WHITE));
        y += 9;
    }
}

static void say_draw(void)
{
    char lines[HAND_SAY_LINES][96];
    int n, i, w = 0, h, x, y, lw;
    u8 frame_colour = (u8)(C_TEAM + 4 * (int)g_side[me] + 2);
    if (!say_on) return;
    n = say_wrap(lines);
    for (i = 0; i < n; i++) {
        lw = txt_w(lines[i]);
        if (lw > w) w = lw;
    }
    lw = txt_w(word(W_SAY_GO));
    if (lw > w) w = lw;
    w += 14;
    if (w > MAP_WW - 4) w = MAP_WW - 4;
    h = n * 9 + 24;
    x = (MAP_WW - w) / 2;
    y = MAP_Y + (MAP_HH - h) / 2;
    box(x, y, w, h, PN_BACK);
    frame(x, y, w, h, frame_colour);
    for (i = 0; i < n; i++) txt(x + 7, y + 7 + 9 * i, lines[i], COL(P_WHITE));
    txt(x + 7, y + 9 * n + 14, word(W_SAY_GO), COL(P_CYAN2));
}

/* ---- the pointer: arrow, sight, place, forbidden, drawn dot for dot ---- */
static const char *const ARROW[12] = {
    "x...........", "xx..........", "xwx.........", "xwwx........", "xwwwx.......", "xwwwwx......",
    "xwwwwwx.....", "xwwwwwwx....", "xwwwwwwwx...", "xwwwwxxxxx..", "xwwxwwx.....", "xwx..xwx....",
};
static const char *const SIGHT[11] = {
    ".....r.....", ".....r.....", ".....r.....", ".....r.....", ".....r.....", "rrrrr.rrrrr",
    ".....r.....", ".....r.....", ".....r.....", ".....r.....", ".....r.....",
};
static const char *const PLACE[9] = {
    "....g....", "....g....", "....g....", "....g....", "ggggggggg", "....g....", "....g....", "....g....", "....g....",
};
static const char *const FORBID[9] = {
    "r.......r", ".r.....r.", "..r...r..", "...r.r...", "....r....", "...r.r...", "..r...r..", ".r.....r.", "r.......r",
};

static void sprite(int x, int y, const char *const *rows, int h, int w)
{
    int r, c;
    char ch;
    u8 colour;
    for (r = 0; r < h; r++) {
        for (c = 0; c < w; c++) {
            ch = rows[r][c];
            if (ch == '.') continue;
            colour = ch == 'x' ? COL(P_BLACK) : ch == 'w' ? COL(P_WHITE) : ch == 'r' ? COL(P_RED1) : ch == 'g' ? COL(P_GREEN1) : COL(P_CYAN2);
            px(x + c, y + r, colour);
        }
    }
}

static void draw_pointer(void)
{
    int tx, ty, arg = 0, ok = 0;
    if (placing >= 0) {
        if (tile_at(in.x, in.y, &tx, &ty)) ok = place_check(placing, tx, ty, &arg) == RS_NONE;
        if (ok) sprite(in.x - 4, in.y - 4, PLACE, 9, 9);
        else sprite(in.x - 4, in.y - 4, FORBID, 9, 9);
    } else if (aiming >= 0) {
        sprite(in.x - 5, in.y - 5, SIGHT, 11, 11);
    } else if (hover_item >= 0 && items[hover_item].reason != RS_NONE) {
        sprite(in.x - 4, in.y - 4, FORBID, 9, 9);
    } else {
        sprite(in.x, in.y, ARROW, 12, 12);
    }
}

/* ---- panel colours, start and the three things the game calls ---- */
int hand_chosen(void)
{
    return placing >= 0 || aiming >= 0 || sel_bld >= 0 || n_sel() > 0;
}

int hand_sel_n(void) { return n_sel(); }
int hand_sel_unit(int u) { return u >= 0 && u < NOX_UNITS && sel[u] && own_u(u); }

int hand_saying(void)
{
    return say_on;
}

void hand_start(void)
{
    int b;
    hints_off = 0;
    memset(waits, 0, sizeof waits);         /* a war begins or is loaded: no order of the one before goes into it */
    hold_on = 0;
    clear_all();
    speed = 1;
    paused_speed = 0;
    want_end = 0;
    list_top = 0;
    attack_on = 0;
    press_on = 0;
    pan_on = 0;
    say_on = 0;
    say_text[0] = 0;
    msg_n = 0;
    alarm_on = 0;
    click_x = -1;
    click_y = -1;
    click_ms = 0;
    group_n = -1;
    group_ms = 0;
    memset(group, 0, sizeof group);
    for (b = 0; b < NOX_BLDS; b++) field_x[b] = field_y[b] = -1;
    sand_idle_t = nox_ticks();
    night_said = 0;
    war_t0 = nox_ticks();
    tip_now = -1;
    for (b = 0; b < TIP_N; b++) tip_done[b] = 0;
    tip_has_last = 0;
    enemy_seen = 0;
    borer_sent = 0;
    lines_t = nox_ticks();
    lines_px = in.x, lines_py = in.y;
    attack_t = (nox_u16)(nox_ticks() - HAND_ALARM_GAP - 1);
    panel_look();
}

static void keys(void)
{
    int i, c, d;
    for (i = 0; i < in.n_hit; i++) {
        c = lower(in.hit[i]);
        if (c == K_ESC) clear_all();
        else if (c == K_SPACE) { if (alarm_on) view_look(alarm_x, alarm_y); }
        else if (c == 'p') pause_toggle();
        else if (c == 't') { lines_t = nox_ticks(); say_start(); }
        else if (c == 'a' && !down(K_CTRL)) attack_on = !attack_on;
        else if (c == 's') order_stop();
        else if (c == 'm') lay_mines();
        else if (c >= '1' && c <= '9') {
            d = c - '0';
            if (down(K_CTRL)) make_group(d);
            else recall_group(d);
        }
        else if (c == '+' || c == '=') speed_up();
        else if (c == '-') speed_down();
        else if (c == K_PGUP) list_top -= HAND_ROWS;             /* the arrows always move the map; the list goes by pages and the wheel */
        else if (c == K_PGDN) list_top += HAND_ROWS;
    }
}

static void scroll(void)
{
    int dx = 0, dy = 0, panel = in.x >= PANEL_X;
    if (down(K_LEFT)) dx--;
    if (down(K_RIGHT)) dx++;
    if (down(K_UP)) dy--;
    if (down(K_DOWN)) dy++;
    if (down('a') && !n_sel()) dx--;
    if (down('d')) dx++;
    if (down('w')) dy--;
    if (down('s') && !n_sel()) dy++;         /* S also stops the chosen units: with units chosen it does not pan too */
    if (!press_on && !panel && in.y >= MAP_Y && in.y < MAP_Y + MAP_HH) {
        if (in.x < HAND_EDGE) dx--;
        else if (in.x >= MAP_WW - HAND_EDGE) dx++;
        if (in.y < MAP_Y + HAND_EDGE) dy--;
        else if (in.y >= MAP_Y + MAP_HH - HAND_EDGE) dy++;
    }
    if (dx || dy) {
        cam_x += dx * HAND_SCROLL;
        cam_y += dy * HAND_SCROLL;
        clamp_cam();
    }
    if (in.middle) {
        if (pan_on) {
            cam_x -= in.x - pan_x;
            cam_y -= in.y - pan_y;
            clamp_cam();
        }
        pan_on = 1;
        pan_x = in.x;
        pan_y = in.y;
    } else {
        pan_on = 0;
    }
}

static void pointer(int eat)
{
    int sx = in.x, sy = in.y, tx, ty, idx, dbl, shift = down(K_SHIFT);
    if (!eat && in.left_hit) {
        if (in_small(sx, sy)) {
            small_tile(sx, sy, &tx, &ty);
            view_look(tx, ty);
        } else if (sx >= PANEL_X) {
            if (sy < MAP_Y) say_start();
            else if (sx >= HAND_BTN_X && sx < HAND_BTN_X + HAND_BTN_W && sy >= HAND_BTN_Y && sy < HAND_BTN_Y + 10 && n_sel() == 1 && rider_sel()) {
                lay_mines();
            } else if (list_arrow(sx, sy)) {
                list_top += list_arrow(sx, sy) == 1 ? -1 : 1;
                list_clamp();
            } else {
                idx = list_index(sx, sy);
                if (idx >= 0) item_click(&items[idx]);
            }
        } else if (tile_at(sx, sy, &tx, &ty)) {
            press_on = 1;
            press_moved = 0;
            press_x = sx;
            press_y = sy;
        }
    }
    if (!eat && in.right_hit) {
        if (in_small(sx, sy)) {
            small_tile(sx, sy, &tx, &ty);
            if (n_orderable()) order_ground(tx, ty);
        } else if (sx >= PANEL_X) {
            placing = -1;
            aiming = -1;
        } else if (tile_at(sx, sy, &tx, &ty)) {
            map_right(tx, ty);
        }
    }
    if (press_on && in.left) {
        if (!press_moved && (HAND_ABS(sx - press_x) > HAND_DRAG || HAND_ABS(sy - press_y) > HAND_DRAG)) press_moved = 1;
        if (press_moved && placing < 0 && aiming < 0) {
            drag_on = 1;
            drag_x0 = press_x;
            drag_y0 = press_y;
            drag_x1 = sx;
            drag_y1 = sy;
        }
    }
    if (in.left_up && press_on) {
        press_on = 0;
        if (drag_on) {
            box_choose(press_x, press_y, sx, sy, shift);
            drag_on = 0;
        } else if (tile_at(sx, sy, &tx, &ty)) {
            dbl = click_x == tx && click_y == ty && plat_ms() - click_ms < (u32)HAND_DOUBLE_MS;
            click_x = tx;
            click_y = ty;
            click_ms = plat_ms();
            map_left(tx, ty, shift, dbl);
        }
    }
    if (in.x != lines_px || in.y != lines_py) {          /* the pointer moved: the goal line comes back */
        lines_t = nox_ticks();
        lines_px = in.x, lines_py = in.y;
    }
    if (!eat && in.wheel && sx >= PANEL_X) {
        list_top -= in.wheel;
        list_clamp();
    }
}

void hand_frame(void)
{
    int eat = 0;
    if (say_on && (in.left_hit || in.right_hit || in.n_hit)) {
        say_on = 0;
        eat = 1;
    }
    if (say_on && (nox_u16)(nox_ticks() - say_t0) >= HAND_SAY_TICKS) say_on = 0;
    if (!eat) keys();
    list_clamp();
    list_build();
    scroll();
    pointer(eat);
    list_build();
    list_clamp();
}

/* a building of ours is making a unit or is being built */
static int making_any(void)
{
    int b;
    for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS; b++) {
        if (b_kind[b] != NOX_NONE && (b_qn[b] || b_left[b])) return 1;
    }
    return 0;
}

/* the quiet hints of a war: the first time the night stands over one of our houses (one line for the war). The tips are tip_tick's. */
static void hints_tick(void)
{
    nox_u16 now = nox_ticks();
    int b, y, k, lo = (1 - (int)me) * NOX_BPS;
    if (making_any() || g_sand[me] <= HAND_SAND_TIP) sand_idle_t = now;
    for (b = lo; b < lo + NOX_BPS && !enemy_seen; b++) {
        if (b_kind[b] != NOX_NONE && s_fog[me][NOX_CELL(b_x[b], b_y[b])] >= 1) enemy_seen = 1;
    }
    if (!night_said) {
        for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS && !night_said; b++) {
            if (b_kind[b] == NOX_NONE) continue;
            k = b_kind[b];
            for (y = b_y[b]; y < b_y[b] + nox_b_h[k]; y++) {
                if (NOX_DARK(y)) {
                    night_said = 1;
                    msg_plain(W_HINT_NIGHT);
                    break;
                }
            }
        }
    }
}

void hand_tick(void)
{
    int i, u, k, a, b, c, t, mine, tx = 0, ty = 0;
    nox_u16 now = nox_ticks();
    for (i = 0; i < g_nev && i < NOX_EVENTS; i++) {
        a = g_ev[i][1];
        b = g_ev[i][2];
        c = g_ev[i][3];
        if (g_ev[i][0] == NOX_EV_BORN) {
            if (own_u(a) && !view_came_up(a)) msg_name(W_MADE, NAME_UNIT(u_kind[a]));   /* up from under is not made */
            if (a < NOX_UNITS && !view_came_up(a)) forget_unit(a);                      /* a new unit: no old choice or group keeps its number */
        } else if (g_ev[i][0] == NOX_EV_DIE) {
            if (a & NOX_BLD) {
                k = a & 0x7F;
                if (k < NOX_NBLDS && nox_b_side[k] == g_side[me]) msg_name(W_LOST, NAME_BLD(k));
            } else if (a < NOX_NUNITS && nox_u_side[a] == g_side[me]) {
                msg_name(W_LOST, NAME_UNIT(a));
            }
        } else if (g_ev[i][0] == NOX_EV_BLD) {
            if (own_b(a) && b_left[a] == 0) msg_name(W_BUILT, NAME_BLD(b_kind[a]));
        } else if (g_ev[i][0] == NOX_EV_SHOT) {
            mine = 0;
            if (b != NOX_NONE) {
                if (b & NOX_BLD) {
                    t = b & 0x7F;
                    if (t < NOX_BLDS && b_kind[t] != NOX_NONE) {
                        mine = NOX_BSLOT(t) == (int)me;
                        tx = b_x[t];
                        ty = b_y[t];
                    }
                } else if (b < NOX_UNITS && u_kind[b] != NOX_NONE) {
                    mine = NOX_USLOT(b) == (int)me;
                    tx = u_x[b];
                    ty = u_y[b];
                }
            }
            if (mine) {
                alarm_on = 1;
                alarm_x = tx;
                alarm_y = ty;
                effect(SFX_ALARM, view_near(tx, ty));
                if ((nox_u16)(now - attack_t) >= HAND_ALARM_GAP) {
                    attack_t = now;
                    shot_line(a, tx, ty);
                }
            }
        } else if (g_ev[i][0] == NOX_EV_BIG) {
            if (a < NOX_NBLDS) {
                if (nox_b_side[a] == g_side[me]) msg_name(W_BIG_MINE, NAME_BLD(a));
                else if (s_fog[me][NOX_CELL(b, c)] >= 1) msg_name(W_BIG_ENEMY, NAME_BLD(a));
            }
        }
    }
    for (u = 0; u < NOX_UNITS; u++) if (!own_u(u)) forget_unit(u);     /* a dead unit's number may go to a new unit: see BORN above */
    if (sel_bld >= 0 && !own_b(sel_bld)) sel_bld = -1;
    if (aiming >= 0 && !own_b(aiming)) aiming = -1;
    hints_tick();
    tip_tick();
}

/* the strip, the panel and the marks on the map: everything but the words, the messages, the hints and the pointer */
static const char *const ARROW_UP[3] = {"..w..", ".www.", "wwwww"};
static const char *const ARROW_DOWN[3] = {"wwwww", ".www.", "..w.."};

/* the list's arrow buttons: drawn only where the list can move that way */
static void list_arrows(void)
{
    int top = (n_items + 1) / 2 - HAND_ROWS;
    if (list_top > 0) sprite(HAND_ARROW_X, HAND_UP_Y, ARROW_UP, 3, 5);
    if (list_top < top) sprite(HAND_ARROW_X, HAND_DOWN_Y, ARROW_DOWN, 3, 5);
}

static void draw_base(void)
{
    list_build();
    hover_item = list_index(in.x, in.y);
    strip();
    box(PANEL_X, MAP_Y, SCR_W - PANEL_X, MAP_HH, PN_BACK);
    box(PANEL_X, MAP_Y, 1, MAP_HH, PN_LINE);
    view_small();
    chosen_block();
    list_draw();
    list_arrows();
    overlay();
    goal_line();
}

void hand_draw(void)
{
    draw_base();
    draw_waits();
    if (hints_off) {
        /* the war is over: the lines over the map (messages, hint band) are cleared, nothing new is written in them */
        int i, y = MAP_Y + 2 + (goal_shown() ? 9 : 0);
        for (i = 0; i < msg_n; i++, y += 9) box(0, y - 1, txt_w(msg_text[i]) + 4, 9, 0);
        box(0, HAND_BAND_Y, MAP_WW, 8, 0);
        say_draw();
        return;
    }
    messages();
    say_draw();
    hint_band();
    advice_band();
    what_band();
    draw_pointer();
}

void hand_draw_clean(void)
{
    draw_base();
}

/* the war is over and the end box is up: nothing stays chosen, placed or aimed, and no hint, what-line or tag is drawn */
void hand_over(void)
{
    int u;
    memset(waits, 0, sizeof waits);
    for (u = 0; u < NOX_UNITS; u++) sel[u] = 0;
    sel_bld = -1, placing = -1, aiming = -1, hover_item = -1;
    hints_off = 1;
}

/* the mission's clock says "hold out" (its rules hold the goal for some time): set when the war begins */
void hand_hold(int on) { hold_on = on; }

/* tests: how many of our orders wait for an answer, how many of them are houses, and whether a message says the word */
int hand_pale(void)
{
    int i, n = 0;
    for (i = 0; i < HAND_WAITS; i++) n += waits[i].used && waits[i].o.code == LINK_BUILD ? 1 : 0;
    return n;
}

int hand_says(const char *word_part)
{
    int i;
    for (i = 0; i < msg_n; i++) if (strstr(msg_text[i], word_part)) return 1;
    return 0;
}
