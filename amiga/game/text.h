/* Words and text of the game on the Amiga (text.c). A text is a run of glyph numbers: the font's order is ASCII 32 to 126, then
   the Danish letters (the story's order, see amiga/disk/campaign_files.py). A word of the menus is taken from the words file by
   its id (words_ids.h, AW_*), in English (lang 0) or Danish (lang 1). */
#ifndef AMIGA_GAME_TEXT_H
#define AMIGA_GAME_TEXT_H

#include "../../core/nox_types.h"

#define G_SPACE 0                    /* ' ' */
#define G_BAR 92                     /* '|': a line break in a text */
#define G_PERCENT 5                  /* '%' */
#define G_D 68                       /* 'd' */
#define G_S 83                       /* 's' */
#define G_ZERO 16                    /* '0': digits are G_ZERO + the digit */
#define G_COLON 26                   /* ':' */
#define G_DOT 14                     /* '.' */
#define G_SLASH 15                   /* '/' */
#define G_MINUS 13                   /* '-' */
#define G_QUESTION 31                /* '?': for a glyph the font has not */
#define GLYPHS 101
#define CHAR_W 8                     /* dots a glyph is wide: one character a column */

/* The font and the words are read once, from the disk: the font by txt_font, the words by txt_words. Both return 0 on
   success. */
int txt_font(const nox_u8 *rows);
int txt_words(const nox_u8 *data);
/* The font the text has (0 before txt_font), and 1 when the words are there too: the panel of the war uses these copies. */
const nox_u8 *txt_font_rows(void);
int txt_loaded(void);

/* The glyphs' rows (8 bytes, bit 7 the left dot) of a glyph number. */
const nox_u8 *txt_glyph(int g);

/* A word from the words file: lang 0 English, 1 Danish. n gets its length; the glyphs are at the result. */
const nox_u8 *txt_word(int id, int lang, int *n);

/* Draws n glyphs at x, y in a colour (the dots of the background are left as they are). Returns the x after the text. */
int txt_draw(int x, int y, int colour, const nox_u8 *s, int n);

/* Splits a text into lines of at most chars glyphs, breaking at a space (or at a G_BAR, which always breaks). start and len
   get the lines; at most max of them. Returns the number of lines (at least 1 when max is). */
int txt_wrap(const nox_u8 *s, int n, int chars, int *start, int *len, int max);

/* A word with its values put in: the first %d (or %02d) takes the first number, the next the next one; %s takes a text.
   out gets at most cap glyphs; returns the length. args: nargs of them, a number (is_text 0) or a text (s, sn). */
struct txt_arg {
    int is_text;
    int num;
    const nox_u8 *s;
    int sn;
};
int txt_format(nox_u8 *out, int cap, const nox_u8 *s, int n, const struct txt_arg *args, int nargs);

/* A number in glyphs: its digits (and a minus), at least width digits with zeros in front. Returns the length. */
int txt_number(nox_u8 *out, int value, int width);

#endif
