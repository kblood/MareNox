/* Mare Nox sound for Windows, Linux and DOS: the tunes and the effects, played by the SID model of tools/music.py (the same
 * steps as web/sid.js and web/sound-effects.js). Three voices for the tune, three for effects; each voice a pulse, saw,
 * triangle or noise wave, with ring and sync, an envelope, and the filter (a state-variable filter in whole numbers, 16 bit
 * state) for the voices routed to it. The data is made by pc/pack_sound.py (snd_freq, snd_tunes, snd_fx).
 * snd_mix works a frame (1/50 s) at a time: the registers of a frame are made once, as the 6502 player makes them, then
 * the samples. The platform stands still while the state changes (plat_sound, pc.h). */
#include <string.h>
#include "pc.h"

#define RATE_MIN 11025
#define RATE_MAX 44100
#define FRAME_CLOCKS 19705              /* clocks of the SID in a frame of 1/50 s */
#define MAXN 884                        /* the longest frame: 882 samples at 44100 (881 or 882 at 11025..44100 with a carry) */
#define FX_SLOTS 3                      /* effects at once */
#define FX_MAX 40                       /* effects in snd_fx */
#define FILTER_RATE 16000               /* below this rate the routed voices skip the filter (allowed: a cheaper way) */
#define FILTER_MAX 12000                /* the filter's f (Q14) is kept below this */
#define OUT_SCALE 116                   /* a voice sum to 16 bits: sum * vol * 116 / 256 (level of the wav of tools/music.py: 0.85 tanh) */
#define KNEE 24000                      /* above this a sample is squeezed to a quarter: no clicks from clipping */
#define PITCH_MAX (94 * 256 + 255)
#define GAP_CS_X8 8                     /* the same effect at most once in 80 ms: 8 / 100 s */
#define ZERO_TAIL 0xFE

static const int PACE[16] = {9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11720, 19532, 31251};

static int slow(int x)
{
    return x >= 94 ? 1 : x >= 55 ? 2 : x >= 27 ? 4 : x >= 15 ? 8 : x >= 7 ? 16 : 30;
}

/* fall_tab[r][x]: the clocks to fall from 255 down to x at decay/release rate r (cumulative), as tools/music.py FALL */
static int fall_tab[16][256];
static int fall_ready;

static void fall_init(void)
{
    int r, x;
    if (fall_ready) return;
    for (r = 0; r < 16; r++) {
        fall_tab[r][0] = 0;
        for (x = 1; x < 256; x++) fall_tab[r][x] = fall_tab[r][x - 1] + 3 * PACE[r] * slow(x);
    }
    fall_ready = 1;
}

/* the level after t clocks of falling from x: the first level y with D[y] >= D[x] - t, not below the floor */
static int fall_end(const int *D, int x, int floor, int t)
{
    int y = x, q = D[x] - t;
    if (x <= floor) return x;
    while (y > floor && D[y - 1] >= q) y--;
    return y;
}

int vol_tune = 8, vol_effect = 8;       /* 0..8 */

/* the recorded tunes (pc/music.c) for the platforms that have them: set by the platform; 0: the notes only. Returns 1
 * when the tune plays from its file, and then the notes of that tune stay silent; 0 means the notes play as before. */
int (*snd_music)(const char *name);

/* ---- the data: the tables and the directories, read from the data file when it is there ---- */
static int rate;                        /* 0: no sound */
static int ready;                       /* the tables are read */
static int rate_base, rate_rem;         /* samples a frame: rate / 50, and the rest of rate / 50 */
static int frame_rem;
static u16 ft[97 * 16];                 /* the chip's frequency for pitch n + k/16 half tones */
static u16 fhz[256];                    /* the filter's cut-off in Hz, by cut value */
static const u8 *tunes_blob, *fx_blob;
static u32 tunes_size, fx_size;

static int ld16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 ld32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

/* A directory: count (u32), then per entry name (16), offset and size (u32, from its start). Returns the entry or 0. */
static const u8 *dir_find(const u8 *dir, u32 size, const char *name, u32 *len, int *index)
{
    u32 i, n, at, sz;
    const u8 *e;
    if (!dir || size < 4) return 0;
    n = ld32(dir);
    for (i = 0; i < n; i++) {
        if (4 + 24 * (i + 1) > size) return 0;
        e = dir + 4 + 24 * i;
        if (!strncmp((const char *)e, name, 16)) {
            at = ld32(e + 16), sz = ld32(e + 20);
            if (at > size || sz > size - at) return 0;
            *len = sz;
            *index = (int)i;
            return dir + at;
        }
    }
    return 0;
}

