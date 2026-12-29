/* The war on the Amiga without its operating system (OCS): the war shown and scrolled, the panel drawn beside it, and the rules
   ticked.

   The screen (320 x 256, as panel.h says): the top line (lines 0 to 15), the map's window of 15 x 14 tiles of 16 x 16 dots at
   (0, 16), the message line (lines 240 to 255), and the panel at the right (x 240 to 319, lines 16 to 239). The panel is drawn
   by panel.c and the small map by minimap.c; this file draws the tiles.

   A PAL rule tick is due every five video fields. The clock keeps counting while the picture is drawn. A late picture
   can leave up to three ticks to catch up over subsequent frames. Every tile of the window has a key that says what it shows (its fog,
   its ground, a building's kind and piece, a unit's kind, direction and step, the chosen corners, the placing square); a tile
   is drawn only when its key has changed since it was drawn. A one-tile scroll copies the overlap and keeps its keys.

   Units and buildings are cookie cut by the blitter (D = A and B or not A and C, A the mask). The night is the copper's:
   a band of the night colours, where the rules' night lies on the screen (scr_night, screen.c).

   The caller starts the rules (war_start in setup.c, or a mission), calls war_begin once, then war_frame in a loop.
   Test builds (WAR_TEST, war_check.c) time the ticks and write the told words (amiga/bench/tell.h). */
#include "../../core/nox.h"
#include "../../core/mission.h"
#include "../bench/tell.h"
#include "box.h"
#include "campaign.h"
#include "disk.h"
#include "input.h"
#include "minimap.h"
#include "panel.h"
#include "profile.h"
#include "screen.h"
#include "sfx.h"
#include "text.h"
#include "war.h"
#include "words_ids.h"

#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define DMACONR 0x002
#define PLANES SCR_PLANES
#define LAST_BAND_LINE 211           /* the copper waits are 8 bits: lines past 255 cannot change colour */
#define CATCH_UP 3                   /* how much time a slow draw may leave to catch up */
#define TICK_FRAMES 5                /* 10 ticks a second at 50 pictures */
#define UNIT_STEP 8                  /* pictures between two steps of a unit's walk */
#define CHECK_EVERY 100              /* test builds: a checksum told every 100 ticks */
#define MM_ROWS 8                    /* the small map renews this many rows a picture (64 rows: 8 pictures) */
#define SHOWN_NONE 0xFFFFFFFFUL      /* a key no tile has: the tile is drawn */
#define K_FOG 0x3UL                  /* 0 never seen (black), 1 seen before (darker ground), 2 seen now */
#define K_BLD 0x20UL                 /* a building: its kind in bits 6..10, its piece in bits 11..13 */
#define K_UNIT 0x8000UL              /* a unit: its kind in bits 16..20, direction 21..23, step 24 */
#define K_SEL 0x4000000UL            /* one of ours that is chosen: the corners of the selection */
#define K_PLACE 0x8000000UL          /* a building is being placed and the pointer is on this tile: the square */
#define K_PLACE_OK 0x10000000UL      /* the placing is allowed here (green); without it the square is red */
#define K_FRAME 0x20000000UL         /* a goal frame on this tile (its edges come from the places when drawn) */
#define K_LOSE 0x40000000UL          /* that frame is the red one, of a place to keep */
#define K_ALARM 0x80000000UL         /* the alarm dot on this tile (it blinks with the frames) */
#define K_FX 0x2000000UL             /* an effect (a shot that hit, a blast) on this tile: a flash in its middle */

#ifdef WAR_TEST
#define WAR_TICK amiga_tick          /* timed by the CIA (tell.c) */
#else
#define WAR_TICK nox_tick
#endif

#define BLTCON0 0x040
#define BLTCON1 0x042
#define BLTAFWM 0x044
#define BLTALWM 0x046
#define BLTCPTH 0x048
#define BLTBPTH 0x04C
#define BLTAPTH 0x050
#define BLTDPTH 0x054
#define BLTSIZE 0x058
#define BLTCMOD 0x060
#define BLTBMOD 0x062
#define BLTAMOD 0x064
#define BLTDMOD 0x066

#define ROW_WORDS SCR_ROW_WORDS                 /* a line of one plane: 40 bytes */
#define ROW_GAP 38                   /* bytes a blit skips after one word to reach the next line of the screen */

/* what the picture shows of a tile, in one long (see want()) */
#define K_GROUND_SHIFT 2             /* NOX_G_* in bits 2..4 */

/* the art of amiga/built/warart.c (amiga/view/convert.py) */
extern const nox_u16 ground_planes[7][5][16];
extern const nox_u16 ground_mask[7][16];
extern const nox_u16 ground_dim[7][5][16];
extern const nox_u16 unit_planes[NOX_NUNITS][8][2][5][16];
extern const nox_u16 unit_masks[NOX_NUNITS][8][2][16];
extern const nox_u16 bld_planes[NOX_NBLDS][2][5][96];
extern const nox_u16 bld_masks[NOX_NBLDS][2][96];
extern const nox_u16 palette_day[32];
extern const nox_u16 palette_night[32];

static const nox_u16 zero16[16] = {0};            /* the black of a tile that no one has seen */
static unsigned long shown[WIN_W * WIN_H];        /* the key of each tile as it was drawn */
int cam_x, cam_y;                 /* war.h: the panel's window (pnl_cam) */
static int war_lang;
static int panel_on;
static int panel_x, panel_y, mini_rows_left;
static int place_state;           /* 0 no placing on the window, 1 the place is allowed, 2 it is not (the pointer's tile) */
static int place_w, place_h;
static int ptile_x = -1, ptile_y = -1;   /* the tile under the pointer (hand.c), -1 when it is not on the window */
static pnl_canvas cv;
static nox_u16 frame_dots[2][PLANES][16];    /* the placing square: its frame in green (0) and red (1), by plane */

