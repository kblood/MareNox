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
#include "disk.h"
#include "input.h"
#include "minimap.h"
#include "panel.h"
#include "profile.h"
#include "screen.h"
#include "sfx.h"
#include "text.h"
#include "war.h"

#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define DMACONR 0x002
#define PLANES SCR_PLANES
#define CATCH_UP 3                   /* how much time a slow draw may leave to catch up */
#define TICK_FRAMES 5                /* 10 ticks a second at 50 pictures */
#define UNIT_STEP 8                  /* pictures between two steps of a unit's walk */
#define CHECK_EVERY 100              /* test builds: a checksum told every 100 ticks */
#define MM_ROWS 8                    /* the small map renews this many rows a picture (64 rows: 8 pictures) */
#define SHOWN_NONE 0xFFFFFFFFUL      /* a key no tile has: the tile is drawn */
#define K_FOG 0x3UL                  /* 0 never seen (black), 1 seen before (darker ground), 2 seen now */
#define K_BLD 0x20UL                 /* a building: its kind in bits 6..10, its piece in bits 11..13 */
#define K_UNIT 0x8000UL              /* a unit: its kind in bits 16..20, direction 21..23, step 24 */
#define K_EDGE 0x2000000UL          /* the tile is at the edge of the fog (a neighbour is more in sight): a dither (pc/view.c) */
#define K_SEL 0x4000000UL            /* one of ours that is chosen: the corners of the selection */
#define K_PLACE 0x8000000UL          /* a building is being placed and the pointer is on this tile: the square */
#define K_PLACE_OK 0x10000000UL      /* the placing is allowed here (green); without it the square is red */
#define K_STAGE_SHIFT 29             /* a building's step, an index of the art's steps (bits 29..31) */
#define BLD_STEPS 4                  /* the steps in the art: convert.py BLD_FRAMES: foundation, walls, nearly done, done */
#define BLD_WORDS 1520               /* the buildings' words a plane, all kinds together (convert.py checks it) */
#define BAR_INK 1                    /* the palette: ink (the bar's back), green1, amber2, red1 */
#define BAR_GREEN 25
#define BAR_AMBER 18
#define BAR_RED 20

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
extern const nox_u16 bld_planes[BLD_STEPS][5][BLD_WORDS];
extern const nox_u16 bld_masks[BLD_STEPS][BLD_WORDS];
extern const nox_u16 bld_off[NOX_NBLDS];          /* a kind's first word in the two tables above */
extern const nox_u16 palette_day[32];
extern const nox_u16 palette_night[32];

static const nox_u16 zero16[16] = {0};            /* the black of a tile that no one has seen */
static const nox_u8 BAYER16[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};   /* pc/view.c BAYER */
#define BAR_WRECK 6                  /* steel3: a wreck's dots */
#define BAR_WHITE 7
static unsigned long shown[WIN_W * WIN_H];        /* the key of each tile as it was drawn */
static nox_u16 shown_bar[WIN_W * WIN_H];          /* the health bar of each tile as it was drawn (bar_of), 0 none */
/* The marks of the events (pc/view.c's scorch, booms and wrecks, as dots): per tile, bits 0..1 the burnt ground (1..3), bits 2..3
   a flash (1..3, a boom or a shot, counted down a tick at a time), bit 4 a wreck. The flashes are a list of at most FLASH_MAX. */
#define MK_FLASH_SHIFT 2
#define MK_WRECK 0x10
#define FLASH_MAX 8
static nox_u8 mark_tile[NOX_TILES];
static nox_u8 shown_mark[WIN_W * WIN_H];
static nox_u16 flash_tile[FLASH_MAX];
static int flash_n;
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

/* A building's step, as pc/view.c picks its frame: the build's quarter of its time (0 to 3), then done. The art's steps are
   foundation (0), walls (1), nearly done (2) and done (3): the quarters 1 and 2 share the walls. */
static const int STAGE_STEP[4] = {0, 1, 1, 2};
static int bld_stage(nox_u8 b)
{
    int kind = b_kind[b], total = nox_b_seconds[kind] * 5 / 2, left = b_left[b], s;
    if (!left)
        return 3;
    if (total < 1)
        total = 1;
    s = (total - left) * 4 / total;
    return STAGE_STEP[s < 0 ? 0 : s > 3 ? 3 : s];
}

