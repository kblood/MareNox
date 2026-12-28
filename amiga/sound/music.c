/* PAL Paula player. Each frame reads sparse rows, updates the SID-style
 * controls, then sets the four Paula channels. No library or allocation. */
#include "music.h"
#include "sound_data.h"

#define NO_REQUEST 254
#define REG_DMA 0x096
#define REG_ADK 0x09e
#define REG_AUD 0x0a0
#define REG_VHPOS 0x006
#define SONG_HEAD 8
#define INST_HEAD 28
#define PITCH_MAX (94 * 256 + 255)
#define MASTER_DMA 0x8200
#define AUDIO_DMA 15
#define DRY_BAND (SND_BANDS - 1)

#ifdef SND_PC_TEST
extern void snd_poke(unsigned int reg, unsigned int val);
extern void snd_wait(unsigned int lines);
extern void snd_note(unsigned int ch);
extern void snd_envelope(unsigned int ch, unsigned int level, unsigned int rms);
#define POKE(reg, val) snd_poke((reg), (unsigned short)(val))
#define NOTE(ch) snd_note(ch)
#define ENV(ch, level, rms) snd_envelope((ch), (level), (rms))
#define WAVE_ADDR(at) ((unsigned long)(at))
#else
#define CUSTOM_WORD(reg) (*(volatile unsigned short *)(0xdff000UL + (reg)))
#define POKE(reg, val) (CUSTOM_WORD(reg) = (unsigned short)(val))
#define NOTE(ch) ((void)(ch))
#define ENV(ch, level, rms) ((void)(ch))
#define WAVE_ADDR(at) ((unsigned long)(snd_wave + (at)))
#endif

typedef struct {
    unsigned short val, target, other;
    short step;
    unsigned char round;
} Walk;

typedef struct {
    const unsigned char *track;
    const unsigned char *inst;
    const unsigned char *arp, *arp_start, *arp_end;
    const unsigned char *wave, *wave_last;
    const unsigned short *attack, *decay, *release;
    short cur, tgt, vibrato;
    unsigned short pitch;
    unsigned char empty, gate, gl, has_pitch, form, level, phase, rms;
    unsigned char vdelay, vcount, vquarter;
    Walk pw;
    unsigned short duty;
} Voice;

typedef struct {
    Voice voice[3];
    const unsigned char *data, *entry, *instruments;
    Walk filter;
    unsigned char route, res, cutoff;
    unsigned char speed, rows, row, frame, pattern, count;
    unsigned char once, ended, loop, gain, id, pending;
} Player;

typedef struct {
    unsigned short wave, period, words, volume;
} Channel;

static Player tune, effect;
static Channel channels[4];
static unsigned char running, dma;
static volatile unsigned char tune_request, effect_request, master;

static unsigned short rd16(const unsigned char *p)
{
    return (unsigned short)((p[0] << 8) | p[1]);
}

static void walk(Walk *w)
{
    int next = w->val + w->step;
    int target = w->target;
    if ((w->step > 0 && next >= target) || (w->step < 0 && next <= target)) {
        next = target;
        if (w->round && target != w->other) {
            w->target = w->other;
            w->other = (unsigned short)target;
            if (w->target < target) w->step = (short)(w->step < 0 ? w->step : -w->step);
            else if (w->step < 0) w->step = (short)-w->step;
        } else w->step = 0;
    }
    w->val = (unsigned short)next;
}

static void pattern(Player *p, unsigned int voices)
{
    unsigned int v;
    for (v = 0; v < voices; ++v) {
        p->voice[v].track = p->data + rd16(p->entry + 2 * v);
        p->voice[v].empty = 0;
    }
}

static void switch_song(Player *p, unsigned int id, unsigned int voices)
{
    const unsigned char *d = snd_songs + snd_song_at[id];
    unsigned int v;
    p->data = d;
    p->entry = d + SONG_HEAD;
    p->instruments = d + rd16(d + 6);
    p->speed = d[0];
    p->rows = d[1];
    p->gain = d[2];
    p->once = d[3];
    p->loop = d[4];
    p->count = d[5];
    p->id = (unsigned char)id;
    p->pending = NO_REQUEST;
    p->frame = p->row = p->pattern = p->ended = 0;
    for (v = 0; v < voices; ++v) {
        Voice *x = &p->voice[v];
        x->has_pitch = x->gate = x->gl = 0;
        /* The SID keeps playing the previous oscillator's release until this
         * voice starts a note in the new tune. Effects always restart fresh. */
        if (voices == 1) {
            x->inst = 0;
            x->level = 0;
            x->phase = 2;
        }
    }
    if (voices == 1) p->route = 0;
    pattern(p, voices);
}

