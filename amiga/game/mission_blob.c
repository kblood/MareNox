/* The parts of a mission's blob on the Amiga (made by amiga/disk/campaign_files.py): its rules, its map and its words. Pure
   reading of the blob, with no disk, so the war (war.c) and the campaign both use it. Plain C89. */
#include "../../core/nox_types.h"
#include "campaign.h"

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