static void tables(void)
{
    u32 size = 0, i;
    const u8 *p;
    fall_init();
    if (ready) return;
    p = pak("snd_freq", &size);
    if (!p || size < 2 * (97 * 16 + 256)) return;
    for (i = 0; i < 97 * 16; i++) ft[i] = (u16)ld16(p + 2 * i);
    for (i = 0; i < 256; i++) fhz[i] = (u16)ld16(p + 2 * (97 * 16 + i));
    tunes_blob = pak("snd_tunes", &tunes_size);
    fx_blob = pak("snd_fx", &fx_size);
    if (tunes_blob && fx_blob) ready = 1;
}

/* ---- the player: a tune's bytes, as tools/music.py encode() writes them without the frequency table ---- */
typedef struct {
    int dead, gate, gl, ip, cur, tgt, slide, hasp, arpi, wavei;
    int vd, vq, vc, vs, vstep, vv;
    int wval, wph, wfrm, wto, wstep, wrnd;
    int rfreq, rpw, rctrl, rad, rsr, fmode, fres, froute;
} Rec;

typedef struct {
    int level, ph;                      /* ph: 0 attack, 1 decay or sustain, 2 release */
} Env;

typedef struct {
    int on;
    int limited, life;                  /* an effect: frames left; the web cuts it so (pattern + 30 frames, 0.6 s) */
    const u8 *d;                        /* the tune */
    int speed, rows, vol, once, loop, plen, ptab, itab, play;
    int rf[3];
    int fr, row, rp, pidx, ended;
    const u8 *pend;                     /* the next tune: it starts at the end of this pattern */
    int pendad[3];
    Rec rec[4];                         /* three voices and the filter */
    int ram[25];                        /* the chip's registers of this frame */
    Env env[3];
    u32 tot[3];                         /* the chip's phase counters, in clocks */
    int lp, bp;                         /* the filter's state */
} Mod;

static Mod tune_mod, fx_mod[FX_SLOTS];
static int fx_gain[FX_SLOTS];           /* 0..256: near */
static u32 fx_last[FX_MAX];             /* the sample an effect last began at */
static u8 fx_seen[FX_MAX];
static u32 samples_out;
static int tune_g, tune_gt, tune_step;  /* the tune's gain 0..65536, where it goes, per sample */
static int pend_on;                     /* a tune waits for the fade out to end */
static const u8 *pend_d;                /* 0: silence */
static char cur_name[16];               /* "" when silent */

static int s8(int v) { return v & 0x80 ? v - 256 : v; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }

static int pat_base(const Mod *m) { return ld16(m->d + m->ptab + 2 * m->d[m->play + m->pidx]); }

static void mod_switch(Mod *m, const u8 *d)
{
    int v;
    m->d = d;
    m->speed = d[0], m->rows = d[1], m->vol = d[2], m->once = d[3] & 1, m->loop = d[4], m->plen = d[5];
    m->ptab = ld16(d + 8), m->itab = ld16(d + 10), m->play = ld16(d + 12);
    for (v = 0; v < 3; v++) {
        Rec *r = &m->rec[v];
        r->dead = 1, r->gate = 0, r->gl = 0, r->hasp = 0;
        r->rctrl &= ZERO_TAIL;
    }
    m->rf[0] = 0, m->rf[1] = m->speed >= 3 ? 1 : 0, m->rf[2] = m->speed >= 3 ? 2 : 0;
    m->fr = 0, m->row = 0, m->pidx = 0, m->ended = 0, m->pend = 0;
    m->rp = pat_base(m);
}

static void mod_init(Mod *m, const u8 *d)
{
    memset(m, 0, sizeof *m);
    m->pendad[0] = m->pendad[1] = m->pendad[2] = 1;
    mod_switch(m, d);
    m->on = 1;
}

static void mod_change(Mod *m, const u8 *d)
{
    if (!m->on) return;
    if (m->ended) mod_switch(m, d);
    else m->pend = d;
}