static void note(Player *p, Voice *x, unsigned int code, unsigned int v)
{
    const unsigned char *i = p->data + rd16(p->instruments + x->track[0]);
    short target = (short)((code - 1) << 8);
    int step;
    x->inst = i;
    x->gl = x->track[1];
    x->track += 2;
    x->gate = 1;
    x->attack = snd_env_dir + rd16(i);
    x->decay = snd_env_dir + rd16(i + 2);
    x->release = snd_env_dir + rd16(i + 4);
    if (!x->has_pitch || !i[21]) x->cur = target;
    x->tgt = target;
    x->has_pitch = 1;
    x->wave = i + INST_HEAD;
    x->wave_last = x->wave + i[8] - 1;
    x->arp = x->wave_last + 1;
    x->arp_end = x->arp + i[9];
    x->arp_start = (i[10] & 128) ? x->arp_end - 1 : x->arp;
    x->vdelay = i[18];
    x->vcount = x->vquarter = 0;
    x->vibrato = 0;
    x->pw.val = (unsigned short)(i[11] | (i[12] << 8));
    step = i[13];
    x->pw.other = (unsigned short)(i[14] | (i[15] << 8));
    x->pw.target = (unsigned short)(i[16] | (i[17] << 8));
    x->pw.step = (short)(x->pw.val > x->pw.target ? -step : step);
    x->pw.round = 1;
    if (i[22]) {
        p->route = (unsigned char)(v + 1);
        p->filter.val = p->filter.other = i[23];
        p->filter.target = i[24];
        step = i[25];
        p->filter.step = (short)(i[23] > i[24] ? -step : step);
        p->filter.round = i[27];
        p->res = i[26];
    }
}

static void oscillator(Voice *x)
{
    const unsigned char *i = x->inst;
    int cur = x->cur;
    int target = x->tgt;
    int pitch;
    if (cur != target) {
        if (cur < target) {
            cur += i[21];
            if (cur > target) cur = target;
        } else {
            cur -= i[21];
            if (cur < target) cur = target;
        }
        x->cur = (short)cur;
    }
    pitch = cur + x->vibrato;
    if (x->arp != x->arp_end) {
        pitch += (int)(signed char)*x->arp++ * 256;
        if (x->arp == x->arp_end) x->arp = x->arp_start;
    }
    if (x->vdelay) --x->vdelay;
    else if (i[20]) {
        if (x->vquarter == 0 || x->vquarter == 3) x->vibrato += i[20];
        else x->vibrato -= i[20];
        if (++x->vcount == i[19]) {
            x->vcount = 0;
            x->vquarter = (x->vquarter + 1) & 3;
        }
    }
    if (pitch < 0) pitch = 0;
    if (pitch > PITCH_MAX) pitch = PITCH_MAX;
    x->pitch = (unsigned short)(pitch >> 4);
    x->form = *x->wave;
    if (x->wave != x->wave_last) ++x->wave;
    x->duty = x->pw.val;
    if (x->pw.step) walk(&x->pw);
}

static void envelope(Voice *x, unsigned int ch)
{
    unsigned int level = x->level;
    const unsigned short *page;
    unsigned int pair;
    if (x->gate) {
        if (x->phase == 2) x->phase = 0;
        if (x->phase == 0 && level == 255) x->phase = 1;
        if (x->phase == 0) {
            page = x->attack;
            if (level >= x->inst[6]) x->phase = 1;
        } else if (level <= x->inst[7]) {
            x->rms = (unsigned char)level;
            ENV(ch, level, level);
            return;
        } else page = x->decay;
    } else {
        x->phase = 2;
        page = x->release;
    }
    pair = snd_env[page[level >> 4] + (level & 15)];
    x->level = (unsigned char)(pair >> 8);
    x->rms = (unsigned char)pair;
    ENV(ch, x->level, x->rms);
}

