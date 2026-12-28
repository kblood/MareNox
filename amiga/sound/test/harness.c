/* The PC test of amiga/sound/music.c: plays one tune or one effect for a number of frames and prints every write to a
 * register (the stand-in of snd_poke) and the frame it was made in. paula.py reads this and plays the four voices.
 *
 *   harness t <tune> <frames>      the tune SND_TUNE_* (0-11)
 *   harness f <effect> <frames>    the effect SND_FX_* (0-27)
 *
 * Output: "f k" before the vertical blank of frame k, then "w offset value" for each register write of that frame.
 * Writes before "f 0" (the start and the first tune) belong to frame 0. Nothing is played: it writes text only. */
#include <stdio.h>
#include <stdlib.h>
#include "music.h"

void snd_poke(unsigned int off, unsigned int val)
{
    printf("w %u %u\n", off, val);
}

int main(int argc, char **argv)
{
    int id, frames, i;
    if (argc != 4 || (argv[1][0] != 't' && argv[1][0] != 'f')) {
        fprintf(stderr, "usage: harness t|f <id> <frames>\n");
        return 2;
    }
    id = atoi(argv[2]);
    frames = atoi(argv[3]);
    snd_start();
    if (argv[1][0] == 't') snd_tune((unsigned char)id);
    else snd_effect((unsigned char)id);
    for (i = 0; i < frames; i++) {
        printf("f %d\n", i);
        snd_vblank();
    }
    return 0;
}
