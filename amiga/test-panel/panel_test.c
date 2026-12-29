/* The panel's test on the PC (amiga/test-panel/run.py builds it with clang and the sanitizers).
   For each side and each language a war is started with the core. The test plays it with the panel only: pnl_hit finds the
   place of a cell, a tab or a tile, pnl_do does the click; nothing calls the core's orders from here. It checks the core's
   counts after each step: a power building, a refinery (the side's host building, when it has one), a producer and two
   units. The panel's planes are written after each step (as 16-bit words, 5 planes of 256 lines of 20 words) for
   planes_png.py to draw.

   usage: panel_test <built> <out>   built: panel-<side>.bin, font, words (amiga/view/convert.py --panel)
                                     out: the planes and the log */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/nox.h"
#include "../../core/maps/maps.h"
#include "../game/panel.h"
#include "../game/minimap.h"
#include "words_ids.h"
#include "replay.h"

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

/* ---- the war ---- */
static const char *SIDE_NAME[3] = {"quorum", "mandate", "remnant"};
static const int CORE_OF[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};
static const int COLLECTOR_OF[3] = {NOX_U_MOTE, NOX_U_HAULER, NOX_U_BORER};
/* the power building, the host (a refinery, or the hive where the side has no refinery; -1: none) and the producer, with the unit
   the test makes in it (two of them) */
static const int POWER_OF[3] = {NOX_B_PETALS, NOX_B_PANELS, NOX_B_KETTLE};
static const int HOST_OF[3] = {NOX_B_HIVE, NOX_B_REFINERY, -1};
static const int PRODUCER_OF[3] = {NOX_B_HIVE, NOX_B_BARRACKS, NOX_B_BURROW};
static const int MAKE_OF[3] = {NOX_U_MOTE, NOX_U_TROOPER, NOX_U_RIDER};

static int checks, fails;
static char logbuf[8192];
static int loglen;
static const char *out_dir;
static pnl_canvas cv;
static nox_u16 planes[PNL_PLANES][PNL_ROW_WORDS * PNL_SCR_H];

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) fails++;
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
}

static void say(const char *what, int n)
{
    printf("  %s %d\n", what, n);
}

static void dump(const char *name)
{
    char path[400];
    FILE *f;
    int p, i;
    sprintf(path, "%s/%s.planes", out_dir, name);
    f = fopen(path, "wb");
    if (!f) { printf("cannot write %s\n", path); exit(2); }
    for (p = 0; p < PNL_PLANES; p++) {
        for (i = 0; i < PNL_ROW_WORDS * PNL_SCR_H; i++) {
            fputc(planes[p][i] >> 8, f);
            fputc(planes[p][i] & 255, f);
        }
    }
    fclose(f);
}

/* the words of a plane that are not 0 (the dots of the rows that a test looks at) */
static int words_set(const nox_u16 *w, int n)
{
    int i, k = 0;
    for (i = 0; i < n; i++)
        if (w[i]) k++;
    return k;
}

static nox_u16 goal_snap[PNL_PLANES][2 * PNL_ROW_WORDS * 8];   /* the message area's rows as the goal test saw them */

static void draw(void)
{
    mm_frame(&cv, 0, MM_DOTS, 0, 0);
    pnl_draw(&cv);
}

static void run_ticks(int n)
{
    int i;
    for (i = 0; i < n; i++) {
        nox_tick();
        if (i % 5 == 0) pnl_time_left(-1);
    }
}

/* the cell that offers (act, kind): scrolls the list until it is there; -1 when it is not in the list */
static int find_cell(int act, int kind)
{
    int scroll, c, a, k, r;
    for (scroll = 0; scroll < 60; scroll++) pnl_key(PNL_KEY_UP, 0);
    for (scroll = 0; scroll < 60; scroll++) {
        for (c = 0; c < PNL_CELLS; c++) {
            if (pnl_cell_item(c, &a, &k, &r) && a == act && k == kind) return c;
        }
        pnl_key(PNL_KEY_DOWN, 0);
    }
    return -1;
}

