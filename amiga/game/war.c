/* The war on the Amiga without its operating system (OCS): the war shown and scrolled, and the rules ticked.

   The rules run in war_frame, one tick every TICK_FRAMES pictures (ten a second when the picture keeps up; a tick that is
   late makes the war later, it never makes it wrong). The picture is a window of WIN_W x WIN_H tiles of 16 x 16 dots, the
   window at (0, 16) on the screen (320 x 256: a top line of 16 dots, the panel at the right, a bottom line of 16 dots), over
   the 32 x 32 tiles of the map. Every tile of the window has a key that says what it shows
   (its fog, its ground, a building's kind and piece, a unit's kind, direction and step); a tile is drawn only when its key
   has changed since it was drawn. When the window moves, every key is new.

   Units and buildings are cookie cut by the blitter (D = A and B or not A and C, A the mask). The night is the copper's:
   a band of the night colours, where the rules' night lies on the screen (scr_night, screen.c).

   The caller starts the rules (war_start in setup.c, or a mission), calls war_begin once, then war_frame in a loop.
   Test builds (WAR_TEST, war_check.c) time the ticks and write the told words (amiga/bench/tell.h). */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "input.h"
#include "screen.h"
#include "war.h"

#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define DMACONR 0x002
#define PLANES SCR_PLANES
#define LAST_BAND_LINE 211           /* the copper waits are 8 bits: lines past 255 cannot change colour */
#define TICK_FRAMES 5                /* 10 ticks a second at 50 pictures */
#define CATCH_UP 3                   /* ticks a picture may run at once to catch up with the clock */
#define UNIT_STEP 8                  /* pictures between two steps of a unit's walk */
#define CHECK_EVERY 100              /* test builds: a checksum told every 100 ticks */
#define SHOWN_NONE 0xFFFFFFFFUL      /* a key no tile has: the tile is drawn */
#define K_FOG 0x3UL                  /* 0 never seen (black), 1 seen before (darker ground), 2 seen now */
#define K_BLD 0x20UL                 /* a building: its kind in bits 6..10, its piece in bits 11..13 */
#define K_UNIT 0x8000UL              /* a unit: its kind in bits 16..20, direction 21..23, step 24 */
#define K_SEL 0x4000000UL            /* one of ours that is chosen (sel): the corners of the selection */

#ifdef WAR_TEST
#define WAR_TICK amiga_tick          /* timed by the CIA (tell.c) */
#else
#define WAR_TICK nox_tick
#endif

/* Test builds time the parts of a picture with timer A (tell_clock16): each part is short, so one wrap is taken off the
   difference, and the cost of the two reads is taken off each part (part_over, measured at war_begin). The parts count E-clock
   units: scan (the tiles' keys), ground (the ground's blits), units (buildings, units and the selection), waits (the beam),
   hand (mouse and keys) and night (the copper's band). */
#ifdef WAR_TEST
static unsigned long part_time[PART_COUNT];
static unsigned long part_n[PART_COUNT];
static long part_over;
#define PART_NOW() tell_clock16()
#define PART_ADD(i, t0) do { long d_ = (long)((tell_clock16() - (t0)) & 0xFFFFu) - part_over; \
    part_time[i] += d_ > 0 ? (unsigned long)d_ : 0; part_n[i]++; } while (0)
#else
#define PART_NOW() 0u
#define PART_ADD(i, t0) ((void)(t0))
#endif

unsigned long war_part(int i)     /* test builds: the E-clock units of a part so far; 0 otherwise */
{
#ifdef WAR_TEST
    return i >= 0 && i < PART_COUNT ? part_time[i] : 0;
#else
    (void)i;
    return 0;
#endif
}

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
static unsigned long ticks;                       /* the ticks the rules have run */
static unsigned long moved_at[NOX_UNITS];         /* the tick a unit last stood on another tile */
static nox_u8 seen_x[NOX_UNITS], seen_y[NOX_UNITS];   /* where each unit stood at the last tick */
#define WALK_TICKS 2                 /* a unit that moved within this many ticks walks (its step shows); else it stands */
int cam_x, cam_y;                 /* war.h */
nox_u8 sel[NOX_UPS];              /* war.h */
/* the corners of a selection: colour 15 (planes 0 to 3, the same mask), nothing in plane 4 */
static const nox_u16 sel_mask[16] = {
    0xFFFF, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001,
    0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0xFFFF
};
static const nox_u16 sel_zero[16] = {0};