/* the square's frame: a dot at each edge of the tile (the mask is one word a line) */
static const nox_u16 frame_mask[16] = {
    0xFFFF, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001,
    0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0xFFFF
};
static const nox_u16 sel_mask[16] = {
    0xFFFF, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001,
    0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0xFFFF
};
static const nox_u16 sel_zero[16] = {0};

/* The PC's goal frames and dots, the alarm and the say box (hand.c and view.c there). */
#define PL_MAX 16                    /* goal and lose places together */
#define BLINK_PICS 40                /* pictures in one half of the blink (0.8 s) */
#define ALARM_TICKS 100              /* ticks the alarm dot stays after the last shot on one of ours (10 s) */
#define ATTACK_GAP 30                /* ticks between two lines "Attack from ..." (the PC's HAND_ALARM_GAP) */
#define SAY_TICKS 120                /* ticks the say box stays (12 s, as the PC's HAND_SAY_TICKS) */
#define SAY_CHARS 27                 /* glyphs in a row of the say box */
#define SAY_ROWS 12                  /* rows of the say box at most */
#define SAY_W 230                    /* the say box's width in dots: the rows, a frame, and a margin */
#define MAP_TOP PNL_WIN_Y
#define MAP_H (PNL_WIN_H * PNL_TILE)
#define MAP_W (PNL_WIN_W * PNL_TILE)
static int pl_n, pl_x[PL_MAX], pl_y[PL_MAX], pl_r[PL_MAX], pl_lose[PL_MAX];
static int blink_on, blink_mm, blink_busy, blink_mm_drawn;  /* the frames and dots show (the blink); the minimap's last state */
static int alarm_on, alarm_x, alarm_y;
static nox_u16 alarm_t, attack_t;
static int night_said;
static unsigned long war_made, war_lost;   /* the units made and lost by slot 0 in this war */
static const nox_u8 *mission_blob;          /* the mission's words (camp_text); 0 in a free war */
static const nox_u8 *say_s;                 /* the say box: its text (glyphs), its length, the ticks it began at */
static int say_n, say_on, say_new;
static nox_u16 say_t0;
/* a 4 x 4 dot at the middle of a tile (the alarm), and the frame's scratch mask */
static const nox_u16 dot_mask[16] = {0, 0, 0, 0, 0, 0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0, 0, 0, 0, 0, 0};
static nox_u16 fr_mask[16];

/* the panel's files: read once (the data area), kept for the wars that follow */
static const nox_u8 *font_file, *words_file, *side_file[3];
static unsigned long side_size[3];
static int side_tried[3], words_ready;
static const char *const SIDE_NAME[3] = {"panel-quorum", "panel-mandate", "panel-remnant"};

/* the war's keys that the panel did not take (for the caller: the campaign's Help and Esc) */
#define KEYQ 8
static int keyq[KEYQ], keyq_n;

static void set_pointer(int reg, const void *p)
{
    unsigned long a = (unsigned long)p;
    REG(reg) = (nox_u16)(a >> 16);
    REG(reg + 2) = (nox_u16)(a & 0xFFFF);
}

#ifdef WAR_PROFILE
unsigned long war_profile[PROFILE_COUNT];
unsigned long war_profile_overhead;
#endif

static void blit_wait(void)
{
    unsigned long before = PROFILE_CLOCK();
    while (REG(DMACONR) & 0x4000)  /* BBUSY */
        ;
    PROFILE_ADD(PROFILE_BLITTER, before);
}

/* One word wide and sixteen lines high, from memory to the screen: a plane of a tile. */
static void blit_copy(const nox_u16 *src, nox_u16 *dst)
{
    blit_wait();
    REG(BLTCON0) = 0x09F0;         /* A to D, minterm A */
    REG(BLTCON1) = 0;
    REG(BLTAFWM) = 0xFFFF;
    REG(BLTALWM) = 0xFFFF;
    REG(BLTAMOD) = 0;
    REG(BLTDMOD) = ROW_GAP;
    set_pointer(BLTAPTH, src);
    set_pointer(BLTDPTH, dst);
    REG(BLTSIZE) = (16 << 6) | 1;
}

/* The cookie cut: where the mask has a dot, the sprite's dot; elsewhere what is on the screen. mod: the bytes a sprite
   skips after one word a line (a sprite of more words than one has the rest of its row in between). */
static void blit_cookie(const nox_u16 *mask, const nox_u16 *dots, nox_u16 *dst, int mod)
{
    blit_wait();
    REG(BLTCON0) = 0x0FCA;         /* A, B, C to D; minterm $CA */
    REG(BLTCON1) = 0;
    REG(BLTAFWM) = 0xFFFF;
    REG(BLTALWM) = 0xFFFF;
    REG(BLTAMOD) = (nox_u16)mod;
    REG(BLTBMOD) = (nox_u16)mod;
    REG(BLTCMOD) = ROW_GAP;
    REG(BLTDMOD) = ROW_GAP;
    set_pointer(BLTAPTH, mask);
    set_pointer(BLTBPTH, dots);
    set_pointer(BLTCPTH, dst);
    set_pointer(BLTDPTH, dst);
    REG(BLTSIZE) = (16 << 6) | 1;
}

/* The screen's words of a tile: the window is at (0, PNL_WIN_Y) on the screen. */
static nox_u16 *cell(int plane, int tx, int ty)
{
    return &scr_bits[plane][(PNL_WIN_Y + ty * TILE) * ROW_WORDS + tx];
}

/* The goal's frame on a tile: the outer edges of the square of each place that the tile lies on (radius r round the place).
   colour: the red one of a place to keep, else green. The edges are worked out here, so a key only needs the frame's bit. */
