/* The words and the text of the game on the Amiga (text.h). Plain C89. The words file is u16 count, then for each word its
   English and its Danish glyphs, each as a u16 length and the bytes (amiga/disk/campaign_files.py). */
#include "screen.h"
#include "text.h"
#include "words_ids.h"

#define FONT_ROW 8

static const nox_u8 *font;
static const nox_u8 *word_data[AW_COUNT][2];
static int word_len[AW_COUNT][2];

static int be16(const nox_u8 *p)
{
    return (p[0] << 8) | p[1];
}

int txt_font(const nox_u8 *rows)
{
    font = rows;
    return font == 0;
}

int txt_words(const nox_u8 *data)
{
    int i, lang, count, pos = 2;
    if (!data)
        return 1;
    count = be16(data);
    if (count != AW_COUNT)
        return 1;
    for (i = 0; i < AW_COUNT; i++) {
        for (lang = 0; lang < 2; lang++) {
            int n = be16(data + pos);
            word_len[i][lang] = n;
            word_data[i][lang] = data + pos + 2;
            pos += 2 + n;
        }
    }
    return 0;
}

const nox_u8 *txt_font_rows(void)
{
    return font;
}

int txt_loaded(void)
{
    return font != 0 && word_data[AW_TITLE][0] != 0;
}

const nox_u8 *txt_glyph(int g)
{
    if (g < 0 || g >= GLYPHS)
        g = G_QUESTION;
    return font + FONT_ROW * g;
}

const nox_u8 *txt_word(int id, int lang, int *n)
{
    if (id < 0 || id >= AW_COUNT)
        id = AW_TITLE;
    lang = lang ? 1 : 0;
    *n = word_len[id][lang];
    return word_data[id][lang];
}

int txt_draw(int x, int y, int colour, const nox_u8 *s, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        scr_glyph(x, y, txt_glyph(s[i]), colour);
        x += CHAR_W;
    }
    return x;
}

int txt_wrap(const nox_u8 *s, int n, int chars, int *start, int *len, int max)
{
    int pos = 0, lines = 0, q;

    if (max <= 0)
        return 0;
    if (n == 0) {
        start[0] = 0;
        len[0] = 0;
        return 1;
    }
    while (pos < n && lines < max) {
        int k, sp = -1, end, next, limit = pos + chars;
        for (k = pos; k < n && k < limit; k++) {
            if (s[k] == G_BAR)
                break;
            if (s[k] == G_SPACE)
                sp = k;
        }
        if (k < n && k < limit) {             /* stopped at a bar */
            end = k;
            next = k + 1;
        } else if (k == n) {                  /* the rest fits */
            end = n;
            next = n;
        } else if (sp > pos) {                /* full: break at the last space */
            end = sp;
            next = sp + 1;
        } else {                              /* full, no space: cut it */
            end = limit;
            next = limit;
        }
        start[lines] = pos;
        len[lines] = end - pos;
        lines++;
        pos = next;
    }
    /* A paragraph's last line that is one short word (a third of the width or less) takes the word before it, where the
       line before was cut at a space with a word to spare and the word fits: the lines stay the same in number, and the
       paragraph does not end on a word alone. wrap_check.py checks the same rule on the host. */
    for (q = 1; q < lines; q++) {
        int s1 = start[q - 1], e1 = s1 + len[q - 1], s2 = start[q], l2 = len[q], e2 = s2 + l2, p, j, one_word = 1;
        if (l2 == 0 || l2 > chars / 3)
            continue;
        if (e2 < n && s[e2] != G_BAR)
            continue;
        for (j = s2; j < e2; j++)
            if (s[j] == G_SPACE)
                one_word = 0;
        if (!one_word || e1 >= n || s[e1] != G_SPACE)
            continue;
        for (p = e1 - 1; p > s1 && s[p] != G_SPACE; p--)
            ;
        if (p <= s1 || (e2 - (p + 1)) > chars)
            continue;
        len[q - 1] = p - s1;
        start[q] = p + 1;
        len[q] = e2 - (p + 1);
    }
    return lines;
}

int txt_format(nox_u8 *out, int cap, const nox_u8 *s, int n, const struct txt_arg *args, int nargs)
{
    int i = 0, a = 0, m = 0;

    while (i < n && m < cap - 12) {
        int width = 0, used = 0, j;
        if (s[i] == G_PERCENT && i + 1 < n) {
            if (s[i + 1] == G_D || s[i + 1] == G_S)
                used = 2;
            else if (s[i + 1] == G_ZERO && i + 3 < n && s[i + 2] == G_ZERO + 2 && s[i + 3] == G_D) {
                width = 2;
                used = 4;
            }
        }
        if (used && a < nargs) {
            const struct txt_arg *arg = &args[a++];
            if (s[i + used - 1] == G_S || arg->is_text) {
                for (j = 0; j < arg->sn && m < cap; j++)
                    out[m++] = arg->s[j];
            } else {
                m += txt_number(out + m, arg->num, width);
            }
            i += used;
            continue;
        }
        out[m++] = s[i++];
    }
    return m;
}

int txt_number(nox_u8 *out, int value, int width)
{
    nox_u8 digits[12];
    int n = 0, m = 0, neg = value < 0, k;

    if (neg)
        value = -value;
    do {
        digits[n++] = (nox_u8)(G_ZERO + value % 10);
        value /= 10;
    } while (value > 0);
    if (neg)
        out[m++] = G_MINUS;
    while (n < width)
        digits[n++] = G_ZERO;
    for (k = n - 1; k >= 0; k--)
        out[m++] = digits[k];
    return m;
}
