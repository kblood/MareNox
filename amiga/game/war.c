/* The war on an Amiga without its operating system (OCS): step 1 of docs/AMIGA.md, the war shown and scrolled.

   The rules run in the main loop, one tick every TICK_FRAMES pictures (ten a second when the picture keeps up; a
   tick that is late makes the war later, it never makes it wrong). The picture is a window of WIN_W x WIN_H tiles of
   16 x 16 dots, the whole screen (320 x 256), over the 32 x 32 tiles of the map. Every tile of the window has a key
   that says what it shows (its fog, its ground, a building's kind and piece, a unit's kind, direction and step); a tile
   is drawn only when its key has changed since it was drawn. When the window moves, every key is new.

   Units and buildings are cookie cut by the blitter (D = A and B or not A and C, A the mask). The night is the copper's:
   a band of the night colours, where the rules' night lies on the screen.

   Told words (amiga/bench/tell.h): word 8 is 1 when the 600 ticks are done, 9 and 10 the CIA time of the rules,
   11 the ticks, 12 the count, 13.. the checksums every 100 ticks. After the 600 ticks the program holds (as the bench does)
   so that the test can read the time from D0. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "setup.h"
#include "war.h"




#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define DMACONR 0x002
#define VPOSR 0x004
#define VHPOSR 0x006
#define COP1LCH 0x080
#define COP1LCL 0x082
#define DMACON 0x096
#define BPLCON0 0x100
#define BPLCON1 0x102
#define BPLCON2 0x104
#define BPL1MOD 0x108
#define BPL2MOD 0x10A
#define BPL1PTH 0x0E0
#define COLOR00 0x180
#define DIWSTRT 0x08E
#define DIWSTOP 0x090
#define DDFSTRT 0x092
#define DDFSTOP 0x094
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

#define PLANES 5
#define ROW_WORDS 20                 /* a line of one plane: 40 bytes */
#define SCREEN_LINES 256
#define ROW_GAP 38                   /* bytes a blit skips after one word to reach the next line of the screen */
#define FIRST_LINE 44                /* the first line of the screen (DIWSTRT $2C81) */
#define LAST_BAND_LINE 211           /* the copper's waits are 8 bits: lines past 255 cannot change colour */
#define COPPER_WORDS 218
#define SCREEN_DMA 0x83E0            /* DMA on, bitplanes, copper, blitter, sprites (the pointer) */
#define TICK_FRAMES 5                /* 10 ticks a second at 50 pictures */
#define UNIT_STEP 8                  /* pictures between two steps of a unit's walk */
#define WAR_TICKS 600
#define CHECK_EVERY 100
#define SHOWN_NONE 0xFFFFFFFFUL      /* a key no tile has: the tile is drawn */

/* what the picture shows of a tile, in one long (see want()) */
#define K_FOG 0x3UL                  /* 0 never seen (black), 1 seen before (darker ground), 2 seen now */
#define K_GROUND_SHIFT 2             /* NOX_G_* in bits 2..4 */
#define K_BLD 0x20UL                 /* a building: its kind in bits 6..10, its piece in bits 11..13 */
#define K_UNIT 0x8000UL              /* a unit: its kind in bits 16..20, direction 21..23, step 24 */
#define K_SEL 0x4000000UL            /* one of ours that is chosen (sel): the corners of the selection */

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

static nox_u16 screen[PLANES][ROW_WORDS * SCREEN_LINES];
static nox_u16 copper[COPPER_WORDS];
static const nox_u16 zero16[16] = {0};            /* the black of a tile that no one has seen */
static unsigned long shown[WIN_W * WIN_H];        /* the key of each tile as it was drawn */
int cam_x, cam_y;                 /* war.h */
nox_u8 sel[NOX_UPS];              /* war.h */
/* the corners of a selection: colour 15 (planes 0 to 3, the same mask), nothing in plane 4 */
static const nox_u16 sel_mask[16] = {
    0xFFFF, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001,
    0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0xFFFF
};
static const nox_u16 sel_zero[16] = {0};
static unsigned long frames, next_tick, ticks;
static int war_done;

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
    return &screen[plane][(ty * TILE) * ROW_WORDS + tx];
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
            unsigned long step = (frames / UNIT_STEP) & 1;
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
}

/* Something a tile's key depends on has changed since the last scan: a tick (fog, ground, buildings, units), a click (the
   chosen units), the window moved, or the unit step turned. Nothing else changes a key, so the scan is skipped otherwise. */
static int need_draw;
static unsigned long drawn_step;

void picture_changed(void)
{
    need_draw = 1;
}

static void redraw(void)
{
    int tx, ty;
    unsigned long step = (frames / UNIT_STEP) & 1;

    if (!need_draw && step == drawn_step)
        return;
    need_draw = 0;
    drawn_step = step;
    for (ty = 0; ty < WIN_H; ty++)
        for (tx = 0; tx < WIN_W; tx++) {
            unsigned long k = want(tx, ty);
            if (k != shown[ty * WIN_W + tx]) {
                draw(tx, ty, k);
                shown[ty * WIN_W + tx] = k;
            }
        }
}

/* The window moves by whole tiles, kept on the map (hand.c moves it at the edge of the picture). Every tile is new then. */
void cam_move(int dx, int dy)
{
    int i;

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
    for (i = 0; i < WIN_W * WIN_H; i++)
        shown[i] = SHOWN_NONE;
    need_draw = 1;
}