static void frame_draw(int tx, int ty, int ax, int ay, int lose)
{
    int i, line, top = 0, bottom = 0, left = 0, right = 0, p;
    for (i = 0; i < pl_n; i++) {
        int dx = ax - pl_x[i], dy = ay - pl_y[i], r = pl_r[i];
        if (pl_lose[i] != lose || dx < -r || dx > r || dy < -r || dy > r)
            continue;
        if (dy == -r) top = 1;
        if (dy == r) bottom = 1;
        if (dx == -r) left = 1;
        if (dx == r) right = 1;
    }
    for (line = 0; line < TILE; line++) {
        nox_u16 m = 0;
        if (line == 0 && top) m |= 0xFFFF;
        if (line == TILE - 1 && bottom) m |= 0xFFFF;
        if (left) m |= 0x8000;
        if (right) m |= 0x0001;
        fr_mask[line] = m;
    }
    for (p = 0; p < PLANES; p++) {
        int bit = lose ? PC_RED1 : PC_GREEN1;
        blit_cookie(fr_mask, ((bit >> p) & 1) ? fr_mask : zero16, cell(p, tx, ty), 0);
    }
}

/* The alarm: a red dot at the middle of the tile. */
static void alarm_draw(int tx, int ty)
{
    int p;
    for (p = 0; p < PLANES; p++)
        blit_cookie(dot_mask, ((PC_RED1 >> p) & 1) ? dot_mask : zero16, cell(p, tx, ty), 0);
}

/* Effects: a flash in the middle of a tile for a shot that hit it and for a blast. At most FX_SLOTS at a time (the oldest is
   given up for a new one); a flash lasts FX_TICKS ticks, and its tile is drawn again when it ends (its key changes). */
#define FX_SLOTS 6
#define FX_TICKS 4
static const nox_u16 fx_mask[16] = {0, 0, 0, 0, 0x0FF0, 0x0FF0, 0x0FF0, 0x0FF0, 0x0FF0, 0x0FF0, 0x0FF0, 0x0FF0, 0, 0, 0, 0};
static struct {
    int used, x, y;
    nox_u16 t0;
} fx_slot[FX_SLOTS];

static void fx_add(int x, int y)
{
    int i, pick = 0;
    nox_u16 now = nox_ticks();
    for (i = 0; i < FX_SLOTS; i++) {
        if (!fx_slot[i].used) {
            pick = i;
            break;
        }
        if ((nox_u16)(now - fx_slot[i].t0) > (nox_u16)(now - fx_slot[pick].t0))
            pick = i;
    }
    fx_slot[pick].used = 1;
    fx_slot[pick].x = x;
    fx_slot[pick].y = y;
    fx_slot[pick].t0 = now;
}

static int fx_nlive, fx_lx[FX_SLOTS], fx_ly[FX_SLOTS];   /* the live flashes' tiles, listed by fx_count() */

static void fx_count(void)
{
    int i;
    nox_u16 now = nox_ticks();
    fx_nlive = 0;
    for (i = 0; i < FX_SLOTS; i++)
        if (fx_slot[i].used && (nox_u16)(now - fx_slot[i].t0) < FX_TICKS) {
            fx_lx[fx_nlive] = fx_slot[i].x;
            fx_ly[fx_nlive] = fx_slot[i].y;
            fx_nlive++;
        }
}


/* the flash: an 8 x 8 square of amber in the tile's middle, by the blitter */
static void fx_draw(int tx, int ty)
{
    int p;
    for (p = 0; p < PLANES; p++)
        blit_cookie(fx_mask, ((PC_AMBER1 >> p) & 1) ? fx_mask : zero16, cell(p, tx, ty), 0);
}

/* The blink's marks of one window row, set by frame_row() for each redraw: a goal frame's edge, the red edge, the alarm dot. */
#define FR_FRAME 1
#define FR_LOSE 2
#define FR_ALARM 4
#define FR_FX 8
static nox_u8 row_fr[WIN_W];
static int row_dirty;                /* row_fr has marks from the last row (so it is cleared before the next) */

/* The frames of the places and the alarm on the window row y (only while the blink is on); 1 when the row can have marks. A place's square of radius r: its
   top and bottom edges are whole rows, its sides are two tiles on each other row. */
static int frame_row(int y)
{
    int i, wx;

    if (row_dirty) {
        for (wx = 0; wx < WIN_W; wx++)
            row_fr[wx] = 0;
        row_dirty = 0;
    }
    for (i = 0; i < fx_nlive; i++) {                /* the flashes do not blink */
        if (fx_ly[i] == y) {
            wx = fx_lx[i] - cam_x;
            if (wx >= 0 && wx < WIN_W) {
                row_fr[wx] |= FR_FX;
                row_dirty = 1;
            }
        }
    }
    if (!blink_on)
        return row_dirty;
    for (i = 0; i < pl_n; i++) {
        int r = pl_r[i], dy = y - pl_y[i], ax, bits = FR_FRAME | (pl_lose[i] ? FR_LOSE : 0);
        if (dy < 0)
            dy = -dy;
        if (dy > r)
            continue;
        row_dirty = 1;
        if (dy == r) {
            for (ax = pl_x[i] - r; ax <= pl_x[i] + r; ax++) {
                wx = ax - cam_x;
                if (wx >= 0 && wx < WIN_W)
                    row_fr[wx] |= (nox_u8)bits;
            }
        } else {
            wx = pl_x[i] - r - cam_x;
            if (wx >= 0 && wx < WIN_W)
                row_fr[wx] |= (nox_u8)bits;
            wx = pl_x[i] + r - cam_x;
            if (wx >= 0 && wx < WIN_W)
                row_fr[wx] |= (nox_u8)bits;
        }
    }
    if (alarm_on && y == alarm_y) {
        wx = alarm_x - cam_x;
        if (wx >= 0 && wx < WIN_W) {
            row_fr[wx] |= FR_ALARM;
            row_dirty = 1;
        }
    }
    return row_dirty;
}

/* The marks of a tile added to its key (the key of a tile with fog only: the marks show on it as well). */
static unsigned long add_marks(unsigned long k, nox_u8 fr)
{
    if (fr & FR_FRAME)
        k |= K_FRAME;
    if (fr & FR_LOSE)
        k |= K_LOSE;
    if (fr & FR_ALARM)
        k |= K_ALARM;
    if (fr & FR_FX)
        k |= K_FX;
    return k;
}