static void walk(Rec *r)
{
    int tgt;
    if (r->wph == 2 || r->wstep == 0) return;
    tgt = r->wph == 0 ? r->wto : r->wfrm;
    if (r->wval < tgt) r->wval = imin(r->wval + r->wstep, tgt);
    else if (r->wval > tgt) r->wval = imax(r->wval - r->wstep, tgt);
    if (r->wval == tgt) {
        if (r->wph == 0) r->wph = r->wrnd ? 1 : 2;
        else r->wph = 0;
    }
}

static void mod_start(Mod *m, int v, int note, int inst, int gl)
{
    const u8 *d = m->d;
    Rec *r = &m->rec[v], *f;
    int ip, pstart, pstep, pfrm, pto, vdelay, vs, vstep, slide, fm, ff, ft_, fst, fres, fr, tgt;
    r->dead = 0, r->gate = 1, r->gl = gl;
    ip = ld16(d + m->itab + 2 * inst);
    r->ip = ip, r->rad = d[ip], r->rsr = d[ip + 1];
    m->pendad[v] = 1;
    pstart = ld16(d + ip + 5), pstep = d[ip + 7], pfrm = ld16(d + ip + 8), pto = ld16(d + ip + 10);
    vdelay = d[ip + 12], vs = d[ip + 13], vstep = d[ip + 14], slide = d[ip + 15];
    fm = d[ip + 16], ff = d[ip + 17], ft_ = d[ip + 18], fst = d[ip + 19], fres = d[ip + 20], fr = d[ip + 21];
    tgt = note << 8;
    if (!(slide && r->hasp)) r->cur = tgt;
    r->tgt = tgt, r->hasp = 1, r->slide = slide;
    r->arpi = 0, r->wavei = 0;
    r->vd = vdelay, r->vq = 0, r->vc = 0, r->vs = vs, r->vstep = vstep, r->vv = 0;
    r->wval = pstart, r->wph = 0, r->wfrm = pfrm, r->wto = pto, r->wstep = pstep, r->wrnd = 1;
    if (fm) {
        f = &m->rec[3];
        f->wval = ff, f->wph = 0, f->wfrm = ff, f->wto = ft_, f->wstep = fst, f->wrnd = fr;
        f->fmode = fm, f->fres = fres, f->froute = 1 << v;
    }
}

static void mod_update(Mod *m, int v)
{
    const u8 *d = m->d;
    Rec *r = &m->rec[v];
    int ip = r->ip, nw = d[ip + 2], na = d[ip + 3], arpflags = d[ip + 4];
    int a = 0, vout, p, w;
    if (r->slide && r->cur != r->tgt) {
        if (r->cur < r->tgt) r->cur = imin(r->cur + r->slide, r->tgt);
        else r->cur = imax(r->cur - r->slide, r->tgt);
    }
    if (na) {
        a = s8(d[ip + 22 + nw + r->arpi]);
        if (arpflags & 1) {
            if (r->arpi < na - 1) r->arpi++;
        } else {
            r->arpi = (r->arpi + 1) % na;
        }
    }
    vout = r->vv;
    if (r->vd) {
        r->vd--;
    } else if (r->vstep) {
        r->vv += (r->vq == 0 || r->vq == 3 ? 1 : -1) * r->vstep;
        r->vc++;
        if (r->vc == r->vs) r->vc = 0, r->vq = (r->vq + 1) & 3;
    }
    p = r->cur + a * 256 + vout;
    p = imin(imax(p, 0), PITCH_MAX);
    r->rfreq = ft[(p >> 8) * 16 + ((p >> 4) & 15)];
    r->rpw = r->wval;
    walk(r);
    w = d[ip + 22 + imin(r->wavei, nw - 1)];
    if (r->wavei < nw - 1) r->wavei++;
    r->rctrl = w | r->gate;
}

static void mod_advance(Mod *m)
{
    if (++m->fr < m->speed) return;
    m->fr = 0, m->row++, m->rp += 9;
    if (m->row < m->rows) return;
    m->row = 0, m->pidx++;
    if (m->pend) {
        const u8 *d = m->pend;
        m->pend = 0;
        mod_switch(m, d);
    } else if (m->pidx == m->plen) {
        if (m->once) {
            m->ended = 1;
        } else {
            m->pidx = m->loop;
            m->rp = pat_base(m);
        }
    } else {
        m->rp = pat_base(m);
    }
}

