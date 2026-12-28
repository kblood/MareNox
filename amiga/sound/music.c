/* Mare Nox sound on the Amiga: the tunes and the effects on Paula. See docs/AMIGA-SOUND.md.
 *
 * The player reads the songs that amiga/sound/convert.py made from the .mus files, and it does what tools/music.py's
 * model does, frame by frame (1/50 s): the same notes, slides, arpeggios, vibrato, pulse width and filter steps.
 * Differences: the envelope is linear in attack and exponential in decay and release; the wave is one of the
 * prepared tables (a pulse width and a band limit are chosen each frame; the filter is the band limit); ring and sync
 * are not done (a bell wave stands in for the ring of the glass). Every register write is made here: the PC build
 * (-DSND_PC_TEST) sends them to snd_poke instead of the chip, so the test can play them.
 *
 * Rules: C89, no library, no 64-bit, no division at run time, bytes read one at a time (the 68000 is big endian, the
 * PC is not: a song reads the same on both). Tables are in chip memory: Paula reads them by DMA. */

#include "music.h"
#include "sound_data.h"

#define PAULA_MIN_PERIOD 124    /* the shortest period the DMA plays (colour clocks) */
#define PITCH_MAX (94 * 256 + 255)
#define MAXLVL 65535UL          /* envelope level: 16 bits */
#define F16 443362L             /* period of a 128 cycle * 16 * frequency: T * hz = F16 (see convert.py) */
#define CH_FX 3                 /* the effects' channel */
#define IN_WAVES 27             /* instrument record: the waves begin here (convert.py encode_inst) */
#define SONG_HEAD 16

#define W_OFF 5                 /* wave code of "off" (silence) */
#define W_NOI 3
#define W_BELL 4

#ifdef SND_PC_TEST
/* the stand-in for the registers: a log of the writes (test/harness.c); an address is its offset in the wave tables */
extern void snd_poke(unsigned int off, unsigned int val);
#define POKE(off, val) snd_poke((unsigned int)(off), (unsigned int)((val) & 0xFFFF))
#define ADDR(p) ((unsigned long)((p) - snd_wave_ptr))
#else
/* the custom chip at 0xDFF000 */
#define POKE(off, val) (*(volatile unsigned short *)(0xDFF000UL + (unsigned long)(off)) = (unsigned short)(val))
#define ADDR(p) ((unsigned long)(p))
#endif

#define REG_DMACON 0x096
#define REG_AUD(ch) (0x0A0 + 0x10 * (ch))   /* LCH, LCL, LEN, PER, VOL */

static const int vt_tab[16] = {0, 3, 5, 8, 11, 13, 16, 19, 21, 24, 27, 29, 32, 35, 37, 40};

typedef struct {
    int val, ph, frm, to, step, rnd;      /* a value walks from frm to to, by step a frame; ph 0 going to to, 1 back, 2 stopped */
} Walk;

typedef struct {
    int gate, gl;                         /* the gate is open; frames left of it (0: until a '---' or the next note) */
    int alive;                            /* a note has started on this voice */
    int ip;                               /* the instrument: its offset in the song */
    int cur, tgt, slide, hasp;            /* pitch in 1/256 half tones, its target, the glide a frame */
    int arpi, wavei;
    int vd, vq, vc, vs, vstep, vv;        /* vibrato: delay, quarter, count, quarter length, step, offset */
    Walk pw;                              /* pulse width, 12 bits */
    int pwv;                              /* the pulse width of this frame */
    unsigned long lvl, ea, df, sus, rf;   /* envelope: level, attack step, decay factor, sustain, release factor */
    int eph;                              /* 0 attack, 1 decay and sustain, 2 release */
    int ti;                               /* the pitch of this frame: index into snd_pitch */
    int code;                             /* the wave of this frame (see convert.py) */
} Voice;

typedef struct {
    int on, ended, song, pend;            /* pend: the song to start at the next pattern, or -1 */
    const unsigned char *d;               /* the song */
    int speed, rows, vt, once, loop, plen, ptab, itab, play;
    int fr, row, pidx, rp;                /* frame in the row, row, index into the play list, offset of the row */
    int nv, chan[3];                      /* voices, and their channels */
    int rf[3];                            /* the frame of a row in which a voice reads its cell */
    Voice v[3];
    Walk f;                               /* the filter's cut-off, walking */
    int fmode, owner;                     /* a filter is on, for the voice owner (the last that started one) */
} Player;