/* The health bar of a tile, as pc/view.c bar() draws it, in the tile's own dots (the tile's top two lines). A unit's bar is 14
   dots from its second dot, shown when it is hurt or chosen. A building's bar runs along the top row of its tiles, 4 dots
   shorter than its width, shown when it is hurt or chosen. Code 0: none; else the colour (bits 14..15: 1 green, 2 amber,
   3 red), the first dot (10..13), the end (5..9) and the lit dots' end (0..4), all in the tile. */
static nox_u16 bar_of(nox_u16 t, int x, int y, int fog, int sel_b)
{
    nox_u8 occ = m_occ[t];
    int lo, hi, lit, full, f, hp, max, colour;
    if (fog == 0 || !occ)
        return 0;
    if (occ & NOX_BLD) {
        nox_u8 b = (nox_u8)(occ & 0x7F);
        int kind = b_kind[b], px;
        if (y != b_y[b])
            return 0;
        hp = b_hp[b], max = nox_b_hp[kind];
        if (max < 1 || (hp >= max && b != sel_b))
            return 0;
        if (hp > max)
            hp = max;
        full = nox_b_w[kind] * TILE - 4;
        f = full * hp / max;
        px = (x - b_x[b]) * TILE;
        lo = 2 - px < 0 ? 0 : 2 - px;
        hi = 2 + full - px > TILE ? TILE : 2 + full - px;
        lit = 2 + f - px < 0 ? 0 : 2 + f - px > TILE ? TILE : 2 + f - px;
    } else {
        nox_u8 u = (nox_u8)(occ - 1);
        int kind = u_kind[u];
        if (u >= NOX_UPS && (fog != 2 || NOX_HIDDEN(u)))
            return 0;
        hp = u_hp[u], max = nox_u_hp[kind];
        if (max < 1)
            return 0;
        if (hp >= max && (u >= NOX_UPS || !pnl_chosen_unit(u)))
            return 0;
        if (hp > max)
            hp = max;
        full = 14;
        lo = 1, hi = 15;
        f = full * hp / max;
        lit = lo + f;
    }
    if (lo >= hi)
        return 0;
    colour = f * 2 > full ? 1 : f * 4 > full ? 2 : 3;
    return (nox_u16)((colour << 14) | (lo << 10) | (hi << 5) | lit);
}

/* The bar of a tile, by whole words: two lines, each plane's word changed where the bar is (the ink, or the colour). The
   tile's own words are what is under the bar: a tile is drawn again from the ground when its bar goes, so nothing is left. */
static void draw_bar(int tx, int ty, nox_u16 code)
{
    int colour = code >> 14, lo = (code >> 10) & 15, hi = (code >> 5) & 31, lit = code & 31, x, r, p;
    int bar_colour = colour == 1 ? BAR_GREEN : colour == 2 ? BAR_AMBER : BAR_RED;
    nox_u16 mask = 0, fill = 0;
    for (x = lo; x < hi; x++) {
        nox_u16 bit = (nox_u16)(1U << (15 - x));
        mask |= bit;
        if (x < lit)
            fill |= bit;
    }
    blit_wait();
    for (r = 0; r < 2; r++)
        for (p = 0; p < PLANES; p++) {
            nox_u16 *w = cell(p, tx, ty) + r * ROW_WORDS;
            nox_u16 ink = ((BAR_INK >> p) & 1) ? (nox_u16)(mask & ~fill) : 0;
            nox_u16 on = ((bar_colour >> p) & 1) ? fill : 0;
            *w = (nox_u16)((*w & ~mask) | ink | on);
        }
}

/* K_EDGE when a neighbour of the tile is more in sight than the tile (its fog is the edge: the dither of draw()). */
static unsigned long fog_edge_bit(int x, int y, nox_u8 fog)
{
    /* the fog is one value per cell of 2^NOX_FS tiles, so only a tile on the border of its cell has a neighbour that may differ */
    int inner = (1 << NOX_FS) - 1;
    if (fog >= 2)
        return 0;
    if ((x & inner) == 0 && x > 0 && (s_fog[0][NOX_CELL(x - 1, y)] > fog))
        return K_EDGE;
    if ((x & inner) == inner && x < NOX_W - 1 && (s_fog[0][NOX_CELL(x + 1, y)] > fog))
        return K_EDGE;
    if ((y & inner) == 0 && y > 0 && (s_fog[0][NOX_CELL(x, y - 1)] > fog))
        return K_EDGE;
    if ((y & inner) == inner && y < NOX_W - 1 && (s_fog[0][NOX_CELL(x, y + 1)] > fog))
        return K_EDGE;
    return 0;
}

