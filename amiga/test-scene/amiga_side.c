/* The scene player of the Amiga on the PC (amiga/test-scene/run.py builds it with clang). The real amiga/game/scene.c,
   scene_pic.c and text.c are used; the screen (five planes, by bytes), the disk (the files of
   the built folder), the keys and the clock are stand-ins. A fake clock: 20 ms a frame, the same as the video fields.
   The player is the test's: an answer (key 1) one second after a choice, Enter after a wait for a key, nothing
   else. Each frame the state that is on the screen is written to the trace, so the PC's and the Amiga's can be compared.

   usage: amiga_side <disk folder> <trace file> <scene name>...
   trace lines: "f T lit pic face np parts...": the time, the text dots lit in the text area, the picture id (-1 black),
   the face (-1 none), the parts; "w T index kind text": a say or a choice that comes on; "end T lang": the scene's end. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/nox_types.h"

static nox_u16 host_dmacon = 0;       /* the blitter's busy bit, read by scene_pic.c: never busy here */
#define REG_DMACONR host_dmacon
static nox_u16 host_word(nox_u16 v)   /* the PC has the low byte of a word first */
{
    return (nox_u16)((v >> 8) | (v << 8));
}
#define SP_WORD(v) host_word(v)
#include "../game/scene.c"
#include "../game/scene_pic.c"
#include "../game/text.h"

/* ---- the screen ---- */
nox_u16 scr_bits[SCR_PLANES][SCR_ROW_WORDS * SCR_H];
nox_u16 told[TELL_WORDS];
static unsigned long fields_now;
static nox_u16 pal_day[32], pal_night[32];
static int night_top, night_bottom;

static void host_dot(int x, int y, int colour)
{
    int p;
    unsigned long off = (unsigned long)y * ROW_BYTES + (unsigned long)(x >> 3);
    nox_u8 m = (nox_u8)(0x80 >> (x & 7));
    if (x < 0 || x > 319 || y < 0 || y > 255)
        return;
    for (p = 0; p < SCR_PLANES; p++) {
        nox_u8 *b = (nox_u8 *)scr_bits[p] + off;
        *b = (nox_u8)((colour >> p) & 1 ? *b | m : *b & ~m);
    }
}

void scr_fill(int x, int y, int w, int h, int colour)
{
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            host_dot(i, j, colour);
}

void scr_palette(const nox_u16 *day, const nox_u16 *night)
{
    int k;
    for (k = 0; k < 32; k++) {
        pal_day[k] = day[k];
        pal_night[k] = night ? night[k] : day[k];
    }
}

void scr_night(int top, int bottom)
{
    night_top = top;
    night_bottom = bottom;
}

unsigned long scr_fields(void)
{
    return fields_now & 0xFFFFFFUL;
}

void scr_glyph(int x, int y, const nox_u8 *rows, int colour)
{
    int r, c;
    for (r = 0; r < 8; r++)
        for (c = 0; c < 8; c++)
            if ((rows[r] >> (7 - c)) & 1)
                host_dot(x + c, y + r, colour);
}

/* the colour of a dot of the screen: the bits of its five planes (the left dot in a byte's top bit) */
static int dot_colour(int x, int y)
{
    int p, c = 0;
    unsigned long off = (unsigned long)y * ROW_BYTES + (unsigned long)(x >> 3);
    nox_u8 m = (nox_u8)(0x80 >> (x & 7));
    for (p = 0; p < SCR_PLANES; p++)
        if (((nox_u8 *)scr_bits[p])[off] & m)
            c |= 1 << p;
    return c;
}

/* ---- the disk: the files of the folder ---- */
static char disk_dir[300];

static nox_u8 *read_disk(const char *name, unsigned long *size)
{
    char path[400];
    FILE *f;
    long n;
    nox_u8 *buf;
    sprintf(path, "%s/%s", disk_dir, name);
    f = fopen(path, "rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (nox_u8 *)malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        return 0;
    }
    fclose(f);
    *size = (unsigned long)n;
    return buf;
}

void *dk_alloc(unsigned long n)
{
    return malloc(n ? (size_t)n : 1);
}

int dk_load(const char *name, void *dest, unsigned long room, unsigned long *size)
{
    unsigned long n = 0;
    nox_u8 *data = read_disk(name, &n);
    if (!data)
        return 1;
    if (n > room) {
        free(data);
        return 2;
    }
    memcpy(dest, data, (size_t)n);
    free(data);
    if (size)
        *size = n;
    return 0;
}

const nox_u8 *dk_file(const char *name, unsigned long *size)
{
    unsigned long n = 0;
    nox_u8 *data = read_disk(name, &n);
    if (size)
        *size = n;
    return data;
}

int dk_size(const char *name, unsigned long *size)
{
    unsigned long n = 0;
    nox_u8 *data = read_disk(name, &n);
    if (!data)
        return 1;
    free(data);
    *size = n;
    return 0;
}

void dk_hold(int on)
{
    (void)on;
}

/* ---- the keys and the clock ---- */
static int pending_key = -1;
static int waited_key;

void in_flush(void)
{
    pending_key = -1;
}

int in_key(void)
{
    int k = pending_key;
    pending_key = -1;
    return k;
}

int in_right_press(void)
{
    return 0;
}

int in_left_press(void)
{
    return 0;
}

int in_x(void)
{
    return 160;
}

int in_y(void)
{
    return 128;
}

/* the frame: the clock goes on, the screen as drawn is written, and the player's key is set for this frame */
static const char *cur_name;
static int cur_lang;
static FILE *trace, *shots;
static unsigned long ev_last;
static int ev_seen;

