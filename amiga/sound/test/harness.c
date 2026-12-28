/* Host harness for the exact player C source. Prints a frame-stamped trace. */
#include <stdio.h>
#include <stdlib.h>
#include "music.h"

void snd_poke(unsigned int reg, unsigned int val)
{
    printf("w %u %u\n", reg, val);
}

void snd_wait(unsigned int clocks)
{
    printf("h %u\n", clocks);
}

void snd_note(unsigned int ch)
{
    printf("n %u\n", ch);
}

int main(int argc, char **argv)
{
    int frame, at = 2;
    if (argc < 2 || (argc - 2) % 3) return 2;
    snd_start();
    for (frame = 0; frame < atoi(argv[1]); ++frame) {
        printf("f %d\n", frame);
        while (at < argc && atoi(argv[at]) == frame) {
            unsigned char id = (unsigned char)atoi(argv[at + 2]);
            switch (argv[at + 1][0]) {
            case 't': snd_tune(id); break;
            case 'e': snd_effect(id); break;
            case 'v': snd_volume(id); break;
            case 's': snd_stop(); break;
            case 'b': snd_start(); break;
            default: return 2;
            }
            at += 3;
        }
        snd_vblank();
    }
    return at != argc;
}