/* the cell found with find_cell, clicked by its place on the screen; the hit must be that cell */
static int click_cell(int act, int kind)
{
    int c, x, y, code;
    c = find_cell(act, kind);
    if (c < 0) return 0;
    code = PNL_HIT_CELL + c;
    if (!pnl_cell_xy(code, &x, &y)) return 0;
    if (pnl_hit(x, y) != code) return 0;
    pnl_do(x, y, PNL_LEFT);
    return 1;
}

static int click_tab(int tab)
{
    int code = PNL_HIT_TAB_BUILD + tab, x, y;
    if (!pnl_cell_xy(code, &x, &y) || pnl_hit(x, y) != code) return 0;
    pnl_do(x, y, PNL_LEFT);
    return 1;
}

/* a map tile on the screen (the window at cam 0 .. ) */
static int tile_xy(int tx, int ty, int *x, int *y)
{
    int cx, cy;
    pnl_cam(&cx, &cy);
    if (tx < cx || ty < cy || tx >= cx + PNL_WIN_W || ty >= cy + PNL_WIN_H) return 0;
    *x = PNL_WIN_X + (tx - cx) * PNL_TILE + PNL_TILE / 2;
    *y = PNL_WIN_Y + (ty - cy) * PNL_TILE + PNL_TILE / 2;
    return 1;
}

static int count_own_bld(int kind)
{
    int b, n = 0;
    for (b = 0; b < NOX_BPS; b++) if (b_kind[b] == kind) n++;
    return n;
}

static int own_bld_index(int kind)
{
    int b;
    for (b = 0; b < NOX_BPS; b++) if (b_kind[b] == kind) return b;
    return -1;
}

static int count_units(int kind)
{
    int u, n = 0;
    for (u = 0; u < NOX_UPS; u++) if (u_kind[u] == kind) n++;
    return n;
}

/* a building of the kind on a free place of the window, placed with the panel only; 1 when the core has it, 0 when not */
static int place_building(int kind)
{
    int ty, tx, x, y, before = count_own_bld(kind), cost_wait = 0;
    if (!click_cell(PNL_ACT_PLACE, kind)) return 0;
    if (pnl_placing() != kind) return 0;
    for (ty = 1; ty < PNL_WIN_H; ty++) {
        for (tx = 1; tx < PNL_WIN_W; tx++) {
            if (!pnl_place_ok(tx, ty)) continue;
            tile_xy(tx, ty, &x, &y);
            if (pnl_hit(x, y) != PNL_HIT_MAP) continue;
            pnl_do(x, y, PNL_LEFT);
            if (count_own_bld(kind) > before) return 1;
            return 0;
        }
    }
    (void)cost_wait;
    return 0;
}

/* runs ticks until the sand is enough for what is needed (or the limit), then makes it so */
static int wait_sand(nox_u16 sand, int limit)
{
    int t;
    for (t = 0; t < limit && g_sand[0] < sand; t++) run_ticks(10);
    return g_sand[0] >= sand;
}

static int wait_built(int b, int limit)
{
    int t;
    for (t = 0; t < limit && b_left[b]; t++) run_ticks(10);
    return b_left[b] == 0;
}

static void new_war(int side)
{
    int other = (side + 1) % 3;
    nox_start(map_open, (nox_u8)side, (nox_u8)other, 20, 77);
    nox_put_bld((nox_u8)CORE_OF[side], 3, 3);
    nox_put_bld((nox_u8)CORE_OF[other], 26, 27);
    nox_put_unit((nox_u8)COLLECTOR_OF[side], 5, 5);
    nox_put_unit((nox_u8)COLLECTOR_OF[side], 6, 5);
}