/* The key of a tile of the window: what it shows now. Equal keys show the same picture. */
static unsigned long want(nox_u16 t, int x, int y, const nox_u8 *fog_row, unsigned long step)
{
    nox_u8 fog = fog_row[x >> NOX_FS];
    nox_u8 occ;
    unsigned long k = fog_edge_bit(x, y, fog);

    if (fog == 0 && !k)
        return 0;
    k |= (unsigned long)fog | ((unsigned long)(m_ground[t] & 7) << K_GROUND_SHIFT);
    if (fog == 0)
        return k;
    occ = m_occ[t];
    if (occ & NOX_BLD) {
        nox_u8 b = (nox_u8)(occ & 0x7F);
        int piece = (y - b_y[b]) * 3 + (x - b_x[b]);
        k |= K_BLD | ((unsigned long)b_kind[b] << 6) | ((unsigned long)piece << 11)
             | ((unsigned long)bld_stage(b) << K_STAGE_SHIFT);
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

/* A box of dots of a colour in a tile: the words of its lines (the blitter is waited for first, as in draw_bar). */
static void draw_box(int tx, int ty, int x0, int y0, int w, int h, int colour)
{
    int r, p, x;
    nox_u16 mask;
    blit_wait();
    for (r = y0; r < y0 + h; r++) {
        mask = 0;
        for (x = x0; x < x0 + w; x++)
            mask |= (nox_u16)(1U << (15 - x));
        for (p = 0; p < PLANES; p++) {
            nox_u16 *word = cell(p, tx, ty) + r * ROW_WORDS;
            *word = (nox_u16)((*word & ~mask) | (((colour >> p) & 1) ? mask : 0));
        }
    }
}

/* The mark of a tile in the window's coordinates (0 when off the map). */
static void mark_scorch(int x, int y, int w, int h, int level)
{
    int i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            int tx = x + i, ty = y + j;
            nox_u8 *m;
            if (tx < 0 || ty < 0 || tx >= NOX_W || ty >= NOX_W)
                continue;
            m = &mark_tile[ty * NOX_W + tx];
            if ((*m & 3) < level)
                *m = (nox_u8)((*m & ~3) | level);
        }
}

/* A flash of a tile for its stage: it is listed once, and the list is counted down each tick (flash_count). */
static void flash_at(int x, int y, int stage)
{
    int i;
    nox_u8 *m;
    if (x < 0 || y < 0 || x >= NOX_W || y >= NOX_W)
        return;
    m = &mark_tile[y * NOX_W + x];
    if (((*m >> MK_FLASH_SHIFT) & 3) < stage)
        *m = (nox_u8)((*m & ~(3 << MK_FLASH_SHIFT)) | (stage << MK_FLASH_SHIFT));
    for (i = 0; i < flash_n; i++)
        if (flash_tile[i] == y * NOX_W + x)
            return;
    if (flash_n < FLASH_MAX)
        flash_tile[flash_n++] = (nox_u16)(y * NOX_W + x);
}

/* The events of the last tick: the burnt ground, the wrecks, the booms and the shots' flashes (pc/view.c view_events, cheaply). */
static void events_read(void)
{
    int i;
    for (i = 0; i < g_nev; i++) {
        int what = g_ev[i][0], a = g_ev[i][1], b = g_ev[i][2], c = g_ev[i][3];
        switch (what) {
        case NOX_EV_DIE:
            if (a & NOX_BLD) {
                int k = a & 0x7F;
                mark_scorch(b, c, nox_b_w[k], nox_b_h[k], 2);
                flash_at(b + nox_b_w[k] / 2, c + nox_b_h[k] / 2, 3);
            } else {
                mark_scorch(b, c, 1, 1, 1);
                if (b >= 0 && c >= 0 && b < NOX_W && c < NOX_W)
                    mark_tile[c * NOX_W + b] |= MK_WRECK;
                flash_at(b, c, 3);
            }
            break;
        case NOX_EV_BIG:
            mark_scorch(b, c, 2, 2, 2);
            flash_at(b, c, 3);
            break;
        case NOX_EV_SHOT:                       /* a: who, b: the target (a unit, or a building with NOX_BLD) */
            if (b & NOX_BLD)
                flash_at(b_x[b & 0x7F], b_y[b & 0x7F], 1);
            else if (b < NOX_UNITS)
                flash_at(u_x[b], u_y[b], 1);
            break;
        default:
            break;
        }
    }
}

/* Each tick: the flashes go down a stage, and a flash at stage 0 is taken off the list. */
static void flash_count(void)
{
    int i = 0;
    while (i < flash_n) {
        nox_u8 *m = &mark_tile[flash_tile[i]];
        int stage = (*m >> MK_FLASH_SHIFT) & 3;
        stage = stage > 0 ? stage - 1 : 0;
        *m = (nox_u8)((*m & ~(3 << MK_FLASH_SHIFT)) | (stage << MK_FLASH_SHIFT));
        if (!stage) {
            flash_tile[i] = flash_tile[--flash_n];
            continue;
        }
        i++;
    }
}

/* A new war: no burnt ground, wrecks or flashes. */
static void marks_clear(void)
{
    int i;
    for (i = 0; i < NOX_TILES; i++)
        mark_tile[i] = 0;
    flash_n = 0;
}

/* The dither at the edge of the fog (pc/view.c dither): the dots of the Bayer pattern below thr are black in every plane. */
static void dither_edge(int tx, int ty, int thr)
{
    /* The pattern repeats every 4 dots and 4 lines: 4 dots per line are worked out, then repeated 4 times in the word. */
    nox_u8 nib[4];
    int r, x, p;
    blit_wait();
    for (r = 0; r < 4; r++) {
        nib[r] = 0;
        for (x = 0; x < 4; x++)
            if (BAYER16[r * 4 + x] < thr)
                nib[r] |= (nox_u8)(1U << (3 - x));
    }
    for (r = 0; r < TILE; r++) {
        nox_u16 off = (nox_u16)(nib[r & 3] * 0x1111U);
        for (p = 0; p < PLANES; p++) {
            nox_u16 *w = cell(p, tx, ty) + r * ROW_WORDS;
            *w = (nox_u16)(*w & ~off);
        }
    }
}

static void draw(int tx, int ty, unsigned long k, nox_u16 bar, nox_u8 mark)
{
    int p, g = (int)((k >> K_GROUND_SHIFT) & 7), fog = (int)(k & K_FOG), edge = (k & K_EDGE) != 0;
    int base = g == NOX_G_BOULDER ? NOX_G_DUST : g;
    unsigned long before = PROFILE_CLOCK();

    for (p = 0; p < PLANES; p++) {
        const nox_u16 *src;
        if (fog == 0 && !edge)
            src = zero16;
        else if (fog == 1 && !edge)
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
        int kind = (int)((k >> 6) & 31), piece = (int)((k >> 11) & 7), stage = (int)((k >> K_STAGE_SHIFT) & 7);
        int wide = nox_b_w[kind], px = piece % 3, py = piece / 3;
        int off = py * TILE * wide + px + bld_off[kind];
        for (p = 0; p < PLANES; p++)
            blit_cookie(bld_masks[stage] + off, bld_planes[stage][p] + off, cell(p, tx, ty), (wide - 1) * 2);
    }
    if (edge && fog < 2)
        dither_edge(tx, ty, fog == 0 ? 8 : 4);
    if (fog && (mark & 3))
        dither_edge(tx, ty, 3 * (mark & 3));                 /* burnt ground: a dark dither, deeper at each level */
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
    if (fog && (mark & MK_WRECK))
        draw_box(tx, ty, 6, 9, 4, 2, BAR_WRECK);
    if (fog && ((mark >> MK_FLASH_SHIFT) & 3)) {
        int stage = (mark >> MK_FLASH_SHIFT) & 3;
        if (stage == 3)
            draw_box(tx, ty, 5, 5, 6, 6, BAR_RED);
        else if (stage == 2)
            draw_box(tx, ty, 6, 6, 4, 4, BAR_AMBER);
        else
            draw_box(tx, ty, 7, 7, 2, 2, BAR_WHITE);
    }
    PROFILE_ADD(PROFILE_UNITS, before);
    if (bar)
        draw_bar(tx, ty, bar);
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

static void redraw(void)
{
    int tx, ty, sel_b = pnl_chosen_building(), inner = (1 << NOX_FS) - 1;
    unsigned long step = ((scr_frames() / UNIT_STEP) & 1) << 24;
    unsigned long *last = shown;
    nox_u16 *last_bar = shown_bar;
    nox_u8 *last_mark = shown_mark;

    if (!need_draw && step == drawn_step)
        return;
    need_draw = 0;
    drawn_step = step;
    find_place_state();
    for (ty = 0; ty < WIN_H; ty++) {
        int y = cam_y + ty;
        nox_u16 t = NOX_TILE(cam_x, y);
        const nox_u8 *fog_row = &s_fog[0][NOX_CELL(0, y)];
        for (tx = 0; tx < WIN_W; tx++, t++, last++, last_bar++, last_mark++) {
            unsigned long before = PROFILE_CLOCK();
            int x = cam_x + tx;
            nox_u8 fog = fog_row[x >> NOX_FS];
            unsigned long k;
            nox_u16 bar;
            nox_u8 mark;
            /* an unseen, empty tile inside its fog cell that shows nothing now and showed nothing: nothing to do */
            if (fog == 0 && !m_occ[t] && !mark_tile[t] && !*last && !*last_bar && !*last_mark && (x & inner) != 0
                && (x & inner) != inner && (y & inner) != 0 && (y & inner) != inner)
                continue;
            k = want(t, x, y, fog_row, step);
            /* most tiles have no bar: the call is skipped for the unseen and the empty ones */
            bar = fog == 0 || !m_occ[t] ? 0 : bar_of(t, x, y, fog, sel_b);
            mark = mark_tile[t];
            PROFILE_ADD(PROFILE_SCAN, before);
            if (k != *last || bar != *last_bar || mark != *last_mark) {
                draw(tx, ty, k, bar, mark);
                *last = k;
                *last_bar = bar;
                *last_mark = mark;
            }
        }
        in_poll();
    }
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
            shown_bar[y * WIN_W + x] = (x + dx < 0 || x + dx >= WIN_W || y + dy < 0 || y + dy >= WIN_H)
                ? 0 : shown_bar[(y + dy) * WIN_W + x + dx];
            shown_mark[y * WIN_W + x] = (x + dx < 0 || x + dx >= WIN_W || y + dy < 0 || y + dy >= WIN_H)
                ? 0 : shown_mark[(y + dy) * WIN_W + x + dx];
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
    if (top > SCR_BAND_MAX)
        top = SCR_BAND_MAX;
    if (bottom > SCR_BAND_MAX)
        bottom = SCR_BAND_MAX;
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
    marks_clear();
    forget_all();
    night_top = night_bottom = -1;
    next_tick = war_fields = 0;
    ticks = 0;
    limit = tick_limit;
    scr_palette(palette_day, palette_night);
    panel_begin();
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

/* A tick of the rules, and (test builds) what the told words keep of it. */
static void tick(void)
{
    flash_count();
    WAR_TICK();
    events_read();
    sfx_tick();
    ticks++;
#ifdef WAR_TEST
    if (ticks % CHECK_EVERY == 0)
        told[TELL_FIRST + ticks / CHECK_EVERY - 1] = nox_checksum();
#endif
    need_draw = 1;
}

void war_frame(void)
{
    int spd, nx, ny, dirty, x, y;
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
    dirty = need_draw;
    redraw();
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
        if (dirty)
            mini_rows_left = MM_DOTS;
        if (dirty || (!spd && mini_rows_left > 0)) {
            before = PROFILE_CLOCK();
            mm_frame(&cv, 0, MM_ROWS, cam_x, cam_y);
            PROFILE_ADD(PROFILE_MAP, before);
            mini_rows_left -= MM_ROWS;
        }
    }
    before = PROFILE_CLOCK();
    paint_night();
    PROFILE_ADD(PROFILE_NIGHT, before);
}
