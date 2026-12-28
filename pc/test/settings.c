/* with: view.c hand.c saves.c story.c quiet */
/* The settings file (MARENOX.SAV) and its line "full N" (the window full screen or not), checked without a window: the file
 * is written by save_game and read by load_game (both from game.c, which this test includes; its main is renamed away). Each
 * check prints one line; exit 1 on a failed check. The file goes to plat_save_file: the folder of NOX_DATA, or pc/built. */
#include <stdio.h>
#include <string.h>
#include "pc.h"

#define main game_program_main
#include "../game.c"
#undef main

static int fails;

static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

/* the whole text of the settings file, or "" when there is none */
static void read_file(char *out, int n)
{
    FILE *f = fopen(plat_save_file(G_SAVE), "r");
    size_t k = 0;
    int c;
    out[0] = 0;
    if (!f) return;
    while ((c = fgetc(f)) != EOF && k + 1 < (size_t)n) out[k++] = (char)c;
    out[k] = 0;
    fclose(f);
}

static void write_file(const char *text)
{
    FILE *f = fopen(plat_save_file(G_SAVE), "w");
    if (!f) return;
    fputs(text, f);
    fclose(f);
}

static int has_line(const char *text, const char *line)
{
    size_t n = strlen(line);
    const char *p = text;
    while ((p = strstr(p, line)) != 0) {
        if ((p == text || p[-1] == '\n') && (p[n] == '\n' || p[n] == 0)) return 1;
        p += n;
    }
    return 0;
}

int main(void)
{
    char text[600];

    /* 1. written: the line is there with 1 when the window is full screen, and with 0 when it is not */
    remove(plat_save_file(G_SAVE));
    lang = 1, volume = 3, intro_seen = 1, advice_opt = 1, free_done = 0, war_level = 1;
    plat_full(1);
    save_game();
    read_file(text, sizeof text);
    check(has_line(text, "full 1"), "a file written with a full screen window has the line full 1");
    check(has_line(text, "lang 1") && has_line(text, "vol 3"), "the other lines are written as before");
    plat_full(0);
    save_game();
    read_file(text, sizeof text);
    check(has_line(text, "full 0") && !has_line(text, "full 1"), "a file written in a window has the line full 0 and no other full line");

    /* 2. read back: the line sets the window, the other settings come back too */
    plat_full(1);
    lang = 0, volume = 0;
    write_file("lang 1\nvol 5\nintro 1\nadvice 0\nfreedone 1\nlevel 2\nfull 0\nwon 0 1\n");
    load_game();
    check(plat_is_full() == 0, "full 0 read: the window is not full screen");
    check(lang == 1 && volume == 5 && advice_opt == 0 && free_done == 1 && war_level == 2, "the other settings are read as before");
    check(won[0][1] == 1, "a win after the full line is read");
    plat_full(0);
    write_file("lang 0\nvol 2\nintro 1\nadvice 1\nfreedone 0\nlevel 0\nfull 1\n");
    load_game();
    check(plat_is_full() == 1, "full 1 read: the window is full screen");

    /* 3. round trip: written with each value and read back gives the same value */
    plat_full(1);
    save_game();
    plat_full(0);
    load_game();
    check(plat_is_full() == 1, "full screen saved and read back: still full screen");
    plat_full(0);
    save_game();
    plat_full(1);
    load_game();
    check(plat_is_full() == 0, "a window saved and read back: still a window");

    /* 4. an old file without the line (written before the line existed): nothing about the window changes */
    write_file("lang 1\nvol 4\nintro 1\nadvice 1\nfreedone 0\nlevel 1\n");
    plat_full(1);
    load_game();
    check(plat_is_full() == 1 && lang == 1 && volume == 4, "an old file without the line: the window is kept as it is (full)");
    plat_full(0);
    load_game();
    check(plat_is_full() == 0, "an old file without the line: the window is kept as it is (a window)");

    /* 5. an old file read and then written again gets the line */
    plat_full(1);
    save_game();
    read_file(text, sizeof text);
    check(has_line(text, "full 1") && has_line(text, "vol 4"), "the old file, written again, has the line full 1");

    remove(plat_save_file(G_SAVE));
    printf("%s\n", fails ? "settings file: FAILED" : "settings file: all checks passed");
    return fails ? 1 : 0;
}