static int glyph_text(const nox_u8 *s, int n, char *out)
{
    int k, o = 0;
    for (k = 0; k < n && o < 200; k++) {
        if (s[k] < 95)
            out[o++] = (char)(s[k] + 32);
        else
            o += sprintf(out + o, "#%d", (int)s[k]);
    }
    out[o] = 0;
    return o;
}

static void trace_say_choose(const struct scn_state *s, unsigned long T)
{
    const nox_u8 *e = s->say ? s->say : s->choose;
    unsigned long idx;
    char buf[400];
    int i, o = 0;
    if (!e) {
        ev_seen = 0;
        return;
    }
    idx = (unsigned long)(e - (R.tl + 8)) / EVSZ;
    if (ev_seen && idx == ev_last)
        return;
    ev_seen = 1;
    ev_last = idx;
    if (e == s->say) {
        int nl = e[1];
        o += sprintf(buf + o, "say %d:", nl);
        for (i = 0; i < nl && i < 3; i++) {
            unsigned long len = 0;
            const nox_u8 *ln = str_of(rd32(e + 8 + 4 * i), &len);
            char tmp[200];
            glyph_text(ln, (int)len, tmp);
            o += sprintf(buf + o, " [%s]", tmp);
        }
    } else {
        o += sprintf(buf, "choose:");
        for (i = 0; i < 2; i++) {
            unsigned long len = 0;
            const nox_u8 *opt = str_of(rd32(e + 8 + 4 * i), &len);
            char tmp[200];
            glyph_text(opt, (int)len, tmp);
            o += sprintf(buf + o, " [%s]", tmp);
        }
    }
    fprintf(trace, "w %lu %lu %s\n", T, idx, buf);
}

static void trace_frame(void)
{
    struct scn_state s;
    int lit = 0, x, y, k;
    unsigned long T = R.T;
    int pic, face = -1;
    state_at(T, &s);
    for (y = SP_PH; y < SCR_H; y++)            /* the key line is on the last line here, under the picture on the PC */
        for (x = 0; x < SCR_W; x++) {
            int c = dot_colour(x, y);
            if (c == SP_TXT_WHITE || c == SP_TXT_CYAN || c == SP_TXT_LGREY)
                lit++;
        }
    pic = shown_cur >= 0 ? buf_id[shown_cur] : -1;
    if (s.face)
        face = (int)rd32(s.face + 8);
    fprintf(trace, "f %lu %d %d %d %d", T, lit, pic, face, s.np);
    for (k = 0; k < s.np; k++)
        fprintf(trace, " %d", (int)rd32(s.parts[k] + 8));
    fprintf(trace, "\n");
    if (shots) {                       /* every point of the picture's rows with its colours: two builds can be compared */
        unsigned long h = 2166136261UL;
        for (y = 0; y < SP_PH; y++)
            for (x = 0; x < SCR_W; x++)
                h = ((h ^ (unsigned long)dot_colour(x, y)) * 16777619UL) & 0xFFFFFFFFUL;
        for (k = 0; k < 32; k++)
            h = ((h ^ pal_day[k] ^ ((unsigned long)(night_bottom > night_top ? pal_night[k] : 0) << 12)) * 16777619UL) & 0xFFFFFFFFUL;
        h = ((h ^ (unsigned long)(night_top * 256 + night_bottom)) * 16777619UL) & 0xFFFFFFFFUL;
        fprintf(shots, "%s %d %lu %lu\n", cur_name, cur_lang, T, h);
    }
    trace_say_choose(&s, T);
}

void ui_frame(void)
{
    fields_now++;
    if (trace)
        trace_frame();
    if (R.paused == 1 || R.paused == 2) {
        waited_key++;
        if (waited_key == 50) {
            pending_key = R.paused == 1 ? KEY_ONE : KEY_RETURN;
            waited_key = 0;
        }
    } else {
        waited_key = 0;
    }
}

/* ---- the program ---- */
static nox_u8 *load_or_die(const char *name, unsigned long *size)
{
    nox_u8 *d = (nox_u8 *)dk_file(name, size);
    if (!d) {
        printf("cannot read %s%s\n", disk_dir, name);
        exit(2);
    }
    return d;
}

int main(int argc, char **argv)
{
    int i, lang;
    unsigned long size = 0;
    nox_u8 *blob, *font, *words;
    if (argc < 3) {
        printf("usage: amiga_side <disk folder> <trace file> <scene>...\n");
        return 2;
    }
    sprintf(disk_dir, "%s/", argv[1]);
    trace = fopen(argv[2], "w");
    if (!trace)
        return 2;
    if (getenv("SCENE_SHOTS"))
        shots = fopen(getenv("SCENE_SHOTS"), "w");
    blob = load_or_die("scenes", &size);
    if (scene_load(blob)) {
        printf("scene_load failed\n");
        return 1;
    }
    font = load_or_die("font", &size);
    if (txt_font(font)) {
        printf("font: bad\n");
        return 1;
    }
    words = load_or_die("words", &size);
    if (txt_words(words)) {
        printf("words: bad\n");
        return 1;
    }
    for (i = 3; i < argc; i++) {
        for (lang = 0; lang < 2; lang++) {
            int left;
            cur_name = argv[i];
            cur_lang = lang;
            fprintf(trace, "scene %s %d\n", argv[i], lang);
            pending_key = -1;
            waited_key = 0;
            ev_seen = 0;
            left = scene_play(argv[i], lang, 0);
            fprintf(trace, "end %lu %d %d\n", (unsigned long)R.T, lang, left);
        }
    }
    fclose(trace);
    if (shots)
        fclose(shots);
    (void)cur_name;
    (void)cur_lang;
    (void)night_top;
    (void)night_bottom;
    (void)pal_day;
    (void)pal_night;
    return 0;
}
