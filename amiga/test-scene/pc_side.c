/* The story of the PC (pc/story.c) on the PC, for the scene test (amiga/test-scene/run.py builds it with clang). The real
   story_play runs; the window, the keys, the clock and the data files are stand-ins, the same as amiga_side.c has: a fake
   clock of 20 ms a frame, the player's key one second after a choice or a wait for a key, nothing else. Each frame the
   state on the screen is written to the trace, in the same form as amiga_side.c writes it.

   usage: pc_side <stpic and stscn folder> <trace file> <scene name>... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../pc/story.c"
#include "../../pc/gen/words.c"

u8 scr[SCR_W * SCR_H];
Input in;
u8 lang;

const char *word(int w)
{
    return w >= 0 && w < W_COUNT ? WORDS[w][lang ? 1 : 0] : "?";
}

void plat_palette(const u8 *rgb, int first, int n)
{
    (void)rgb;
    (void)first;
    (void)n;
}

void plat_sound(int on)               /* the story locks the sound while it changes it: no sound here */
{
    (void)on;
}

void snd_tune(const char *name)
{
    (void)name;
}

void snd_effect(int sfx, int near)
{
    (void)sfx;
    (void)near;
}

/* ---- the files and the clock ---- */
static u8 *stpic_buf, *stscn_buf;
static u32 stpic_n, stscn_n;
static u32 clock_ms;

const u8 *pak(const char *name, u32 *size)
{
    if (strcmp(name, "stpic") == 0) {
        if (size)
            *size = stpic_n;
        return stpic_buf;
    }
    if (strcmp(name, "stscn") == 0) {
        if (size)
            *size = stscn_n;
        return stscn_buf;
    }
    return 0;
}

u32 plat_ms(void)
{
    return clock_ms;
}

/* ---- the trace ---- */
static FILE *trace;
static unsigned long ev_last;
static int ev_seen;

struct pst {
    int cur;
    const u8 *say, *choose, *face;
    const u8 *parts[MAX_PARTS];
    int np;
};

/* the state at T: the same events as render_at reads (the picture, the words, the face and the parts) */
static void pc_state(u32 T, struct pst *s)
{
    u32 n = rd32(R.tl + 4), i, t;
    const u8 *e;
    s->cur = -1;
    s->say = s->choose = s->face = 0;
    s->np = 0;
    for (i = 0; i < n; i++) {
        e = R.tl + 8 + i * EVSZ;
        t = rd32(e + 4);
        if (t > T)
            break;
        switch (e[0]) {
        case OP_PIC: s->cur = (int)rd32(e + 8); break;
        case OP_PART: if (s->np < MAX_PARTS) s->parts[s->np++] = e; break;
        case OP_CLEAR: s->np = 0; s->face = 0; break;
        case OP_FACE: s->face = e; break;
        case OP_SAY: s->say = e; s->choose = 0; break;
        case OP_CHOOSE: s->choose = e; s->say = 0; break;
        default: break;
        }
    }
    if (s->choose && T >= rd32(s->choose + 4) + rd32(s->choose + 20))
        s->choose = 0;
}

static int glyph_text(const u8 *s, int n, char *out)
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

static void trace_say_choose(const struct pst *s, u32 T)
{
    const u8 *e = s->say ? s->say : s->choose;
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
            u32 len = 0;
            const u8 *ln = str_of(rd32(e + 8 + 4 * i), &len);
            char tmp[200];
            glyph_text(ln, (int)len, tmp);
            o += sprintf(buf + o, " [%s]", tmp);
        }
    } else {
        o += sprintf(buf, "choose:");
        for (i = 0; i < 2; i++) {
            u32 len = 0;
            const u8 *opt = str_of(rd32(e + 8 + 4 * i), &len);
            char tmp[200];
            glyph_text(opt, (int)len, tmp);
            o += sprintf(buf + o, " [%s]", tmp);
        }
    }
    fprintf(trace, "w %lu %lu %s\n", (unsigned long)T, idx, buf);
}

