/* The files of the disk for the game, and the memory they are read into (disk.h). Plain C89. */
#include "../disk/floppy_hw.h"
#include "../disk/loader.h"
#include "../bench/tell.h"
#include "disk.h"

#ifndef DATA_BASE
#define DATA_BASE 0xC10000UL          /* the A500's slow memory above its Kickstart part; make.py passes each machine's place */
#endif
#ifndef DATA_ROOM
#define DATA_ROOM 0x3A000UL           /* the data: the words, the story, the missions, the pictures; make.py passes its size */
#endif

static nox_u8 *data_next;
static unsigned long data_left;
static int hold;                         /* 1 while a group of loads runs (dk_hold): the motor stays on between them */

void dk_start(void)
{
    nox_load_use(nox_floppy_track);
    nox_floppy_spinning();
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
    int r;
    told[TELL_BUSY] = 1;
    r = nox_file_size(name, size);
    told[TELL_BUSY] = 0;
    if (!hold)
        nox_floppy_idle();                  /* the directory was read: the motor goes off as after a load */
    return r;
}

/* A group of loads (1) keeps the motor on between its files; 0 ends it and turns the motor off. */
void dk_hold(int on)
{
    hold = on;
    if (!on)
        nox_floppy_idle();
}

int dk_load(const char *name, void *dest, unsigned long room, unsigned long *size)
{
    unsigned long got = 0;
    int r;
    told[TELL_BUSY] = 1;
    r = nox_file_load(name, dest, room, &got);
    told[TELL_BUSY] = 0;
    if (!hold)
        nox_floppy_idle();
    if (size)
        *size = got;
    return r;
}

const nox_u8 *dk_file(const char *name, unsigned long *size)
{
    unsigned long n = 0;
    nox_u8 *mem;
    if (dk_size(name, &n) != NOX_LOAD_OK)
        return 0;
    mem = (nox_u8 *)dk_alloc(n ? n : 1);
    if (!mem)
        return 0;
    if (dk_load(name, mem, n, size) != NOX_LOAD_OK)
        return 0;
    return mem;
}
