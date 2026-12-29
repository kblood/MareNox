/* Connect the game's scenes and last tick's events to Paula's sound player. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "../sound/music.h"
#include "sfx.h"

#define BATTLE_TICKS 120
#define ALARM_TICKS 70
#define DMA_READ (*(volatile nox_u16 *)0xDFF002UL)

static const char *const tunes[SND_TUNE_COUNT] = {
    "briefing", "defeat", "mandate-battle", "mandate-calm", "mandate-victory",
    "quorum-battle", "quorum-calm", "quorum-victory", "remnant-battle", "remnant-calm",
    "remnant-victory", "title"
};
static const unsigned char calm[] = {SND_TUNE_QUORUM_CALM, SND_TUNE_MANDATE_CALM, SND_TUNE_REMNANT_CALM};
static const unsigned char battle[] = {SND_TUNE_QUORUM_BATTLE, SND_TUNE_MANDATE_BATTLE, SND_TUNE_REMNANT_BATTLE};
static const unsigned char shots[NOX_NUNITS] = {
    SND_FX_HIT, SND_FX_SHOT_SPARK, SND_FX_SHOT_STILT, SND_FX_SHOT_LANCE, SND_FX_HIT, SND_FX_HIT,
    SND_FX_HIT, SND_FX_SHOT_TROOPER, SND_FX_SHOT_BULWARK, SND_FX_SHOT_PETREL, SND_FX_HIT,
    SND_FX_SHOT_HOPPER, SND_FX_HIT, SND_FX_SHOT_RIDER, SND_FX_SHOT_OX, SND_FX_SHOT_THROWER,
    SND_FX_HIT, SND_FX_HIT
};
static int level = 5, battle_left, alarm_left;
static nox_u8 last_front;
static nox_u16 last_sand;

void sfx_enable_irq(void);

void sfx_vblank(void)
{
    snd_vblank();
    told[TELL_SOUND_FIELDS]++;
    told[TELL_SOUND_DMA] |= DMA_READ & 15;
}

void sfx_start(void)
{
    snd_start();
    sfx_set_volume(level);
    sfx_enable_irq();
}

int sfx_volume(void)
{
    return level;
}

void sfx_set_volume(int volume)
{
    level = volume < 0 ? 0 : volume > 8 ? 8 : volume;
    snd_volume((unsigned char)level);
    told[TELL_SOUND_LEVEL] = (nox_u16)level;
}

static void tune(int id)
{
    snd_tune((unsigned char)id);
    told[TELL_SOUND_TUNE] = (nox_u16)id;
}

void sfx_tune(const char *name)
{
    int i;
    for (i = 0; name && i < SND_TUNE_COUNT; i++) {
        const char *a = name, *b = tunes[i];
        while (*a && *a == *b) {
            a++;
            b++;
        }
        if (*a == *b) {
            tune(i);
            return;
        }
    }
    tune(SND_NO_TUNE);
}

static void effect(int id)
{
    snd_effect((unsigned char)id);
    told[TELL_SOUND_EFFECT] = (nox_u16)(id + 1);
}

void sfx_scene(int cue)
{
    static const unsigned char cues[] = {SND_FX_CHOSEN, SND_FX_UNIT_READY, SND_FX_NIGHT_BEGINS,
                                        SND_FX_BOOM_SMALL, SND_FX_BIG_HAMMER, SND_FX_BIG_GLASS};
    if (cue >= 0 && cue < (int)sizeof cues)
        effect(cues[cue]);
}

static int own(int id)
{
    if (id & NOX_BLD)
        return (id & 0x7f) < NOX_BPS;
    return id < NOX_UPS;
}

static int seen(int x, int y)
{
    return s_fog[0][NOX_CELL(x, y)] >= 2;
}

void sfx_war_start(void)
{
    battle_left = alarm_left = 0;
    last_front = g_front;
    last_sand = g_sand[0];
    tune(calm[g_side[0]]);
}

int sfx_battle_left(void)
{
    return battle_left;
}

void sfx_restore_battle(int ticks)
{
    battle_left = ticks;
    if (battle_left)
        tune(battle[g_side[0]]);
}

void sfx_tick(void)
{
    int i, a, b, c, id = -1, priority = 0, fighting = 0;

    for (i = 0; i < g_nev; i++) {
        int next = -1, rank = 0;
        a = g_ev[i][1];
        b = g_ev[i][2];
        c = g_ev[i][3];
        switch (g_ev[i][0]) {
        case NOX_EV_SHOT:
            if (own(a) || own(b))
                fighting = 1;
            if (!(a & NOX_BLD) && a < NOX_UNITS && u_kind[a] < NOX_NUNITS && seen(u_x[a], u_y[a]))
                next = shots[u_kind[a]];
            a &= 0x7f;
            if ((g_ev[i][1] & NOX_BLD) && a < NOX_BLDS && b_kind[a] != NOX_NONE && seen(b_x[a], b_y[a]))
                next = SND_FX_TURRET;
            rank = 1;
            if (own(b) && (b & NOX_BLD) && !alarm_left) {
                alarm_left = ALARM_TICKS;
                next = SND_FX_ALARM;
                rank = 4;
            }
            break;
        case NOX_EV_DIE:
            if (seen(b, c)) next = (a & NOX_BLD) ? SND_FX_BOOM_BIG : SND_FX_BOOM_SMALL;
            rank = 3;
            break;
        case NOX_EV_BLD:
            if (a < NOX_BPS && b_kind[a] != NOX_NONE)
                next = b_left[a] ? SND_FX_BUILT_PLACED : SND_FX_BUILT_DONE;
            rank = 2;
            break;
        case NOX_EV_BORN:
            if (a < NOX_UPS) next = SND_FX_UNIT_READY;
            rank = 2;
            break;
        case NOX_EV_BLOW:
            if (seen(b, c))
                next = (m_ground[NOX_TILE(b, c)] & 7) == NOX_G_BOULDER ? SND_FX_HIT : SND_FX_CHIP;
            rank = 1;
            break;
        case NOX_EV_MINE:
            if (seen(b, c)) next = SND_FX_BOOM_SMALL;
            rank = 3;
            break;
        case NOX_EV_BIG:
            if (seen(b, c))
                next = a == NOX_B_GLASS ? SND_FX_BIG_GLASS : a == NOX_B_DRIVER ? SND_FX_BIG_DRIVER : SND_FX_BIG_HAMMER;
            rank = 4;
            break;
        }
        if (next >= 0 && rank >= priority) {
            id = next;
            priority = rank;
        }
    }
    if (id < 0 && g_sand[0] > last_sand) id = SND_FX_SAND_HOME;
    if (id < 0 && !last_front && g_front) id = SND_FX_NIGHT_BEGINS;
    if (id >= 0) effect(id);
    last_front = g_front;
    last_sand = g_sand[0];
    if (alarm_left) alarm_left--;
    if (fighting) {
        if (!battle_left) tune(battle[g_side[0]]);
        battle_left = BATTLE_TICKS;
    } else if (battle_left && !--battle_left) {
        tune(calm[g_side[0]]);
    }
}
