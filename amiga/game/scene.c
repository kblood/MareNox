/* The story between the missions on the Amiga (scene.h). The scenes of the disk are played the way pc/story.c plays them, event
   by event: the timeline and its pauses (a key or a click finishes a line, the next one goes on, Esc leaves), the words written
   letter by letter at 25 a second, the choice under the picture, the pictures and their transitions (scene_pic.c), the parts
   that move over a picture, the faces that talk, the stars, the effects (shake, glitch, flash, tint, shadow) and the sound cues.
   The clock is the video fields (20 ms each); the scene's time is the PC's: it runs with the clock and jumps when a line is
   finished, as the PC's does.

   The file is the one pack_story.py makes (its docstring has the layout). Every number is little endian. Plain C89. */
#include "../bench/tell.h"
#include "disk.h"
#include "input.h"
#include "scene.h"
#include "scene_pic.h"
#include "screen.h"
#include "sfx.h"
#include "text.h"
#include "ui.h"
#include "words_ids.h"

enum { OP_MUSIC = 1, OP_PIC, OP_PART, OP_STARS, OP_SAY, OP_WAITKEY, OP_CHOOSE, OP_FACE, OP_EFFECT, OP_SCAN, OP_SOUND, OP_CLEAR };
enum { FX_GLITCH, FX_FLASH, FX_SHAKE, FX_TINT, FX_SHADOW };
#define EVSZ 24
#define FIELD_MS 20                   /* one field of the PAL display: the scene's clock */
#define DT_MAX 2000                   /* ms: the most one frame may add. A read ahead from the disk stops the picture, not the clock */
#define MAX_PARTS 16
#define MAX_FX 24
#define MAX_TXT 40
#define MAX_PART_FILES 8
#define FACE_FILES 5
#define FACE_BYTES 8192UL             /* four frames of 64 x 64 dots, each four planes (amiga/disk/assets.py) */
#define FACE_FRAME 2048UL
#define FACE_BUFS 2                   /* the face that talks and the one after it */
#define FACE_Y 88
#define CHOOSE_Y0 168                 /* the two answers, and the clicks that pick them */
#define CHOOSE_Y1 184
#define ROW_H 16                     /* a line of the text area */
#define CHOOSE_MARK 30                /* the glyph '>' */
#define KEY_ONE 0x01                  /* Amiga raw codes of the keys 1 and 2 */
#define KEY_TWO 0x02
#define SAY_Y 176                     /* the glyph slots of one, two and three lines */
#define TXT_TOP SCR_TEXT_Y

static const int MOUTH[4] = {0, 1, 2, 1};

static const nox_u8 *sts;
static const nox_u8 *part_mem[MAX_PART_FILES];
static int part_failed[MAX_PART_FILES];
static nox_u8 *face_mem[FACE_BUFS];
static int face_id[FACE_BUFS], face_now;     /* the faces in memory, and which of them is on the screen */
static int face_failed[FACE_FILES];

