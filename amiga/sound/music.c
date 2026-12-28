/* PAL Paula player. The score bank carries shared register-command phrases. */
#include "music.h"
#include "sound_data.h"

#define NO_REQUEST 254
#define REG_DMA 0x096
#define REG_ADK 0x09e
#define REG_AUD 0x0a0
#define REG_VHPOS 0x006
#define SONG_HEAD 6
#define AUDIO_DMA 15
#define MASTER_DMA 0x8200
#define CMD_WAVE 1
#define CMD_WORDS 2
#define CMD_PERIOD 4
#define CMD_VOLUME 8
#define CMD_NOTE 16

#ifdef SND_PC_TEST
extern void snd_poke(unsigned int reg, unsigned int val);
extern void snd_wait(unsigned int clocks);
extern void snd_note(unsigned int ch);
#define POKE(reg, val) snd_poke((reg), (unsigned short)(val))
#define NOTE(ch) snd_note(ch)
#define WAVE_ADDR(at) ((unsigned long)(at))
#else
#define CUSTOM_WORD(reg) (*(volatile unsigned short *)(0xdff000UL + (reg)))
#define POKE(reg, val) (CUSTOM_WORD(reg) = (unsigned short)(val))
#define NOTE(ch) ((void)(ch))
#define WAVE_ADDR(at) ((unsigned long)(snd_wave + (at)))
#endif

typedef struct {
    const unsigned char *blocks, *events;
    unsigned short wave, per, words;
    unsigned char score_volume, volume, hold;
} Channel;

typedef struct {
    const unsigned char *data, *next, *end, *loop, *once;
    unsigned short frames;
    unsigned char span, id, pending;
} Player;

static Player tune, effect;
static Channel channels[4];
static unsigned char running, dma, master_used;
static unsigned int start_mask, stop_mask, periods_changed, old_period;
#ifndef SND_PC_TEST
static unsigned short stopped_at;
#endif
static volatile unsigned char tune_request, effect_request, master;

static unsigned short rd16(const unsigned char *p)
{
    return (unsigned short)((p[0] << 8) | p[1]);
}

static void select_song(Player *p, unsigned int id)
{
    const unsigned char *data = snd_songs + snd_song_at[id];
    p->data = data;
    p->next = data + SONG_HEAD;
    p->end = data + rd16(data);
    p->loop = data + rd16(data + 2);
    p->once = rd16(data + 4) ? data + rd16(data + 4) : 0;
    p->frames = 0;
    p->id = (unsigned char)id;
    p->pending = NO_REQUEST;
}

static void halt(const Channel *ch, unsigned int bit)
{
    if (dma & bit) {
        POKE(REG_DMA, bit);
#ifndef SND_PC_TEST
        stopped_at = CUSTOM_WORD(REG_VHPOS);
#endif
        dma &= (unsigned char)~bit;
        stop_mask |= bit;
        if (ch->per > old_period) old_period = ch->per;
    }
}

static void volume(Channel *ch, unsigned int reg, unsigned int bit)
{
    unsigned int updated = ch->score_volume;
    if (master_used != 8) {
        updated = (unsigned short)(updated * master_used + 4) >> 3;
        if (!updated && master_used && ch->score_volume) updated = 1;
    }
    if (updated != ch->volume) {
        POKE(reg + 8, updated);
        ch->volume = (unsigned char)updated;
    }
    if (!updated) halt(ch, bit);
    else if (!(dma & bit)) start_mask |= bit;
}

static void changes(Channel *ch, unsigned int v, unsigned int reg, unsigned int bit,
                    unsigned int cmd, const unsigned char *data)
{
    unsigned int wave = ch->wave;
    if (cmd & CMD_WAVE) {
        wave = rd16(data);
        data += 2;
    }
    if (cmd & CMD_WORDS) {
        unsigned int next = 1U << *data++;
        if (next != ch->words) {
            halt(ch, bit);
            POKE(reg + 4, next);
            ch->words = (unsigned short)next;
        }
    }
    if (wave != ch->wave) {
        unsigned long addr = WAVE_ADDR(wave);
        POKE(reg, addr >> 16);
        POKE(reg + 2, addr);
        ch->wave = (unsigned short)wave;
    }
    if (cmd & CMD_PERIOD) {
        unsigned int next = rd16(data);
        if (next != ch->per) {
            if (stop_mask & bit) periods_changed |= bit;
            else POKE(reg + 6, next);
            ch->per = (unsigned short)next;
        }
        data += 2;
    }
    if (cmd & CMD_VOLUME) ch->score_volume = *data++;
    if (cmd & CMD_NOTE) NOTE(v);
    ch->events = data;
}