static int play(int side, int lang, const struct pnl_setup *s)
{
    char name[64], tag[64];
    int b, producer, ok = 1, i, kind_ok;
    struct pnl_setup setup = *s;
    setup.lang = lang;
    sprintf(tag, "%s %s", SIDE_NAME[side], lang ? "da" : "en");
    new_war(side);
    if (pnl_start(&setup) != 0) { printf("panel does not start\n"); return 0; }
    pnl_set_cam(0, 0);
    memset(&cv, 0, sizeof cv);
    cv.row = PNL_ROW_WORDS;
    for (i = 0; i < PNL_PLANES; i++) { memset(planes[i], 0, sizeof planes[i]); cv.bits[i] = planes[i]; }
    mm_reset();
    pnl_msg_word(AW_BUILD);
    /* the first picture: a full draw */
    {
        unsigned long before = cv.writes;
        draw();
        printf("%s: full draw %lu words written\n", tag, cv.writes - before);
    }
    sprintf(name, "%s-%s-0-build", SIDE_NAME[side], lang ? "da" : "en");
    dump(name);
    /* the goal: the top line of the message area; the message line moves down under it */
    {
        int gn = 0, i, ink = 0, changed = 0;
        const nox_u8 *gs = word_fn(AW_SAND, lang, &gn);
        pnl_goal(0, 0);
        draw();
        for (i = 0; i < PNL_PLANES; i++)
            memcpy(goal_snap[i], planes[i] + PNL_MSG_Y * PNL_ROW_WORDS, sizeof goal_snap[i]);
        pnl_goal(gs, gn);
        draw();
        for (i = 0; i < PNL_PLANES; i++) {
            if (memcmp(goal_snap[i], planes[i] + PNL_MSG_Y * PNL_ROW_WORDS, sizeof goal_snap[i])) changed = 1;
            ink += words_set(planes[i] + (PNL_MSG_Y + 8) * PNL_ROW_WORDS, 8 * PNL_ROW_WORDS);
        }
        check(changed, "the goal is drawn on the top line of the message area");
        check(ink > 0, "the message line is drawn under the goal");
        pnl_goal(0, 0);
        draw();
    }
    /* 1. a power building: placed on the map, the core takes its sand */
    kind_ok = click_tab(PNL_TAB_BUILD);
    check(kind_ok, "BUILD tab clicked");
    {
        int cost = nox_b_sand[POWER_OF[side]];
        int w = wait_sand((nox_u16)cost, 5000);
        check(w, "power building: the sand is there (the core's price)");
        if (!w) return 0;
    }
    if (!place_building(POWER_OF[side])) { check(0, "power building placed by a click on a green square"); return 0; }
    check(1, "power building placed by a click on a green square");
    b = own_bld_index(POWER_OF[side]);
    check(b >= 0 && wait_built(b, 4000), "power building finished");
    /* 2. the refinery: the side's host building (the Remnant has none in the core) */
    if (HOST_OF[side] >= 0) {
        int w = wait_sand(nox_b_sand[HOST_OF[side]], 5000);
        check(w, "refinery: the sand is there");
        if (!w) return 0;
        if (!place_building(HOST_OF[side])) { check(0, "refinery placed by a click"); return 0; }
        check(1, "refinery placed by a click");
        b = own_bld_index(HOST_OF[side]);
        check(b >= 0 && wait_built(b, 4000), "refinery finished");
    } else {
        printf("  refinery: the %s has none in the core; the producer below is the side's other building\n", SIDE_NAME[side]);
    }
    /* 3. the producer: clicked on the map, its MAKE tab, two units */
    producer = own_bld_index(PRODUCER_OF[side]);
    if (producer < 0) {
        int w = wait_sand(nox_b_sand[PRODUCER_OF[side]], 5000);
        check(w, "producer: the sand is there");
        if (!w) return 0;
        if (!place_building(PRODUCER_OF[side])) { check(0, "producer placed by a click"); return 0; }
        producer = own_bld_index(PRODUCER_OF[side]);
        check(producer >= 0 && wait_built(producer, 4000), "producer finished");
    }
    {
        int x, y, tx = b_x[producer], ty = b_y[producer], mx = 0, my = 0;
        pnl_cam(&mx, &my);
        /* the window may need to show the producer: scroll so that its tile is inside */
        if (tx < mx || ty < my || tx >= mx + PNL_WIN_W || ty >= my + PNL_WIN_H) {
            pnl_set_cam(tx - 2, ty - 2);
        }
        tile_xy(tx, ty, &x, &y);
        pnl_do(x, y, PNL_LEFT);
        check(pnl_chosen_building() == producer, "producer chosen by a click on the map");
    }
    check(click_tab(PNL_TAB_MAKE), "MAKE tab clicked");
    draw();
    {
        int before = count_units(MAKE_OF[side]), t, n = 0;
        /* a make order is paid when queued: the sand must be there before each click */
        check(wait_sand(nox_u_sand[MAKE_OF[side]], 5000), "the sand for the first unit is there");
        check(click_cell(PNL_ACT_MAKE, MAKE_OF[side]), "a unit of the producer's list clicked");
        check(wait_sand(nox_u_sand[MAKE_OF[side]], 5000), "the sand for the second unit is there");
        check(click_cell(PNL_ACT_MAKE, MAKE_OF[side]), "the unit clicked a second time");
        for (t = 0; t < 4000 && count_units(MAKE_OF[side]) < before + 2; t++) run_ticks(10);
        n = count_units(MAKE_OF[side]) - before;
        say("units made (the core's count, slot 0)", n);
        check(n == 2, "two units made by the core");
    }
    draw();
    sprintf(name, "%s-%s-1-make", SIDE_NAME[side], lang ? "da" : "en");
    dump(name);
    /* 4. the orders tab, the chosen producer still chosen: a draw with the orders */
    check(click_tab(PNL_TAB_ORDERS), "ORDERS tab clicked");
    draw();
    sprintf(name, "%s-%s-2-orders", SIDE_NAME[side], lang ? "da" : "en");
    dump(name);
    /* the counts the core keeps */
    check(count_own_bld(POWER_OF[side]) >= 1, "the core has the power building");
    check(count_own_bld(PRODUCER_OF[side]) >= 1, "the core has the producer");
    /* a change costs a few words */
    {
        unsigned long before = cv.writes;
        pnl_key(PNL_KEY_ESC, 0);
        draw();
        printf("%s: a change (Esc: the orders' cell lose their frame) %lu words written\n", tag, cv.writes - before);
    }
    ok = fails == 0;
    (void)ok;
    (void)loglen;
    (void)logbuf;
    return 1;
}

