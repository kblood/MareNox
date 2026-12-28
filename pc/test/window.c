/* with: quiet */
/* The window's size from the screen, checked without a window: the largest whole multiple of the picture that fits the usable
 * part of the screen less the title bar, never less than 1, and the window then fits. Prints one line a check; exit 1 on a
 * failed check. */
#include <stdio.h>
#include "pc.h"
#include "../winsize.h"

static int fails;

static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

static void fits(int usable_w, int usable_h, int want, const char *what)
{
    int s = win_scale(usable_w, usable_h, SCR_W, SCR_H);
    check(s == want, what);
    if (want > 1) check(s * SCR_W <= usable_w && s * SCR_H + WIN_BAR <= usable_h, "the window fits the usable screen");
}

int main(void)
{
    fits(1920, 1040, 5, "1920 x 1040 gives 5 (1600 x 1000)");
    fits(1366, 728, 3, "1366 x 728 gives 3 (960 x 600)");
    fits(1280, 680, 3, "1280 x 680 gives 3");
    fits(2560, 1400, 6, "2560 x 1400 gives 6 (1920 x 1200)");
    fits(3840, 2080, 10, "3840 x 2080 gives 10 (3200 x 2000)");
    fits(640, 480, 2, "640 x 480 gives 2 (640 x 400)");
    fits(320, 200, 1, "a screen of the picture's own size gives 1, never 0");
    fits(100, 50, 1, "a tiny screen gives 1 (the smallest size there is)");
    printf("%s\n", fails ? "window size: FAILED" : "window size: all checks passed");
    return fails ? 1 : 0;
}