static void trace_frame(void)
{
    struct pst s;
    u32 T = R.T;
    int lit = 0, x, y, k;
    int face = -1;
    pc_state(T, &s);
    for (y = PH; y < PH + 48; y++)
        for (x = 0; x < 320; x++)
            if (scr[y * 320 + x] != BASE)
                lit++;
    if (s.face)
        face = (int)rd32(s.face + 8);
    fprintf(trace, "f %lu %d %d %d %d", (unsigned long)T, lit, s.cur, face, s.np);
    for (k = 0; k < s.np; k++)
        fprintf(trace, " %d", (int)rd32(s.parts[k] + 8));
    fprintf(trace, "\n");
    trace_say_choose(&s, T);
}

/* ---- the frame: the clock goes on, the screen as drawn is written, the player's key is set for this frame ---- */
static int pending_key = -1;
static int waited;

void plat_frame(void)
{
    if (trace)
        trace_frame();
    clock_ms += 20;
    in.n_hit = 0;
    if (R.paused == 1 || R.paused == 2) {
        waited++;
        if (waited == 50) {
            pending_key = R.paused == 1 ? '1' : KEY_ENTER;
            waited = 0;
        }
    } else {
        waited = 0;
    }
    if (pending_key >= 0) {
        in.hit[0] = (u8)pending_key;
        in.n_hit = 1;
        pending_key = -1;
    }
}

static u8 *read_file(const char *folder, const char *name, u32 *n)
{
    char path[400];
    FILE *f;
    long size;
    u8 *buf;
    sprintf(path, "%s/%s", folder, name);
    f = fopen(path, "rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (u8 *)malloc((size_t)size + 1);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        return 0;
    }
    fclose(f);
    *n = (u32)size;
    return buf;
}

/* --stills <out folder> then name lang ms...: the screen at each moment (the scene's time in ms), 320 x 200 colour
   indices (0 to 15 are the picture's, 16 to 19 are the text's: the PC's colour minus 240) in <name>-<lang>-<ms>.raw */
static int stills(const char *out, int argc, char **argv, int first)
{
    int i;
    for (i = first; i + 2 < argc; i += 3) {
        char path[400];
        FILE *f;
        int y, x;
        u32 ms = (u32)atol(argv[i + 2]);
        lang = (u8)atoi(argv[i + 1]);
        story_still(argv[i], lang, 0, ms);
        sprintf(path, "%s/%s-%d-%lu.raw", out, argv[i], (int)lang, (unsigned long)ms);
        f = fopen(path, "wb");
        if (!f)
            return 1;
        for (y = 0; y < SCR_H; y++)
            for (x = 0; x < SCR_W; x++) {
                int c = scr[y * SCR_W + x] - BASE;
                fputc(c < 0 ? 0 : c, f);
            }
        fclose(f);
        printf("still %s\n", path);
    }
    return 0;
}

int main(int argc, char **argv)
{
    int i, l;
    if (argc < 3) {
        printf("usage: pc_side <folder> <trace file> <scene>...\n");
        return 2;
    }
    stpic_buf = read_file(argv[1], "stpic", &stpic_n);
    stscn_buf = read_file(argv[1], "stscn", &stscn_n);
    if (!stpic_buf || !stscn_buf) {
        printf("cannot read stpic or stscn in %s\n", argv[1]);
        return 2;
    }
    if (strcmp(argv[2], "--stills") == 0) {
        if (argc < 4)
            return 2;
        return stills(argv[3], argc, argv, 4);
    }
    trace = fopen(argv[2], "w");
    if (!trace)
        return 2;
    for (i = 3; i < argc; i++) {
        for (l = 0; l < 2; l++) {
            int left;
            lang = (u8)l;
            fprintf(trace, "scene %s %d\n", argv[i], l);
            pending_key = -1;
            waited = 0;
            ev_seen = 0;
            left = story_play(argv[i]);
            fprintf(trace, "end %lu %d %d\n", (unsigned long)R.T, l, left);
        }
    }
    fclose(trace);
    return 0;
}