static void set_pointer(int reg, const void *p)
{
    unsigned long a = (unsigned long)p;
    REG(reg) = (nox_u16)(a >> 16);
    REG(reg + 2) = (nox_u16)(a & 0xFFFF);
}

static void blit_wait(void)
{
    while (REG(DMACONR) & 0x4000)  /* BBUSY */
        ;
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

static nox_u16 *cell(int plane, int tx, int ty)
{
    return &scr_bits[plane][(WIN_Y + ty * TILE) * ROW_WORDS + WIN_X / TILE + tx];
}

/* The key of a tile of the window: what it shows now. Equal keys show the same picture. */
static unsigned long want(int tx, int ty)
{
    int x = cam_x + tx, y = cam_y + ty;
    nox_u8 fog = s_fog[0][NOX_CELL(x, y)];
    nox_u16 t = NOX_TILE(x, y);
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
            unsigned long step = (ticks - moved_at[u] < WALK_TICKS) ? (scr_frames() / UNIT_STEP) & 1 : 0;
            k |= K_UNIT | ((unsigned long)u_kind[u] << 16) | ((unsigned long)(u_dir[u] & 7) << 21) | (step << 24);
            if (u < NOX_UPS && sel[u])
                k |= K_SEL;
        }
    }
    return k;
}