static void voices(Player *p, unsigned int count, unsigned int first)
{
    unsigned int v;
    for (v = 0; v < count; ++v) {
        Voice *x = &p->voice[v];
        if (x->gl && !--x->gl) x->gate = 0;
        if (!p->ended && p->frame == (p->speed >= 3 ? v : 0)) {
            if (x->empty) --x->empty;
            else {
                unsigned int code = *x->track++;
                if (code >= 128) x->empty = (unsigned char)(code - 128);
                else if (code == 0) x->gate = x->gl = 0;
                else {
                    note(p, x, code, v);
                    NOTE(first + v);
                }
            }
        }
        if (x->inst) {
            if (x->has_pitch) oscillator(x);
            envelope(x, first + v);
        }
    }
    p->cutoff = (unsigned char)p->filter.val;
    if (p->filter.step) walk(&p->filter);
}

static void advance(Player *p, unsigned int count)
{
    unsigned int stride;
    if (++p->frame < p->speed) return;
    p->frame = 0;
    if (++p->row < p->rows) return;
    p->row = 0;
    if (p->ended) return;
    if (p->pending != NO_REQUEST) {
        switch_song(p, p->pending, count);
        return;
    }
    stride = 2 * count;
    if (++p->pattern == p->count) {
        if (p->once) {
            p->ended = 1;
            if (count == 1) p->voice[0].gate = p->voice[0].gl = 0;
            return;
        }
        p->pattern = p->loop;
        p->entry = p->data + SONG_HEAD + stride * p->loop;
    } else p->entry += stride;
    pattern(p, count);
}

static void output(Player *p, Channel *next, unsigned int count, unsigned int gain)
{
    unsigned int scale = ((unsigned short)(p->gain * gain * 17) + 4) >> 3;
    unsigned int v;
    for (v = 0; v < count; ++v) {
        Voice *x = &p->voice[v];
        unsigned int freq, length, per, g, band, vol, family = x->form;
        next[v].volume = 0;
        if (!scale || !x->inst || !x->rms || family == SND_W_OFF) continue;
        freq = snd_pitch[x->pitch];
        length = freq >> 12;
        per = freq & 4095;
        if ((x->inst[10] & 7) > length) {
            unsigned int fixed = x->inst[10] & 7;
            per <<= fixed - length;
            length = fixed;
        }
        if (family == SND_W_PULSE) {
            unsigned int duty = x->duty;
            if (duty > 2048) duty = 4096 - duty;
            duty = (duty + 256) >> 9;
            if (!duty) duty = 1;
            family += duty - 1;
        }
        band = DRY_BAND;
        g = snd_dry[family];
        if (p->route == v + 1) {
            int diff = p->cutoff - snd_pcut[x->pitch] + SND_FILTER_ZERO + SND_PCUT_BIAS;
            unsigned int filter;
            if (diff < 0) diff = 0;
            if (diff >= SND_FILTER_SIZE) diff = SND_FILTER_SIZE - 1;
            filter = snd_filter[p->res * SND_FILTER_SIZE + diff];
            band = filter >> 8;
            g = (unsigned short)(g * (filter & 255)) >> 6;
        }
        vol = ((unsigned short)(x->rms * scale) + 128) >> 8;
        vol = (vol * g + 128) >> 8;
        if (!vol) vol = 1;
        if (vol > 64) vol = 64;
        next[v].volume = (unsigned short)vol;
        next[v].words = (unsigned short)((family == SND_W_NOISE ? 128U : 64U) >> length);
        next[v].period = (unsigned short)per;
        next[v].wave = snd_wave_at[(family * SND_BANDS + band) * SND_LENGTHS + length];
    }
}

/* Paula may finish the current two-byte word after clearing DMA. Wait two
 * old sample periods rounded up in whole lines, plus the partial first line.
 * Wait only while rearming a channel that was active in this same frame. */
static void wait_audio(unsigned int period)
{
    unsigned int lines = 2;
    while (period > 112) {
        period -= 112;
        ++lines;
    }
#ifdef SND_PC_TEST
    snd_wait(lines);
#else
    {
        unsigned int line = CUSTOM_WORD(REG_VHPOS) & 0xff00;
        do {
            unsigned int next;
            do next = CUSTOM_WORD(REG_VHPOS) & 0xff00; while (line == next);
            line = next;
        } while (--lines);
    }
#endif
}

