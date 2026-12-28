/* with: quiet */
/* The hand with the real core: a mission (quorum-1) played by a script (pc/head.c). The view is a stand-in here (pc/view.c
 * is another lane's): a plain map, so the panel, the strip and the pointer can be looked at. At the end it prints what the
 * core got: the stock, our buildings and units, the choice. Environment NOX_LANG=en for English (Danish by default).
 * Usage: ./pc/built/test-hand.exe test-results/hand-x.txt    (see the scripts in test-results/) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"
#include "../../core/missions.h"
#include "../hand.c"              /* the part itself: same object name as this file, so it is included, not linked */

#define SMALL_STEP (64 / NOX_W)           /* the small map: dots a tile */

u8 me = 0;
int cam_x, cam_y;

/* ---- stand-ins for the view ---- */
static void map_box(int x, int y, int w, int h, u8 colour)
{
    if (x < MAP_X) { w += x - MAP_X; x = MAP_X; }
    if (y < MAP_Y) { h += y - MAP_Y; y = MAP_Y; }
    if (x + w > MAP_X + MAP_WW) w = MAP_X + MAP_WW - x;
    if (y + h > MAP_Y + MAP_HH) h = MAP_Y + MAP_HH - y;
    if (w > 0 && h > 0) box(x, y, w, h, colour);
}

void view_start(void) {}
void view_events(void) {}
int view_came_up(int u) { return u < 0; }     /* nothing goes under in this test */

void view_look(int tx, int ty)
{
    int mx = NOX_W * TILE - MAP_WW, my = NOX_W * TILE - MAP_HH;
    cam_x = tx * TILE + TILE / 2 - MAP_WW / 2;
    cam_y = ty * TILE + TILE / 2 - MAP_HH / 2;
    if (cam_x < 0) cam_x = 0;
    if (cam_x > mx) cam_x = mx;
    if (cam_y < 0) cam_y = 0;
    if (cam_y > my) cam_y = my;
}

int view_near(int tx, int ty)
{
    (void)tx;
    (void)ty;
    return 200;
}

/* a picture of a unit or a building: a box in its side's colour with its number; grey when it cannot be had */
void view_icon(int is_bld, int kind, int x, int y, int w, int h, int grey)
{
    u8 c = (u8)(is_bld ? COL(P_STEEL3) : COL(P_CYAN1));
    if (grey) c = COL(P_DUST3);
    box(x + 2, y + 2, w - 4, h - 4, c);
    frame(x, y, w, h, COL(P_WHITE));
    num(x + 4, y + h / 2 - 4, kind, COL(P_BLACK));
}

static u8 team_colour(int slot) { return (u8)(C_TEAM + 4 * (int)g_side[slot] + 3); }

static u8 ground_colour(int t)
{
    switch (m_ground[t] & 7) {
    case NOX_G_SAND: return COL(P_AMBER1);
    case NOX_G_DARK: return COL(P_RUST0);
    case NOX_G_ROCK: return COL(P_STEEL1);
    case NOX_G_BOULDER: return COL(P_STEEL3);
    case NOX_G_RIM: return COL(P_CYAN0);
    case NOX_G_ICE: return COL(P_CYAN2);
    default: return COL(P_DUST1);
    }
}

void view_draw(int alpha)
{
    int tx, ty, t, x, y, u, b, k, i, j, sx, sy;
    (void)alpha;
    for (ty = cam_y / TILE; ty <= (cam_y + MAP_HH - 1) / TILE && ty < NOX_W; ty++) {
        for (tx = cam_x / TILE; tx <= (cam_x + MAP_WW - 1) / TILE && tx < NOX_W; tx++) {
            t = ty * NOX_W + tx;
            x = tx * TILE - cam_x + MAP_X;
            y = ty * TILE - cam_y + MAP_Y;
            map_box(x, y, TILE, TILE, s_fog[me][NOX_CELL(tx, ty)] == 0 ? COL(P_INK) : ground_colour(t));
        }
    }
    for (u = 0; u < NOX_UNITS; u++) {
        if (u_kind[u] == NOX_NONE) continue;
        if (NOX_USLOT(u) != (int)me && s_fog[me][NOX_CELL(u_x[u], u_y[u])] != 2) continue;
        x = u_x[u] * TILE - cam_x + MAP_X + 4;
        y = u_y[u] * TILE - cam_y + MAP_Y + 4;
        map_box(x, y, 8, 8, team_colour(NOX_USLOT(u) ? 1 : 0));
    }
    for (b = 0; b < NOX_BLDS; b++) {
        k = b_kind[b];
        if (k == NOX_NONE) continue;
        if (NOX_BSLOT(b) != (int)me && s_fog[me][NOX_CELL(b_x[b], b_y[b])] != 2) continue;
        for (j = 0; j < nox_b_h[k]; j++) {
            for (i = 0; i < nox_b_w[k]; i++) {
                sx = (b_x[b] + i) * TILE - cam_x + MAP_X;
                sy = (b_y[b] + j) * TILE - cam_y + MAP_Y;
                map_box(sx + 1, sy + 1, TILE - 2, TILE - 2, team_colour(NOX_BSLOT(b) ? 1 : 0));
            }
        }
    }
}