static Player tune_p, fx_p;
static int started;
static unsigned long c_addr[4];
static int c_words[4], c_per[4], c_vol[4];

static int rd16(const unsigned char *p)
{
    return ((int)p[0] << 8) | (int)p[1];
}

static void walk(Walk *w)
{
    int tgt;
    if (w->ph == 2 || w->step == 0) return;
    tgt = (w->ph == 0) ? w->to : w->frm;
    if (w->val < tgt) {
        w->val += w->step;
        if (w->val > tgt) w->val = tgt;
    } else if (w->val > tgt) {
        w->val -= w->step;
        if (w->val < tgt) w->val = tgt;
    }
    if (w->val == tgt) {
        if (w->ph == 0) w->ph = w->rnd ? 1 : 2;
        else w->ph = 0;
    }
}

/* the register writes of one channel; each is made only when it changes */
static void put(int ch, unsigned long addr, int words, int per, int vol)
{
    unsigned int base = REG_AUD(ch);
    if (c_addr[ch] != addr) {
        POKE(base + 0, (addr >> 16) & 0xFFFF);
        POKE(base + 2, addr & 0xFFFE);
        c_addr[ch] = addr;
    }
    if (c_words[ch] != words) {
        POKE(base + 4, words);
        c_words[ch] = words;
    }
    if (c_per[ch] != per) {
        POKE(base + 6, per);
        c_per[ch] = per;
    }
    if (c_vol[ch] != vol) {
        POKE(base + 8, vol);
        c_vol[ch] = vol;
    }
}

static void silence(int ch)
{
    put(ch, ADDR(snd_wave_ptr), 8, PAULA_MIN_PERIOD, 0);   /* offset 0: 16 bytes of zero */
}

static int pat_base(const Player *p)
{
    return rd16(p->d + p->ptab + 2 * p->d[p->play + p->pidx]);
}

static void switch_song(Player *p, int song)
{
    int i;
    const unsigned char *d = snd_songs + snd_song_at[song];
    p->song = song;
    p->d = d;
    p->speed = d[0];
    p->rows = d[1];
    p->vt = vt_tab[d[2] & 15];
    p->once = d[3] & 1;
    p->loop = d[4];
    p->plen = d[5];
    p->ptab = rd16(d + 8);
    p->itab = rd16(d + 10);
    p->play = rd16(d + 12);
    p->fr = 0;
    p->row = 0;
    p->pidx = 0;
    p->ended = 0;
    p->pend = -1;
    p->fmode = 0;
    p->owner = 0;
    p->f.val = 0;
    p->f.ph = 2;
    p->f.step = 0;
    for (i = 0; i < 3; i++) {
        Voice *x = &p->v[i];
        x->gate = 0;                     /* the level stays: the voice releases what it had */
        x->gl = 0;
        x->alive = 0;
        x->hasp = 0;
        x->pw.ph = 2;
        x->pw.step = 0;
        p->rf[i] = (p->speed >= 3) ? i : 0;
    }
    p->rp = pat_base(p);
}

static void start_player(Player *p, int song, int nv, int chan0)
{
    int i;
    p->nv = nv;
    for (i = 0; i < nv; i++) p->chan[i] = chan0 + i;
    p->on = 1;
    switch_song(p, song);
}

