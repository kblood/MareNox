/* The platform without a window: a script plays, pictures go to files. Usage: <program> <script>
 *   wait N            N pictures (20 ms each)
 *   move X Y          the pointer jumps there
 *   down | up         the left button        rdown | rup   the right one
 *   click X Y         move, down, 2 pictures, up, 2 pictures            rclick X Y
 *   key NAME          pressed and let go: a letter, a digit, ESC, ENTER, SPACE, LEFT, RIGHT, UP, DOWN, TAB, CTRL, SHIFT
 *   hold NAME | free NAME
 *   shot FILE.png     the picture as it stands
 *   sound FILE.wav N  the next N pictures' sound (22050 Hz) goes to the file
 *   quit              (also at the end of the script) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"

#define RATE 22050
static u8 pal[768];
static FILE *script, *wav;
static u32 ms, wav_n;
static int pause_, wav_left, after;       /* after: what a click still has to do */

static u32 crc_of(const u8 *p, u32 n, u32 c)
{
    int k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c;
}

static void be(u8 *p, u32 v) { p[0] = (u8)(v >> 24), p[1] = (u8)(v >> 16), p[2] = (u8)(v >> 8), p[3] = (u8)v; }

static void chunk(FILE *f, const char *name, const u8 *p, u32 n)
{
    u8 b[4];
    u32 c;
    be(b, n), fwrite(b, 1, 4, f), fwrite(name, 1, 4, f);
    if (n) fwrite(p, 1, n, f);
    c = crc_of(p, n, crc_of((const u8 *)name, 4, 0xFFFFFFFFu)) ^ 0xFFFFFFFFu;
    be(b, c), fwrite(b, 1, 4, f);
}

static void shot(const char *name)
{
    static u8 z[2 + SCR_H * (5 + SCR_W + 1) + 4];
    u8 h[13], *p = z;
    u32 a = 1, b = 0;
    int x, y, n = SCR_W + 1;
    FILE *f = fopen(name, "wb");
    if (!f) { printf("cannot write %s\n", name); exit(1); }
    *p++ = 0x78, *p++ = 1;
    for (y = 0; y < SCR_H; y++) {         /* a row a stored block */
        *p++ = (u8)(y == SCR_H - 1), *p++ = (u8)n, *p++ = (u8)(n >> 8), *p++ = (u8)~n, *p++ = (u8)(~n >> 8);
        *p++ = 0;
        b = (b + a) % 65521;
        for (x = 0; x < SCR_W; x++) {
            *p++ = scr[y * SCR_W + x];
            a = (a + scr[y * SCR_W + x]) % 65521;
            b = (b + a) % 65521;
        }
    }
    be(p, b << 16 | a), p += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be(h, SCR_W), be(h + 4, SCR_H), h[8] = 8, h[9] = 3, h[10] = h[11] = h[12] = 0;
    chunk(f, "IHDR", h, 13), chunk(f, "PLTE", pal, 768), chunk(f, "IDAT", z, (u32)(p - z)), chunk(f, "IEND", z, 0);
    fclose(f);
}

static void le32(u32 v) { fputc(v & 255, wav), fputc(v >> 8 & 255, wav), fputc(v >> 16 & 255, wav), fputc(v >> 24, wav); }

static void wav_head(u32 n)
{
    rewind(wav);
    fwrite("RIFF", 1, 4, wav), le32(36 + 2 * n), fwrite("WAVEfmt ", 1, 8, wav), le32(16), le32(1 | 1 << 16);
    le32(RATE), le32(2 * RATE), le32(2 | 16 << 16), fwrite("data", 1, 4, wav), le32(2 * n);
}

static int key_of(const char *s)
{
    static const struct { const char *name; int k; } NAMES[] = {{"ESC", K_ESC}, {"ENTER", K_ENTER}, {"SPACE", K_SPACE}, {"LEFT", K_LEFT},
        {"RIGHT", K_RIGHT}, {"UP", K_UP}, {"DOWN", K_DOWN}, {"CTRL", K_CTRL}, {"SHIFT", K_SHIFT}, {"TAB", K_TAB}};
    unsigned i;
    for (i = 0; i < sizeof NAMES / sizeof *NAMES; i++) if (!strcmp(NAMES[i].name, s)) return NAMES[i].k;
    if (s[0] && !s[1]) return s[0];
    printf("no key %s\n", s);
    exit(1);
    return 0;
}

