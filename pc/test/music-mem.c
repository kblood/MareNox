/* with: music/mp3.c quiet */
/* The memory the recorded tunes take: the players' rings and state (static), and one decoder (dr_mp3, on the heap: two for a
 * tune that loops). Prints the numbers; fails only when the total is above 2 MB. Silent: no device. */
#include <stdio.h>
#include "../music.c"

int main(void)
{
    long slots = (long)(SLOTS * sizeof(Slot));
    long decoder = mp3_size();
    long total = slots + 2 * SLOTS * decoder;      /* two decoders a player, the most a player has open */
    printf("music-mem: one player %lu bytes (the ring of %d frames, the source buffer, the state)\n", (unsigned long)sizeof(Slot), RING);
    printf("music-mem: %d players %ld bytes; one MP3 decoder %ld bytes, two a player: %ld bytes\n", SLOTS, slots, decoder, 2 * SLOTS * decoder);
    printf("music-mem: total about %ld bytes (%ld KB)\n", total, total / 1024);
    printf("music-mem: index %lu bytes\n", (unsigned long)sizeof index_);
    printf(total <= 2L * 1024 * 1024 ? "music-mem: ok\n" : "music-mem: failed: more than 2 MB\n");
    return total <= 2L * 1024 * 1024 ? 0 : 1;
}
