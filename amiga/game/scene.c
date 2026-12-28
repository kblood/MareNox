/* The story between the missions on the Amiga (scene.h). The file is the one pack_story.py makes (its docstring has the
   layout): "STS1", the offset of the scenes, the strings (u32 count, offsets, then u32 length and the bytes), the scenes (u32
   count, then name string, chooses and the offset of the table, 12 bytes each), the tables (index = lang * 2^chooses + the
   answers) and the timelines (u32 duration in ms, u32 count, then events of 24 bytes: op, k, k2, k3, u32 time, f1..f4).
   Every number is little endian.

   This is the simple version of pc/story.c: pictures cut in (no transitions), the words all at once (no letter by letter),
   waits, choices and clears. Parts, faces, stars, scans and effects are not drawn yet (docs/AMIGA.md). Time counts pictures:
   one picture is 20 ms. Plain C89. */
#include "../bench/tell.h"
#include "disk.h"
#include "input.h"
#include "scene.h"
#include "screen.h"
#include "sfx.h"
#include "text.h"
#include "ui.h"

enum { OP_MUSIC = 1, OP_PIC, OP_PART, OP_STARS, OP_SAY, OP_WAITKEY, OP_CHOOSE, OP_FACE, OP_EFFECT, OP_SCAN, OP_SOUND, OP_CLEAR };
#define EVENT_BYTES 24
#define MS_PER_PICTURE 20
#define SKIP_AFTER 1000             /* ms: a key or a click before this does not end the scene */
#define SAY_Y 168                   /* the first line of words; a line is 16 lines high */
#define PIC_BYTES (4 + 4 * 20 * 152) /* a picture file: two words of size, four planes of 20 bytes a row, 152 rows */

static const nox_u8 *sts;
static nox_u8 *pic_buf;