static unsigned long rd32(const nox_u8 *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

static unsigned long lcg(unsigned long s)
{
    return (1664525UL * s + 1013904223UL) & 0xFFFFFFFFUL;
}

/* The random numbers of glitch and shake (pc/story.c's rng_n): floor(s / 2^32 * n) */
static unsigned long rng_s;
static int rng_n(int n)
{
    unsigned long hi, lo;
    rng_s = lcg(rng_s);
    hi = rng_s >> 16;
    lo = rng_s & 0xFFFFUL;
    return (int)((hi * (unsigned long)n + ((lo * (unsigned long)n) >> 16)) >> 16);
}

/* floor of a / b for b > 0 */
static int floordiv(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* ---- the scene's data ---- */

/* a string of the strings table: its glyphs (the bytes) and its length */
static const nox_u8 *str_of(unsigned long i, unsigned long *len)
{
    const nox_u8 *base = sts + 8;
    const nox_u8 *p = base + rd32(base + 4 + 4 * i);
    *len = rd32(p);
    return p + 4;
}

/* the table of a scene by its name; chooses gets its number of choices. 0 when there is no such scene. */
static const nox_u8 *find_scene(const char *name, int *chooses)
{
    const nox_u8 *dir = sts + rd32(sts + 4);
    unsigned long n = 0, i, count = rd32(dir), len;
    while (name[n])
        n++;
    for (i = 0; i < count; i++) {
        const nox_u8 *e = dir + 4 + 12 * i;
        const nox_u8 *s = str_of(rd32(e), &len);
        unsigned long j;
        if (len != n)
            continue;
        for (j = 0; j < n && s[j] == (nox_u8)name[j]; j++)
            ;
        if (j == n) {
            *chooses = (int)rd32(e + 4);
            return sts + rd32(e + 8);
        }
    }
    return 0;
}

int scene_exists(const char *name)
{
    int chooses = 0;
    return sts != 0 && find_scene(name, &chooses) != 0;
}

/* a part of the story (its frames), loaded when first wanted; 0 when there is no such file */
static const nox_u8 *part_get(unsigned long id)
{
    char name[10];
    unsigned long size = 0;
    if (id >= MAX_PART_FILES)
        return 0;
    if (part_mem[id])
        return part_mem[id];
    if (part_failed[id])
        return 0;
    name[0] = 'p';
    name[1] = 'a';
    name[2] = 'r';
    name[3] = 't';
    name[4] = '-';
    name[5] = (char)('0' + (int)id / 10);
    name[6] = (char)('0' + (int)id % 10);
    name[7] = 0;
    part_mem[id] = dk_file(name, &size);
    part_failed[id] = part_mem[id] == 0;
    return part_mem[id];
}

static int face_have(unsigned long id)
{
    int i;
    for (i = 0; i < FACE_BUFS; i++)
        if (face_id[i] == (int)id)
            return i;
    return -1;
}

/* the buffer with a face (4 frames), read when it is not in memory, over the one that is not on the screen; -1 when it cannot
   be had */
static int face_get(unsigned long id)
{
    char name[10];
    unsigned long size = 0;
    int i;
    if (id >= FACE_FILES || face_failed[id])
        return -1;
    i = face_have(id);
    if (i >= 0)
        return i;
    i = 1 - face_now;
    name[0] = 'f';
    name[1] = 'a';
    name[2] = 'c';
    name[3] = 'e';
    name[4] = '-';
    name[5] = (char)('0' + (int)id / 10);
    name[6] = (char)('0' + (int)id % 10);
    name[7] = 0;
    face_id[i] = -1;
    if (dk_load(name, face_mem[i], FACE_BYTES, &size) != 0) {
        face_failed[id] = 1;
        return -1;
    }
    face_id[i] = (int)id;
    return i;
}

/* ---- the timeline and the clock (the state machine of pc/story.c) ---- */

static struct {
    const nox_u8 *tbl, *tl;               /* the scene's table of timelines; the timeline now */
    int chooses, lang, paused, done, last; /* paused: 0 no, 1 at an answer, 2 at a wait for a key */
    unsigned long combo, n, ei, dur, T;
} R;

static const nox_u8 *ev_at(unsigned long i)
{
    return R.tl + 8 + i * EVSZ;
}

static const nox_u8 *timeline(const nox_u8 *tbl, int chooses, int lang, unsigned long combo)
{
    return sts + rd32(tbl + 4 * ((unsigned long)(lang ? 1 : 0) * (1UL << chooses) + combo));
}

static void choose_timeline(unsigned long combo)
{
    R.combo = combo;
    R.tl = timeline(R.tbl, R.chooses, R.lang, combo);
    R.n = rd32(R.tl + 4);
    R.dur = rd32(R.tl);
}

static void tune_of(unsigned long id)
{
    char name[48];
    unsigned long len, k;
    const nox_u8 *s;
    if (id == 0xFFFFFFFFUL) {
        sfx_tune(0);
        return;
    }
    s = str_of(id, &len);
    if (len > sizeof name - 1)
        len = sizeof name - 1;
    for (k = 0; k < len; k++)
        name[k] = (char)s[k];
    name[len] = 0;
    sfx_tune(name);
}

/* the events up to the target; a choice or a wait for a key stops them at its time. jumping: no sound effects */
static void go_to(unsigned long target, int jumping)
{
    while (R.ei < R.n) {
        const nox_u8 *e = ev_at(R.ei);
        unsigned long t = rd32(e + 4);
        if (t > target)
            break;
        if (e[0] == OP_CHOOSE) {
            R.T = t;
            R.paused = 1;
            return;
        }
        if (e[0] == OP_WAITKEY) {
            R.T = t;
            R.paused = 2;
            return;
        }
        R.ei++;
        if (e[0] == OP_MUSIC)
            tune_of(rd32(e + 8));
        else if (e[0] == OP_SOUND && !jumping)
            sfx_scene(e[1] < 6 ? e[1] : 0);
    }
    R.T = target;
    if (target >= R.dur)
        R.done = 1;
}

static void pick(int p)
{
    const nox_u8 *e = ev_at(R.ei);
    unsigned long t = rd32(e + 4), id = e[1], dur = rd32(e + 20);
    choose_timeline((R.combo & ~(1UL << id)) | ((unsigned long)(p - 1) << id));
    R.ei = 0;
    while (R.ei < R.n && rd32(ev_at(R.ei) + 4) <= t)
        R.ei++;
    R.paused = 0;
    R.last = p;
    go_to(t + dur, 1);
}

static void resume_wait(void)
{
    const nox_u8 *e = ev_at(R.ei);
    unsigned long t = rd32(e + 4), hold = rd32(e + 8);
    R.paused = 0;
    R.ei++;
    go_to(t + hold, 1);
}

static int answer(int p)
{
    if (R.paused != 1 || p < 1 || p > 2)
        return 0;
    pick(p);
    return 1;
}

/* 1 while the text being written (the last say, with no answer after it) is not done; its end is set */
static int say_going(unsigned long *end)
{
    unsigned long i;
    const nox_u8 *last = 0;
    for (i = 0; i < R.n; i++) {
        const nox_u8 *e = ev_at(i);
        if (rd32(e + 4) > R.T)
            break;
        if (e[0] == OP_SAY || e[0] == OP_CHOOSE)
            last = e;
    }
    if (!last || last[0] != OP_SAY)
        return 0;
    *end = rd32(last + 4) + 40UL * rd32(last + 20);
    return R.T < *end;
}

/* the time of the next text, answer or wait; the scene's end when there is none */
static unsigned long next_stop(void)
{
    unsigned long i;
    for (i = R.ei; i < R.n; i++) {
        const nox_u8 *e = ev_at(i);
        if (e[0] == OP_SAY || e[0] == OP_CHOOSE || e[0] == OP_WAITKEY) {
            unsigned long t = rd32(e + 4);
            return t > R.T ? t : R.T;
        }
    }
    return R.dur;
}

/* a key or a click: finish the text being written, else go on to the next text, answer or wait */
static void advance(void)
{
    unsigned long end = 0;
    if (R.done)
        return;
    if (R.paused == 2) {
        resume_wait();
        return;
    }
    if (R.paused == 1)
        return;
    if (say_going(&end))
        go_to(end, 1);
    else
        go_to(next_stop(), 1);
}

static void click(int x, int y)
{
    (void)x;
    if (R.paused == 1) {
        if (y >= CHOOSE_Y0 && y < CHOOSE_Y0 + ROW_H)
            answer(1);
        else if (y >= CHOOSE_Y1 && y < CHOOSE_Y1 + ROW_H)
            answer(2);
        return;
    }
    advance();
}

static void step(unsigned long dt)
{
    if (R.paused || R.done)
        return;
    R.T += dt;
    go_to(R.T, 0);
}

/* ---- the state at a time (the events up to it, as pc/story.c's render_at) ---- */

struct scn_state {
    const nox_u8 *say, *choose, *stars, *face;
    const nox_u8 *parts[MAX_PARTS], *fx[MAX_FX];
    int np, nfx;
    int cur, old, trans;
    unsigned long pt, pdur;
};

static void state_at(unsigned long T, struct scn_state *s)
{
    unsigned long i;
    s->say = s->choose = s->stars = s->face = 0;
    s->np = s->nfx = 0;
    s->cur = s->old = -1;
    s->trans = SP_TR_CUT;
    s->pt = s->pdur = 0;
    for (i = 0; i < R.n; i++) {
        const nox_u8 *e = ev_at(i);
        unsigned long t = rd32(e + 4);
        if (t > T)
            break;
        switch (e[0]) {
        case OP_PIC:
            s->old = s->cur;
            s->cur = (int)rd32(e + 8);
            s->trans = e[1];
            s->pt = t;
            s->pdur = rd32(e + 12);
            break;
        case OP_PART:
            if (s->np < MAX_PARTS)
                s->parts[s->np++] = e;
            break;
        case OP_CLEAR:
            s->np = 0;
            s->face = 0;
            break;
        case OP_FACE:
            s->face = e;
            break;
        case OP_SAY:
            s->say = e;
            s->choose = 0;
            break;
        case OP_CHOOSE:
            s->choose = e;
            s->say = 0;
            break;
        case OP_STARS:
            s->stars = e;
            break;
        case OP_EFFECT:
            if (s->nfx < MAX_FX)
                s->fx[s->nfx++] = e;
            break;
        default:
            break;
        }
    }
    if (s->choose && T >= rd32(s->choose + 4) + rd32(s->choose + 20))
        s->choose = 0;
}

/* the effects running now: the palette's (flash, tints, the shadow band) and the moves (shake, glitch) */
struct fx_now {
    int flash, ntint, tint[MAX_FX];
    int shadow_a, shadow_b;
    int dx, dy, move, torn;               /* torn: some of rowsh is not 0 */
    signed char rowsh[SP_PH];
};

static void effects(const struct scn_state *s, unsigned long T, struct fx_now *f)
{
    int k, yy, shake_done = 0;
    f->flash = 0;
    f->ntint = 0;
    f->shadow_a = f->shadow_b = 0;
    f->dx = f->dy = 0;
    f->move = f->torn = 0;
    for (k = 0; k < s->nfx; k++) {
        const nox_u8 *ee = s->fx[k];
        unsigned long et = rd32(ee + 4), ed = rd32(ee + 8), ddt;
        int kind = ee[1];
        if (!(et <= T && T < et + ed) || ed == 0)
            continue;
        ddt = T - et;
        if (kind == FX_SHADOW) {
            if (!f->shadow_b) {
                int num = 152 * (int)ed - 213 * (int)ddt;
                int t0 = floordiv(2 * num + (int)ed, 2 * (int)ed);
                int a = t0 > 0 ? t0 : 0, b = t0 + 61 < SP_PH ? t0 + 61 : SP_PH;
                if (b > a) {
                    f->shadow_a = a;
                    f->shadow_b = b;
                }
            }
        } else if (kind == FX_TINT) {
            if (f->ntint < MAX_FX)
                f->tint[f->ntint++] = ee[2] & 15;
        } else if (kind == FX_FLASH) {
            f->flash = 1;
        } else if (kind == FX_GLITCH) {
            int n;
            for (yy = 0; !f->torn && yy < SP_PH; yy++)
                f->rowsh[yy] = 0;
            f->torn = 1;
            rng_s = (T / 80UL) + et;
            for (n = 0; n < 5; n++) {
                int ry = rng_n(SP_PH), rh = 1 + rng_n(6), rdx = rng_n(33) - 16;
                int sh = rdx >= 8 ? 1 : rdx <= -8 ? -1 : 0;
                for (yy = ry; yy < ry + rh && yy < SP_PH; yy++)
                    f->rowsh[yy] = (signed char)(f->rowsh[yy] + sh);
            }
            f->move = 1;
        } else if (kind == FX_SHAKE && !shake_done) {
            int nn, ddy;
            shake_done = 1;
            rng_s = (T / 80UL) + 99991UL + et;
            nn = rng_n(15) - 7;
            f->dx = (nn * (int)(ed - ddt)) / (int)ed;
            nn = rng_n(7) - 3;
            ddy = (nn * (int)(ed - ddt)) / (int)ed;
            f->dy = ddy;
            f->move = 1;
        }
    }
}

/* ---- the text area: the words and the choice (its lines are SCR_TEXT_Y and down) ---- */

static const nox_u8 *txt_ev;          /* the say or the choice on the text area */
static int txt_kind;                  /* 0 none, 1 a say, 2 a choice */
static unsigned long txt_pick;
static int txt_shown[3];              /* the letters of each line drawn so far */
static int key_shown;                 /* the key line (its words) is on the text area's first line */

static int centred(int len)
{
    int x = (SCR_W - CHAR_W * len) / 2;
    return x < 0 ? 0 : x;
}

/* one line of glyphs at x, y in a colour; the text stops at the right edge (as pc/story.c) */
static void draw_line(int x, int y, const nox_u8 *s, int n, int colour)
{
    int k;
    for (k = 0; k < n; k++, x += CHAR_W) {
        if (x + CHAR_W > SCR_W)
            break;
        sp_glyph(x, y, txt_glyph(s[k]), colour);
    }
}

static void choose_draw(const nox_u8 *e, unsigned long pick)
{
    int i;
    for (i = 0; i < 2; i++) {
        unsigned long len = 0;
        const nox_u8 *opt = str_of(rd32(e + 8 + 4 * i), &len);
        nox_u8 buf[MAX_TXT + 2];
        int sel = pick == (unsigned long)(i + 1), n2, k;
        if (len > MAX_TXT)
            len = MAX_TXT;
        buf[0] = sel ? CHOOSE_MARK : 0;
        buf[1] = 0;
        for (k = 0; k < (int)len; k++)
            buf[2 + k] = opt[k];
        n2 = (int)len + 2;
        draw_line(centred(n2), i == 0 ? CHOOSE_Y0 : CHOOSE_Y1, buf, n2, sel ? SP_TXT_CYAN : SP_TXT_LGREY);
    }
}

/* the letters of a say: 25 a second from its time; a line that has not come yet shows nothing */
static void say_draw(const nox_u8 *e, unsigned long T)
{
    int nl = e[1], i, slot[3] = {0, 0, 0}, left;
    unsigned long total = rd32(e + 20), st = rd32(e + 4), cnt;
    if (nl == 1) {
        slot[0] = SAY_Y;
    } else if (nl == 2) {
        slot[0] = CHOOSE_Y0;
        slot[1] = CHOOSE_Y1;
    } else if (nl == 3) {
        slot[0] = 160;
        slot[1] = 176;
        slot[2] = 192;
    }
    cnt = (T - st) * 25UL / 1000UL + 1;
    left = (int)(cnt < total ? cnt : total);
    for (i = 0; i < nl && i < 3; i++) {
        unsigned long len = 0;
        const nox_u8 *ln = str_of(rd32(e + 8 + 4 * i), &len);
        int show = left > 0 ? (left < (int)len ? left : (int)len) : 0, k;
        int x0 = centred((int)len);
        for (k = txt_shown[i]; k < show; k++) {
            int x = x0 + CHAR_W * k;
            if (x + CHAR_W > SCR_W)
                break;
            sp_glyph(x, slot[i], txt_glyph(ln[k]), SP_TXT_WHITE);
        }
        if (show > txt_shown[i])
            txt_shown[i] = show;
        left -= (int)len;
    }
}

static void text_update(const struct scn_state *s, unsigned long T)
{
    const nox_u8 *ev = 0;
    int kind = 0;
    unsigned long pick = 0;
    if (s->choose) {
        ev = s->choose;
        kind = 2;
        pick = rd32(ev + 16);
    } else if (s->say) {
        ev = s->say;
        kind = 1;
    }
    if (kind != txt_kind || ev != txt_ev || pick != txt_pick) {
        scr_fill(0, TXT_TOP, SCR_W, SCR_H - TXT_TOP, SP_TXT_BG);
        txt_kind = kind;
        txt_ev = ev;
        txt_pick = pick;
        txt_shown[0] = txt_shown[1] = txt_shown[2] = 0;
        key_shown = 0;
        if (kind == 2)
            choose_draw(ev, pick);
    }
    if (kind == 1)
        say_draw(ev, T);
}

/* The key line (pc/story.c's key_line): how to go on, on the screen's last line for the first six seconds, and not at a
   choice (there Enter does nothing). The story's words end above it. Its line is cleared when it goes off. */
#define KEY_Y (SCR_H - 8)
static void key_update(int want)
{
    unsigned long n = 0;
    int len;
    const nox_u8 *s;
    if (want == key_shown)
        return;
    if (!want) {
        scr_fill(0, KEY_Y, SCR_W, 8, SP_TXT_BG);
        key_shown = 0;
        return;
    }
    s = txt_word(AW_STORY_KEYS, R.lang, &len);
    n = (unsigned long)len;
    if (!s || n == 0)
        return;
    key_shown = 1;
    draw_line(centred((int)n), KEY_Y, s, (int)n, SP_TXT_LGREY);
}

/* ---- the overlays: stars, parts and the face, over the picture (scene_pic.c saves their ground) ----
   The parts and the face are listed first: when the list and the picture are those of the last frame, nothing is drawn. */

struct item {
    short x, y, wb, h;
    const nox_u8 *mask, *planes;
};
static struct item items[2][MAX_PARTS + 1];      /* this frame's and the last one's */
static int n_items[2], items_now, items_old_ok;

static int face_at[2] = {-1, -1};     /* the face's place in this frame's list and the last one's (-1: none) */
static int stars_on;                  /* 1 when the last frame has stars */
static int waited;                    /* 1 when a frame had to wait for a disk read: the scene's clock leaves that out */

static void add_item(int x, int y, int wb, int h, const nox_u8 *mask, const nox_u8 *planes)
{
    struct item *t = &items[items_now][n_items[items_now]++];
    t->x = (short)x;
    t->y = (short)y;
    t->wb = (short)wb;
    t->h = (short)h;
    t->mask = mask;
    t->planes = planes;
}

/* whether two overlays of a list overlap (wb in bytes, dots in x) */
static int overlap(const struct item *a, const struct item *b)
{
    return a->x < b->x + 8 * b->wb && b->x < a->x + 8 * a->wb && a->y < b->y + b->h && b->y < a->y + a->h;
}

/* The face's frame alone changed (the same face, at the same place, opaque, no part over it): the new frame is copied over the
   old one, without the background being put back. 0 when that is not so: the frame is then drawn the full way. */
static int face_copy(const struct sp_view *v)
{
    const struct item *now = items[items_now], *old = items[!items_now], *f;
    int k, fi = face_at[items_now], n = n_items[items_now];
    if (!items_old_ok || fi < 0 || face_at[!items_now] != fi || n != n_items[!items_now] || !sp_same(v))
        return 0;
    f = &now[fi];
    if (f->mask || old[fi].mask || f->x != old[fi].x || f->y != old[fi].y || f->wb != old[fi].wb || f->h != old[fi].h
        || f->planes == old[fi].planes)
        return 0;
    for (k = 0; k < n; k++) {
        if (k == fi)
            continue;
        if (now[k].x != old[k].x || now[k].y != old[k].y || now[k].planes != old[k].planes || now[k].mask != old[k].mask
            || overlap(&now[k], f))
            return 0;
    }
    return sp_face_swap(f->x, f->y, f->wb, f->h, f->planes);
}

static int items_same(void)
{
    const struct item *a = items[0], *b = items[1];
    int k;
    if (!items_old_ok || n_items[0] != n_items[1])
        return 0;
    for (k = 0; k < n_items[0]; k++, a++, b++)
        if (a->x != b->x || a->y != b->y || a->planes != b->planes)
            return 0;
    return 1;
}

static void list_parts(const struct scn_state *s, unsigned long T, int dx, int dy)
{
    int k;
    for (k = 0; k < s->np; k++) {
        const nox_u8 *pe = s->parts[k];
        unsigned long pdur = rd32(pe + 20), pd = T - rd32(pe + 4), pid = rd32(pe + 8);
        unsigned long p12 = rd32(pe + 12), p16 = rd32(pe + 16);
        unsigned long x0 = p12 & 0xFFFFUL, y0 = p12 >> 16, x1 = p16 & 0xFFFFUL, y1 = p16 >> 16;
        unsigned long x, y, nf, wb, fh;
        const nox_u8 *part, *frame;
        if (pdur == 0) {
            x = pd > 0 ? x1 : x0;
            y = pd > 0 ? y1 : y0;
        } else if (pd >= pdur) {
            x = x1;
            y = y1;
        } else {
            x = (2UL * (x0 * (pdur - pd) + x1 * pd) + pdur) / (2UL * pdur);
            y = (2UL * (y0 * (pdur - pd) + y1 * pd) + pdur) / (2UL * pdur);
        }
        if (pid < MAX_PART_FILES && !part_mem[pid] && !part_failed[pid])
            waited = 1;
        part = part_get(pid);
        if (!part)
            continue;
        nf = rd32(part);
        wb = rd32(part + 4) >> 3;
        fh = rd32(part + 8);
        if (!nf || !wb || !fh)
            continue;
        frame = part + 12 + (pd * 6UL / 1000UL) % nf * (5UL * wb * fh);      /* the mask, then the four planes */
        add_item((int)x + dx, (int)y + dy, (int)wb, (int)fh, frame, frame + wb * fh);
    }
}

static void list_face(const struct scn_state *s, unsigned long T, int dx, int dy)
{
    unsigned long fid = rd32(s->face + 8), idx;
    int speak = 0, buf;
    if (s->say) {
        unsigned long st = rd32(s->say + 4), en = st + 40UL * rd32(s->say + 20);
        speak = st <= T && T < en;
    }
    if (speak)
        idx = (unsigned long)MOUTH[(T / 160UL) % 4UL];
    else
        idx = (T % 3700UL) < 120UL ? 3UL : 0UL;
    if (fid < FACE_FILES && face_have(fid) < 0 && !face_failed[fid]) {
        waited = 1;
        items_old_ok = 0;             /* the last frame's list may point into the buffer that is read over */
    }
    buf = face_get(fid);
    if (buf < 0)
        return;
    face_now = buf;
    face_at[items_now] = n_items[items_now];
    add_item((s->face[1] == 0 ? 16 : 240) + dx, FACE_Y + dy, 8, 64, 0, face_mem[buf] + idx * FACE_FRAME);
}

/* ---- one frame ---- */

/* What comes next is read ahead while the words stand: the next picture, the next face and the parts, one file a call. The
   scene's changes then wait for no disk. Returns 1 when it read something. */
static const nox_u8 *pf_tl;           /* the timeline and the event from which all is in memory */
static unsigned long pf_at;

static int read_ahead(void)
{
    unsigned long i;
    int pic = 0, face = 0;
    if (pf_tl == R.tl && pf_at == R.ei)
        return 0;
    for (i = R.ei; i < R.n; i++) {
        const nox_u8 *e = ev_at(i);
        unsigned long id = rd32(e + 8);
        if (e[0] == OP_PIC && !pic) {
            pic = 1;
            if (!sp_have((int)id)) {
                sp_prefetch((int)id);
                return 1;
            }
        } else if (e[0] == OP_FACE && !face) {
            face = 1;
            if (id < FACE_FILES && face_have(id) < 0 && !face_failed[id]) {
                items_old_ok = 0;
                face_get(id);
                return 1;
            }
        } else if (e[0] == OP_PART) {
            if (id < MAX_PART_FILES && !part_mem[id] && !part_failed[id]) {
                part_get(id);
                return 1;
            }
        }
    }
    pf_tl = R.tl;
    pf_at = R.ei;
    return 0;
}

#ifdef SCENE_PROFILE
static void profile_mark(int k);
#define MARK(k) profile_mark(k)
#else
#define MARK(k) ((void)0)
#endif

static void draw(void)
{
    struct scn_state s;
    struct fx_now f;
    struct sp_view v;
    struct sp_fx pf;
    unsigned long dt;
    int k, twinkles;

    state_at(R.T, &s);
    effects(&s, R.T, &f);
    dt = R.T >= s.pt ? R.T - s.pt : 0;

    v.cur = s.cur;
    v.old = s.old;
    v.trans = s.trans;
    v.pt = s.pt;
    v.dt = dt;
    v.dur = s.pdur;
    v.move = f.move;
    v.dy = f.dy;
    v.dxw = f.dx / 16;
    v.rowsh = f.torn ? f.rowsh : 0;

    items_now = !items_now;
    n_items[items_now] = 0;
    face_at[items_now] = -1;
    list_parts(&s, R.T, f.dx, f.dy);
    if (s.face)
        list_face(&s, R.T, f.dx, f.dy);
    twinkles = s.stars && s.stars[1] > 0;
    MARK(0);
    /* a face's new frame alone is copied in place; the copy starts with the beam near the top (ui_frame waited for it) */
    if (twinkles || stars_on || (!items_same() && !face_copy(&v)) || !sp_same(&v)) {
        sp_ov_restore();
        sp_show(&v);
        MARK(1);
        if (twinkles) {
            sp_stars_make(rd32(s.stars + 8), s.stars[1]);
            sp_stars(s.cur, R.T, f.dx, f.dy);
        }
        for (k = 0; k < n_items[items_now]; k++) {
            const struct item *t = &items[items_now][k];
            sp_image(t->x, t->y, t->wb, t->h, t->mask, t->planes);
        }
        items_old_ok = 1;
        stars_on = twinkles;
        MARK(2);
    }

    text_update(&s, R.T);
    key_update(R.T < 6000 && R.paused != 1);
    MARK(3);

    pf.fade = 0;
    pf.fade_num = pf.fade_dur = 0;
    if (s.trans == SP_TR_FADE && s.pdur > 0 && dt < s.pdur) {
        pf.fade = 1;
        pf.fade_dur = s.pdur;
        pf.fade_num = 2 * dt < s.pdur ? s.pdur - 2 * dt : 2 * dt - s.pdur;
    }
    pf.flash = f.flash;
    pf.ntint = f.ntint;
    for (k = 0; k < f.ntint; k++)
        pf.tint[k] = f.tint[k];
    pf.shadow_a = f.shadow_a;
    pf.shadow_b = f.shadow_b;
    sp_palette(&pf);
    MARK(4);
}

/* ---- the entry points ---- */

int scene_load(const nox_u8 *blob)
{
    unsigned long size = 0;
    const nox_u8 *pal;
    int i;
    if (!blob || blob[0] != 'S' || blob[1] != 'T' || blob[2] != 'S' || blob[3] != '1')
        return 1;
    pal = dk_file("palette8", &size);
    if (!pal || size < 48)
        return 1;
    if (sp_start())
        return 1;
    sp_colours(pal);
    for (i = 0; i < FACE_BUFS; i++) {
        face_mem[i] = (nox_u8 *)dk_alloc(FACE_BYTES);
        face_id[i] = -1;
        if (!face_mem[i])
            return 1;
    }
    sts = blob;
    return 0;
}

#ifdef SCENE_PROFILE
/* The frames of a scene for the emulator's test (scene-profile.adf). Four longest with no disk read in them, as fields and the
   scene's time in tenths of a second (two words each); then where the longest one's fields went: the step and the frame's
   lists, the picture, the images on it, the words (a byte each); the colours, the read ahead, the wait for the beam and the
   input (a byte each), and the frames of the display's wait; the sound's interrupts and the beam's line at its end; the
   change of the events' number and the event; then the number of frames and of fields, and the number of frames longer than
   ten fields and the longest with a disk read. The right button ends the scene and leaves them in D1 to D7 and A0 to A2, for
   the picture order that prints the registers. */
unsigned long scene_profile[10];
static unsigned long part_at;
static nox_u8 part_of[8];
static nox_u16 sound_at;
static unsigned long event_at;

/* The fields since the last mark belong to part k. */
static void profile_mark(int k)
{
    unsigned long now = scr_fields(), n = (now - part_at) & 0xFFFFFFUL;
    part_of[k] = (nox_u8)(n > 255 ? 255 : n);
    part_at = now;
}

static void profile_frame(unsigned long gap, int read)
{
    unsigned long v = (gap << 16 | (R.T / 100 & 0xFFFFUL));
    int i;
    scene_profile[8] += 0x10000UL + gap;
    if (read) {
        if (gap > (scene_profile[9] & 0xFFFFUL))
            scene_profile[9] = (scene_profile[9] & 0xFFFF0000UL) | gap;
    } else {
        if (gap > 10)
            scene_profile[9] += 0x10000UL;
        if (v > scene_profile[0]) {
            for (i = 0; i < 4; i++) {
                scene_profile[4] = scene_profile[4] << 8 | part_of[i];
                scene_profile[5] = scene_profile[5] << 8 | part_of[4 + i];
            }
            scene_profile[6] = (unsigned long)(nox_u16)(told[TELL_SOUND_FIELDS] - sound_at) << 16
                               | *(volatile nox_u16 *)0xDFF006UL;
            scene_profile[7] = (R.ei - event_at) << 16 | (R.ei & 0xFFFFUL);
        }
        for (i = 0; i < 4; i++) {
            if (v > scene_profile[i]) {
                unsigned long old = scene_profile[i];
                scene_profile[i] = v;
                v = old;
            }
        }
    }
    sound_at = told[TELL_SOUND_FIELDS];
    event_at = R.ei;
    for (i = 0; i < 8; i++)
        part_of[i] = 0;
}

static void profile_hold(void)
{
    __asm__ __volatile__("movem.l scene_profile,%%d1-%%d7/%%a0-%%a2"
                         : : : "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a0", "a1", "a2");
    for (;;)
        ;
}
#endif

int scene_play(const char *name, int lang, int state)
{
    int chooses = 0, left = 0, read = 0;
    unsigned long last, now, dt, gap;
    const nox_u8 *tbl;

    if (!sts)
        return 0;
    tbl = find_scene(name, &chooses);
    if (!tbl)
        return 0;
    sp_begin();
    txt_kind = 0;
    txt_ev = 0;
    txt_pick = 0;
    txt_shown[0] = txt_shown[1] = txt_shown[2] = 0;
    key_shown = 0;
    pf_tl = 0;
    items_old_ok = 0;
    stars_on = 0;
    scr_fill(0, TXT_TOP, SCR_W, SCR_H - TXT_TOP, SP_TXT_BG);
    R.tbl = tbl;
    R.chooses = chooses;
    R.lang = lang ? 1 : 0;
    R.paused = 0;
    R.done = 0;
    R.last = 0;
    R.ei = 0;
    R.T = 0;
    choose_timeline(0);
    told[TELL_STATE] = 0;
    told[TELL_SCENE_GAP] = 0;
    in_flush();
    go_to(0, 0);
    draw();
    dk_hold(1);
    while (read_ahead())                  /* before the clock starts: the next picture, the first faces, the parts */
        ;
    dk_hold(0);
    told[TELL_STATE] = (nox_u16)state;
    last = scr_fields();
    for (;;) {
        int k;
#ifdef SCENE_PROFILE
        scr_frame();                      /* ui_frame, its two parts timed */
        MARK(6);
        in_frame();
        MARK(7);
#else
        ui_frame();
#endif
        now = scr_fields();
        gap = (now - last) & 0xFFFFFFUL;
        if (!read && gap > told[TELL_SCENE_GAP])
            told[TELL_SCENE_GAP] = (nox_u16)(gap > 0xFFFFUL ? 0xFFFFUL : gap);
#ifdef SCENE_PROFILE
        profile_frame(gap, read);
#endif
        dt = gap * FIELD_MS;
        last = now;
        if (dt > DT_MAX)
            dt = DT_MAX;
        step(dt);
        if (in_right_press()) {
#ifdef SCENE_PROFILE
            profile_hold();
#endif
            left = 1;
            break;
        }
        while ((k = in_key()) >= 0) {
            if (k == KEY_ESC) {
                left = 1;
                break;
            }
            if (k == KEY_ONE || k == KEY_TWO)
                answer(k == KEY_ONE ? 1 : 2);
            else if (k == KEY_SPACE || k == KEY_RETURN)
                advance();
        }
        if (left)
            break;
        if (in_left_press())
            click(in_x(), in_y());
        waited = 0;
        sp_waited();
        draw();
        if (R.done)
            break;
        read = waited | sp_waited();
        if (read)
            last = scr_fields();          /* a change that had to wait for the disk is seen from its start */
        read |= read_ahead();
        MARK(5);
    }
    told[TELL_STATE] = 0;
    tune_of(0xFFFFFFFFUL);
    return left;
}
