/* The Mare Nox picture on an Amiga without its operating system (OCS): a screen of 320 x 256 in 32 colours, five
   bitplanes, ground tiles of 16 x 16 dots, 80 units drawn with masks by the blitter, the camera scrolling in whole
   tiles, and the night as a band of darker colours that the copper paints and moves from south to north.

   Units stand on tiles and are drawn on tiles (the rules core moves them between tiles; this view does not yet).
   Every unit's cell is restored from the ground before the units are drawn again, so no picture is kept in memory
   apart from the screen. When the camera moves the whole screen is drawn again from the map.

   Counts for the test (CIA-A timer A, E clock, 709379 Hz on PAL), read from the registers when the program has
   held for a while: D0 frames, D1 all work, D2 the redraws of a camera move, D3 camera moves, D4 the units. */
#include "view.h"

#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define DMACONR 0x002
#define VPOSR 0x004
#define VHPOSR 0x006
#define COP1LCH 0x080
#define COP1LCL 0x082
#define DMACON 0x096
#define INTENA 0x09A
#define DIWSTRT 0x08E
#define DIWSTOP 0x090
#define DDFSTRT 0x092
#define DDFSTOP 0x094
#define BPLCON0 0x100
#define BPLCON1 0x102
#define BPLCON2 0x104
#define BPL1MOD 0x108
#define BPL2MOD 0x10A
#define BPL1PTH 0x0E0
#define COLOR00 0x180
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

#define CIA_TA_LO (*(volatile unsigned char *)0xBFE401)
#define CIA_TA_HI (*(volatile unsigned char *)0xBFE501)
#define CIA_CRA (*(volatile unsigned char *)0xBFEE01)

#define SCREEN_DMA 0x83C0          /* set: DMA on, bitplanes, copper, blitter */
#define FIRST_LINE 44              /* vertical start of the screen (DIWSTRT $2C81) */
#define LAST_BAND_LINE 211         /* the copper's waits stay below line 255 */
#define COPPER_WORDS 218
#define CAMERA_STEP 6              /* frames between camera moves */
#define UNIT_STEP 8                /* frames between unit moves */
#define ROW_BYTES 40
#define ROW_GAP 38                 /* bytes a blit skips to the next line of the screen after one word */

typedef struct {
    nox_u8 x, y;                   /* world tile, where it is */
    nox_u8 drawn;                  /* 1 when it is on the screen, at drawn_x, drawn_y */
    nox_u8 drawn_x, drawn_y;
    nox_u8 kind;
} Unit;

static nox_u16 screen[PLANES][ROW_WORDS * TILES_Y * TILE];
static nox_u16 copper[COPPER_WORDS];
static Unit units[COUNT_UNITS];
static nox_u8 occupied[MAP * MAP];
static int cam_x, cam_y, cam_dx = 1, cam_dy = 1, camera_turn;
static nox_u16 seed = 0x1989;

/* The test waits for the program with the told marks of the bench (amiga/bench/tell.h): the first eight words are the marks,
   written at run time, so the test finds them and starts its pictures when the program runs. */
#define TELL_MARK(i) ((nox_u16)(((i) * 0x1b35) ^ 0x4a7d))
volatile nox_u16 told[16];      /* global and volatile: the stores are never dropped (a static array that is never read is) */
static unsigned long frames, all_work, scroll_work, scroll_moves, unit_work;

static unsigned int count(void)
{
    unsigned int lo, hi;
    do {                           /* the counter runs on between the two bytes: read again when the high byte moved */
        hi = CIA_TA_HI;
        lo = CIA_TA_LO;
    } while (hi != CIA_TA_HI);
    return (hi << 8) | lo;
}

static unsigned long elapsed(unsigned int from)
{
    return (from - count()) & 0xFFFF;
}

static nox_u16 random16(void)
{
    seed = (nox_u16)(seed * 25173u + 13849u);
    return (nox_u16)(seed >> 4);
}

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

/* One word wide, sixteen lines high, from memory to the screen: a tile of one plane. */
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