static void voice_start(Player *p, int vi, int note, int inst, int gl)
{
    Voice *x = &p->v[vi];
    const unsigned char *r;
    int ip = rd16(p->d + p->itab + 2 * inst);
    int tgt = note << 8;
    r = p->d + ip;
    x->gate = 1;
    x->gl = gl;
    x->alive = 1;
    x->ip = ip;
    x->ea = (unsigned long)rd16(r + 0);
    x->df = (unsigned long)rd16(r + 2);
    x->sus = (unsigned long)rd16(r + 4);
    x->rf = (unsigned long)rd16(r + 6);
    x->eph = 0;
    if (!(r[14] && x->hasp)) x->cur = tgt;
    x->tgt = tgt;
    x->hasp = 1;
    x->slide = r[14];
    x->arpi = 0;
    x->wavei = 0;
    x->vd = r[11];
    x->vq = 0;
    x->vc = 0;
    x->vs = r[12];
    x->vstep = r[13];
    x->vv = 0;
    x->pw.val = rd16(r + 15);
    x->pw.ph = 0;
    x->pw.frm = rd16(r + 18);
    x->pw.to = rd16(r + 20);
    x->pw.step = r[17];
    x->pw.rnd = 1;
    if (r[22]) {
        p->fmode = 1;
        p->owner = vi;
        p->f.val = r[23];
        p->f.ph = 0;
        p->f.frm = r[23];
        p->f.to = r[24];
        p->f.step = r[25];
        p->f.rnd = r[26];
    }
}

static void voice_update(Player *p, int vi)
{
    Voice *x = &p->v[vi];
    const unsigned char *r = p->d + x->ip;
    int nw = r[8], na = r[9], arpflags = r[10];
    int a = 0, vout, k, t;

    if (x->slide && x->cur != x->tgt) {
        if (x->cur < x->tgt) {
            x->cur += x->slide;
            if (x->cur > x->tgt) x->cur = x->tgt;
        } else {
            x->cur -= x->slide;
            if (x->cur < x->tgt) x->cur = x->tgt;
        }
    }
    if (na) {
        t = r[IN_WAVES + nw + x->arpi];
        a = (t >= 128) ? t - 256 : t;
        if (arpflags & 1) {
            if (x->arpi < na - 1) x->arpi++;
        } else {
            x->arpi++;
            if (x->arpi >= na) x->arpi = 0;
        }
    }
    vout = x->vv;
    if (x->vd) {
        x->vd--;
    } else if (x->vstep) {
        x->vv += (x->vq == 0 || x->vq == 3) ? x->vstep : -x->vstep;
        x->vc++;
        if (x->vc == x->vs) {
            x->vc = 0;
            x->vq = (x->vq + 1) & 3;
        }
    }
    t = x->cur + a * 256 + vout;
    if (t < 0) t = 0;
    if (t > PITCH_MAX) t = PITCH_MAX;
    x->ti = (t >> 8) * 16 + ((t >> 4) & 15);

    x->pwv = x->pw.val;
    walk(&x->pw);

    k = x->wavei;
    if (k > nw - 1) k = nw - 1;
    x->code = r[IN_WAVES + k];
    if (x->wavei < nw - 1) x->wavei++;
}

/* the envelope of a voice, for every voice (a voice that was switched off goes on releasing) */
static void env_step(Voice *x)
{
    if (x->gate) {
        if (x->eph == 0) {
            x->lvl += x->ea;
            if (x->lvl >= MAXLVL) {
                x->lvl = MAXLVL;
                x->eph = 1;
            }
        } else if (x->lvl > x->sus) {
            x->lvl = (x->lvl * x->df) >> 16;
            if (x->lvl < x->sus) x->lvl = x->sus;
        }
    } else {
        x->eph = 2;
        x->lvl = (x->lvl * x->rf) >> 16;
    }
}

/* the registers of one voice for this frame: the period of the cycle that fits (the longest with a period of 124 or
 * more), the band limit the filter asks for, the volume */