static unsigned long rd32(const nox_u8 *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

int scene_load(const nox_u8 *blob)
{
    if (!blob || blob[0] != 'S' || blob[1] != 'T' || blob[2] != 'S' || blob[3] != '1')
        return 1;
    pic_buf = (nox_u8 *)dk_alloc(PIC_BYTES);
    if (!pic_buf)
        return 1;
    sts = blob;
    return 0;
}

/* a string of the strings table: its glyphs (the bytes) and its length */
static const nox_u8 *str_of(unsigned long i, unsigned long *len)
{
    const nox_u8 *str_base = sts + 8;
    const nox_u8 *p = str_base + rd32(str_base + 4 + 4 * i);
    *len = rd32(p);
    return p + 4;
}

/* the table of a scene by its name; chooses gets the number of choices, 0 when there is no such scene */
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

/* the timeline of a language and the answers (combo: bit i is the answer of choice i, 1 for the second option) */
static const nox_u8 *timeline(const nox_u8 *tbl, int chooses, int lang, unsigned long combo)
{
    unsigned long index = (unsigned long)(lang ? 1 : 0) * (1UL << chooses) + combo;
    return sts + rd32(tbl + 4 * index);
}

/* The event i of a timeline, and its time in ms. */
static const nox_u8 *event_of(const nox_u8 *tl, unsigned long i)
{
    return tl + 8 + EVENT_BYTES * i;
}

static void say_lines(const nox_u8 *e)
{
    int k, i, n = e[1];
    ui_clear_text();
    for (i = 0; i < n && i < 3; i++) {
        unsigned long len = 0;
        const nox_u8 *s = str_of(rd32(e + 8 + 4 * i), &len);
        if (len > 40)
            len = 40;
        k = (SCR_W - CHAR_W * (int)len) / 2;
        txt_draw(k < 0 ? 0 : k, SAY_Y + 16 * i, 15, s, (int)len);
    }
}

static void picture(unsigned long id)
{
    nox_u8 name[8];
    unsigned long size = 0;
    name[0] = 'p';
    name[1] = 'i';
    name[2] = 'c';
    name[3] = '-';
    name[4] = (nox_u8)('0' + (id / 10) % 10);
    name[5] = (nox_u8)('0' + id % 10);
    name[6] = 0;
    if (!pic_buf)
        return;
    if (dk_load((const char *)name, pic_buf, PIC_BYTES, &size) == 0)
        scr_picture(pic_buf);
}

static void name_of(const nox_u8 *e_str, unsigned long len, char *out, int cap)
{
    unsigned long i;
    for (i = 0; i < len && (int)i < cap - 1; i++)
        out[i] = (char)e_str[i];
    out[i] = 0;
}

/* A choice: the two answers as a menu under the picture. Returns the answer (0 or 1). */
static int choose(const nox_u8 *e)
{
    struct ui_row rows[2];
    unsigned long len[2];
    const nox_u8 *s[2];
    int dflt = (int)rd32(e + 16) - 1, at, r;
    if (dflt < 0 || dflt > 1)
        dflt = 0;
    at = dflt;
    s[0] = str_of(rd32(e + 8), &len[0]);
    s[1] = str_of(rd32(e + 12), &len[1]);
    ui_clear_text();
    rows[0].s = s[0];
    rows[0].n = (int)len[0];
    rows[0].ok = 1;
    rows[1].s = s[1];
    rows[1].n = (int)len[1];
    rows[1].ok = 1;
    for (;;) {
        r = ui_menu(rows, 2, &at, SAY_Y, 0);
        if (r == UI_CHOSEN)
            return at;
        if (r == UI_BACK)
            return dflt;
    }
}

int scene_play(const char *name, int lang, int state)
{
    int chooses = 0, lng = lang ? 1 : 0;
    unsigned long combo = 0, idx = 0, count, dur, now = 0, pause = 0, start;
    const nox_u8 *tbl, *tl;
    char tune[24];

    if (!sts)
        return 0;
    tbl = find_scene(name, &chooses);
    if (!tbl)
        return 0;
    tl = timeline(tbl, chooses, lng, combo);
    dur = rd32(tl);
    count = rd32(tl + 4);
    told[TELL_STATE] = 0;
    in_flush();
    start = scr_frames();
    for (;;) {
        ui_frame();
        now = (scr_frames() - start) * MS_PER_PICTURE;
        if (now >= dur)
            break;
        if (now >= SKIP_AFTER && (in_left_press() || in_key() >= 0))
            return 1;
        while (idx < count && now >= pause) {
            const nox_u8 *e = event_of(tl, idx);
            unsigned long t = rd32(e + 4);
            if (t > now)
                break;
            idx++;
            switch (e[0]) {
            case OP_PIC:
                picture(rd32(e + 8));
                break;
            case OP_SAY:
                say_lines(e);
                break;
            case OP_WAITKEY:
                pause = t + rd32(e + 8);
                break;
            case OP_CLEAR:
                ui_clear_text();
                break;
            case OP_CHOOSE: {
                unsigned long i;
                int answer = choose(e);
                combo |= (unsigned long)answer << e[1];
                tl = timeline(tbl, chooses, lng, combo);
                count = rd32(tl + 4);
                dur = rd32(tl);
                idx = 0;
                for (i = 0; i < count; i++) {
                    if (event_of(tl, i)[0] == OP_CHOOSE && event_of(tl, i)[1] == e[1]) {
                        idx = i + 1;
                        break;
                    }
                }
                break;
            }
            case OP_MUSIC: {
                unsigned long len = 0;
                const nox_u8 *s = str_of(rd32(e + 8), &len);
                name_of(s, len, tune, (int)sizeof tune);
                sfx_tune(tune);
                break;
            }
            case OP_SOUND:
                sfx_effect(e[1]);
                break;
            default:
                break;
            }
        }
        if (now >= SKIP_AFTER)
            told[TELL_STATE] = (nox_u16)state;
    }
    return 0;
}
