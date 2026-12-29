/* The story between the missions: plays scenes/<name>.scene the way tools/scene.py draws them (pictures and their
 * transitions, parts, faces, effects, text) and the way web/story.js plays them (next text, answers, leaving).
 * 320 x 200 dots; the C64's 16 colours are 240..255. Data: pak entries stpic and stscn, made by pc/pack_story.py
 * (layout there). Time is whole milliseconds: a frame is 80 ms, a letter 40 ms. C89, no floats, no allocation.
 *
 * story_play(name): blocking; calls plat_frame itself; returns the last answer (1, 2) or 0.
 * story_still(name, lang, combo, ms): one frame as story_play draws it at that time (tests and tools). */
#include <string.h>
#include "pc.h"

#define BASE 240                          /* the C64's colours: BASE + index */
#define PW 160                            /* picture dots a row; each is seen twice as wide */
#define PH 152                            /* picture rows; the rows below are black */
#define PIC_N (PW * PH)
#define EVSZ 24                           /* op, k, k2, k3 (4 bytes), t (u32 ms), f1..f4 (u32) */
#define MAX_PARTS 16
#define MAX_FX 24
#define MAX_SH 3                          /* shadows the table handles; more: the slow way */
#define FADE_BIT 16                       /* a pixel of a fade: its colour is fade_tab[colour] */
#define MAX_TXT 40
#define KEY_ESC 27
#define KEY_ENTER 13
#define KEY_SPACE 32

enum { OP_MUSIC = 1, OP_PIC, OP_PART, OP_STARS, OP_SAY, OP_WAITKEY, OP_CHOOSE, OP_FACE, OP_EFFECT, OP_SCAN, OP_SOUND, OP_CLEAR };
enum { FX_GLITCH, FX_FLASH, FX_SHAKE, FX_TINT, FX_SHADOW };
enum { TR_CUT, TR_FADE, TR_WIPE, TR_DISSOLVE, TR_SCAN };
enum { C_BLACK = 0, C_WHITE = 1, C_BLUE = 6, C_CYAN = 3, C_DGREY = 11, C_LGREY = 15 };

/* the sound words of the scenes (scene.py SOUNDS) and the effects of snd.c they are played with */
static const int SFX_OF_WORD[6] = {SFX_CHOOSE, SFX_READY, SFX_NIGHT, SFX_BOOM, SFX_HAMMER, SFX_GLASS};
static const int MOUTH[4] = {0, 1, 2, 1};

/* ---- the data ---- */
static const u8 *sp_pic, *sp_scn;         /* stpic, stscn */
static u32 n_pic, n_part, n_face, n_glyph;
static const u8 *pic_dir, *part_dir, *face_dir, *font;
static const u8 *str_base, *sc_dir;       /* the strings (a count, offsets, the bytes); the scenes' table */
static u32 n_scene;
static u8 c64[16][3];