static void voice_out(Player *p, int vi)
{
    Voice *x = &p->v[vi];
    int ch = p->chan[vi];
    int T, s, fam, band, d, vol, per, words;
    unsigned long addr;
    long prod;

    vol = 0;
    if (x->code != W_OFF) vol = (int)((x->lvl * (unsigned long)p->vt) >> 16);
    T = snd_pitch[x->ti];
    s = 0;
    while (s < 3 && ((T << s) >> 4) < PAULA_MIN_PERIOD) s++;
    per = (T << s) >> 4;
    words = (64 >> s);                       /* 128 >> s bytes, in words */

    if (x->code == 0) {
        fam = 0;                             /* triangle */
    } else if (x->code == 1) {
        fam = 1;                             /* saw */
    } else if (x->code == 2) {
        int xx = x->pwv;
        if (xx > 2048) xx = 4096 - xx;
        d = (xx + 256) >> 9;
        if (d < 1) d = 1;
        if (d > 4) d = 4;
        fam = 1 + d;                         /* pulse, 1/8 to 1/2: families 2 to 5 */
    } else if (x->code == W_NOI) {
        fam = 6;
    } else if (x->code == W_BELL) {
        fam = 7;
    } else {
        fam = 0;                             /* off: silent, the volume is 0 */
    }

    band = 3;
    if (p->fmode && p->owner == vi) {
        prod = (long)snd_cut_hz[p->f.val] * (long)T;      /* cut-off / frequency = prod / F16 */
        if (prod >= 64L * F16) band = 3;
        else if (prod >= 8L * F16) band = 2;
        else if (prod >= 3L * F16) band = 1;
        else band = 0;
    }
    addr = ADDR(snd_wave_ptr + snd_wave_at[(fam * 4 + band) * 4 + s]);
    if (x->code == W_OFF) addr = ADDR(snd_wave_ptr);
    put(ch, addr, words, per, vol);
}

static void player_frame(Player *p)
{
    int v;
    for (v = 0; v < p->nv; v++) {
        Voice *x = &p->v[v];
        if (x->gl) {
            x->gl--;
            if (x->gl == 0) x->gate = 0;
        }
        if (p->fr == p->rf[v] && !p->ended) {
            const unsigned char *cell = p->d + p->rp + 3 * v;
            int code = cell[0];
            if (code == 1) {
                x->gate = 0;
                x->gl = 0;
            } else if (code >= 2) {
                voice_start(p, v, code - 2, cell[1], cell[2]);
            }
        }
        if (x->alive) voice_update(p, v);
        env_step(x);
    }
    walk(&p->f);
    for (v = 0; v < p->nv; v++) voice_out(p, v);

    /* the next frame, the next row, the next pattern */
    p->fr++;
    if (p->fr < p->speed) return;
    p->fr = 0;
    p->row++;
    p->rp += 9;
    if (p->row < p->rows || p->ended) return;
    p->row = 0;
    p->pidx++;
    if (p->pend >= 0) {
        int song = p->pend;
        p->pend = -1;
        switch_song(p, song);
    } else if (p->pidx == p->plen) {
        if (p->once) {
            p->ended = 1;
        } else {
            p->pidx = p->loop;
            p->rp = pat_base(p);
        }
    } else {
        p->rp = pat_base(p);
    }
}

void snd_start(void)
{
    int ch;
    for (ch = 0; ch < 4; ch++) {
        c_addr[ch] = 0xFFFFFFFFUL;
        c_words[ch] = -1;
        c_per[ch] = -1;
        c_vol[ch] = -1;
    }
    tune_p.on = 0;
    fx_p.on = 0;
    started = 1;
    for (ch = 0; ch < 4; ch++) silence(ch);          /* pointer, length, period first: DMA loads them when it starts */
    POKE(REG_DMACON, 0x8000 | 0x0200 | 0x000F);     /* DMA on, channels 0 to 3 */
}

void snd_stop(void)
{
    int ch;
    for (ch = 0; ch < 4; ch++) silence(ch);
    POKE(REG_DMACON, 0x000F);                       /* the four channels off */
    tune_p.on = 0;
    fx_p.on = 0;
    started = 0;
}

void snd_tune(unsigned char n)
{
    int ch;
    if (!started) return;
    if (n == SND_NO_TUNE) {
        tune_p.on = 0;
        for (ch = 0; ch < 3; ch++) silence(ch);
        return;
    }
    if (n >= SND_TUNE_COUNT) return;
    if (tune_p.on && tune_p.song == n && !tune_p.pend) return;
    if (tune_p.on && !tune_p.ended) {
        tune_p.pend = n;
        return;
    }
    start_player(&tune_p, n, 3, 0);
}

void snd_effect(unsigned char n)
{
    if (!started || n >= SND_FX_COUNT) return;
    start_player(&fx_p, SND_TUNES + n, 1, CH_FX);
}

void snd_vblank(void)
{
    if (!started) return;
    if (tune_p.on) player_frame(&tune_p);
    if (fx_p.on) player_frame(&fx_p);
}
