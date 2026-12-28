/* The window's size, from the screen: the largest whole multiple of the picture that fits the usable part of the screen
 * (less the title bar), and never less than 1. Header only, so a test can check it without a window (pc/test/window.c). */
#ifndef PC_WINSIZE_H
#define PC_WINSIZE_H

#define WIN_BAR 32                        /* the title bar of the window, in dots */

static int win_scale(int usable_w, int usable_h, int pic_w, int pic_h)
{
    int by_w = usable_w / pic_w, by_h = (usable_h - WIN_BAR) / pic_h;
    int s = by_w < by_h ? by_w : by_h;
    return s < 1 ? 1 : s;
}

#endif