/* the registers of the next frame (the 6502 player's frame, the same steps in the same order) */
static void mod_frame(Mod *m)
{
    int v, cell, code, inst, gl;
    Rec *r, *f;
    for (v = 0; v < 3; v++) {
        r = &m->rec[v];
        if (r->gl) {
            r->gl--;
            if (r->gl == 0) r->gate = 0;
        }
        if (m->fr == m->rf[v] && !m->ended) {
            cell = m->rp + 3 * v;
            code = m->d[cell], inst = m->d[cell + 1], gl = m->d[cell + 2];
            if (code == 1) {
                r->gate = 0, r->gl = 0;
            } else if (code >= 2) {
                mod_start(m, v, code - 2, inst, gl);
            }
        }
        if (!r->dead) mod_update(m, v);
        if (m->pendad[v]) {
            m->ram[7 * v + 5] = r->rad, m->ram[7 * v + 6] = r->rsr;
            m->pendad[v] = 0;
        }
        m->ram[7 * v] = r->rfreq & 255, m->ram[7 * v + 1] = r->rfreq >> 8;
        m->ram[7 * v + 2] = r->rpw & 255, m->ram[7 * v + 3] = (r->rpw >> 8) & 15;
        m->ram[7 * v + 4] = r->rctrl;
    }
    f = &m->rec[3];
    f->rpw = f->wval;
    walk(f);
    m->ram[21] = 0;
    m->ram[22] = f->rpw & 255;
    m->ram[23] = ((f->fres << 4) | f->froute) & 255;
    m->ram[24] = (f->fmode | m->vol) & 255;
    mod_advance(m);
}

/* ---- the chip: the samples of a frame ---- */
static int tc[MAXN];                    /* the chip's clock at each sample of the frame, 0..FRAME_CLOCKS */
static int flen;                        /* the samples of this frame */
static int fpos;                        /* the next one to hand out */
static int fout[MAXN];                  /* the frame's samples, as they are mixed */
static int tmp[MAXN], sig[MAXN], rt[MAXN];
static int lvl[3][MAXN];
static u32 fre[3][MAXN], pha[3][MAXN];

/* The envelope of one voice over a frame, as tools/music.py _env() makes it: per frame, from the level at its start.
 * Attack: the level rises by one for each PACE[a] clocks; after it has reached 255 it falls as decay does. Decay and
 * release: fall(x, t) = the first level y with fall_tab[D][y] >= fall_tab[D][x] - t, not below the floor (a step from
 * level x takes 3 * PACE * slow(x) clocks). The walk down is kept from sample to sample (t only grows in a frame). */
static void env_frame(Env *e, int gate, int ad, int sr, int n, int *out)
{
    int a = ad >> 4, dd = ad & 15, sus = (sr >> 4) * 17, rr = sr & 15;
    int L = e->level, ph = e->ph, i, t, q, thr, pa, t_top, y, dx, q2, floor;
    const int *D;
    if (gate) {
        if (ph == 2) ph = 0;
        if (ph == 0 && L >= 255) ph = 1;
        floor = sus;
        D = fall_tab[dd];
    } else {
        ph = 2;
        floor = 0;
        D = fall_tab[rr];
    }
    if (ph == 0) {
        pa = PACE[a];
        t_top = (255 - L) * pa;
        q = 0, thr = pa;
        y = 255, dx = D[255];
        for (i = 0; i < n; i++) {
            t = tc[i];
            if (t < t_top) {
                while (t >= thr) q++, thr += pa;
                out[i] = L + q > 255 ? 255 : L + q;
            } else {
                q2 = dx - (t - t_top);
                while (y > floor && D[y - 1] >= q2) y--;
                out[i] = y;
            }
        }
        if (FRAME_CLOCKS >= t_top) {
            L = fall_end(D, 255, floor, FRAME_CLOCKS - t_top);
            ph = 1;
        } else {
            L = L + FRAME_CLOCKS / pa;
            L = L > 255 ? 255 : L;
        }
    } else {
        y = L, dx = D[L];
        for (i = 0; i < n; i++) {
            t = tc[i];
            q2 = dx - t;
            while (y > floor && D[y - 1] >= q2) y--;
            out[i] = y;
        }
        L = fall_end(D, L, floor, FRAME_CLOCKS);
        if (!gate) ph = 2;
        else ph = 1;
    }
    e->level = L, e->ph = ph;
}