static void draw(int tx, int ty, unsigned long k)
{
    int p, g = (int)((k >> K_GROUND_SHIFT) & 7), fog = (int)(k & K_FOG);
    int base = g == NOX_G_BOULDER ? NOX_G_DUST : g;
    unsigned int t0 = PART_NOW();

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
    PART_ADD(PART_GROUND, t0);
    t0 = PART_NOW();
    if (fog && (k & K_BLD)) {
        int kind = (int)((k >> 6) & 31), piece = (int)((k >> 11) & 7);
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
    PART_ADD(PART_UNITS, t0);
}

/* Something a tile's key depends on has changed since the last scan: a tick (fog, ground, buildings, units), a click (the
   chosen units), the window moved, or the unit step turned. Nothing else changes a key, so the scan is skipped otherwise. */
static int need_draw;
static unsigned long drawn_step;
static unsigned long step_now(void)
{
    return (scr_frames() / UNIT_STEP) & 1;
}

void picture_changed(void)
{
    need_draw = 1;
}

static void redraw(void)
{
    int tx, ty;
    unsigned long step = step_now();

    if (!need_draw && step == drawn_step)
        return;
    need_draw = 0;
    drawn_step = step;
    for (ty = 0; ty < WIN_H; ty++)
        for (tx = 0; tx < WIN_W; tx++) {
            unsigned int t0 = PART_NOW();
            unsigned long k = want(tx, ty);
            PART_ADD(PART_SCAN, t0);
            if (k != shown[ty * WIN_W + tx]) {
                draw(tx, ty, k);
                shown[ty * WIN_W + tx] = k;
            }
        }
}

/* The picture moves by one tile: the window's rows are copied by the blitter, in the direction that does not overwrite
   what is still to be copied (a move to the right or down copies upwards; to the left or up, the blitter goes backwards:
   DESC, with negative modulos). The tiles that come in at the edge are new (SHOWN_NONE) and are drawn by the next scan.
   The keys move with the picture: a tile's key says what it shows, and that does not change with the window. */
static void scroll_plane_x(int dx)
{
    int p, words = WIN_W - 1, lines = WIN_H * TILE;
    int mod = ROW_WORDS * 2 - words * 2;
    for (p = 0; p < PLANES; p++) {
        if (dx > 0) {
            blit_wait();
            REG(BLTCON0) = 0x09F0;
            REG(BLTCON1) = 0;
            REG(BLTAMOD) = (nox_u16)mod;
            REG(BLTDMOD) = (nox_u16)mod;
            set_pointer(BLTAPTH, cell(p, 1, 0));
            set_pointer(BLTDPTH, cell(p, 0, 0));
        } else {
            blit_wait();
            REG(BLTCON0) = 0x09F0;
            REG(BLTCON1) = 0x0002;                       /* DESC */
            REG(BLTAMOD) = (nox_u16)(-mod);
            REG(BLTDMOD) = (nox_u16)(-mod);
            set_pointer(BLTAPTH, cell(p, WIN_W - 2, WIN_H - 1) + (TILE - 1) * ROW_WORDS);   /* the last word of the rect */
            set_pointer(BLTDPTH, cell(p, WIN_W - 1, WIN_H - 1) + (TILE - 1) * ROW_WORDS);
        }
        REG(BLTAFWM) = 0xFFFF;
        REG(BLTALWM) = 0xFFFF;
        REG(BLTSIZE) = (nox_u16)((lines << 6) | words);
    }
}

static void scroll_plane_y(int dy)
{
    int p, words = WIN_W, lines = (WIN_H - 1) * TILE;
    int mod = ROW_WORDS * 2 - words * 2;
    for (p = 0; p < PLANES; p++) {
        blit_wait();
        REG(BLTCON0) = 0x09F0;
        REG(BLTAFWM) = 0xFFFF;
        REG(BLTALWM) = 0xFFFF;
        if (dy > 0) {
            REG(BLTCON1) = 0;
            REG(BLTAMOD) = (nox_u16)mod;
            REG(BLTDMOD) = (nox_u16)mod;
            set_pointer(BLTAPTH, cell(p, 0, 1));
            set_pointer(BLTDPTH, cell(p, 0, 0));
        } else {
            REG(BLTCON1) = 0x0002;                       /* DESC */
            REG(BLTAMOD) = (nox_u16)(-mod);
            REG(BLTDMOD) = (nox_u16)(-mod);
            set_pointer(BLTAPTH, cell(p, 0, WIN_H - 2) + (TILE - 1) * ROW_WORDS);       /* the last line of the rect */
            set_pointer(BLTDPTH, cell(p, 0, WIN_H - 1) + (TILE - 1) * ROW_WORDS);
        }
        REG(BLTSIZE) = (nox_u16)((lines << 6) | words);
    }
}

/* The keys follow the picture: a tile takes the key of the tile it was over before the move. */
static void shift_keys(int dx, int dy)
{
    int tx, ty;
    if (dx > 0)
        for (ty = 0; ty < WIN_H; ty++)
            for (tx = 0; tx < WIN_W - 1; tx++)
                shown[ty * WIN_W + tx] = shown[ty * WIN_W + tx + 1];
    if (dx < 0)
        for (ty = 0; ty < WIN_H; ty++)
            for (tx = WIN_W - 1; tx > 0; tx--)
                shown[ty * WIN_W + tx] = shown[ty * WIN_W + tx - 1];
    if (dy > 0)
        for (ty = 0; ty < WIN_H - 1; ty++)
            for (tx = 0; tx < WIN_W; tx++)
                shown[ty * WIN_W + tx] = shown[(ty + 1) * WIN_W + tx];
    if (dy < 0)
        for (ty = WIN_H - 1; ty > 0; ty--)
            for (tx = 0; tx < WIN_W; tx++)
                shown[ty * WIN_W + tx] = shown[(ty - 1) * WIN_W + tx];
    if (dx > 0)
        for (ty = 0; ty < WIN_H; ty++)
            shown[ty * WIN_W + WIN_W - 1] = SHOWN_NONE;
    if (dx < 0)
        for (ty = 0; ty < WIN_H; ty++)
            shown[ty * WIN_W] = SHOWN_NONE;
    if (dy > 0)
        for (tx = 0; tx < WIN_W; tx++)
            shown[(WIN_H - 1) * WIN_W + tx] = SHOWN_NONE;
    if (dy < 0)
        for (tx = 0; tx < WIN_W; tx++)
            shown[tx] = SHOWN_NONE;
}

/* The window moves by whole tiles, kept on the map (hand.c moves it at the edge of the picture). A move of one tile across and
   one up or down is scrolled; anything more starts the picture again. */
void cam_move(int dx, int dy)
{
    int i, ox = cam_x, oy = cam_y;

    cam_x += dx;
    cam_y += dy;
    if (cam_x < 0)
        cam_x = 0;
    if (cam_x > NOX_W - WIN_W)
        cam_x = NOX_W - WIN_W;
    if (cam_y < 0)
        cam_y = 0;
    if (cam_y > NOX_W - WIN_H)
        cam_y = NOX_W - WIN_H;
    dx = cam_x - ox;
    dy = cam_y - oy;
    if (dx == 0 && dy == 0)
        return;
    if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
        if (dx)
            scroll_plane_x(dx);
        if (dy)
            scroll_plane_y(dy);
        shift_keys(dx, dy);
    } else {
        for (i = 0; i < WIN_W * WIN_H; i++)
            shown[i] = SHOWN_NONE;
    }
    need_draw = 1;
}