/* The key of a tile of the window: what it shows now. Equal keys show the same picture. */
static unsigned long want(nox_u16 t, int x, int y, const nox_u8 *fog_row, unsigned long step)
{
    nox_u8 fog = fog_row[x >> NOX_FS];
    nox_u8 occ;
    unsigned long k;

    if (fog == 0)
        return 0;
    k = (unsigned long)fog | ((unsigned long)(m_ground[t] & 7) << K_GROUND_SHIFT);
    occ = m_occ[t];
    if (occ & NOX_BLD) {
        nox_u8 b = (nox_u8)(occ & 0x7F);
        int piece = (y - b_y[b]) * 3 + (x - b_x[b]);
        k |= K_BLD | ((unsigned long)b_kind[b] << 6) | ((unsigned long)piece << 11);
    } else if (occ) {
        nox_u8 u = (nox_u8)(occ - 1);
        if (u < NOX_UPS || (fog == 2 && !NOX_HIDDEN(u))) {
            k |= K_UNIT | ((unsigned long)u_kind[u] << 16) | ((unsigned long)(u_dir[u] & 7) << 21) | step;
            if (u < NOX_UPS && pnl_chosen_unit(u))
                k |= K_SEL;
        }
    }
    if (place_state) {
        int dx = x - ptile_x, dy = y - ptile_y;
        if (dx >= 0 && dy >= 0 && dx < place_w && dy < place_h) {
            k |= K_PLACE;
            if (place_state == 1)
                k |= K_PLACE_OK;
        }
    }
    return k;
}

static void draw(int tx, int ty, unsigned long k)
{
    int p, g = (int)((k >> K_GROUND_SHIFT) & 7), fog = (int)(k & K_FOG);
    int base = g == NOX_G_BOULDER ? NOX_G_DUST : g;
    unsigned long before = PROFILE_CLOCK();

    for (p = 0; p < PLANES; p++) {
        const nox_u16 *src;
        if (fog == 0)
            src = zero16;
        else if (fog == 1)
            src = ground_dim[base][p];
        else
            src = ground_planes[base][p];
        blit_copy(src, cell(p, tx, ty));
    }
    if (fog && g == NOX_G_BOULDER)
        for (p = 0; p < PLANES; p++)
            blit_cookie(ground_mask[g], fog == 1 ? ground_dim[g][p] : ground_planes[g][p], cell(p, tx, ty), 0);
    PROFILE_ADD(PROFILE_TERRAIN, before);
    before = PROFILE_CLOCK();
    if (fog && (k & K_BLD)) {
        int kind = (int)((k >> 6) & 31), piece = (int)((k >> 11) & 15);
        int wide = nox_b_w[kind], px = piece % 3, py = piece / 3;
        int off = py * TILE * wide + px;
        for (p = 0; p < PLANES; p++)
            blit_cookie(bld_masks[kind][0] + off, bld_planes[kind][0][p] + off, cell(p, tx, ty), (wide - 1) * 2);
    }
    if (fog == 2 && (k & K_UNIT)) {
        int kind = (int)((k >> 16) & 31), dir = (int)((k >> 21) & 7), step = (int)((k >> 24) & 1);
        for (p = 0; p < PLANES; p++)
            blit_cookie(unit_masks[kind][dir][step], unit_planes[kind][dir][step][p], cell(p, tx, ty), 0);
    }
    if (fog == 2 && (k & K_SEL)) {
        for (p = 0; p < PLANES; p++)
            blit_cookie(sel_mask, p < 4 ? sel_mask : sel_zero, cell(p, tx, ty), 0);
    }
    if (fog && (k & K_PLACE)) {
        int ok = (k & K_PLACE_OK) != 0;
        for (p = 0; p < PLANES; p++)
            blit_cookie(frame_mask, frame_dots[ok ? 0 : 1][p], cell(p, tx, ty), 0);
    }
    if (fog && (k & K_FRAME))
        frame_draw(tx, ty, cam_x + tx, cam_y + ty, (k & K_LOSE) != 0);
    if (fog && (k & K_ALARM))
        alarm_draw(tx, ty);
    if (fog && (k & K_FX))
        fx_draw(tx, ty);
    PROFILE_ADD(PROFILE_UNITS, before);
}

/* Something a tile's key depends on has changed since the last scan: a tick (fog, ground, buildings, units), a click (the
   chosen units, the placing), the window moved, or the unit step turned. Nothing else changes a key, so the scan is skipped
   otherwise. */
static int need_draw;
static unsigned long drawn_step;

void picture_changed(void)
{
    need_draw = 1;
}

/* The tile under the pointer (hand.c): -1, -1 when it is not on the window. A new tile is a new picture of the placing. */
void war_pointer(int tx, int ty)
{
    if (tx != ptile_x || ty != ptile_y) {
        ptile_x = tx;
        ptile_y = ty;
        if (pnl_placing() >= 0)
            need_draw = 1;
    }
}

/* The placing's state for the pointer's tile: the core's rule for the anchor (pnl_place_ok), 1 green, 2 red, 0 none. */
static void find_place_state(void)
{
    place_state = 0;
    if (ptile_x < 0 || pnl_placing() < 0)
        return;
    pnl_place_size(&place_w, &place_h);
    if (place_w < 1 || place_h < 1)
        return;
    place_state = pnl_place_ok(ptile_x, ptile_y) ? 1 : 2;
}

static int redraw(void)
{
    int tx, ty, any = 0;
    unsigned long step = ((scr_frames() / UNIT_STEP) & 1) << 24;
    unsigned long *last = shown;
    if (!need_draw && step == drawn_step && blink_on == blink_mm_drawn)
        return 0;
    need_draw = 0;
    drawn_step = step;
    blink_mm_drawn = blink_on;
    find_place_state();
    fx_count();
    for (ty = 0; ty < WIN_H; ty++) {
        int y = cam_y + ty;
        nox_u16 t = NOX_TILE(cam_x, y);
        const nox_u8 *fog_row = &s_fog[0][NOX_CELL(0, y)];
        int marks = frame_row(y);
        for (tx = 0; tx < WIN_W; tx++, t++, last++) {
            unsigned long before = PROFILE_CLOCK();
            unsigned long k = want(t, cam_x + tx, y, fog_row, step);
            if (marks && k && row_fr[tx])
                k = add_marks(k, row_fr[tx]);
            PROFILE_ADD(PROFILE_SCAN, before);
            if (k != *last) {
                draw(tx, ty, k);
                *last = k;
                any = 1;
            }
        }
        in_poll();
    }
    return any;
}