/* The top bar draws only the letters that changed: after each step it must be what a panel started anew draws for the same
   numbers. The numbers grow and shrink, so a part's letters move and go. */
static void top_bar(int lang, const struct pnl_setup *s)
{
    static const struct { int sand, made, used, he4; long left; } STEP[] = {
        {502, 20, 0, 0, 7950}, {503, 20, 0, 0, 7950}, {503, 20, 0, 0, 7940}, {9999, 120, 8, 0, 6000}, {7, 20, 44, 0, 5990},
        {7, 100, 120, 0, 90}, {1000, 8, 8, 400, -1}, {1000, 8, 12, 36, -1}, {88, 120, 120, 4, 11990}, {88, 120, 119, 4, 11990}};
    enum { STEPS = sizeof STEP / sizeof STEP[0], TOP_WORDS = PNL_TOP_H * PNL_ROW_WORDS };
    static nox_u16 seen[STEPS][PNL_PLANES][PNL_TOP_H * PNL_ROW_WORDS];
    struct pnl_setup setup = *s;
    int pass, i, p, same = 1;
    unsigned long before, most = 0;

    setup.lang = lang;
    new_war(0);
    memset(&cv, 0, sizeof cv);
    cv.row = PNL_ROW_WORDS;
    for (p = 0; p < PNL_PLANES; p++)
        cv.bits[p] = planes[p];
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < STEPS; i++) {
            if (i == 0 || pass) {
                pnl_start(&setup);
                for (p = 0; p < PNL_PLANES; p++)
                    memset(planes[p], 0xA5, sizeof planes[p]);
            }
            g_sand[0] = (nox_u16)STEP[i].sand;
            g_made[0] = (nox_u8)STEP[i].made;
            g_used[0] = (nox_u8)STEP[i].used;
            g_he4[0] = (nox_u16)STEP[i].he4;
            pnl_time_left(STEP[i].left);
            before = cv.writes;
            pnl_draw(&cv);
            if (!pass && i && i < 3 && cv.writes - before > most)
                most = cv.writes - before;
            for (p = 0; p < PNL_PLANES; p++) {
                if (!pass)
                    memcpy(seen[i][p], planes[p], TOP_WORDS * sizeof(nox_u16));
                else if (memcmp(seen[i][p], planes[p], TOP_WORDS * sizeof(nox_u16)))
                    same = 0;
            }
        }
    printf("top bar: a changed digit writes at most %lu words, the rest of the panel with it\n", most);
    check(same, "the top bar drawn by its changed letters is the bar drawn anew");
}