/* The night: the rows the core has given to the night (NOX_DARK), as a band of the copper's colours. */
static void paint_night(void)
{
    int top = (NOX_W - (int)g_front - cam_y) * TILE;
    int bottom = top + NOX_SUN_ROWS * TILE;

    if (top < 0)
        top = 0;
    if (top > LAST_BAND_LINE)
        top = LAST_BAND_LINE;
    if (bottom > LAST_BAND_LINE)
        bottom = LAST_BAND_LINE;
    if (bottom < top)
        bottom = top;
    copper[84] = (nox_u16)(((FIRST_LINE + top) << 8) | 1);
    copper[150] = (nox_u16)(((FIRST_LINE + bottom) << 8) | 1);
}

static void build_copper(void)
{
    int i, p, c = 0;
    unsigned long a;

    for (p = 0; p < PLANES; p++) {
        a = (unsigned long)screen[p];
        copper[c++] = (nox_u16)(BPL1PTH + 4 * p);
        copper[c++] = (nox_u16)(a >> 16);
        copper[c++] = (nox_u16)(BPL1PTH + 4 * p + 2);
        copper[c++] = (nox_u16)(a & 0xFFFF);
    }
    /* 20: the day colours; 84: the top of the night; 86: the night colours; 150: the bottom; 152: the day again */
    for (i = 0; i < 32; i++) {
        copper[20 + 2 * i] = (nox_u16)(COLOR00 + 2 * i);
        copper[21 + 2 * i] = palette_day[i];
        copper[86 + 2 * i] = (nox_u16)(COLOR00 + 2 * i);
        copper[87 + 2 * i] = palette_night[i];
        copper[152 + 2 * i] = (nox_u16)(COLOR00 + 2 * i);
        copper[153 + 2 * i] = palette_day[i];
    }
    copper[84] = (nox_u16)(((FIRST_LINE + LAST_BAND_LINE) << 8) | 1);
    copper[85] = 0xFFFE;
    copper[150] = (nox_u16)(((FIRST_LINE + LAST_BAND_LINE) << 8) | 1);
    copper[151] = 0xFFFE;
    copper[216] = 0xFFFF;
    copper[217] = 0xFFFE;
}

/* The line of the beam: 9 bits, bit 8 in VPOSR bit 0 (VHPOSR gives the other 8). Line 1 and line 257 both have 1 in the
   8 bits of VHPOSR, so the loop used to run twice a picture; one picture is one pass now. */
static nox_u16 vpos(void)
{
    return (nox_u16)(((REG(VPOSR) & 1) << 8) | ((REG(VHPOSR) >> 8) & 0xFF));
}

static void wait_frame(void)
{
    while (vpos() != 1)
        ;
    while (vpos() == 1)
        ;
}

static void setup_screen(void)
{
    int i;

    REG(BPLCON0) = 0x5200;           /* five planes, colour */
    REG(BPLCON1) = 0;
    REG(BPLCON2) = 0;
    REG(BPL1MOD) = 0;
    REG(BPL2MOD) = 0;
    REG(DIWSTRT) = 0x2C81;
    REG(DIWSTOP) = 0x2CC1;
    REG(DDFSTRT) = 0x0038;
    REG(DDFSTOP) = 0x00D0;
    build_copper();
    set_pointer(COP1LCH, copper);
    for (i = 0; i < 32; i++)
        REG(COLOR00 + 2 * i) = palette_day[i];
}

/* A tick of the rules, and what the told words keep of it. */
static void tick(void)
{
    amiga_tick();
    ticks++;
    if (ticks % CHECK_EVERY == 0)
        told[TELL_FIRST + ticks / CHECK_EVERY - 1] = nox_checksum();
    next_tick = frames + TICK_FRAMES;
    need_draw = 1;
}

/* The end: the time is final, and the processor holds at once, so the test reads the registers in the hold. D0 is the time of
   the rules, D1 the orders the hand gave, D2 the clicks that chose (the test prints them in the registers). Before, the hold
   came after a whole picture's redraw, and the test read the registers in the redraw: a time of 0 in D0 (run 52262601505). */
static void war_hold(void)
{
    __asm__ __volatile__("moveq #0,%%d1\n\tmove.w %0,%%d1\n\tmoveq #0,%%d2\n\tmove.w %1,%%d2"
                         : : "g"(told[TELL_ORDERS]), "g"(told[TELL_CHOICE]) : "d1", "d2");
    tell_hold();
}

int main(void)
{
    tell_start();                    /* no operating system: its interrupts and DMA are off, the CIA counts */
    setup_screen();
    war_start();
    {
        int i;
        for (i = 0; i < WIN_W * WIN_H; i++)
            shown[i] = SHOWN_NONE;
    }
    hand_start();
    need_draw = 1;
    REG(DMACON) = SCREEN_DMA;
    frames = 0;
    next_tick = 0;
    ticks = 0;
    war_done = 0;
    while (!war_done) {
        wait_frame();
        frames++;
        hand_frame();
        if (ticks < WAR_TICKS && frames >= next_tick)
            tick();
        redraw();                    /* the last tick is drawn too, before the end */
        paint_night();
        if (ticks == WAR_TICKS)
            war_done = 1;
    }
    told[TELL_COUNT] = WAR_TICKS / CHECK_EVERY;
    tell_done();                     /* sets told word 8: the test then reads the registers in war_hold */
    for (;;)
        war_hold();
    return 0;
}
