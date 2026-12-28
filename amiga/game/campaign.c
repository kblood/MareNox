/* The campaign and the free war on the Amiga (campaign.h). The missions are the disk's blobs (amiga/disk/campaign_files.py):
   the rules run by core/mission.c, the map, and the words. Plain C89. */
#include "../../core/nox.h"
#include "../../core/mission.h"
#include "../bench/tell.h"
#include "campaign.h"
#include "disk.h"
#include "input.h"
#include "setup.h"
#include "war.h"

nox_u8 won[3][6];

static const nox_u8 *blobs[CAMP_MISSIONS];           /* kept once read */
static int tried[CAMP_MISSIONS];
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

const nox_u8 *camp_mission(int idx)
{
    static const char NAME[] = "mission-00";
    char name[12];
    unsigned long size;
    int i;

    if (idx < 0 || idx >= CAMP_MISSIONS)
        return 0;
    if (!tried[idx]) {               /* read once: a missing one is not looked for again */
        tried[idx] = 1;
        for (i = 0; i < 11; i++)
            name[i] = NAME[i];
        name[8] = (char)('0' + idx / 10);
        name[9] = (char)('0' + idx % 10);
        blobs[idx] = dk_file(name, &size);
    }
    return blobs[idx];
}

static unsigned long u16(const nox_u8 *p)
{
    return ((unsigned long)p[0] << 8) | p[1];
}

/* The blob after one text blob (u16 length, then the glyphs). */
static const nox_u8 *skip_text(const nox_u8 *p)
{
    return p + 2 + u16(p);
}

int camp_parts(const nox_u8 *blob, const nox_u8 **rules, const nox_u8 **map)
{
    unsigned long n;

    if (!blob)
        return 0;
    n = u16(blob);
    *rules = blob + 2;
    *map = blob + 2 + n;
    return 1;
}

static const nox_u8 *words_at(const nox_u8 *blob)
{
    const nox_u8 *rules, *map;

    camp_parts(blob, &rules, &map);
    return map + 256;
}

int camp_count(const nox_u8 *blob)
{
    if (!blob)
        return 0;
    return (int)u16(words_at(blob));
}

const nox_u8 *camp_text(const nox_u8 *blob, int i, int lang, int *n)
{
    const nox_u8 *p;
    int w;

    if (!blob || i < 0 || i > camp_count(blob))
        return 0;
    p = words_at(blob) + 2;
    for (w = 0; w < i; w++)
        p = skip_text(skip_text(p));     /* a word: its English, then its Danish */
    if (lang)
        p = skip_text(p);
    *n = (int)u16(p);
    return p + 2;
}

/* The war until it ends: the rules are ticked by war_frame; Esc leaves it. The result is the player's (slot 0). */
static int run_war(int state)
{
    war_begin(0);
    war_look_at_ours();
    for (;;) {
        int k;

        if (nox_winner() != NOX_NONE)
            break;
        war_frame();
        told[TELL_TICKS] = nox_ticks();
        told[TELL_SIDE] = g_side[0];
        told[TELL_STATE] = (nox_u16)state;
        if (!war_take_key(&k))
            k = -1;
        if (k == KEY_ESC)
            return CAMP_QUIT;
#ifdef CAMP_TEST
        if (k == KEY_HELP)               /* the test's win: the progress and the scenes after it */
            return CAMP_WON;
#endif
    }
    return nox_winner() == g_side[0] ? CAMP_WON : CAMP_LOST;
}

int camp_mission_war(const nox_u8 *blob, nox_u16 seed)
{
    const nox_u8 *rules, *map;

    if (!camp_parts(blob, &rules, &map))
        return CAMP_LOST;
    if (nox_mission(rules, map, seed))
        return CAMP_LOST;
    return run_war(ST_WAR);
}

int camp_free_war(int side, int foe, int map, int level, nox_u16 seed)
{
    nox_start(war_map(map), (nox_u8)side, (nox_u8)foe, (nox_u8)(seed % NOX_SUN_LOOP), seed);
    nox_put_bld(MAIN[side], 3, 3);
    nox_put_bld(MAIN[foe], 26, 27);
    nox_computer(1);
    nox_level(1, (nox_u8)level);
    return run_war(ST_FREEWAR);
}
