/* The saved progress (save.h). A copy is one sector:
     bytes 0-3      'MNSV'
     bytes 4-7      the counter, big endian (1 or more; each write adds one)
     bytes 8-25     won[3][6], one byte each (0 or 1)
     byte 26        the language (0 or 1)
     byte 27        the sound level (0 to 8)
     bytes 28-507   zero
     bytes 508-511  the checksum of bytes 0-507, big endian
   The checksum is a rotate-and-xor over the bytes: a cut write changes it. */
#include "save.h"

#define MAGIC0 'M'
#define MAGIC1 'N'
#define MAGIC2 'S'
#define MAGIC3 'V'
#define AT_COUNTER 4
#define AT_WON 8
#define AT_LANG 26
#define AT_SOUND 27
#define AT_CHECK 508
#define SOUND_MAX 8

static unsigned long check_of(const unsigned char *s)
{
    unsigned long c = 0;
    int i;
    for (i = 0; i < AT_CHECK; i++)
        c = ((((c << 1) | (c >> 31)) & 0xFFFFFFFFUL) ^ s[i]);
    return c;
}

/* A record copied field by field: the 68000 has no C library in the game, so no struct assignment or memcpy. */
static void copy_record(SaveData *to, const SaveData *from)
{
    int i, j;
    for (i = 0; i < SAVE_SIDES; i++)
        for (j = 0; j < SAVE_MISSIONS; j++)
            to->won[i][j] = from->won[i][j];
    to->lang = from->lang;
    to->sound = from->sound;
}

static unsigned long long_at(const unsigned char *s, int at)
{
    return ((unsigned long)s[at] << 24) | ((unsigned long)s[at + 1] << 16) | ((unsigned long)s[at + 2] << 8) | s[at + 3];
}

void save_pack(const SaveData *d, unsigned long counter, unsigned char *sector)
{
    unsigned long c;
    int i, k;
    for (i = 0; i < SAVE_SECTOR; i++)
        sector[i] = 0;
    sector[0] = MAGIC0;
    sector[1] = MAGIC1;
    sector[2] = MAGIC2;
    sector[3] = MAGIC3;
    for (i = 0; i < 4; i++)
        sector[AT_COUNTER + i] = (unsigned char)(counter >> (24 - 8 * i));
    k = 0;
    for (i = 0; i < SAVE_SIDES; i++) {
        int j;
        for (j = 0; j < SAVE_MISSIONS; j++)
            sector[AT_WON + k++] = d->won[i][j] ? 1 : 0;
    }
    sector[AT_LANG] = d->lang ? 1 : 0;
    sector[AT_SOUND] = d->sound > SOUND_MAX ? SOUND_MAX : d->sound;
    c = check_of(sector);
    for (i = 0; i < 4; i++)
        sector[AT_CHECK + i] = (unsigned char)(c >> (24 - 8 * i));
}

int save_unpack(const unsigned char *sector, SaveData *d, unsigned long *counter)
{
    unsigned long n;
    int i, j, k;
    SaveData got;
    if (sector[0] != MAGIC0 || sector[1] != MAGIC1 || sector[2] != MAGIC2 || sector[3] != MAGIC3)
        return 0;
    if (long_at(sector, AT_CHECK) != check_of(sector))
        return 0;
    n = long_at(sector, AT_COUNTER);
    if (n == 0)
        return 0;
    k = 0;
    for (i = 0; i < SAVE_SIDES; i++)
        for (j = 0; j < SAVE_MISSIONS; j++) {
            unsigned char v = sector[AT_WON + k++];
            if (v > 1)
                return 0;
            got.won[i][j] = v;
        }
    if (sector[AT_LANG] > 1 || sector[AT_SOUND] > SOUND_MAX)
        return 0;
    got.lang = sector[AT_LANG];
    got.sound = sector[AT_SOUND];
    copy_record(d, &got);
    *counter = n;
    return 1;
}

/* Compare serial numbers across a wrap. The two good copies are normally one write apart. */
static int newer_or_equal(unsigned long a, unsigned long b)
{
    return ((a - b) & 0xFFFFFFFFUL) < 0x80000000UL;
}

int save_pick(const unsigned char *a, const unsigned char *b, SaveData *d, unsigned long *counter, int *slot)
{
    SaveData da, db;
    unsigned long na = 0, nb = 0;
    int ok_a = save_unpack(a, &da, &na);
    int ok_b = save_unpack(b, &db, &nb);
    if (ok_a && (!ok_b || newer_or_equal(na, nb))) {
        copy_record(d, &da);
        *counter = na;
        *slot = 0;
        return 1;
    }
    if (ok_b) {
        copy_record(d, &db);
        *counter = nb;
        *slot = 1;
        return 1;
    }
    *slot = -1;
    return 0;
}

int save_plan(const unsigned char *a, const unsigned char *b, int read_a, int read_b, int force)
{
    SaveData d;
    unsigned long na = 0, nb = 0;
    int ok_a, ok_b;
    if (!force && (!read_a || !read_b))
        return -1;
    ok_a = read_a && save_unpack(a, &d, &na);
    ok_b = read_b && save_unpack(b, &d, &nb);
    if (!ok_a && !ok_b)
        return 0;
    if (!ok_a)
        return 0;
    if (!ok_b)
        return 1;
    return newer_or_equal(na, nb) ? 1 : 0;
}

int save_target(const unsigned char *a, const unsigned char *b)
{
    return save_plan(a, b, 1, 1, 1);
}