static void replay_click(int x, int y, int buttons)
{
    printf("replay %s %d %d\n", buttons == PNL_LEFT ? "left" : "right", x, y);
    pnl_do(x, y, buttons);
}

static void replay_expect(int word, int expected)
{
    int actual = replay_count(word);
    check(actual == expected, "Mandate replay core count");
    printf("replay told %d %d\n", word, actual);
}

static void replay_input(const struct pnl_setup *setup)
{
    struct pnl_setup s = *setup;
    int i, x, y;
    s.lang = 0;
    replay_start();
    check(pnl_start(&s) == 0, "Mandate replay panel starts");
    pnl_set_cam(0, 0);

    replay_click(301, 156, PNL_LEFT);
    replay_click(104, 72, PNL_LEFT);
    run_ticks(140);
    replay_expect(REPLAY_POWER, 1);

    replay_click(301, 189, PNL_LEFT);
    replay_click(104, 120, PNL_LEFT);
    run_ticks(160);
    replay_expect(REPLAY_PRODUCER, 1);

    replay_click(104, 120, PNL_LEFT);
    replay_click(280, 131, PNL_LEFT);
    replay_click(259, 156, PNL_LEFT);
    replay_click(259, 156, PNL_LEFT);
    run_ticks(180);
    replay_expect(REPLAY_UNITS, 2);

    printf("replay key 19\n");
    pnl_key('p', 0);
    for (i = 0; i < NOX_UPS && u_kind[i] != NOX_U_TROOPER; i++)
        ;
    if (i == NOX_UPS || !tile_xy(u_x[i], u_y[i], &x, &y)) {
        check(0, "a trooper is on the map");
        return;
    }
    printf("replay double %d %d\n", x, y);
    pnl_do(x, y, PNL_LEFT);
    pnl_do(x, y, PNL_LEFT | PNL_DBL);
    /* Ctrl+1 keeps what is chosen as group 1 (the hand passes Ctrl on); Esc lets go; 1 calls the group back. Host only:
       the Amiga's replay does not carry these keys, and the chosen units are the same again before the attack. */
    {
        int chosen = pnl_chosen_count();
        pnl_key('1', 1);
        pnl_key(PNL_KEY_ESC, 0);
        check(chosen > 0 && pnl_chosen_count() == 0, "Esc lets go of the chosen troopers before the group is called");
        pnl_key('1', 0);
        check(pnl_chosen_count() == chosen, "1 calls group 1 back: the troopers chosen with Ctrl+1 are chosen again");
    }
    printf("replay key 20\n");
    pnl_key('a', 0);
    replay_click(200, 152, PNL_RIGHT);
    replay_expect(REPLAY_ATTACKING, 2);
}

int main(int argc, char **argv)
{
    static const char *files_side[3] = {"panel-quorum.bin", "panel-mandate.bin", "panel-remnant.bin"};
    unsigned long n_side, n_font, n_words;
    nox_u8 *font, *words, *side;
    struct pnl_setup setup;
    int side_i, lang, rc;
    if (argc != 3) { printf("usage: panel_test <built> <out>\n"); return 2; }
    out_dir = argv[2];
    font = read_file(argv[1], "font", &n_font);
    words = read_file(argv[1], "words", &n_words);
    parse_words(words, n_words);
    if (n_font != 101 * 8) { printf("font: %lu bytes, not 808\n", n_font); return 2; }
    for (side_i = 0; side_i < 3; side_i++) {
        side = read_file(argv[1], files_side[side_i], &n_side);
        for (lang = 0; lang < 2; lang++) {
            memset(&setup, 0, sizeof setup);
            setup.font = font;
            setup.word = word_fn;
            setup.side = side;
            setup.side_n = n_side;
            setup.slot = 0;
            setup.lang = lang;
            printf("--- %s, %s\n", SIDE_NAME[side_i], lang ? "Danish" : "English");
            if (side_i == 0)
                top_bar(lang, &setup);
            rc = play(side_i, lang, &setup);
            check(rc, "the panel's flow ran to its end");
        }
        free(side);
    }
    side = read_file(argv[1], "panel-mandate.bin", &setup.side_n);
    setup.side = side;
    replay_input(&setup);
    free(side);
    printf("panel test: %d checks, %d failed\n", checks, fails);
    free(font);
    free(words);
    return fails ? 1 : 0;
}