static void forget_all(void)
{
    int i;
    for (i = 0; i < WIN_W * WIN_H; i++)
        shown[i] = SHOWN_NONE;
    need_draw = 1;
}

/* Copy the overlap as one rectangle per plane. Descending blits start at
   the last word of the last row and subtract the same positive modulo. */
static void scroll_bits(int dx, int dy)
{
    int p, words = WIN_W - (dx != 0), lines = (WIN_H - (dy != 0)) * TILE;
    int sx = dx > 0 ? dx : 0, sy = dy > 0 ? dy : 0;
    int tx = dx < 0 ? -dx : 0, ty = dy < 0 ? -dy : 0;
    int descending = dy < 0 || (dy == 0 && dx < 0);
    int end = descending ? (lines - 1) * ROW_WORDS + words - 1 : 0;
    nox_u16 modulo = (nox_u16)((ROW_WORDS - words) * 2);

    blit_wait();
    REG(BLTCON0) = 0x09F0;
    REG(BLTCON1) = descending ? 2 : 0;
    REG(BLTAFWM) = REG(BLTALWM) = 0xFFFF;
    REG(BLTAMOD) = REG(BLTDMOD) = modulo;
    for (p = 0; p < PLANES; p++) {
        blit_wait();
        set_pointer(BLTAPTH, cell(p, sx, sy) + end);
        set_pointer(BLTDPTH, cell(p, tx, ty) + end);
        REG(BLTSIZE) = (nox_u16)((lines << 6) | words);
    }
}

static void move_window(int nx, int ny)
{
    int dx = nx - cam_x, dy = ny - cam_y;
    int x, y, row, col;

    if (!dx && !dy)
        return;
    cam_x = nx;
    cam_y = ny;
    if (dx < -1 || dx > 1 || dy < -1 || dy > 1) {
        forget_all();
        return;
    }
    scroll_bits(dx, dy);
    for (row = 0; row < WIN_H; row++) {
        y = dy < 0 ? WIN_H - 1 - row : row;
        for (col = 0; col < WIN_W; col++) {
            x = dx < 0 ? WIN_W - 1 - col : col;
            shown[y * WIN_W + x] = (x + dx < 0 || x + dx >= WIN_W || y + dy < 0 || y + dy >= WIN_H)
                ? SHOWN_NONE : shown[(y + dy) * WIN_W + x + dx];
        }
    }
    need_draw = 1;
}

void cam_move(int dx, int dy)
{
    int x, y;
    pnl_set_cam(cam_x + dx, cam_y + dy);
    pnl_cam(&x, &y);
    move_window(x, y);
}

#ifdef WAR_PROFILE
/* Compare every screen word with a software rectangle copy, including the
   words beside the window and in the header and footer. */
int war_check_scroll(void)
{
    int dx, dy, p, x, y;
    for (dy = -1; dy <= 1; dy++)
        for (dx = -1; dx <= 1; dx++) {
            if (!dx && !dy)
                continue;
            for (p = 0; p < PLANES; p++)
                for (y = 0; y < SCR_H; y++)
                    for (x = 0; x < ROW_WORDS; x++)
                        scr_bits[p][y * ROW_WORDS + x] = (nox_u16)(p * SCR_H * ROW_WORDS + y * ROW_WORDS + x);
            scroll_bits(dx, dy);
            blit_wait();
            for (p = 0; p < PLANES; p++)
                for (y = 0; y < SCR_H; y++)
                    for (x = 0; x < ROW_WORDS; x++) {
                        int sy = y + dy * TILE, sx = x + dx;
                        int index = y * ROW_WORDS + x;
                        if (x < WIN_W && y >= PNL_WIN_Y && y < PNL_MSG_Y &&
                            sx >= 0 && sx < WIN_W && sy >= PNL_WIN_Y && sy < PNL_MSG_Y)
                            index = sy * ROW_WORDS + sx;
                        if (scr_bits[p][y * ROW_WORDS + x] != (nox_u16)(p * SCR_H * ROW_WORDS + index))
                            return 0;
                    }
        }
    scr_fill(0, 0, SCR_W, SCR_H, PC_BLACK);
    return 1;
}
#endif

/* The window goes to the player's own ground (slot 0): its first building (the core), else its first unit. A mission puts its
   buildings in the first ticks, so the campaign calls this until the first tick is done (the free war has the core at once).
   The window's corner is kept on the map; the picture is drawn again. */
static void look_at(int x, int y);

void war_look_at_ours(void)
{
    int i, x = -1, y = -1;

    for (i = 0; i < NOX_BPS && x < 0; i++)
        if (b_kind[i] != NOX_NONE) {
            x = b_x[i];
            y = b_y[i];
        }
    for (i = 0; i < NOX_UPS && x < 0; i++)
        if (u_kind[i] != NOX_NONE) {
            x = u_x[i];
            y = u_y[i];
        }
    if (x < 0)
        return;
    look_at(x, y);
}

/* The window on the tile (x, y), kept on the map; the picture is drawn again. */
static void look_at(int x, int y)
{
    cam_x = x - WIN_W / 2;
    cam_y = y - WIN_H / 2;
    if (cam_x < 0)
        cam_x = 0;
    if (cam_x > NOX_W - WIN_W)
        cam_x = NOX_W - WIN_W;
    if (cam_y < 0)
        cam_y = 0;
    if (cam_y > NOX_W - WIN_H)
        cam_y = NOX_W - WIN_H;
    pnl_set_cam(cam_x, cam_y);
    forget_all();
}

