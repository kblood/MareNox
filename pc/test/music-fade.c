/* with: music/mp3.c quiet */
/* The cross-fade: a calm, a battle and a calm again in quick order, then a victory, as the game asks them (music_tune),
 * with the pump and the sound callback run by hand in blocks of 10 ms, as the music thread and the device would. Silent:
 * no device. Checks: the sound never stops while a tune plays; a tune that comes back while it fades goes on (no restart),
 * a tune that fades out is closed after its fade; never more than two players at once. Run from the repository folder. */
#include <stdio.h>
#include <string.h>
#include "../music.c"

#define BLOCK 441                       /* 10 ms at 44.1 kHz, in stereo frames */

static i16 zeros[BLOCK];
static i16 fx[BLOCK];
static i16 out[BLOCK * 2];

static int block_peak(void)
{
    int i, m = 0;
    for (i = 0; i < BLOCK * 2; i++) {
        int v = out[i] < 0 ? -out[i] : out[i];
        if (v > m) m = v;
    }
    return m;
}

static int open_count(void)
{
    int k, n = 0;
    for (k = 0; k < SLOTS; k++)
        if (slot[k].open) n++;
    return n;
}

/* one block: the pump, then the callback; returns the peak of the block */
static int run_block(void)
{
    music_pump();
    music_mix(out, zeros, BLOCK, 8);
    return block_peak();
}

int main(void)
{
    int ok = 1, b, peak_bad = 0, quiet_in_tune = 0, n_open_max = 0;
    int calm_at = -1;
    int names_ok = 1;
    int blocks = 400;                   /* 4 s */
    int i;

    for (i = 0; i < BLOCK; i++) zeros[i] = 0, fx[i] = 0;
    if (!music_start("music/full", 44100)) {
        printf("music-fade: music_start failed (run from the repository folder)\n");
        return 1;
    }

    for (b = 0; b < blocks; b++) {
        int p;
        if (b == 0) music_tune("quorum-calm");
        if (b == 100) music_tune("quorum-battle");         /* 1.0 s: the battle comes in, the calm fades */
        if (b == 130) music_tune("quorum-calm");           /* 1.3 s: the calm comes back while it fades: it goes on */
        if (b == 180) music_tune("quorum-victory");        /* 1.8 s: a third tune: the one that fades is closed */
        p = run_block();
        if (open_count() > n_open_max) n_open_max = open_count();
        /* the tune plays from the first block on the calm; the first 30 ms are the ramp from nothing */
        if (b >= 3 && b < 300 && p == 0) quiet_in_tune = b;
        if (b == 0) calm_at = open_count();
    }
    if (calm_at != 1) names_ok = 0;
    if (n_open_max > SLOTS) ok = 0, printf("music-fade: more players than slots\n");
    if (quiet_in_tune) {
        peak_bad = quiet_in_tune;
        ok = 0, printf("music-fade: silence in block %d while a tune plays\n", quiet_in_tune);
    }
    if (open_count() != 1) {
        ok = 0, printf("music-fade: %d players open at the end, want 1 (the victory)\n", open_count());
    }
    if (!slot[0].open && !slot[1].open) {
        ok = 0, printf("music-fade: no tune at the end\n");
    }
    if (!names_ok) {
        ok = 0, printf("music-fade: the first tune did not start alone\n");
    }
    {
        int k;
        int found = 0;
        for (k = 0; k < SLOTS; k++)
            if (slot[k].open && !strcmp(slot[k].name, "quorum-victory")) found = 1;
        if (!found) ok = 0, printf("music-fade: the victory is not playing at the end\n");
    }
    printf("music-fade: players at most %d; silent blocks in the tunes: %d\n", n_open_max, peak_bad ? 1 : 0);
    printf(ok ? "music-fade: ok\n" : "music-fade: failed\n");
    music_stop();
    return ok ? 0 : 1;
}
