/* The play test's replay on the PC (amiga/test-play/run.py builds it with clang and the sanitizers).
   The war is the Amiga's free war on easy (game/play.h): the same calls as camp_free_war, the same panel and hand calls
   (pnl_do, pnl_hit, pnl_cell_xy, the minimap and the keys), and one step of the rules per tick, as war.c does it. The steps
   are: the BUILD tab, the power building on a green square, the producer on a green square, the MAKE tab and two troopers,
   the two troopers chosen by a double click, the attack key and the minimap to the enemy's main building, a right click on it,
   then the fight until an own unit fires. Each step is written to the replay with the tick it is made at; the Amiga's orders
   (amiga/make.py play_orders) wait for that tick and then click, and wait for the told words this program checks here.

   usage: play_test <built> <replay>   built: panel-mandate.bin, font, words, words_ids.h (amiga/view/convert.py --panel)
                                       replay: the file the steps are written to */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/nox.h"
#include "../../core/maps/maps.h"
#include "../bench/tell.h"
#include "../game/minimap.h"
#include "../game/panel.h"
#include "../game/play.h"
#include "words_ids.h"

/* the host's copy of the told words (the Amiga's are bench/tell.c's): play_tell in panel.c writes them each tick */
nox_u16 told[TELL_WORDS];

#define SETTLE_TICKS 40           /* ticks between two steps: the Amiga's pointer moves in that time */
#define LIMIT 6000                /* ticks a wait may take */
#define PICTURE_MIN 8             /* colours a picture needs (the whole screen: the map, the panel and the top line) */

/* ---- the files ---- */
static nox_u8 *read_file(const char *dir, const char *name, unsigned long *n)
{
    char path[400];
    FILE *f;
    nox_u8 *buf;
    long size;
    sprintf(path, "%s/%s", dir, name);
    f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (nox_u8 *)malloc((size_t)size + 1);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) { printf("cannot read %s\n", path); exit(2); }
    fclose(f);
    *n = (unsigned long)size;
    return buf;
}

static const nox_u8 *wd_ptr[AW_COUNT][2];
static int wd_len[AW_COUNT][2];

static void parse_words(const nox_u8 *d, unsigned long n)
{
    unsigned long at = 2;
    int i, j, l;
    int count = (d[0] << 8) | d[1];
    if (count != AW_COUNT) { printf("words: %d words, the ids say %d\n", count, AW_COUNT); exit(2); }
    for (i = 0; i < count; i++) {
        for (j = 0; j < 2; j++) {
            if (at + 2 > n) { printf("words: cut\n"); exit(2); }
            l = (d[at] << 8) | d[at + 1];
            at += 2;
            if (at + (unsigned long)l > n) { printf("words: cut at word %d\n", i); exit(2); }
            wd_ptr[i][j] = d + at;
            wd_len[i][j] = l;
            at += (unsigned long)l;
        }
    }
}

static const nox_u8 *word_fn(int id, int lang, int *n)
{
    if (id < 0 || id >= AW_COUNT) { *n = 0; return 0; }
    *n = wd_len[id][lang ? 1 : 0];
    return wd_ptr[id][lang ? 1 : 0];
}

/* ---- the replay and the checks ---- */
static FILE *rep;
static int checks, fails;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) fails++;
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
}

/* one tick of the rules, as war.c's tick: the rules, then the panel's tick (which keeps the told words) */
static void step(void)
{
    nox_tick();
    pnl_tip_tick();
}

static void settle(void)
{
    int i;
    for (i = 0; i < SETTLE_TICKS; i++) step();
}

/* the tick the next replay line is made at: the Amiga's orders wait for it, then act */
static void at_tick(void)
{
    fprintf(rep, "tick %d\n", nox_ticks());
}

static void click(int x, int y, int buttons)
{
    at_tick();
    fprintf(rep, "click %d %d %s\n", x, y, (buttons & PNL_RIGHT) ? "right" : "left");
    pnl_do(x, y, buttons);
}