/* The night: the rows the core has given to the night (NOX_DARK), as a band of the copper's colours. The copper is written
   only when the band's edges have moved (night_top, night_bottom: -1 when nothing is written yet in this war). */
static int night_top = -1, night_bottom = -1;

static void paint_night(void)
{
    int top = PNL_WIN_Y + (NOX_W - (int)g_front - cam_y) * TILE;
    int bottom = top + NOX_SUN_ROWS * TILE;

    if (top < 0)
        top = 0;
    if (top > LAST_BAND_LINE)
        top = LAST_BAND_LINE;
    if (bottom > LAST_BAND_LINE)
        bottom = LAST_BAND_LINE;
    if (bottom < top)
        bottom = top;
    if (top == night_top && bottom == night_bottom)
        return;
    night_top = top;
    night_bottom = bottom;
    scr_night(top, bottom);
}

static unsigned long next_tick, ticks, limit;
static unsigned long last_field, war_fields;

/* The files of the panel: the words and the font (once), the side's pictures (once a side). 0 when one is missing. */
static int load_words(void)
{
    unsigned long n;
    if (words_ready)
        return 1;
    font_file = dk_file("font", &n);
    words_file = dk_file("words", &n);
    if (!font_file || !words_file || txt_font(font_file) || txt_words(words_file))
        return 0;
    words_ready = 1;
    return 1;
}

static const nox_u8 *side_bytes(int side, unsigned long *n)
{
    if (side < 0 || side > 2)
        return 0;
    if (!side_tried[side]) {
        side_tried[side] = 1;
        side_file[side] = dk_file(SIDE_NAME[side], &side_size[side]);
    }
    *n = side_size[side];
    return side_file[side];
}

/* The panel of the war: the side that plays slot 0 (the player's), its words in the language. The screen's parts that the
   panel does not draw are cleared first (the map's window is drawn in full by the picture). */
static void panel_begin(void)
{
    struct pnl_setup s;
    unsigned long n = 0;
    const nox_u8 *sd;
    int p, i;

    panel_on = 0;
    told[TELL_PANEL] = 0;
    panel_x = panel_y = -1;
    if (!load_words())
        return;
    sd = side_bytes(g_side[0], &n);
    if (!sd)
        return;
    s.font = font_file;
    s.word = txt_word;
    s.side = sd;
    s.side_n = n;
    s.slot = 0;
    s.lang = war_lang;
    if (pnl_start(&s) != 0)
        return;
    panel_on = 1;
    told[TELL_PANEL] = 1;
    scr_fill(PNL_X, PNL_Y, PNL_W, PNL_H, PC_BLACK);
    cv.row = PNL_ROW_WORDS;
    for (p = 0; p < PLANES; p++)
        cv.bits[p] = scr_bits[p];
    cv.writes = 0;
    cv.poll = in_poll;
    mm_reset();
    mini_rows_left = MM_DOTS;
    for (i = 0; i < PLANES; i++) {
        int line;
        for (line = 0; line < 16; line++) {
            nox_u16 green = (nox_u16)((PC_GREEN1 >> i) & 1 ? frame_mask[line] : 0);
            nox_u16 red = (nox_u16)((PC_RED1 >> i) & 1 ? frame_mask[line] : 0);
            frame_dots[0][i][line] = green;
            frame_dots[1][i][line] = red;
        }
    }
}

void war_set_lang(int lang)
{
    war_lang = lang ? 1 : 0;
}

void war_begin(unsigned long tick_limit)
{
#ifdef WAR_PROFILE
    int i;
    for (i = 0; i < PROFILE_COUNT; i++)
        war_profile[i] = 0;
    war_profile_overhead = 0;
    for (i = 0; i < 64; i++) {
        unsigned long before = tell_clock();
        war_profile_overhead += tell_clock() - before;
    }
    war_profile_overhead /= 64;
#endif
    forget_all();
    night_top = night_bottom = -1;
    next_tick = war_fields = 0;
    ticks = 0;
    limit = tick_limit;
    scr_palette(palette_day, palette_night);
    panel_begin();
    pnl_goal(0, 0);
    pl_n = 0;
    blink_on = blink_mm = blink_busy = blink_mm_drawn = 0;
    alarm_on = night_said = 0;
    say_on = say_new = 0;
    say_s = 0;
    mission_blob = 0;
    war_made = war_lost = 0;
    attack_t = (nox_u16)(nox_ticks() - ATTACK_GAP - 1);
    mm_places(0, pl_x, pl_y, pl_lose, 0);
    keyq_n = 0;
    cam_x = cam_y = 0;
    pnl_set_cam(0, 0);
    pnl_cam(&cam_x, &cam_y);
    hand_start();
    sfx_war_start();
    last_field = scr_fields();
}

unsigned long war_ticks(void)
{
    return ticks;
}

int war_take_key(int *k)
{
    int i;
    if (keyq_n <= 0)
        return 0;
    *k = keyq[0];
    for (i = 1; i < keyq_n; i++)
        keyq[i - 1] = keyq[i];
    keyq_n--;
    return 1;
}

/* For hand.c: a key the panel does not take goes to the caller. */
void war_keep_key(int k)
{
    if (keyq_n < KEYQ)
        keyq[keyq_n++] = k;
}

/* The side a shot comes from, seen from the target: 0 north, then clockwise (1 north-east .. 7 north-west), the W_DIR_ words'
   order (the PC's hand.c from_side). */
static int from_side(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int v = dy < 0 ? -1 : dy > 0 ? 1 : 0, h = dx < 0 ? -1 : dx > 0 ? 1 : 0;
    if (2 * ax < ay) h = 0;
    if (2 * ay < ax) v = 0;
    if (v < 0 && h == 0) return 0;
    if (v < 0 && h > 0) return 1;
    if (h > 0) return v == 0 ? 2 : 3;
    if (v > 0 && h == 0) return 4;
    if (v > 0) return h < 0 ? 5 : 4;
    return 7;
}

