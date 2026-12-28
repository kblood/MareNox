/* The unpacker on the PC: a packed file made by lz.py (argument 1: the packed file, argument 2: the unpacked file, argument 3:
   its size). Prints OK when the bytes equal the unpacked file. Plain C89. */
#include <stdio.h>
#include <stdlib.h>
#include "../unpack.h"

struct source { FILE *f; };

static int next_byte(void *from)
{
    int b = fgetc(((struct source *)from)->f);
    return b == EOF ? -1 : b;
}

int main(int argc, char **argv)
{
    struct source src;
    FILE *want;
    unsigned long size, i;
    unsigned char *out;
    int wb, bad = 0;

    if (argc != 4)
        return 2;
    size = strtoul(argv[3], NULL, 10);
    src.f = fopen(argv[1], "rb");
    want = fopen(argv[2], "rb");
    if (!src.f || !want)
        return 2;
    out = malloc(size ? size : 1);
    if (!out)
        return 2;
    if (nox_unpack(next_byte, &src, out, size) != 0) {
        printf("unpack: the stream is bad\n");
        free(out);
        fclose(src.f);
        fclose(want);
        return 1;
    }
    for (i = 0; i < size; i++) {
        wb = fgetc(want);
        if (wb != out[i]) {
            bad++;
            break;
        }
    }
    printf(bad ? "unpack: differs at %lu\n" : "unpack: OK, %lu bytes\n", i);
    free(out);
    fclose(src.f);
    fclose(want);
    return bad ? 1 : 0;
}