static u32 rd32(const u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

/* the blobs are read once; 0 when they are not in the data file */
static int load(void)
{
    const u8 *p;
    int i;
    if (!sp_pic) sp_pic = pak("stpic", 0);
    if (!sp_scn) sp_scn = pak("stscn", 0);
    if (!sp_pic || !sp_scn || memcmp(sp_pic, "STP1", 4) || memcmp(sp_scn, "STS1", 4)) return 0;
    for (i = 0; i < 16; i++) c64[i][0] = sp_pic[4 + 3 * i], c64[i][1] = sp_pic[5 + 3 * i], c64[i][2] = sp_pic[6 + 3 * i];
    p = sp_pic + 52;
    n_pic = rd32(p), pic_dir = p + 4;
    p = pic_dir + 8 * n_pic;
    n_part = rd32(p), part_dir = p + 4;
    p = part_dir + 16 * n_part;
    n_face = rd32(p), face_dir = p + 4;
    p = face_dir + 4 * n_face;
    n_glyph = rd32(p), font = p + 4;
    str_base = sp_scn + 8;                    /* "STS1", the scenes' offset; the strings start here */
    p = sp_scn + rd32(sp_scn + 4);
    n_scene = rd32(p), sc_dir = p + 4;
    return 1;
}

static void set_palette(void)
{
    plat_palette(&sp_pic[4], BASE, 16);
}

/* text number i of the scenes: its length and its glyph numbers */
static const u8 *str_of(u32 i, u32 *len)
{
    const u8 *p = str_base + rd32(str_base + 4 + 4 * i);
    *len = rd32(p);
    return p + 4;
}

/* the offsets table of a scene by name, and its chooses; 0 when there is no such scene */
static const u8 *find_scene(const char *name, int *chooses)
{
    u32 i, len, n = strlen(name);
    for (i = 0; i < n_scene; i++) {
        const u8 *e = sc_dir + 12 * i;
        const u8 *s = str_of(rd32(e), &len);
        if (len == n && !memcmp(s, name, n)) {
            *chooses = (int)rd32(e + 4);
            return sp_scn + rd32(e + 8);
        }
    }
    return 0;
}

/* the timeline of a language and answers: lang 0 English, 1 Danish; combo: bit i = pick i + 1 is 2 */
static const u8 *timeline(const u8 *tbl, int chooses, int lang, u32 combo)
{
    return sp_scn + rd32(tbl + 4 * ((u32)(lang ? 1 : 0) * (1u << chooses) + combo));
}

/* ---- the pictures: decoded into three slots when they are shown (the least used is replaced) ---- */
static u8 zero_pic[PIC_N];
static u8 pcache[3][PIC_N];
static int pc_id[3] = {-1, -1, -1};
static u32 pc_use[3], pc_clock;

static void decode(int id, u8 *dst)
{
    const u8 *src = sp_pic + rd32(pic_dir + 8 * id);
    u32 out = 0, c, n;
    while (out < PIC_N) {
        c = *src++;
        if (c < 128) {
            n = c + 1;
            memcpy(dst + out, src, n);
            src += n;
        } else {
            n = c - 125;
            memset(dst + out, *src++, n);
        }
        out += n;
    }
}

static const u8 *picture(int id)
{
    int i, slot = 0;
    if (id < 0 || (u32)id >= n_pic) return zero_pic;
    for (i = 0; i < 3; i++) if (pc_id[i] == id) {
        pc_use[i] = ++pc_clock;
        return pcache[i];
    }
    for (i = 1; i < 3; i++) if (pc_use[i] < pc_use[slot]) slot = i;
    decode(id, pcache[slot]);
    pc_id[slot] = id;
    pc_use[slot] = ++pc_clock;
    return pcache[slot];
}

/* ---- colour ---- */
/* r = (a * r + b * w) / d for each of the three colours: the shadow, a tint, the scan lines */
static void mix(int *r, const u8 *w, int a, int b, int d)
{
    int k;
    for (k = 0; k < 3; k++) r[k] = (a * r[k] + b * (int)w[k]) / d;
}

static int nearest(int r, int g, int b)
{
    int c, best = 0, best_d = -1, d, dr, dg, db;
    for (c = 0; c < 16; c++) {
        dr = r - c64[c][0], dg = g - c64[c][1], db = b - c64[c][2];
        d = dr * dr + dg * dg + db * db;
        if (best_d < 0 || d < best_d) best_d = d, best = c;
    }
    return best;
}

/* floor of a / b for b > 0 (a may be below 0) */
static int floordiv(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* the random numbers of glitch and shake: the web's generator (s = 1664525 s + 1013904223, then s / 2^32),
 * floor(s / 2^32 * n) computed exactly in 32 bits */
static u32 rng_s;
static int rng_n(int n)
{
    u32 hi, lo;
    rng_s = 1664525u * rng_s + 1013904223u;
    hi = rng_s >> 16, lo = rng_s & 0xFFFFu;
    return (int)((hi * (u32)n + ((lo * (u32)n) >> 16)) >> 16);
}

/* ---- one frame: the state at time T of a timeline, then the screen ---- */
static u8 pix[PH * 320];                  /* colour of each dot, + FADE_BIT for a fade */
static u8 fade_tab[16][3];
static u8 rgbbuf[PH * 320 * 3], rgb2[PH * 320 * 3], row_tmp[320 * 3];
static u8 lut[16][32];
static u8 rowcls[PH];

static void put_text(int x, int y, const u8 *s, int n, int colour)
{
    int k, gy, gx, x0;
    for (k = 0; k < n; k++) {
        const u8 *g;
        u32 id = s[k];
        x0 = x + 8 * k;
        if (x0 + 8 > 320) break;
        if (id >= n_glyph) id = '?' - 32;
        g = font + 8 * id;
        for (gy = 0; gy < 8; gy++) for (gx = 0; gx < 8; gx++) {
            if (y + gy < 200 && (g[gy] >> (7 - gx)) & 1) scr[(y + gy) * 320 + x0 + gx] = (u8)(BASE + colour);
        }
    }
}

static int centred(int len)
{
    int x = (320 - 8 * len) / 2;
    return x < 0 ? 0 : x;
}

static void render_at(const u8 *tl, u32 T)
{
    u32 n = rd32(tl + 4), i, t, pic_t = 0, pic_dur = 0, dt;
    const u8 *e, *say = 0, *choose = 0, *stars = 0, *face = 0;
    const u8 *parts[MAX_PARTS], *fx[MAX_FX], *cur_p, *old_p;
    int cur = -1, old = -1, trans = TR_CUT, np = 0, nfx = 0, scan = 0;
    int x, y, layer, k, j, nsh = 0, ntint = 0, nglitch = 0, nshake = 0, flash = 0, slow = 0;
    int ra[MAX_SH], rb[MAX_SH], tint[MAX_FX];

    /* the events up to T, as state_at() of tools/scene.py */
    for (i = 0; i < n; i++) {
        e = tl + 8 + i * EVSZ;
        t = rd32(e + 4);
        if (t > T) break;
        switch (e[0]) {
        case OP_PIC: old = cur, cur = (int)rd32(e + 8), trans = e[1], pic_t = t, pic_dur = rd32(e + 12); break;
        case OP_PART: if (np < MAX_PARTS) parts[np++] = e; break;
        case OP_CLEAR: np = 0, face = 0; break;
        case OP_FACE: face = e; break;
        case OP_SAY: say = e, choose = 0; break;
        case OP_CHOOSE: choose = e, say = 0; break;
        case OP_STARS: stars = e; break;
        case OP_SCAN: scan = e[1]; break;
        case OP_EFFECT: if (nfx < MAX_FX) fx[nfx++] = e; break;
        default: break;
        }
    }
    if (choose && T >= rd32(choose + 4) + rd32(choose + 20)) choose = 0;

    cur_p = picture(cur), old_p = picture(old);
    dt = T - pic_t;
    /* the picture: cut, or the transition at its progress dt / pic_dur (as transition() of scene.py) */
    for (y = 0; y < PH; y++) for (x = 0; x < 320; x++) {
        u8 a = cur_p[y * PW + (x >> 1)], b = old_p[y * PW + (x >> 1)], v = a;
        if (pic_dur > 0 && dt < pic_dur && trans != TR_CUT) {
            switch (trans) {
            case TR_WIPE: v = (u32)x < dt * 320 / pic_dur ? a : b; break;
            case TR_SCAN: {
                u32 bl = dt * PH / pic_dur;
                v = (u32)y < bl ? a : ((u32)y == bl && bl > 0 && bl < PH) ? C_WHITE : b;
                break;
            }
            case TR_DISSOLVE: {
                u32 tile = (u32)(y >> 3) * 40 + (u32)(x >> 3);
                u32 hv = (tile * 0x9E3779B1u) >> 16;
                v = hv * pic_dur < dt << 16 ? a : b;
                break;
            }
            case TR_FADE:
                v = (2 * dt < pic_dur ? b : a) | FADE_BIT;
                break;
            default: break;
            }
        }
        pix[y * 320 + x] = v;
    }
    if (pic_dur > 0 && dt < pic_dur && trans == TR_FADE) {
        int num = 2 * dt < pic_dur ? (int)(pic_dur - 2 * dt) : (int)(2 * dt - pic_dur);
        for (k = 0; k < 16; k++) for (j = 0; j < 3; j++) fade_tab[k][j] = (u8)(c64[k][j] * num / (int)pic_dur);
    }

    /* stars: on the black of the new picture, in three layers */
    if (stars && stars[1] > 0) {
        int nl = stars[1];
        u32 seed = rd32(stars + 8);
        for (layer = 1; layer <= nl && layer <= 3; layer++) {
            int count = layer == 1 ? 120 : layer == 2 ? 60 : 30, colour = layer == 1 ? C_DGREY : layer == 2 ? C_LGREY : C_WHITE;
            u32 s = seed + (u32)layer * 7919u;
            for (k = 0; k < count; k++) {
                int sx, sy;
                s = 1664525u * s + 1013904223u;
                sx = (int)((s >> 8) % 320);
                s = 1664525u * s + 1013904223u;
                sy = (int)((s >> 8) % PH);
                if (layer == 2 && ((T + 130u * (u32)k) / 800u) % 2u) continue;
                if (layer == 3) {
                    sx = (sx - (int)(T / 1600u)) % 320;
                    if (sx < 0) sx += 320;
                }
                if (cur_p[sy * PW + (sx >> 1)] == 0) pix[sy * 320 + sx] = (u8)colour;
            }
        }
    }

    /* parts: each at its place, its frame by the time it has run (6 a second) */
    for (k = 0; k < np; k++) {
        const u8 *pe = parts[k];
        u32 pdur = rd32(pe + 20), pd = T - rd32(pe + 4), pid = rd32(pe + 8), x0, y0, x1, y1, nf, fw, fh, off, fr;
        const u8 *data;
        int px, py, gx, gy;
        x0 = rd32(pe + 12) & 0xFFFFu, y0 = rd32(pe + 12) >> 16;
        x1 = rd32(pe + 16) & 0xFFFFu, y1 = rd32(pe + 16) >> 16;
        if (pdur == 0) {
            x = pd > 0 ? (int)x1 : (int)x0, y = pd > 0 ? (int)y1 : (int)y0;
        } else if (pd >= pdur) {
            x = (int)x1, y = (int)y1;
        } else {
            x = (int)((2 * (x0 * (pdur - pd) + x1 * pd) + pdur) / (2 * pdur));
            y = (int)((2 * (y0 * (pdur - pd) + y1 * pd) + pdur) / (2 * pdur));
        }
        if (pid >= n_part) continue;
        off = rd32(part_dir + 16 * pid), nf = rd32(part_dir + 16 * pid + 4);
        fw = rd32(part_dir + 16 * pid + 8), fh = rd32(part_dir + 16 * pid + 12);
        if (!nf) continue;
        fr = (pd * 6 / 1000) % nf;
        data = sp_pic + off + fr * fw * fh;
        for (py = 0; py < (int)fh; py++) for (px = 0; px < (int)fw; px++) {
            u8 v = data[py * fw + px];
            gx = x + px, gy = y + py;
            if (v != 255 && gx >= 0 && gx < 320 && gy >= 0 && gy < PH) pix[gy * 320 + gx] = v;
        }
    }

    /* the face: its mouth moves while the text is written, else it blinks now and then */
    if (face) {
        u32 fid = rd32(face + 8), idx, speak = 0, fo;
        const u8 *data;
        int fx0, py, px, gx, gy;
        if (say) {
            u32 st = rd32(say + 4), en = st + 40 * rd32(say + 20);
            speak = st <= T && T < en;
        }
        if (speak) idx = (u32)MOUTH[(T / 160) % 4];
        else idx = T % 3700 < 120 ? 3 : 0;
        if (fid < n_face) {
            fo = rd32(face_dir + 4 * fid);
            data = sp_pic + fo + idx * 64 * 64;
            fx0 = face[1] == 0 ? 16 : 240;     /* k: 0 left, 1 right */
            for (py = 0; py < 64; py++) for (px = 0; px < 64; px++) {
                gx = fx0 + px, gy = 88 + py;
                if (gx >= 0 && gx < 320 && gy >= 0 && gy < PH) pix[gy * 320 + gx] = data[py * 64 + px];
            }
        }
    }

    /* effects: those running now, in the order of the timeline */
    for (k = 0; k < nfx; k++) {
        const u8 *ee = fx[k];
        u32 et = rd32(ee + 4), ed = rd32(ee + 8);
        int kind = ee[1];
        if (!(et <= T && T < et + ed)) continue;
        if (kind == FX_SHADOW && nsh < MAX_SH) {
            int a, b;
            u32 dd = ed, ddt = T - et;
            int num = 152 * (int)dd - 213 * (int)ddt;
            int t0 = floordiv(2 * num + (int)dd, 2 * (int)dd);
            a = t0 > 0 ? t0 : 0;
            b = t0 + 61 < PH ? t0 + 61 : PH;
            ra[nsh] = a, rb[nsh] = b;
            nsh++;
        } else if (kind == FX_SHADOW) {
            slow = 1;
            nsh++;
        } else if (kind == FX_TINT) {
            tint[ntint++] = ee[2];
        } else if (kind == FX_GLITCH) {
            nglitch++;
        } else if (kind == FX_SHAKE) {
            nshake++;
        } else if (kind == FX_FLASH) {
            flash = 1;
        }
    }
    if (nglitch || nshake || nsh > MAX_SH) slow = 1;

    /* the screen: rows below the picture are black */
    memset(scr + PH * 320, BASE, 48 * 320);

    if (!slow) {
        /* the fast way: a table per row class (shadow bands and scan lines) and colour (a fade's too) */
        int cls, c;
        for (y = 0; y < PH; y++) {
            cls = 0;
            for (j = 0; j < nsh; j++) if (y >= ra[j] && y < rb[j]) cls |= 1 << j;
            if (scan && (y & 1)) cls |= 8;
            rowcls[y] = (u8)cls;
        }
        for (cls = 0; cls < 16; cls++) for (k = 0; k < 2; k++) for (c = 0; c < 16; c++) {
            int r[3], q;
            for (q = 0; q < 3; q++) r[q] = k ? fade_tab[c][q] : c64[c][q];
            for (j = 0; j < nsh; j++) if (cls & (1 << j)) mix(r, c64[C_BLUE], 45, 55, 100);
            for (j = 0; j < ntint; j++) mix(r, c64[tint[j]], 6, 4, 10);
            if (cls & 8) mix(r, c64[C_BLACK], 7, 0, 10);
            if (flash) r[0] = c64[C_WHITE][0], r[1] = c64[C_WHITE][1], r[2] = c64[C_WHITE][2];
            lut[cls][k * 16 + c] = (u8)nearest(r[0], r[1], r[2]);
        }
        for (y = 0; y < PH; y++) for (x = 0; x < 320; x++) {
            scr[y * 320 + x] = (u8)(BASE + lut[rowcls[y]][pix[y * 320 + x] & 31]);
        }
    } else {
        /* the slow way, the same steps in colour values: shadows, tints, glitch, shake, scan lines, flash */
        int q, yy, xx, r[3];
        u8 *dst = rgbbuf;
        for (y = 0; y < PH; y++) for (x = 0; x < 320; x++) {
            u8 v = pix[y * 320 + x], c = v & 15;
            const u8 *src = (v & FADE_BIT) ? fade_tab[c] : c64[c];
            dst[(y * 320 + x) * 3] = src[0], dst[(y * 320 + x) * 3 + 1] = src[1], dst[(y * 320 + x) * 3 + 2] = src[2];
        }
        for (k = 0; k < nfx; k++) {
            const u8 *ee = fx[k];
            u32 et = rd32(ee + 4), ed = rd32(ee + 8), ddt = T - et;
            if (!(et <= T && T < et + ed) || ee[1] != FX_SHADOW) continue;
            {
                int num = 152 * (int)ed - 213 * (int)ddt;
                int t0 = floordiv(2 * num + (int)ed, 2 * (int)ed);
                int a = t0 > 0 ? t0 : 0, b = t0 + 61 < PH ? t0 + 61 : PH;
                for (yy = a; yy < b; yy++) for (xx = 0; xx < 320; xx++) {
                    u8 *p = rgbbuf + (yy * 320 + xx) * 3;
                    for (q = 0; q < 3; q++) r[q] = p[q];
                    mix(r, c64[C_BLUE], 45, 55, 100);
                    for (q = 0; q < 3; q++) p[q] = (u8)r[q];
                }
            }
        }
        for (j = 0; j < ntint; j++) {
            for (k = 0; k < 320 * PH; k++) {
                u8 *p = rgbbuf + k * 3;
                for (q = 0; q < 3; q++) r[q] = p[q];
                mix(r, c64[tint[j]], 6, 4, 10);
                for (q = 0; q < 3; q++) p[q] = (u8)r[q];
            }
        }
        for (k = 0; k < nfx; k++) {
            const u8 *ee = fx[k];
            u32 et = rd32(ee + 4), ed = rd32(ee + 8), ddt = T - et, sd;
            int nn, kk, ry, rh, rdx, dy, dx;
            if (!(et <= T && T < et + ed)) continue;
            if (ee[1] == FX_GLITCH) {
                rng_s = (T / 80u) + et;       /* the web's seed: trunc(T * 12.5) + trunc(t * 1000) */
                for (kk = 0; kk < 5; kk++) {
                    ry = rng_n(PH), rh = 1 + rng_n(6), rdx = rng_n(33) - 16;
                    for (yy = ry; yy < ry + rh && yy < PH; yy++) {
                        memcpy(row_tmp, rgbbuf + yy * 320 * 3, 320 * 3);
                        for (xx = 0; xx < 320; xx++) {
                            int src = (xx - rdx) % 320;
                            if (src < 0) src += 320;
                            memcpy(rgbbuf + (yy * 320 + xx) * 3, row_tmp + src * 3, 3);
                        }
                    }
                }
            } else if (ee[1] == FX_SHAKE) {
                sd = (T / 80) + 99991u + et;
                rng_s = sd;
                nn = rng_n(15) - 7;
                dx = (nn * (int)(ed - ddt)) / (int)ed;
                nn = rng_n(7) - 3;
                dy = (nn * (int)(ed - ddt)) / (int)ed;
                memcpy(rgb2, rgbbuf, PH * 320 * 3);
                memset(rgbbuf, 0, PH * 320 * 3);
                for (yy = 0; yy < PH; yy++) {
                    int sy = yy - dy;
                    if (sy < 0 || sy >= PH) continue;
                    for (xx = 0; xx < 320; xx++) {
                        int sx = xx - dx;
                        if (sx < 0 || sx >= 320) continue;
                        memcpy(rgbbuf + (yy * 320 + xx) * 3, rgb2 + (sy * 320 + sx) * 3, 3);
                    }
                }
            }
        }
        for (y = 0; y < PH; y++) for (x = 0; x < 320; x++) {
            u8 *p = rgbbuf + (y * 320 + x) * 3;
            if (scan && (y & 1)) for (q = 0; q < 3; q++) p[q] = (u8)(7 * p[q] / 10);
            if (flash) for (q = 0; q < 3; q++) p[q] = c64[C_WHITE][q];
            scr[y * 320 + x] = (u8)(BASE + nearest(p[0], p[1], p[2]));
        }
    }

    /* the text: the answers, or the words being written */
    if (choose) {
        u32 pick = rd32(choose + 16), i;
        for (i = 0; i < 2; i++) {
            u32 len;
            const u8 *opt = str_of(rd32(choose + 8 + 4 * i), &len);
            u8 buf[MAX_TXT + 2];
            int sel = pick == i + 1, n2 = 0, xx2, colour = sel ? C_CYAN : C_LGREY;
            if (len > MAX_TXT) len = MAX_TXT;
            buf[0] = sel ? '>' - 32 : 0, buf[1] = 0;
            memcpy(buf + 2, opt, len);
            n2 = (int)len + 2;
            xx2 = centred(n2);
            put_text(xx2, i == 0 ? 168 : 184, buf, n2, colour);
        }
    } else if (say) {
        /* letters at 25 a second; a line that has not come yet shows nothing; the lines are centred */
        int nl = say[1], left, cnt, i2;
        int slot[3] = {0, 0, 0};
        u32 total = rd32(say + 20), st = rd32(say + 4);
        if (nl == 1) slot[0] = 176;
        else if (nl == 2) slot[0] = 168, slot[1] = 184;
        else if (nl == 3) slot[0] = 160, slot[1] = 176, slot[2] = 192;
        cnt = (int)((T - st) * 25u / 1000u) + 1;
        left = cnt < (int)total ? cnt : (int)total;
        for (i2 = 0; i2 < nl; i2++) {
            u32 len;
            const u8 *ln = str_of(rd32(say + 8 + 4 * i2), &len);
            int show = left > 0 ? (left < (int)len ? left : (int)len) : 0;
            put_text(centred((int)len), slot[i2], ln, show, C_WHITE);
            left -= (int)len;
        }
    }
}

/* ---- playing: the clock, the events, the pauses (the same as web/story.js) ---- */
static struct {
    const u8 *tbl, *tl;                   /* the scene's table of timelines; the timeline now */
    int chooses, lang, paused, done, last;   /* paused: 0 no, 1 at an answer, 2 at a wait for a key */
    u32 combo, n, ei, dur, T;
} R;

static const u8 *ev_at(u32 i)
{
    return R.tl + 8 + i * EVSZ;
}

/* the sound is locked while snd.c changes its state (pc.h: plat_sound), as game.c locks its own calls */
static void tune_of(u32 id)
{
    static char name[48];
    u32 len, k;
    const u8 *s;
    if (id == 0xFFFFFFFFu) {
        plat_sound(0);
        snd_tune(0);
        plat_sound(1);
        return;
    }
    s = str_of(id, &len);
    if (len > sizeof name - 1) len = sizeof name - 1;
    for (k = 0; k < len; k++) name[k] = (char)s[k];
    name[len] = 0;
    plat_sound(0);
    snd_tune(name);
    plat_sound(1);
}

/* events up to the time target; an answer or a wait for a key stops them at its time */
static void go_to(u32 target, int jumping)
{
    while (R.ei < R.n) {
        const u8 *e = ev_at(R.ei);
        u32 t = rd32(e + 4);
        if (t > target) break;
        if (e[0] == OP_CHOOSE) {
            R.T = t, R.paused = 1;
            return;
        }
        if (e[0] == OP_WAITKEY) {
            R.T = t, R.paused = 2;
            return;
        }
        R.ei++;
        if (e[0] == OP_MUSIC) tune_of(rd32(e + 8));
        else if (e[0] == OP_SOUND && !jumping) {
            plat_sound(0);
            snd_effect(SFX_OF_WORD[e[1] < 6 ? e[1] : 0], 255);
            plat_sound(1);
        }
    }
    R.T = target;
    if (target >= R.dur) R.done = 1;
}

static void choose_timeline(u32 combo)
{
    R.combo = combo;
    R.tl = timeline(R.tbl, R.chooses, R.lang, combo);
    R.n = rd32(R.tl + 4);
    R.dur = rd32(R.tl);
}

static void pick(int p)
{
    const u8 *e = ev_at(R.ei);
    u32 t = rd32(e + 4), id = e[1], dur = rd32(e + 20);
    choose_timeline((R.combo & ~(1u << id)) | ((u32)(p - 1) << id));
    R.ei = 0;
    while (R.ei < R.n && rd32(ev_at(R.ei) + 4) <= t) R.ei++;
    R.paused = 0, R.last = p;
    go_to(t + dur, 1);
}

static void resume_wait(void)
{
    const u8 *e = ev_at(R.ei);
    u32 t = rd32(e + 4), hold = rd32(e + 8);
    R.paused = 0, R.ei++;
    go_to(t + hold, 1);
}

static int answer(int p)
{
    if (R.paused != 1 || p < 1 || p > 2) return 0;
    pick(p);
    return 1;
}

/* the time when the text being written (the last say, with no answer after it) is done; 0 when none */
static int say_going(u32 *end)
{
    u32 i;
    const u8 *last = 0;
    for (i = 0; i < R.n; i++) {
        const u8 *e = ev_at(i);
        if (rd32(e + 4) > R.T) break;
        if (e[0] == OP_SAY || e[0] == OP_CHOOSE) last = e;
    }
    if (!last || last[0] != OP_SAY) return 0;
    *end = rd32(last + 4) + 40 * rd32(last + 20);
    return R.T < *end;
}

static u32 next_stop(void)
{
    u32 i;
    for (i = R.ei; i < R.n; i++) {
        const u8 *e = ev_at(i);
        if (e[0] == OP_SAY || e[0] == OP_CHOOSE || e[0] == OP_WAITKEY) {
            u32 t = rd32(e + 4);
            return t > R.T ? t : R.T;
        }
    }
    return R.dur;
}

/* next text: finish the text being written, else go on to the next text, answer or wait */
static void advance(void)
{
    u32 end = 0;
    if (R.done) return;
    if (R.paused == 2) {
        resume_wait();
        return;
    }
    if (R.paused == 1) return;
    if (say_going(&end)) go_to(end, 1);
    else go_to(next_stop(), 1);
}

static void click(int x, int y)
{
    (void)x;
    if (R.paused == 1) {
        if (y >= 168 && y < 176) answer(1);
        else if (y >= 184 && y < 192) answer(2);
        return;
    }
    advance();
}

static void step(u32 dt)
{
    if (R.paused || R.done) return;
    R.T += dt;
    go_to(R.T, 0);
}

/* the key line for the first six seconds of a scene, under the picture: the letters as the words give them.
 * Not at a choose: there Enter does nothing, so the line would be false. */
static void key_line(void)
{
    static const u8 more[6] = {0xA6, 0xB8, 0xA5, 0x86, 0x98, 0x85};
    const char *s = word(W_STORY_KEYS);
    u8 ids[64];
    int n = 0;
    while (*s && n < (int)sizeof ids) {
        int c = (u8)*s++, i, id = '?' - 32;
        if (c == 0xC3 && *s) {
            c = (u8)*s++;
            for (i = 0; i < 6; i++) if (more[i] == c) id = 95 + i;
        } else if (c >= 32 && c <= 126) id = c - 32;
        ids[n++] = (u8)id;
    }
    put_text(centred(n), 152, ids, n, C_LGREY);
}

/* one picture at time T; choice: 1 when the scene waits at a choose (no key line there) */
static void draw_at(const u8 *tl, u32 T, int choice)
{
    render_at(tl, T);
    if (T < 6000 && !choice) key_line();
}

static void draw(void)
{
    draw_at(R.tl, R.T, R.paused == 1);
}

int story_play(const char *name)
{
    int chooses = 0, left = 0, k;
    const u8 *tbl;
    u32 last_ms, now, dt;
    if (!load()) return 0;
    tbl = find_scene(name, &chooses);
    if (!tbl) return 0;
    set_palette();
    memset(&R, 0, sizeof R);
    R.tbl = tbl, R.chooses = chooses, R.lang = lang ? 1 : 0;
    choose_timeline(0);
    go_to(0, 0);
    draw();
    last_ms = plat_ms();
    for (;;) {
        plat_frame();
        if (in.quit) break;
        now = plat_ms();
        dt = now - last_ms;
        last_ms = now;
        if (dt > 100) dt = 100;
        step(dt);
        if (in.right_hit) {
            left = 1;
            break;
        }
        for (k = 0; k < in.n_hit; k++) {
            int key = in.hit[k];
            if (key == KEY_ESC) {
                left = 1;
                break;
            }
            if (key == '1' || key == '2') answer(key - '0');
            else if (key == KEY_SPACE || key == KEY_ENTER) advance();
        }
        if (left) break;
        if (in.left_hit) click(in.x, in.y);
        draw();
        if (R.done) break;
    }
    if (left) memset(scr, BASE, SCR_W * SCR_H);
    tune_of(0xFFFFFFFFu);
    return R.last;
}

/* one frame of a scene at a time, as story_play would draw it; combo as in timeline(). keys: the key line is drawn too */
static int still_frame(const char *name, int l, u32 combo, u32 t, int keys)
{
    int chooses = 0;
    const u8 *tbl;
    if (!load()) return 1;
    tbl = find_scene(name, &chooses);
    if (!tbl || combo >= (1u << chooses)) return 1;
    set_palette();
    draw_at(timeline(tbl, chooses, l, combo), t, keys ? 0 : 1);
    return 0;
}

int story_still(const char *name, int l, u32 combo, u32 t)
{
    return still_frame(name, l, combo, t, 1);
}

/* the title's and the setups' backdrop: no key line, which would stay on the menus */
int story_backdrop(const char *name, int l, u32 combo, u32 t)
{
    return still_frame(name, l, combo, t, 0);
}