static void double_click(int x, int y)
{
    at_tick();
    fprintf(rep, "double %d %d\n", x, y);
    pnl_do(x, y, PNL_LEFT);
    pnl_do(x, y, PNL_LEFT | PNL_DBL);
}

static void key(int c)
{
    at_tick();
    fprintf(rep, "key %c\n", c);
    pnl_key(c, 0);
}

static void picture(const char *name, int colours)
{
    at_tick();
    fprintf(rep, "picture %s %d\n", name, colours);
}

/* a told word the Amiga must show: the orders wait for it, and the host has it now */
static void told_is(int word, int value, const char *what)
{
    fprintf(rep, "told %d %d\n", word, value);
    check(told[word] == value, what);
}

/* ---- the panel's helpers (the same as amiga/test-panel/panel_test.c) ---- */
static int tile_xy(int tx, int ty, int *x, int *y)
{
    int cx, cy;
    pnl_cam(&cx, &cy);
    if (tx < cx || ty < cy || tx >= cx + PNL_WIN_W || ty >= cy + PNL_WIN_H) return 0;
    *x = PNL_WIN_X + (tx - cx) * PNL_TILE + PNL_TILE / 2;
    *y = PNL_WIN_Y + (ty - cy) * PNL_TILE + PNL_TILE / 2;
    return 1;
}

/* the cell that offers (act, kind) on the first page of the list (the Amiga's list is not scrolled); -1 when it is not there */
static int find_cell(int act, int kind)
{
    int c, a, k, r;
    for (c = 0; c < PNL_CELLS; c++)
        if (pnl_cell_item(c, &a, &k, &r) && a == act && k == kind) return c;
    return -1;
}

static int click_cell(int act, int kind)
{
    int c = find_cell(act, kind), x, y, code;
    if (c < 0) return 0;
    code = PNL_HIT_CELL + c;
    if (!pnl_cell_xy(code, &x, &y) || pnl_hit(x, y) != code) return 0;
    click(x, y, PNL_LEFT);
    return 1;
}

static int click_tab(int tab)
{
    int code = PNL_HIT_TAB_BUILD + tab, x, y;
    if (!pnl_cell_xy(code, &x, &y) || pnl_hit(x, y) != code) return 0;
    click(x, y, PNL_LEFT);
    return 1;
}

static int count_own_bld(int kind)
{
    int b, n = 0;
    for (b = 0; b < NOX_BLDS; b++) if (b_kind[b] == kind && !NOX_BSLOT(b)) n++;
    return n;
}

static int count_own_units(int kind)
{
    int u, n = 0;
    for (u = 0; u < NOX_UNITS; u++) if (u_kind[u] == kind && !NOX_USLOT(u)) n++;
    return n;
}

static int own_bld_index(int kind)
{
    int b;
    for (b = 0; b < NOX_BLDS; b++) if (b_kind[b] == kind && !NOX_BSLOT(b)) return b;
    return -1;
}

/* a building of the kind on the first free green square the window shows (the scan of panel_test.c); 1 when the core has it */
static int place_green(int kind)
{
    int ty, tx, x, y, before = count_own_bld(kind);
    for (ty = 1; ty < PNL_WIN_H; ty++) {
        for (tx = 1; tx < PNL_WIN_W; tx++) {
            if (!pnl_place_ok(tx, ty)) continue;
            if (!tile_xy(tx, ty, &x, &y) || pnl_hit(x, y) != PNL_HIT_MAP) return 0;
            click(x, y, PNL_LEFT);
            return count_own_bld(kind) > before;
        }
    }
    return 0;
}

/* the sand the price needs: the rules run until it is there (or the limit) */
static int wait_sand(int cost)
{
    int t;
    for (t = 0; t < LIMIT && g_sand[0] < cost; t++) step();
    return g_sand[0] >= cost;
}