/* a unit or building of slot 0 (the core's codes; NOX_BLD for buildings) */
static int mine_code(int code)
{
    if (code == NOX_NONE)
        return 0;
    if (code & NOX_BLD)
        return (code & 0x7F) < NOX_BLDS && !NOX_BSLOT(code & 0x7F);
    return code < NOX_UNITS && !NOX_USLOT(code);
}

/* the line "Attack from south-east!" for a shot on one of ours from `from`, seen from the target (tx, ty); "Under attack"
   when the shooter is gone */
static void attack_line(int from, int tx, int ty)
{
    static nox_u8 buf[48];
    struct txt_arg arg;
    const nox_u8 *s, *d;
    int sx = 0, sy = 0, ok = 0, k, dn = 0, sn = 0, m;
    if (from & NOX_BLD) {
        k = from & 0x7F;
        if (k < NOX_BLDS && b_kind[k] != NOX_NONE) {
            sx = b_x[k], sy = b_y[k], ok = 1;
        }
    } else if (from < NOX_UNITS && u_kind[from] != NOX_NONE) {
        sx = u_x[from], sy = u_y[from], ok = 1;
    }
    if (!ok) {
        pnl_msg_word(AW_ATTACK);
        return;
    }
    d = txt_word(AW_DIR_N + from_side(sx - tx, sy - ty), war_lang, &dn);
    s = txt_word(AW_ATTACK_FROM, war_lang, &sn);
    arg.is_text = 1;
    arg.num = 0;
    arg.s = d;
    arg.sn = dn;
    m = txt_format(buf, sizeof buf, s, sn, &arg, 1);
    pnl_msg(buf, m);
}

/* A shot at one of ours: the alarm dot goes to the target, and a line says where the shot came from (not more than one line
   in ATTACK_GAP ticks). */
static void attacked(int from, int target)
{
    int tx = 0, ty = 0, k;
    if (target & NOX_BLD) {
        k = target & 0x7F;
        if (k >= NOX_BLDS || b_kind[k] == NOX_NONE)
            return;
        tx = b_x[k], ty = b_y[k];
    } else {
        if (target >= NOX_UNITS || u_kind[target] == NOX_NONE)
            return;
        tx = u_x[target], ty = u_y[target];
    }
    alarm_on = 1;
    alarm_x = tx;
    alarm_y = ty;
    alarm_t = nox_ticks();
    if ((nox_u16)(nox_ticks() - attack_t) >= ATTACK_GAP) {
        attack_t = nox_ticks();
        attack_line(from, tx, ty);
    }
}

/* The mission's say: word a of its words (0 the task, 1 won, 2 lost, then the radio words) in the box, for SAY_TICKS. */
static void say_set(const nox_u8 *s, int n)
{
    if (!s || n <= 0)
        return;
    say_s = s;
    say_n = n;
    say_on = 1;
    say_new = 1;
    say_t0 = nox_ticks();
}

static void say_mission(int a)
{
    int n = 0;
    const nox_u8 *s;
    if (!mission_blob || a < 0)
        return;
    s = camp_text(mission_blob, a, war_lang, &n);
    say_set(s, n);
}

/* What the tick's events mean for the player: our units made and lost, the words of the mission, the alarm, the night over our
   buildings (once in a war). */
/* a shot hit this code (a unit, or a building): its flash */
static void fx_hit(int code)
{
    int k;
    if (code & NOX_BLD) {
        k = code & 0x7F;
        if (k < NOX_BLDS && b_kind[k] != NOX_NONE)
            fx_add(b_x[k], b_y[k]);
    } else if (code < NOX_UNITS && u_kind[code] != NOX_NONE) {
        fx_add(u_x[code], u_y[code]);
    }
}

static void events(void)
{
    int i, a, b;
    for (i = 0; i < g_nev && i < NOX_EVENTS; i++) {
        a = g_ev[i][1];
        b = g_ev[i][2];
        switch (g_ev[i][0]) {
        case NOX_EV_BORN:
            if (mine_code(a))
                war_made++;
            break;
        case NOX_EV_DIE:
            if (mine_code(a))
                war_lost++;
            fx_add(b, g_ev[i][3]);
            break;
        case NOX_EV_BIG:
            fx_add(b, g_ev[i][3]);
            break;
        case NOX_EV_SAY:
            say_mission(a);
            break;
        case NOX_EV_SHOT:
            if (b != NOX_NONE && mine_code(b))
                attacked(a, b);
            if (b != NOX_NONE)
                fx_hit(b);
            break;
        default:
            break;
        }
    }
    if (!night_said) {
        int k, y;
        for (k = 0; k < NOX_BPS && !night_said; k++) {
            if (b_kind[k] == NOX_NONE)
                continue;
            for (y = b_y[k]; y < b_y[k] + nox_b_h[b_kind[k]] && !night_said; y++)
                if (NOX_DARK(y)) {
                    night_said = 1;
                    pnl_msg_word(AW_HINT_NIGHT);
                }
        }
    }
}

/* A tick of the rules, and (test builds) what the told words keep of it. */
static void tick(void)
{
    WAR_TICK();
    events();
    pnl_tip_tick();
    if (alarm_on && (nox_u16)(nox_ticks() - alarm_t) >= ALARM_TICKS) {
        alarm_on = 0;
        need_draw = 1;
    }
    sfx_tick();
    ticks++;
#ifdef WAR_TEST
    if (ticks % CHECK_EVERY == 0)
        told[TELL_FIRST + ticks / CHECK_EVERY - 1] = nox_checksum();
#endif
    need_draw = 1;
}

static void say_draw(void);