void view_small(void)
{
    int tx, ty, x, y;
    u8 c;
    for (ty = 0; ty < NOX_W; ty++) {
        for (tx = 0; tx < NOX_W; tx++) {
            c = s_fog[me][NOX_CELL(tx, ty)] ? ground_colour(ty * NOX_W + tx) : COL(P_BLACK);
            x = SMALL_X + tx * SMALL_STEP;
            y = SMALL_Y + ty * SMALL_STEP;
            box(x, y, SMALL_STEP, SMALL_STEP, c);
        }
    }
    for (x = 0; x < NOX_UNITS; x++) {
        if (u_kind[x] == NOX_NONE) continue;
        box(SMALL_X + u_x[x] * SMALL_STEP, SMALL_Y + u_y[x] * SMALL_STEP, 2, 2, team_colour(NOX_USLOT(x) ? 1 : 0));
    }
    x = cam_x / TILE;
    y = cam_y / TILE;
    frame(SMALL_X + x * SMALL_STEP - 1, SMALL_Y + y * SMALL_STEP - 1,
          (MAP_WW / TILE) * SMALL_STEP + 2, (MAP_HH / TILE) * SMALL_STEP + 2, COL(P_WHITE));
}

/* ---- the test itself ---- */
static void check_words(void)
{
    int w, l, n;
    u8 saved = lang;
    for (l = 0; l < 2; l++) {
        lang = (u8)l;
        for (w = 0; w < W_COUNT; w++) {
            n = txt_w(word(w));
            if (n > 76) printf("wide %s W_%d %d px: %s\n", l ? "da" : "en", w, n, word(w));
        }
    }
    lang = saved;
}

static void summary(int frames)
{
    int b, u, k, cnt_b[NOX_NBLDS], cnt_u[NOX_NUNITS], chosen = 0;
    for (k = 0; k < NOX_NBLDS; k++) cnt_b[k] = 0;
    for (k = 0; k < NOX_NUNITS; k++) cnt_u[k] = 0;
    for (b = (int)me * NOX_BPS; b < (int)me * NOX_BPS + NOX_BPS; b++) if (b_kind[b] != NOX_NONE) cnt_b[b_kind[b]]++;
    for (u = (int)me * NOX_UPS; u < (int)me * NOX_UPS + NOX_UPS; u++) {
        if (u_kind[u] != NOX_NONE) cnt_u[u_kind[u]]++;
        if (sel[u]) chosen++;
    }
    printf("frames %d tick %u checksum %04x\n", frames, (unsigned)nox_ticks(), (unsigned)nox_checksum());
    printf("sand %d helium %d made %d used %d\n", (int)g_sand[me], (int)(g_he4[me] / 4), (int)g_made[me], (int)g_used[me]);
    for (k = 0; k < NOX_NBLDS; k++) if (cnt_b[k]) printf("building %s %d\n", NAME_BLD(k), cnt_b[k]);
    for (k = 0; k < NOX_NUNITS; k++) if (cnt_u[k]) printf("unit %s %d\n", NAME_UNIT(k), cnt_u[k]);
    printf("chosen %d building %d placing %d aiming %d speed %d\n", chosen, sel_bld, placing, aiming, speed);
}

int main(int argc, char **argv)
{
    int acc = 0, frames = 0;
    const char *l = getenv("NOX_LANG");
    if (plat_start(argc, argv)) return 1;
    if (pak_start()) { printf("no MARENOX.DAT: python pc/pack.py\n"); return 1; }
    base_palette();
    lang = l && !strcmp(l, "en") ? 0 : 1;
    if (nox_mission(nox_msn_rules[0], nox_msn_map[0], 77)) { printf("the mission does not start\n"); return 1; }
    hand_start();
    hand_say(nox_msn_words[0][lang ? 1 : 0]);
    check_words();
    while (!in.quit) {
        plat_frame();
        hand_frame();
        if (speed) {
            acc += speed;
            while (acc >= 5) {
                acc -= 5;
                nox_tick();
                hand_tick();
            }
        }
        view_draw(0);
        hand_draw();
        frames++;
    }
    summary(frames);
    plat_end();
    return 0;
}