static void play(Player *p, unsigned int first, unsigned int count, unsigned int volume_change)
{
    unsigned int v, reg = REG_AUD + 16 * first, bit = 1U << first;
    Channel *ch = channels + first;
    unsigned int new_block;
    if (!p->frames) {
        const unsigned char *entry;
        if (p->pending != NO_REQUEST) select_song(p, p->pending);
        if (p->next == p->end) p->next = p->loop;
        entry = p->next;
        p->frames = rd16(entry);
        p->span = 0;
        for (v = 0; v < count; ++v) {
            entry += 2;
            ch[v].blocks = p->data + rd16(entry);
        }
        p->next = entry + 2;
    }
    --p->frames;
    new_block = !p->span;
    if (new_block) p->span = SND_BLOCK_FRAMES;
    --p->span;
    for (v = 0; v < count; ++v, ++ch, bit <<= 1, reg += 16) {
        unsigned int update = volume_change;
        if (new_block) {
            ch->events = snd_phrases + rd16(ch->blocks);
            ch->blocks += 2;
            ch->hold = 0;
        }
        if (ch->hold) --ch->hold;
        else {
            unsigned int cmd = *ch->events++;
            if (cmd <= 64) {
                ch->score_volume = (unsigned char)cmd;
                if (cmd && master_used == 8 && (dma & bit)) {
                    POKE(reg + 8, cmd);
                    ch->volume = (unsigned char)cmd;
                    update = 0;
                } else update = 1;
            } else if (cmd < 128) ch->hold = (unsigned char)(cmd - 65);
            else {
                changes(ch, first + v, reg, bit, cmd, ch->events);
                update |= cmd & (CMD_WORDS | CMD_VOLUME);
            }
        }
        if (update) volume(ch, reg, bit);
    }
}

/* A disabled channel may finish its current two-byte sample word. The
 * beam keeps time while the other voices' registers are being written. */
static void wait_audio(unsigned int period)
{
    unsigned int clocks = 2 * period + 8;
#ifdef SND_PC_TEST
    snd_wait(clocks);
#else
    unsigned int from = stopped_at;
    unsigned int now, lines;
    int elapsed;
    do {
        now = CUSTOM_WORD(REG_VHPOS);
        lines = ((now >> 8) - (from >> 8)) & 255;
        if (lines > 16) {
            /* At the field boundary the raster restarts at line zero. */
            from = now;
            elapsed = 0;
        } else {
            elapsed = (int)(lines * 226) + (int)(now & 255) - (int)(from & 255);
        }
    } while (elapsed < (int)clocks);
#endif
}

void snd_start(void)
{
    unsigned int v;
    snd_stop();
    for (v = 0; v < 4; ++v) {
        channels[v].wave = 65535;
        channels[v].words = channels[v].per = channels[v].volume = 0;
        channels[v].score_volume = 0;
    }
    master = master_used = 8;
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
    unsigned int requested, v, bit, reg;
    unsigned int gain, volume_change;
    if (!running) return;
    start_mask = stop_mask = periods_changed = old_period = 0;
    gain = master;
    volume_change = gain != master_used;
    master_used = (unsigned char)gain;
    requested = tune_request;
    tune_request = NO_REQUEST;
    if (requested == SND_NO_TUNE) {
        tune.id = SND_NO_TUNE;
        for (v = 0; v < 3; ++v) {
            channels[v].score_volume = 0;
            volume(&channels[v], REG_AUD + 16 * v, 1U << v);
        }
    } else if (requested != NO_REQUEST) {
        if (requested == tune.id) tune.pending = NO_REQUEST;
        else if (tune.id == SND_NO_TUNE || (tune.once &&
                 (tune.next > tune.once || (tune.next == tune.once && !tune.frames))))
            select_song(&tune, requested);
        else tune.pending = (unsigned char)requested;
    }
    if (tune.id != SND_NO_TUNE) play(&tune, 0, 3, volume_change);
    requested = effect_request;
    effect_request = NO_REQUEST;
    if (requested != NO_REQUEST) {
        halt(&channels[3], 8);
        select_song(&effect, requested + SND_TUNE_COUNT);
    }
    if (effect.id != SND_NO_TUNE) {
        play(&effect, 3, 1, volume_change);
        if (!effect.frames && effect.next == effect.end && !channels[3].score_volume) effect.id = SND_NO_TUNE;
    }
    if (start_mask & stop_mask) wait_audio(old_period);
    if (periods_changed) {
        for (v = 0, bit = 1, reg = REG_AUD; v < 4; ++v, bit <<= 1, reg += 16)
            if (periods_changed & bit) POKE(reg + 6, channels[v].per);
    }
    if (start_mask) {
        POKE(REG_DMA, 0x8000 | start_mask);
        dma |= (unsigned char)start_mask;
    }
}
