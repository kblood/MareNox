/* The files of the disk for the game, and the memory they are read into (disk.h). Plain C89. */
#include "../disk/floppy_hw.h"
#include "../disk/loader.h"
#include "../bench/tell.h"
#include "disk.h"

#define TELL_BUSY 62                 /* told word: 1 while a file is being read from the disk (the test waits for 0) */

#ifndef DATA_BASE
#define DATA_BASE 0xC10000UL          /* the A500's slow memory above its Kickstart part; make.py passes each machine's place */
#endif
#define DATA_ROOM 0x40000UL           /* 256 KB for the data: the words, the story, the missions, the pictures */

static nox_u8 *data_next;
static unsigned long data_left;

void dk_start(void)
{
    nox_load_use(nox_floppy_track);
    data_next = (nox_u8 *)DATA_BASE;
    data_left = DATA_ROOM;
}

void *dk_alloc(unsigned long n)
{
    nox_u8 *p;
    n = (n + 1) & ~1UL;               /* even, so that words stay on words */
    if (n > data_left)
        return 0;
    p = data_next;
    data_next += n;
    data_left -= n;
    return p;
}

int dk_size(const char *name, unsigned long *size)
{
    return nox_file_size(name, size);
}

int dk_load(const char *name, void *dest, unsigned long room, unsigned long *size)
{
    unsigned long got = 0;
    int r;
    told[TELL_BUSY] = 1;
    r = nox_file_load(name, dest, room, &got);
    told[TELL_BUSY] = 0;
    if (size)
        *size = got;
    return r;
}

const nox_u8 *dk_file(const char *name, unsigned long *size)
{
    unsigned long n = 0;
    nox_u8 *mem;
    if (nox_file_size(name, &n) != NOX_LOAD_OK)
        return 0;
    mem = (nox_u8 *)dk_alloc(n ? n : 1);
    if (!mem)
        return 0;
    if (dk_load(name, mem, n, size) != NOX_LOAD_OK)
        return 0;
    return mem;
}