void war_frame(void)
{
    int spd, nx, ny, dirty, x, y, drawn, blink, blink_changed;
    unsigned long field, interval;
    unsigned long before = PROFILE_CLOCK();
    scr_frame();
    PROFILE_ADD(PROFILE_VBLANK, before);
    field = scr_fields();
    war_fields += (field - last_field) & 0xFFFFFFUL;
    last_field = field;
    before = PROFILE_CLOCK();
    in_frame();
    hand_frame();
    PROFILE_ADD(PROFILE_INPUT, before);
    if (panel_on) {
        pnl_cam(&nx, &ny);
        move_window(nx, ny);
    }
    spd = panel_on ? pnl_speed() : 1;
    told[TELL_SPEED] = (nox_u16)spd;
    if (spd == 0) {
        next_tick = war_fields + TICK_FRAMES;
    } else if ((!limit || ticks < limit) && war_fields >= next_tick) {
        interval = TICK_FRAMES / (unsigned long)spd;
        tick();
        next_tick += interval;
        if (war_fields > next_tick + CATCH_UP * interval)
            next_tick = war_fields - CATCH_UP * interval;
    }
    if (say_on && (nox_u16)(nox_ticks() - say_t0) >= SAY_TICKS)
        war_say_close();
    blink = (pl_n || alarm_on) && ((scr_frames() / BLINK_PICS) & 1) ? 1 : 0;
    blink_on = blink;
    blink_changed = blink != blink_mm;
    blink_mm = blink;
    dirty = need_draw;
    drawn = redraw();
    if (say_on && (drawn || say_new))
        say_draw();
    say_new = 0;
    if (panel_on) {
        x = in_x();
        y = in_y();
        if (dirty || x != panel_x || y != panel_y) {
            pnl_time_left(g_limit ? (long)g_limit * 10 - nox_ticks() : -1);
            before = PROFILE_CLOCK();
            pnl_draw(&cv);
            PROFILE_ADD(PROFILE_PANEL, before);
            panel_x = x;
            panel_y = y;
        }
        if (blink_changed && pl_n) {
            mm_places(pl_n, pl_x, pl_y, pl_lose, blink_on);
            mini_rows_left = MM_DOTS;
            blink_busy = 1;
        }
        if (dirty)
            mini_rows_left = MM_DOTS;
        if (dirty || (!spd && mini_rows_left > 0) || (blink_busy && mini_rows_left > 0)) {
            before = PROFILE_CLOCK();
            mm_frame(&cv, 0, MM_ROWS, cam_x, cam_y);
            PROFILE_ADD(PROFILE_MAP, before);
            mini_rows_left -= MM_ROWS;
            if (mini_rows_left <= 0)
                blink_busy = 0;
        }
    }
    before = PROFILE_CLOCK();
    paint_night();
    PROFILE_ADD(PROFILE_NIGHT, before);
}

/* ---- for the rest of the game: the mission's places, goal and words; the say box; the alarm; the counts ---- */

/* The say box: the words in rows of SAY_CHARS glyphs (a '|' breaks a row), centred on the map in a cyan frame; the line under
   them says how to go on, in as many rows as it takes. */
static void say_draw(void)
{
    int start[SAY_ROWS], len[SAY_ROWS], gs[2], gl[2], n, g, i, h, x, y, gn = 0;
    const nox_u8 *go = txt_word(AW_SAY_GO, war_lang, &gn);
    n = txt_wrap(say_s, say_n, SAY_CHARS, start, len, SAY_ROWS);
    g = txt_wrap(go, gn, SAY_CHARS, gs, gl, 2);
    h = n * 9 + g * 9 + 15;
    x = (MAP_W - SAY_W) / 2;
    y = MAP_TOP + (MAP_H - h) / 2;
    if (y < MAP_TOP)
        y = MAP_TOP;
    box_paint(x, y, SAY_W, h, PC_CYAN2);
    for (i = 0; i < n; i++)
        txt_draw(x + 7, y + 7 + 9 * i, PC_WHITE, say_s + start[i], len[i]);
    for (i = 0; i < g; i++)
        txt_draw(x + 7, y + 9 * (n + i) + 14, PC_CYAN2, go + gs[i], gl[i]);
}

/* The say box goes; the map under it is drawn again. */
void war_say_close(void)
{
    if (say_on) {
        say_on = 0;
        forget_all();
    }
}

int war_saying(void)
{
    return say_on;
}

/* T: the words said last again (the box for SAY_TICKS). */
void war_say_again(void)
{
    if (say_s) {
        say_on = 1;
        say_new = 1;
        say_t0 = nox_ticks();
    }
}

/* Space: the window goes to the alarm's place when there is one. 1 when it did. */
int war_alarm_look(void)
{
    if (!alarm_on)
        return 0;
    look_at(alarm_x, alarm_y);
    return 1;
}

/* A box of the window was drawn over the map: the map is drawn again on the next picture. */
void war_redraw(void)
{
    forget_all();
}

void war_counts(unsigned long *made, unsigned long *lost)
{
    *made = war_made;
    *lost = war_lost;
}

int war_get_lang(void)
{
    return war_lang;
}

/* The mission's places (its win list: goals, and its lose list: places to keep), its goal line and its task words. NULL: a free
   war (no places, no goal). Call after war_begin. */
void war_mission(const nox_u8 *blob)
{
    const nox_u8 *rules, *map, *c;
    int n = 0, k = 0, list;
    mission_blob = 0;
    pl_n = 0;
    if (blob && camp_parts(blob, &rules, &map)) {
        mission_blob = blob;
        for (list = 0; list < 2; list++) {
            int cnt = 0;
            for (c = rules + rules[16 + list]; *c && cnt < 8 && k < PL_MAX; c += 6) {
                int r;
                if (c[0] != NOX_MC_AT && c[0] != NOX_MC_FREE && c[0] != NOX_MC_STAND)
                    continue;
                r = c[0] == NOX_MC_AT ? 2 : c[2];
                pl_x[k] = c[3];
                pl_y[k] = c[4];
                pl_r[k] = r ? r : 1;
                pl_lose[k] = list;
                k++;
                cnt++;
            }
        }
        pl_n = k;
        pnl_goal(camp_text(blob, camp_count(blob), war_lang, &n), n);
        say_set(camp_text(blob, 0, war_lang, &n), n);
    }
    mm_places(pl_n, pl_x, pl_y, pl_lose, 0);
    blink_mm = -1;
    forget_all();
}