static int wait_built(int b)
{
    int t;
    for (t = 0; t < LIMIT && b_left[b]; t++) step();
    return b_left[b] == 0;
}

static int wait_count(int kind, int n)
{
    int t;
    for (t = 0; t < LIMIT && count_own_units(kind) < n; t++) step();
    return count_own_units(kind) >= n;
}

static int first_own_unit(int kind)
{
    int u;
    for (u = 0; u < NOX_UNITS; u++) if (u_kind[u] == kind && !NOX_USLOT(u)) return u;
    return -1;
}

static int foe_building(void)
{
    int b;
    for (b = 0; b < NOX_BLDS; b++)
        if (b_kind[b] == PLAY_MAIN_FOE && NOX_BSLOT(b) && b_x[b] == PLAY_FOE_X && b_y[b] == PLAY_FOE_Y) return b;
    return -1;
}

int main(int argc, char **argv)
{
    static const char *side_file = "panel-mandate.bin";
    unsigned long n_font, n_words, n_side;
    nox_u8 *font, *words, *side;
    struct pnl_setup setup;
    int b, prod, u1, u2, fb, t;

    if (argc != 3) { printf("usage: play_test <built> <replay>\n"); return 2; }
    font = read_file(argv[1], "font", &n_font);
    words = read_file(argv[1], "words", &n_words);
    parse_words(words, n_words);
    if (n_font != 101 * 8) { printf("font: %lu bytes, not 808\n", n_font); return 2; }
    side = read_file(argv[1], side_file, &n_side);
    rep = fopen(argv[2], "w");
    if (!rep) { printf("cannot write %s\n", argv[2]); return 2; }
    fprintf(rep, "# the play test's replay: the war of the Amiga's free war (Mandate against Remnant, easy, seed %d)\n", PLAY_SEED);

    /* the war: camp_free_war's calls, in its order */
    nox_start(map_open, PLAY_SIDE, PLAY_FOE, (nox_u8)(PLAY_SEED % NOX_SUN_LOOP), PLAY_SEED);
    nox_put_bld(PLAY_MAIN_SIDE, PLAY_SIDE_X, PLAY_SIDE_Y);
    nox_put_bld(PLAY_MAIN_FOE, PLAY_FOE_X, PLAY_FOE_Y);
    nox_computer(1);
    nox_level(1, PLAY_LEVEL);
    memset(&setup, 0, sizeof setup);
    setup.font = font;
    setup.word = word_fn;
    setup.side = side;
    setup.side_n = n_side;
    setup.slot = 0;
    setup.lang = 0;
    if (pnl_start(&setup) != 0) { printf("panel does not start\n"); return 2; }
    pnl_set_cam(0, 0);

    /* 1. the BUILD tab, the power building on a green square */
    check(click_tab(PNL_TAB_BUILD), "BUILD tab clicked");
    check(wait_sand(nox_b_sand[PLAY_POWER]), "power building: the sand is there");
    check(click_cell(PNL_ACT_PLACE, PLAY_POWER), "the power building's cell clicked");
    check(pnl_placing() == PLAY_POWER, "the power building is being placed");
    check(place_green(PLAY_POWER), "power building placed by a click on a green square");
    settle();
    picture("play-power", PICTURE_MIN);
    b = own_bld_index(PLAY_POWER);
    check(b >= 0 && wait_built(b), "power building finished");
    settle();
    told_is(TELL_PLAY_POWER, 1, "the power building stands");

    /* 2. the producer the same way, on a green square */
    check(click_tab(PNL_TAB_BUILD), "BUILD tab clicked again");
    check(wait_sand(nox_b_sand[PLAY_PRODUCER]), "producer: the sand is there");
    check(click_cell(PNL_ACT_PLACE, PLAY_PRODUCER), "the producer's cell clicked");
    check(place_green(PLAY_PRODUCER), "producer placed by a click on a green square");
    settle();
    picture("play-producer", PICTURE_MIN);
    prod = own_bld_index(PLAY_PRODUCER);
    check(prod >= 0 && wait_built(prod), "producer finished");
    settle();
    told_is(TELL_PLAY_PRODUCER, 1, "the producer stands");
    {
        int x = 0, y = 0, in = prod >= 0 && tile_xy(b_x[prod], b_y[prod], &x, &y);
        check(in, "the producer's tile is in the window");
        if (in) click(x, y, PNL_LEFT);
        check(pnl_chosen_building() == prod, "producer chosen by a click on the map");
    }

    /* 3. the MAKE tab, two troopers (each paid when it is queued) */
    check(click_tab(PNL_TAB_MAKE), "MAKE tab clicked");
    check(wait_sand(nox_u_sand[PLAY_UNIT]), "the sand for the first unit is there");
    check(click_cell(PNL_ACT_MAKE, PLAY_UNIT), "a trooper of the producer's list clicked");
    check(wait_sand(nox_u_sand[PLAY_UNIT]), "the sand for the second unit is there");
    check(click_cell(PNL_ACT_MAKE, PLAY_UNIT), "the trooper clicked a second time");
    check(wait_count(PLAY_UNIT, 2), "two troopers made by the core");
    settle();
    picture("play-make", PICTURE_MIN);
    told_is(TELL_PLAY_MADE, 2, "two units made");

    /* 4. the two troopers chosen by a double click on one of them (it chooses every trooper of the window) */
    u1 = first_own_unit(PLAY_UNIT);
    check(u1 >= 0, "a trooper is on the map");
    if (u1 >= 0) {
        int x, y;
        check(tile_xy(u_x[u1], u_y[u1], &x, &y), "the trooper is in the window");
        double_click(x, y);
    }
    u2 = -1;
    for (t = 0; t < NOX_UNITS && u2 < 0; t++)
        if (t != u1 && u_kind[t] == PLAY_UNIT && !NOX_USLOT(t)) u2 = t;
    check(u1 >= 0 && u2 >= 0 && pnl_chosen_unit((nox_u8)u1) && pnl_chosen_unit((nox_u8)u2),
          "both troopers are chosen");
    settle();
    picture("play-chosen", PICTURE_MIN);

    /* 5. the attack key, the minimap to the enemy's main building, a right click on it */
    key('a');
    {
        int mx = PNL_X + (PLAY_FOE_X << MM_SHIFT), my = PNL_Y + (PLAY_FOE_Y << MM_SHIFT), x = 0, y = 0, in;
        check(pnl_hit(mx, my) == PNL_HIT_MINI, "the minimap's dot of the enemy's building is the minimap");
        click(mx, my, PNL_LEFT);
        fb = foe_building();
        in = fb >= 0 && tile_xy(PLAY_FOE_X, PLAY_FOE_Y, &x, &y);
        check(in, "the enemy's building is in the window after the minimap");
        if (in) click(x, y, PNL_RIGHT);
    }
    check(pnl_has_choice(), "the troopers have their orders");
    settle();
    picture("play-walk", PICTURE_MIN);
    told_is(TELL_PLAY_ATTACK, 2, "the two troopers got the attack order");

    /* 6. the fight: the rules run until an own unit fires (the shot is kept in the told word) */
    for (t = 0; t < LIMIT && !told[TELL_PLAY_SHOT]; t++) step();
    check(told[TELL_PLAY_SHOT] == 1, "a shot was fired by an own unit");
    picture("play-fight", PICTURE_MIN);
    told_is(TELL_PLAY_SHOT, 1, "the shot is on the told word");

    /* 7. the end of the step: a picture a while later */
    settle();
    picture("play-end", PICTURE_MIN);
    fprintf(rep, "# the end: %d ticks\n", nox_ticks());

    fprintf(rep, "# checks %d, failed %d\n", checks, fails);
    fclose(rep);
    printf("play test: %d checks, %d failed (replay written)\n", checks, fails);
    free(font);
    free(words);
    free(side);
    return fails ? 1 : 0;
}
