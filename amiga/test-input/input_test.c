/* The host test of the button queue (input.c, in_event): two clicks in one picture are both kept, in order, with their places;
   a full queue drops the newest edge and counts it; the queue wraps round. Built with clang on the PC; no Amiga hardware is read
   (in_poll is not called here: record_edge takes the pointer's place that the test sets). */
#include <stdio.h>
#include "../game/input.c"

static int checks, fails;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        fails++;
        printf("FAIL: %s\n", what);
    }
}

int main(void)
{
    int kind = -1, x = -1, y = -1, n = 0, i;

    /* 1. two clicks in one picture: press, release, press, release */
    in_flush_edges();
    mx = 100; my = 50; record_edge(IN_LEFT_DOWN);
    mx = 102; my = 51; record_edge(IN_LEFT_UP);
    mx = 200; my = 120; record_edge(IN_LEFT_DOWN);
    mx = 201; my = 121; record_edge(IN_LEFT_UP);
    check(in_event(&kind, &x, &y) && kind == IN_LEFT_DOWN && x == 100 && y == 50, "click 1 press");
    check(in_event(&kind, &x, &y) && kind == IN_LEFT_UP && x == 102 && y == 51, "click 1 release");
    check(in_event(&kind, &x, &y) && kind == IN_LEFT_DOWN && x == 200 && y == 120, "click 2 press");
    check(in_event(&kind, &x, &y) && kind == IN_LEFT_UP && x == 201 && y == 121, "click 2 release");
    check(in_event(&kind, &x, &y) == 0, "queue empty after two clicks");

    /* 2. a full queue: 10 edges, 8 kept (the oldest), 2 dropped */
    in_flush_edges();
    for (i = 0; i < 10; i++) {
        mx = i; my = i; record_edge((i & 1) ? IN_LEFT_UP : IN_LEFT_DOWN);
    }
    n = 0;
    while (in_event(&kind, &x, &y)) {
        check(x == n && y == n, "full queue keeps the oldest in order");
        n++;
    }
    check(n == EVQ, "full queue holds 8 edges");
    check(ev_lost == 2, "two edges dropped and counted");

    /* 3. wrap round: fill, take 5, push 5, take all in order */
    in_flush_edges();
    for (i = 0; i < 8; i++) { mx = i; my = 0; record_edge(IN_RIGHT_DOWN); }
    for (i = 0; i < 5; i++) { check(in_event(&kind, &x, &y) && x == i, "wrap: first five"); }
    for (i = 8; i < 13; i++) { mx = i; my = 1; record_edge(IN_LEFT_UP); }
    for (i = 5; i < 13; i++) {
        check(in_event(&kind, &x, &y) && x == i, "wrap: order after the wrap");
    }
    check(in_event(&kind, &x, &y) == 0, "wrap: empty at the end");

    /* 4. the start's flush: queued edges are gone */
    mx = 3; my = 3; record_edge(IN_LEFT_DOWN);
    in_flush_edges();
    check(in_event(&kind, &x, &y) == 0, "flush empties the queue");

    printf("input queue: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
