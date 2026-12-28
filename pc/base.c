/* The data file, letters, simple drawing, the colours. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"

u8 scr[SCR_W * SCR_H];
Input in;
u8 lang = 1;
static u8 *data;
static u32 data_n;

static u32 le(const u8 *p) { return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

/* MARENOX.DAT: "NOXP", number of files, then 24 bytes each: name (16, ends with 0), offset, size */
int pak_start(void)
{
    FILE *f = fopen(plat_file("MARENOX.DAT"), "rb");
    long n;
    if (!f) return 1;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    data = (u8 *)malloc(n > 0 ? (size_t)n : 1);
    if (!data || n < 8 || fread(data, 1, (size_t)n, f) != (size_t)n || memcmp(data, "NOXP", 4)) {
        fclose(f);
        return 2;
    }
    fclose(f);
    data_n = (u32)n;
    return 0;
}

void pak_end(void)                        /* the data file is given back at the end of the program */
{
    free(data);
    data = 0;
    data_n = 0;
}

const u8 *pak(const char *name, u32 *size)
{
    u32 i, n = data ? le(data + 4) : 0;
    for (i = 0; i < n; i++) {
        const u8 *e = data + 8 + 24 * i;
        if (!strncmp((const char *)e, name, 16)) {
            if (le(e + 16) + le(e + 20) > data_n) return 0;
            if (size) *size = le(e + 20);
            return data + le(e + 16);
        }
    }
    return 0;
}

void box(int x, int y, int w, int h, u8 colour)
{
    if (x < 0) w += x, x = 0;
    if (y < 0) h += y, y = 0;
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0) return;
    for (; h > 0; h--, y++) memset(scr + y * SCR_W + x, colour, (size_t)w);
}

void frame(int x, int y, int w, int h, u8 colour)
{
    box(x, y, w, 1, colour);
    box(x, y + h - 1, w, 1, colour);
    box(x, y, 1, h, colour);
    box(x + w - 1, y, 1, h, colour);
}

/* the next letter's place in the font, and s after it; the font: 32..126, then the Danish six in this order */
static int letter(const char **s)
{
    static const u8 more[6] = {0xA6, 0xB8, 0xA5, 0x86, 0x98, 0x85};
    int c = (u8)*(*s)++, i;
    if (c == 0xC3 && **s) {
        c = (u8)*(*s)++;
        for (i = 0; i < 6; i++) if (more[i] == c) return 95 + i;
        return '?' - 32;
    }
    return c < 32 || c > 126 ? '?' - 32 : c - 32;
}

/* a letter's advance in dots: its own from "fontadv" in the data file (one byte a letter), 6 when there is none */
static int advance(const u8 *adv, u32 n, int id)
{
    return adv && (u32)id < n && adv[id] ? adv[id] : 6;
}

int txt(int x, int y, const char *s, u8 colour)
{
    const u8 *font = pak("font", 0), *adv;
    const u8 *g;
    u32 an = 0;
    int i, j, id, w;
    if (!font) return x;
    adv = pak("fontadv", &an);
    for (; *s; x += w) {
        id = letter(&s);
        w = advance(adv, an, id);
        g = font + 8 * id;
        for (j = 0; j < 8; j++) {
            if (y + j < 0 || y + j >= SCR_H || !g[j]) continue;
            for (i = 0; i < w && i < 8; i++) if (g[j] & (0x80 >> i) && x + i >= 0 && x + i < SCR_W) scr[(y + j) * SCR_W + x + i] = colour;
        }
    }
    return x;
}

int txt_w(const char *s)
{
    const u8 *adv;
    u32 an = 0;
    int n = 0;
    adv = pak("fontadv", &an);
    while (*s) n += advance(adv, an, letter(&s));
    return n;
}

int num(int x, int y, long n, u8 colour)
{
    char t[16];
    sprintf(t, "%ld", n);
    return txt(x, y, t, colour);
}

void base_palette(void)
{
    const u8 *p = pak("palette", 0);
    if (p) plat_palette(p, 0, 240);
}

#include "gen/words.c"

const char *word(int w) { return w >= 0 && w < W_COUNT ? WORDS[w][lang ? 1 : 0] : "?"; }

const char *cell_name(int bld, int k)
{
    const char *full = bld ? NAME_BLD(k) : NAME_UNIT(k);
    return txt_w(full) <= CELL_NAME_DOTS ? full : bld ? SHORT_BLD(k) : SHORT_UNIT(k);
}