/* The night: the rows the core has given to the night (NOX_DARK), as a band of the copper's colours. */
static void paint_night(void)
{
    int top = WIN_Y + (NOX_W - (int)g_front - cam_y) * TILE;
    int bottom = top + NOX_SUN_ROWS * TILE;

    if (top < 0)
        top = 0;
    if (top > LAST_BAND_LINE)
        top = LAST_BAND_LINE;
    if (bottom > LAST_BAND_LINE)
        bottom = LAST_BAND_LINE;
    if (bottom < top)
        bottom = top;
    scr_night(top, bottom);
}

static unsigned long next_tick, limit;

/* The colour the frame of the screen is filled with (the top and bottom lines, the panel): the most used colour of the sand. */
static int ground_colour(void)
{
    int count[32], i, r, p, best = 0;
    for (i = 0; i < 32; i++)
        count[i] = 0;
    for (r = 0; r < TILE; r++)
        for (i = 0; i < 16; i++) {
            int c = 0, bit = 15 - i;
            for (p = 0; p < PLANES; p++)
                c |= ((ground_planes[NOX_G_SAND][p][r] >> bit) & 1) << p;
            count[c]++;
        }
    for (i = 1; i < 32; i++)
        if (count[i] > count[best])
            best = i;
    return best;
}

/* The frame of the screen, outside the window: a colour of the ground. The panel and the lines are drawn over it later. */
static void frame_fill(void)
{
    int g = ground_colour(), right = WIN_X + WIN_W * TILE, bottom = WIN_Y + WIN_H * TILE;
    scr_fill(0, 0, SCR_W, WIN_Y, g);
    scr_fill(right, WIN_Y, SCR_W - right, WIN_H * TILE, g);
    scr_fill(0, bottom, SCR_W, SCR_H - bottom, g);
}

void war_begin(unsigned long tick_limit)
{
    int i;
#ifdef WAR_TEST
    {
        long sum = 0;
        int n;
        for (n = 0; n < 64; n++) {
            unsigned int a = PART_NOW(), b = PART_NOW();
            sum += (long)((b - a) & 0xFFFFu);
        }
        part_over = sum / 64;
    }
#endif

    for (i = 0; i < WIN_W * WIN_H; i++)
        shown[i] = SHOWN_NONE;
    need_draw = 1;
    next_tick = scr_frames();
    ticks = 0;
    limit = tick_limit;
    scr_palette(palette_day, palette_night);
    frame_fill();
    hand_start();
}

unsigned long war_ticks(void)
{
    return ticks;
}

/* A tick of the rules, and (test builds) what the told words keep of it. */
static void tick(void)
{
    int u;
    WAR_TICK();
    ticks++;
    for (u = 0; u < NOX_UNITS; u++)  /* a unit that stands on another tile now has moved this tick */
        if (u_kind[u] != NOX_NONE && (u_x[u] != seen_x[u] || u_y[u] != seen_y[u])) {
            seen_x[u] = u_x[u];
            seen_y[u] = u_y[u];
            moved_at[u] = ticks;
        }
#ifdef WAR_TEST
    if (ticks % CHECK_EVERY == 0)
        told[TELL_FIRST + ticks / CHECK_EVERY - 1] = nox_checksum();
#endif
    next_tick += TICK_FRAMES;        /* the clock keeps its pace: a late tick is caught up by the next pictures */
    if (next_tick + CATCH_UP * TICK_FRAMES < scr_frames())
        next_tick = scr_frames();    /* more than CATCH_UP ticks late (a slow picture): the war goes on at its own pace */
    need_draw = 1;
}

void war_frame(void)
{
    unsigned int t0 = PART_NOW();
    scr_frame();
    PART_ADD(PART_WAIT, t0);
    t0 = PART_NOW();
    in_frame();
    hand_frame();
    PART_ADD(PART_HAND, t0);
    {
        int n = 0;
        while ((!limit || ticks < limit) && scr_frames() >= next_tick && n < CATCH_UP) {
            tick();
            n++;
        }
    }
    redraw();                        /* a tick's change is drawn in the same picture */
    t0 = PART_NOW();
    paint_night();
    PART_ADD(PART_NIGHT, t0);
}
