/* with: view.c quiet */
/* The fault of 0.1.0 and 0.2.0 (fixed in "An enemy in sight can be clicked in every tick"): the view asked the fog for 2, but 3
 * means seen now too, so an enemy in sight could not be clicked. Here a spark of ours and a Mandate trooper and refinery stand
 * beside each other with no computer playing. The spark is chosen once; then, in each of 20 ticks, the enemy trooper and the
 * enemy refinery are clicked (the way the game does it: the pointer, the press, the release). Each click must become an attack
 * order (LINK_HIT): the spark's prey is what was clicked, and it is in attack mode. An enemy that is not in sight is a failure
 * of the test itself. Exit 1 when a click is not an attack. Usage: ./pc/built/test-sight.exe SCRIPT: plat_start wants a script
 * file to exist (pc.yml writes "wait 5, quit"); the script's words are not played, the test drives its own ticks. */
#include <stdio.h>
#include "pc.h"
#include "../../core/maps/maps.h"
#include "../hand.c"              /* the part itself: its click and its fog are made here */

extern nox_u8 u_prey[NOX_UNITS];  /* the one a fighter was told to attack (core/nox_int.h says the same) */

static int bad, clicks;

static void check(int ok, const char *what)
{
    if (!ok) {
        bad++;
        printf("FAILED: %s\n", what);
    }
}

/* the dot of the middle of tile tx, ty with the camera as the view keeps it (head.c's tile_dot: the same sums) */
static void dot(int tx, int ty, int *x, int *y)
{
    *x = TILE * tx + TILE / 2 - cam_x + MAP_X;
    *y = TILE * ty + TILE / 2 - cam_y + MAP_Y;
}

/* a press and a release at the pointer, as a player makes a click: the hand takes both in its frames */
static void click(int x, int y)
{
    in.x = x, in.y = y, in.left = in.left_hit = 1;
    hand_frame();
    in.left = 0, in.left_up = 1;
    hand_frame();
    in.left_up = 0;
    clicks++;
}

int main(int argc, char **argv)
{
    int t, spark, trooper, refinery, x, y, sx, sy, fresh = 0;
    if (plat_start(argc, argv)) return 1;
    if (pak_start()) {
        printf("no MARENOX.DAT: python pc/pack.py\n");
        return 1;
    }
    base_palette();
    lang = 1;

    /* a free war: ours is the Quorum (slot 0), the enemy the Mandate; no computer plays, so nothing moves but our orders */
    nox_start(map_open, NOX_SIDE_QUORUM, NOX_SIDE_MANDATE, 0, 1);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 26, 27);
    spark = nox_put_unit(NOX_U_SPARK, 10, 10);
    refinery = nox_put_bld(NOX_B_REFINERY, 13, 10);
    trooper = nox_put_unit(NOX_U_TROOPER, 13, 13);
    if (spark == NOX_NONE || refinery == NOX_NONE || trooper == NOX_NONE) {
        printf("the test could not place its units\n");
        return 1;
    }
    hand_start();
    view_start();
    hand_advice(0);
    view_look(10, 10);                    /* the camera on our spark: all three are on the window */

    for (t = 0; t < 20; t++) {
        nox_tick();
        view_events();
        hand_tick();
        view_draw(0);                     /* the pictures of the units and buildings: where a click hits them */
        if (t == 0) {
            dot(u_x[spark], u_y[spark], &sx, &sy);
            click(sx, sy);                /* the fighter is chosen */
            check(hand_sel_n() == 1, "the spark is chosen by the first click");
        }
        if (u_kind[trooper] == NOX_NONE || b_kind[refinery] == NOX_NONE) {
            printf("FAILED: tick %d: the enemy is gone before its click\n", t);
            bad++;
            break;
        }
        /* in sight: the cell is seen now, fog 2 or 3 (hand.c seen()). The core looks again every 16 ticks, so the 3 holds for a few ticks only */
        check(s_fog[0][NOX_CELL(u_x[trooper], u_y[trooper])] >= 2, "the trooper is in sight (fog 2 or 3)");
        check(s_fog[0][NOX_CELL(b_x[refinery], b_y[refinery])] >= 2, "the refinery is in sight (fog 2 or 3)");
        if (s_fog[0][NOX_CELL(u_x[trooper], u_y[trooper])] == 3) fresh++;
        dot(u_x[trooper], u_y[trooper], &x, &y);
        click(x, y);
        check(u_mode[spark] == NOX_ATTACK && (int)u_prey[spark] == trooper, "a click on the enemy trooper in sight is an attack order");
        dot(b_x[refinery], b_y[refinery], &x, &y);
        click(x, y);
        check(u_mode[spark] == NOX_ATTACK && (int)u_prey[spark] == (refinery | NOX_BLD),
              "a click on the enemy refinery in sight is an attack order");
    }
    check(fresh > 0, "some clicks came at fog 3, the value the old check (== 2) refused");
    printf("%d clicks in 20 ticks, %d of them at fog 3, %d failed\n", clicks, fresh, bad);
    return bad ? 1 : 0;
}