static void paula(Channel *next, unsigned int retrigger)
{
    unsigned int v, stop = 0, start = 0, bit = 1, period = 0, reg = REG_AUD;
    for (v = 0; v < 4; ++v, bit <<= 1) {
        if (dma & bit) {
            if (!next[v].volume || next[v].words != channels[v].words || (retrigger & bit)) {
                stop |= bit;
                if (next[v].volume && channels[v].period > period) period = channels[v].period;
            }
        }
        if (next[v].volume && (!(dma & bit) || (stop & bit))) start |= bit;
    }
    if (stop) POKE(REG_DMA, stop);
    if (period) wait_audio(period);
    for (v = 0; v < 4; ++v, reg += 16) {
        Channel *have = &channels[v];
        Channel *want = &next[v];
        if (want->volume) {
            if (have->wave != want->wave) {
                unsigned long addr = WAVE_ADDR(want->wave);
                POKE(reg, addr >> 16);
                POKE(reg + 2, addr);
                have->wave = want->wave;
            }
            if (have->words != want->words) {
                POKE(reg + 4, want->words);
                have->words = want->words;
            }
            if (have->period != want->period) {
                POKE(reg + 6, want->period);
                have->period = want->period;
            }
        }
        if (have->volume != want->volume) {
            POKE(reg + 8, want->volume);
            have->volume = want->volume;
        }
    }
    if (start) POKE(REG_DMA, 0x8000 | start);
    dma = (unsigned char)((dma & ~stop) | start);
}

void snd_start(void)
{
    unsigned int v;
    snd_stop();
    for (v = 0; v < 4; ++v) {
        channels[v].wave = 65535;
        channels[v].words = channels[v].period = channels[v].volume = 0;
    }
    master = 8;
    POKE(REG_ADK, 0x00ff);
    POKE(REG_DMA, MASTER_DMA);
    running = 1;
}

void snd_stop(void)
{
    unsigned int v;
    running = dma = 0;
    POKE(REG_DMA, AUDIO_DMA);
    for (v = 0; v < 4; ++v) POKE(REG_AUD + 16 * v + 8, 0);
    tune.id = effect.id = SND_NO_TUNE;
    tune_request = effect_request = NO_REQUEST;
    tune.route = 0;
    for (v = 0; v < 3; ++v) {
        tune.voice[v].inst = 0;
        tune.voice[v].level = 0;
        tune.voice[v].phase = 2;
    }
}

void snd_tune(unsigned char id)
{
    if (id < SND_TUNE_COUNT || id == SND_NO_TUNE) tune_request = id;
}

void snd_effect(unsigned char id)
{
    if (id < SND_FX_COUNT) effect_request = id;
}

void snd_volume(unsigned char level)
{
    master = level > 8 ? 8 : level;
}

void snd_vblank(void)
{
    Channel next[4];
    unsigned int v, requested, volume, retrigger = 0;
    if (!running) return;
    requested = tune_request;
    tune_request = NO_REQUEST;
    if (requested == SND_NO_TUNE) {
        tune.id = SND_NO_TUNE;
        tune.route = 0;
        for (v = 0; v < 3; ++v) {
            tune.voice[v].inst = 0;
            tune.voice[v].level = 0;
            tune.voice[v].phase = 2;
        }
    } else if (requested != NO_REQUEST) {
        if (requested == tune.id) tune.pending = NO_REQUEST;
        else if (tune.id == SND_NO_TUNE || tune.ended) switch_song(&tune, requested, 3);
        else tune.pending = (unsigned char)requested;
    }
    requested = effect_request;
    effect_request = NO_REQUEST;
    if (requested != NO_REQUEST) {
        switch_song(&effect, requested + SND_TUNE_COUNT, 1);
        retrigger = 8;
    }
    for (v = 0; v < 4; ++v) next[v].volume = 0;
    volume = master;
    if (tune.id != SND_NO_TUNE) {
        voices(&tune, 3, 0);
        output(&tune, next, 3, volume);
        advance(&tune, 3);
    }
    if (effect.id != SND_NO_TUNE) {
        voices(&effect, 1, 3);
        output(&effect, next + 3, 1, volume);
        advance(&effect, 1);
        if (effect.ended && !effect.voice[0].level) effect.id = SND_NO_TUNE;
    }
    paula(next, retrigger);
}