/* the filter: Chamberlin's state-variable filter in whole numbers. f = 2 sin(pi fc / fs) in Q14, damp = 1 / Q in Q8 */
static void svf(Mod *m, int n, int f14, int damp, int fmode)
{
    int i, x, hp, lp = m->lp, bp = m->bp, y;
    for (i = 0; i < n; i++) {
        x = rt[i];
        hp = x - lp - ((damp * bp) >> 8);
        bp += (f14 * hp) >> 14;
        bp = imin(imax(bp, -32767), 32767);
        lp += (f14 * bp) >> 14;
        lp = imin(imax(lp, -32767), 32767);
        y = fmode == 0x10 ? lp : fmode == 0x20 ? bp : hp;
        sig[i] += y;
    }
    m->lp = lp, m->bp = bp;
}

/* one frame of one model: out[i] = the voices' sum times the volume (0..15), for the flen samples of this frame */
static void mod_render(Mod *m, int n, int *out)
{
    int v, i, p, w, k, other, down, pw, src, form, route, fmode, vol, ct[3], fq[3], f14, damp, *dst;
    u32 base;
    route = m->ram[23] & 7, fmode = m->ram[24] & 0x70, vol = m->ram[24] & 15;
    for (v = 0; v < 3; v++) {
        fq[v] = m->ram[7 * v] | m->ram[7 * v + 1] << 8;
        ct[v] = m->ram[7 * v + 4];
        env_frame(&m->env[v], ct[v] & 1, m->ram[7 * v + 5], m->ram[7 * v + 6], n, lvl[v]);
        base = m->tot[v];
        for (i = 0; i < n; i++) fre[v][i] = base + (u32)fq[v] * (u32)tc[i];
    }
    for (v = 0; v < 3; v++) {
        src = (v + 2) % 3;
        if ((ct[v] & 2) && fq[src]) {
            for (i = 0; i < n; i++)
                pha[v][i] = (((u32)fq[v] * ((fre[src][i] & 0xFFFFFF) >> 8)) / (u32)fq[src] << 8) & 0xFFFFFF;
        } else {
            for (i = 0; i < n; i++) pha[v][i] = fre[v][i] & 0xFFFFFF;
        }
    }
    memset(sig, 0, sizeof sig[0] * (size_t)n);
    memset(rt, 0, sizeof rt[0] * (size_t)n);
    for (v = 0; v < 3; v++) {
        form = ct[v] & 0xF0;
        if (!form) continue;
        pw = m->ram[7 * v + 2] | (m->ram[7 * v + 3] & 15) << 8;
        dst = (route >> v) & 1 ? rt : sig;
        for (i = 0; i < n; i++) {
            p = (int)pha[v][i];
            if (form & 0x10) {
                other = (ct[v] & 4) ? (int)pha[(v + 2) % 3][i] : 0;
                down = ((p ^ other) >> 23) & 1;
                w = ((down ? p ^ 0xFFFFFF : p) >> 11) & 0xFFF;
            } else if (form & 0x20) {
                w = (p >> 12) & 0xFFF;
            } else if (form & 0x40) {
                w = (p >> 12) >= pw ? 0xFFF : 0;
            } else {
                k = (int)(fre[v][i] >> 19);
                w = (int)(((u32)k * 2654435761u + 12345u) >> 20) & 0xFFF;
            }
            dst[i] += ((w - 2048) * lvl[v][i]) >> 8;
        }
    }
    for (v = 0; v < 3; v++) m->tot[v] += (u32)fq[v] * (u32)FRAME_CLOCKS;
    if (fmode && route && rate >= FILTER_RATE) {
        f14 = fhz[m->ram[22]] * 102944 / rate;
        f14 = imin(f14, FILTER_MAX);
        damp = 512 / ((m->ram[23] >> 4) + 1);
        svf(m, n, f14, damp, fmode);
    } else {
        for (i = 0; i < n; i++) sig[i] += rt[i];
        m->lp = 0, m->bp = 0;
    }
    for (i = 0; i < n; i++) out[i] = sig[i] * vol;
}

