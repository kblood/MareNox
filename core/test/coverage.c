/* Prints where every saved item lies in memory; coverage.py matches the variables of the core files against these. */
#include <stddef.h>
#include <stdio.h>
#include "nox_int.h"

static void show(void *p, nox_u16 n, nox_u8 w)
{
    printf("ITEM %p %lu\n", p, (unsigned long)n * (unsigned long)w);   /* %p: the whole address, as a hex number */
}

int main(void)
{
    save_list(show);
    return 0;
}