/* The cookie cut: where the mask is set, the unit's dots; elsewhere the screen. D = (A and B) or (not A and C). */
static void blit_unit(const nox_u16 *mask, const nox_u16 *dots, nox_u16 *dst)
{
    blit_wait();
    REG(BLTCON0) = 0x0FCA;         /* A, B, C to D; minterm $CA */
    REG(BLTCON1) = 0;
    REG(BLTAFWM) = 0xFFFF;
    REG(BLTALWM) = 0xFFFF;
    REG(BLTAMOD) = 0;
    REG(BLTBMOD) = 0;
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

static void draw_ground(int tx, int ty)
{
    int g = world_map[cam_y + ty][cam_x + tx];
    int p;

    for (p = 0; p < PLANES; p++)
        blit_copy(ground_planes[g][p], cell(p, tx, ty));
}

static void draw_all(void)
{
    int tx, ty;

    for (ty = 0; ty < TILES_Y; ty++)
        for (tx = 0; tx < TILES_X; tx++)
            draw_ground(tx, ty);
}

static int on_screen(int x, int y, int *tx, int *ty)
{
    *tx = x - cam_x;
    *ty = y - cam_y;
    return *tx >= 0 && *tx < TILES_X && *ty >= 0 && *ty < TILES_Y;
}

static void restore(Unit *u)
{
    int tx, ty;

    if (u->drawn && on_screen(u->drawn_x, u->drawn_y, &tx, &ty)) {
        int g = world_map[u->drawn_y][u->drawn_x];
        int p;
        for (p = 0; p < PLANES; p++)
            blit_copy(ground_planes[g][p], cell(p, tx, ty));
    }
    u->drawn = 0;
}

static void draw_unit(Unit *u)
{
    int tx, ty, p, f;

    if (!on_screen(u->x, u->y, &tx, &ty))
        return;
    f = (int)((frames / UNIT_STEP) & 1);    /* the two frames of the walk */
    for (p = 0; p < PLANES; p++)
        blit_unit(unit_masks[u->kind][f], unit_planes[u->kind][f][p], cell(p, tx, ty));
    u->drawn = 1;
    u->drawn_x = u->x;
    u->drawn_y = u->y;
}

static int passable(int x, int y)
{
    return !occupied[y * MAP + x];   /* every demo ground can be walked on */
}

static void move_units(void)
{
    int i;

    for (i = 0; i < COUNT_UNITS; i++) {
        Unit *u = &units[i];
        int d = random16() & 3;
        int nx = u->x + (d == 0) - (d == 1);
        int ny = u->y + (d == 2) - (d == 3);
        if (nx < 0 || ny < 0 || nx >= MAP || ny >= MAP || !passable(nx, ny))
            continue;
        occupied[u->y * MAP + u->x] = 0;
        occupied[ny * MAP + nx] = 1;
        u->x = (nox_u8)nx;
        u->y = (nox_u8)ny;
    }
}

static void place_units(void)
{
    int i = 0;

    while (i < COUNT_UNITS) {
        int x = random16() % MAP;
        int y = random16() % MAP;
        if (!passable(x, y))
            continue;
        occupied[y * MAP + x] = 1;
        units[i].x = (nox_u8)x;
        units[i].y = (nox_u8)y;
        units[i].kind = (nox_u8)(i % UNITS);
        units[i].drawn = 0;
        i++;
    }
}

/* The camera moves one whole tile every CAMERA_STEP frames, across and then down, turning at the edges of the map. */
static int move_camera(void)
{
    if (camera_turn++ & 1) {
        cam_x += cam_dx;
        if (cam_x <= 0 || cam_x >= MAP - TILES_X)
            cam_dx = -cam_dx;
    } else {
        cam_y += cam_dy;
        if (cam_y <= 0 || cam_y >= MAP - TILES_Y)
            cam_dy = -cam_dy;
    }
    return 1;
}

/* The night: a band of NIGHT_LINES lines that rises from the bottom of the screen, two lines a frame. The copper
   switches to the night colours at its top and back at its bottom. Its waits are the only words that change. */
static void paint_night(void)
{
    int top = 256 - (int)((frames * 2) % (256 + NIGHT_LINES));
    int bottom = top + NIGHT_LINES;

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

/* The vertical line is 9 bits: VPOSR bit 0 is the top bit (VHPOSR alone has 8, so line 257 matched line 1 and a frame
   was counted twice). */
static nox_u16 vline(void)
{
    return (nox_u16)(((REG(VPOSR) & 1) << 8) | ((REG(VHPOSR) >> 8) & 0xFF));
}

static void wait_frame(void)
{
    while (vline() != 1)
        ;
    while (vline() == 1)
        ;
}

static void frame(void)
{
    unsigned int t0 = count(), t;
    int i;

    frames++;
    if (frames % CAMERA_STEP == 0) {
        unsigned int s0 = count();
        move_camera();
        draw_all();
        for (i = 0; i < COUNT_UNITS; i++)
            units[i].drawn = 0;
        scroll_work += elapsed(s0);
        scroll_moves++;
    } else {
        t = count();
        for (i = 0; i < COUNT_UNITS; i++)
            restore(&units[i]);
        unit_work += elapsed(t);
    }
    if (frames % UNIT_STEP == 0)
        move_units();
    t = count();
    for (i = 0; i < COUNT_UNITS; i++)
        draw_unit(&units[i]);
    unit_work += elapsed(t);
    paint_night();
    all_work += elapsed(t0);
}

static void hold(void)
{
    __asm__ __volatile__(
        "move.l %0,%%d0\n\t"
        "move.l %1,%%d1\n\t"
        "move.l %2,%%d2\n\t"
        "move.l %3,%%d3\n\t"
        "move.l %4,%%d4"
        : : "g"(frames), "g"(all_work), "g"(scroll_work), "g"(scroll_moves), "g"(unit_work)
        : "d0", "d1", "d2", "d3", "d4");
}

int main(void)
{
    int i;

    REG(INTENA) = 0x7FFF;
    REG(DMACON) = 0x7FFF;
    for (i = 0; i < 8; i++)
        told[i] = TELL_MARK(i);
    REG(BPLCON0) = 0x5200;          /* five planes, colour */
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
    place_units();
    /* the blitter must run before the first blit waits for it: with its DMA off, blit_wait would spin for ever */
    REG(DMACON) = SCREEN_DMA;
    draw_all();
    for (i = 0; i < COUNT_UNITS; i++)
        draw_unit(&units[i]);
    /* the timer, as the bench has it */
    CIA_CRA = 0x00;
    CIA_TA_LO = 0xFF;
    CIA_TA_HI = 0xFF;
    CIA_CRA = 0x10;
    CIA_CRA = 0x01;

    while (frames < FRAMES_TO_HOLD) {
        wait_frame();
        frame();
    }
    told[8] = 1;                     /* word 8 is 1 when the frames are done (the test waits for it: a frame can take longer than 20 ms) */
    for (;;)
        hold();
    return 0;
}