int plat_start(int argc, char **argv)
{
    if (argc < 2 || !(script = fopen(argv[1], "r"))) {
        printf("usage: %s <script>; see pc/head.c\n", argv[0]);
        return 1;
    }
    in.x = 160, in.y = 100;
    snd_start(RATE);
    return 0;
}

void plat_end(void)
{
    if (wav) wav_head(wav_n), fclose(wav), wav = 0;
    fflush(stdout);
}

void plat_palette(const u8 *rgb, int first, int n) { memcpy(pal + 3 * first, rgb, (size_t)(3 * n)); }
u32 plat_ms(void) { return ms; }
void plat_sound(int on) { (void)on; }

const char *plat_file(const char *name)
{
    static char path[260];
    const char *d = getenv("NOX_DATA");
    sprintf(path, "%.200s/%.40s", d ? d : "pc/built", name);
    return path;
}

const char *plat_save_file(const char *name) { return plat_file(name); }   /* the test's own folder, as the data */

static void press(int k) { in.held[k & 127] = 1; if (in.n_hit < 16) in.hit[in.n_hit++] = (u8)k; }

void plat_frame(void)
{
    static i16 s[RATE / 50];
    static int let_key;
    char line[400], w[4][256];
    int i, n;
    ms += 20;
    snd_mix(s, RATE / 50);
    if (wav_left) {
        for (i = 0; i < RATE / 50; i++) fputc(s[i] & 255, wav), fputc(s[i] >> 8 & 255, wav);
        wav_n += RATE / 50;
        if (!--wav_left) wav_head(wav_n), fclose(wav), wav = 0;
    }
    in.left_hit = in.right_hit = in.left_up = in.n_hit = 0, in.wheel = 0;
    if (let_key) in.held[let_key] = 0, let_key = 0;
    if (pause_ > 0) { pause_--; return; }
    if (after) {
        if (in.left) in.left = 0, in.left_up = 1;
        in.right = 0, after = 0, pause_ = 1;
        return;
    }
    while (fgets(line, sizeof line, script)) {
        if (!strchr(line, '\n') && !feof(script)) { printf("the script says: a line is longer than 399 bytes: %.40s\n", line); exit(1); }
        n = sscanf(line, "%255s %255s %255s %255s", w[0], w[1], w[2], w[3]);
        if (n < 1 || w[0][0] == '#') continue;
        if (!strcmp(w[0], "wait") && n > 1) { pause_ = atoi(w[1]) - 1; return; }
        if (!strcmp(w[0], "move") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]); return; }
        if (!strcmp(w[0], "down")) { in.left = in.left_hit = 1; return; }
        if (!strcmp(w[0], "up")) { in.left = 0, in.left_up = 1; return; }
        if (!strcmp(w[0], "rdown")) { in.right = in.right_hit = 1; return; }
        if (!strcmp(w[0], "rup")) { in.right = 0; return; }
        if (!strcmp(w[0], "click") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]), in.left = in.left_hit = 1, after = 1, pause_ = 1; return; }
        if (!strcmp(w[0], "rclick") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]), in.right = in.right_hit = 1, after = 1, pause_ = 1; return; }
        if (!strcmp(w[0], "key") && n > 1) { press(let_key = key_of(w[1])); return; }
        if (!strcmp(w[0], "hold") && n > 1) { press(key_of(w[1])); return; }
        if (!strcmp(w[0], "free") && n > 1) { in.held[key_of(w[1]) & 127] = 0; return; }
        if (!strcmp(w[0], "shot") && n > 1) { shot(w[1]); continue; }
        if (!strcmp(w[0], "sound") && n > 2) { if (!(wav = fopen(w[1], "wb"))) exit(1); wav_n = 0, wav_head(0), wav_left = atoi(w[2]); continue; }
        if (!strcmp(w[0], "quit")) break;
        printf("the script says: %s", line);
        exit(1);
    }
    in.quit = 1;
}