/* ---- the frame: tunes and effects mixed into fout ---- */
static const char *fx_name(int sfx)
{
    static const char *const SHOT[18] = {"shot_trooper", "shot_spark", "shot_stilt", "shot_lance", "shot_trooper",
        "shot_trooper", "shot_trooper", "shot_trooper", "shot_bulwark", "shot_petrel", "shot_trooper", "shot_hopper",
        "shot_trooper", "shot_rider", "shot_ox", "shot_thrower", "shot_trooper", "shot_trooper"};
    if (sfx >= SFX_SHOT0 && sfx < SFX_SHOT0 + 18) return SHOT[sfx - SFX_SHOT0];
    if (sfx == SFX_SHOT0 + 18) return "turret";
    switch (sfx) {
    case SFX_CHOOSE: return "chosen";
    case SFX_ORDER: return "order_quorum";
    case SFX_NO: return "not_possible";
    case SFX_PLACE: return "built_placed";
    case SFX_DONE: return "built_done";
    case SFX_READY: return "unit_ready";
    case SFX_ALARM: return "alarm";
    case SFX_HIT: return "hit";
    case SFX_BOOM: return "boom_small";
    case SFX_BIGBOOM: return "boom_big";
    case SFX_SAND_HOME: return "sand_home";
    case SFX_NIGHT: return "night_begins";
    case SFX_GLASS: return "big_glass";
    case SFX_DRIVER: return "big_driver";
    case SFX_HAMMER: return "big_hammer";
    default: return 0;
    }
}

static void start_frame(void)
{
    int i, q, r, e, t, s, val, g;
    flen = rate_base;
    frame_rem += rate_rem;
    if (frame_rem >= 50) frame_rem -= 50, flen++;
    q = FRAME_CLOCKS / flen, r = FRAME_CLOCKS % flen, t = 0, e = 0;
    for (i = 0; i < flen; i++) {
        tc[i] = t;
        t += q, e += r;
        if (e >= flen) e -= flen, t++;
    }
    fpos = 0;
    if (pend_on && tune_g == 0) {                 /* the fade out is over: the next tune starts */
        pend_on = 0;
        if (pend_d) {
            mod_init(&tune_mod, pend_d);
            tune_gt = 65536;
        } else {
            tune_mod.on = 0;
        }
    }
    if (tune_mod.on) mod_frame(&tune_mod);
    for (s = 0; s < FX_SLOTS; s++) {
        Mod *m = &fx_mod[s];
        if (!m->on) continue;
        if (m->limited) {
            if (m->life == 0) {
                m->on = 0;
                continue;
            }
            m->life--;
        }
        mod_frame(m);
    }

    for (i = 0; i < flen; i++) fout[i] = 0;
    if (tune_mod.on) {
        mod_render(&tune_mod, flen, tmp);
        for (i = 0; i < flen; i++) {
            g = tune_g >> 8;
            val = ((tmp[i] * OUT_SCALE) >> 8);
            val = (val * g) >> 8;
            fout[i] = (val * vol_tune) >> 3;
            if (tune_g < tune_gt) tune_g = imin(tune_g + tune_step, tune_gt);
            else if (tune_g > tune_gt) tune_g = imax(tune_g - tune_step, tune_gt);
        }
    }
    for (s = 0; s < FX_SLOTS; s++) {
        Mod *m = &fx_mod[s];
        if (!m->on) continue;
        mod_render(m, flen, tmp);
        for (i = 0; i < flen; i++) {
            val = ((tmp[i] * OUT_SCALE) >> 8);
            val = (val * fx_gain[s]) >> 8;
            fout[i] += (val * vol_effect) >> 3;
        }
        if (m->ended && m->env[0].level == 0 && m->env[1].level == 0 && m->env[2].level == 0) m->on = 0;
    }
}

/* ---- the platform's calls ---- */
void snd_start(int r)
{
    if (r < RATE_MIN) r = RATE_MIN;
    if (r > RATE_MAX) r = RATE_MAX;
    rate = r;
    rate_base = rate / 50, rate_rem = rate % 50;
    frame_rem = 0, flen = 0, fpos = 0;
    memset(&tune_mod, 0, sizeof tune_mod);
    memset(fx_mod, 0, sizeof fx_mod);
    memset(fx_seen, 0, sizeof fx_seen);
    tune_g = 0, tune_gt = 0, tune_step = 262144 / rate;
    pend_on = 0, pend_d = 0, samples_out = 0;
    cur_name[0] = 0;
    tables();
}

void snd_mix(i16 *out, int n)
{
    int k, v;
    if (!rate || !ready) tables();
    if (!rate || !ready) {
        memset(out, 0, sizeof *out * (size_t)n);
        return;
    }
    while (n > 0) {
        if (fpos >= flen) start_frame();
        k = flen - fpos;
        if (k > n) k = n;
        for (v = 0; v < k; v++) {
            int x = fout[fpos + v];
            if (x > KNEE) x = KNEE + (x - KNEE) / 4;
            else if (x < -KNEE) x = -KNEE + (x + KNEE) / 4;
            *out++ = (i16)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
        }
        fpos += k, n -= k;
        samples_out += (u32)k;
    }
}

static int same_family(const char *a, const char *b)
{
    const char *da = strrchr(a, '-'), *db = strrchr(b, '-');
    size_t la = da ? (size_t)(da - a) : strlen(a), lb = db ? (size_t)(db - b) : strlen(b);
    return la == lb && la > 0 && !strncmp(a, b, la);
}

void snd_tune(const char *name)
{
    const u8 *d = 0;
    u32 len = 0;
    int index = 0;
    char nm[16];
    tables();
    if (!ready || !rate) return;
    if (snd_music) {
        if (name && *name && snd_music(name)) {     /* the recorded tune: the notes of this one are off */
            tune_mod.on = 0, tune_g = 0, tune_gt = 0, pend_on = 0;
            strncpy(cur_name, name, 15), cur_name[15] = 0;
            return;
        }
        snd_music(0);                   /* no file: a recorded tune fades out and the notes play, as before */
    }
    if (name && *name) {
        d = dir_find(tunes_blob, tunes_size, name, &len, &index);
        if (!d) return;                 /* no such tune: what plays goes on */
    }
    if (name && *name && !strncmp(name, cur_name, 16)) {
        if (tune_mod.on) {              /* the same tune again: it goes on */
            pend_on = 0, tune_gt = 65536;
            return;
        }
    }
    strncpy(nm, name && *name ? name : "", 15);
    nm[15] = 0;
    if (tune_mod.on && d && cur_name[0] && same_family(cur_name, name) && tune_gt == 65536 && !pend_on) {
        mod_change(&tune_mod, d);       /* the same side: it changes at the end of the pattern playing now */
        strcpy(cur_name, nm);
        return;
    }
    strcpy(cur_name, nm);
    if (!tune_mod.on) {
        if (d) mod_init(&tune_mod, d);
        tune_g = 0, tune_gt = d ? 65536 : 0, pend_on = 0;
        if (!d) tune_mod.on = 0;
        return;
    }
    pend_on = 1, pend_d = d, tune_gt = 0;   /* fade out, then the next one */
}

void snd_effect(int sfx, int near)
{
    const char *nm;
    const u8 *d;
    u32 len = 0, gap;
    int index = 0, s, free_slot = -1;
    tables();
    if (!ready || !rate) return;
    nm = fx_name(sfx);
    if (!nm) return;
    d = dir_find(fx_blob, fx_size, nm, &len, &index);
    if (!d || index >= FX_MAX) return;
    gap = (u32)rate * GAP_CS_X8 / 100;
    if (fx_seen[index] && samples_out - fx_last[index] < gap) return;
    for (s = 0; s < FX_SLOTS; s++)
        if (!fx_mod[s].on) {
            free_slot = s;
            break;
        }
    if (free_slot < 0) return;          /* three are playing: this one is not heard */
    mod_init(&fx_mod[free_slot], d);
    fx_mod[free_slot].limited = 1;
    fx_mod[free_slot].life = (int)d[0] * (int)d[1] * (int)d[5] + 30;   /* speed * rows * patterns, and 0.6 s of tail */
    fx_gain[free_slot] = 64 + 192 * imin(imax(near, 0), 255) / 255;
    fx_last[index] = samples_out;
    fx_seen[index] = 1;
}
