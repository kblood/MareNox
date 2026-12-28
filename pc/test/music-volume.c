/* with: music/mp3.c quiet */
/* Volume and music off for the recorded tunes: volume 0 gives no tune at all (the effects and notes pass as they are), the
 * volume scales the tune, and a tune that is asked for while the volume is 0 is still read and plays when it is turned up.
 * Silent: no device. Run from the repository folder. */
#include <stdio.h>
#include <string.h>
#include "../music.c"

#define BLOCK 441                       /* 10 ms at 44.1 kHz, in stereo frames */

static i16 zeros[BLOCK * 2];           /* zero for the mono input (BLOCK) and for the stereo compare (BLOCK * 2) */
static i16 fx[BLOCK];
static i16 out[BLOCK * 2];

static int peak_of(const i16 *v, int n)
{
    int i, m = 0;
    for (i = 0; i < n; i++) {
        int a = v[i] < 0 ? -v[i] : v[i];
        if (a > m) m = a;
    }
    return m;
}

/* the sum of the samples of out that differ from fx (the tune's share), as a rough level */
static long tune_level(const i16 *v, const i16 *base, int n)
{
    int i;
    long s = 0;
    for (i = 0; i < n; i++) {
        long d = (long)v[i] - base[i];
        s += d < 0 ? -d : d;
    }
    return s;
}

int main(void)
{
    int ok = 1, b, i, mono_ok = 1;
    long lvl_off = 0, lvl_low = 0, lvl_high = 0;
    static i16 low_fx[BLOCK];

    for (i = 0; i < BLOCK; i++) zeros[i] = 0, fx[i] = 1000, low_fx[i] = 0;
    if (!music_start("music/full", 44100)) {
        printf("music-volume: music_start failed (run from the repository folder)\n");
        return 1;
    }
    music_tune("quorum-calm");

    /* the effects alone pass through when the volume is 0: out is the mono value on both channels */
    music_mix(out, fx, BLOCK, 0);
    for (i = 0; i < BLOCK; i++)
        if (out[2 * i] != 1000 || out[2 * i + 1] != 1000) mono_ok = 0;
    if (!mono_ok) ok = 0, printf("music-volume: FAIL with volume 0 the effects do not pass as they are\n");

    /* the tune plays while the volume is 0 (it is read, and kept in step), and is silent in the output */
    for (b = 0; b < 100; b++) {
        music_pump();
        music_mix(out, zeros, BLOCK, 0);
        if (peak_of(out, BLOCK * 2) != 0) {
            ok = 0, printf("music-volume: FAIL a tune is heard with the volume at 0 (block %d)\n", b);
            break;
        }
    }
    if (!slot[0].open) ok = 0, printf("music-volume: FAIL the tune is not being read while the volume is 0\n");

    /* 100 blocks at volume 2, then 100 at volume 8: the tune's share is about four times as large (the tune is the same
     * music, the blocks are the next ones in it; the ratio, not the level, is what is checked) */
    for (b = 0; b < 100; b++) {
        music_pump();
        music_mix(out, zeros, BLOCK, 2);
        lvl_low += tune_level(out, zeros, BLOCK * 2);
    }
    for (b = 0; b < 100; b++) {
        music_pump();
        music_mix(out, zeros, BLOCK, 8);
        lvl_high += tune_level(out, zeros, BLOCK * 2);
    }
    if (lvl_low == 0 || lvl_high <= 2 * lvl_low) ok = 0, printf("music-volume: FAIL volume 8 is not louder than volume 2 (%ld against %ld)\n", lvl_high, lvl_low);
    music_mix(out, fx, BLOCK, 0);
    lvl_off = 0;
    for (i = 0; i < BLOCK; i++)
        if (out[2 * i] != fx[i] || out[2 * i + 1] != fx[i]) lvl_off++;
    if (lvl_off != 0) ok = 0, printf("music-volume: FAIL volume 0 still changes the output (%ld frames)\n", lvl_off);

    printf("music-volume: level at volume 2: %ld, at volume 8: %ld\n", lvl_low, lvl_high);
    printf(ok ? "music-volume: ok\n" : "music-volume: failed\n");
    music_stop();
    return ok ? 0 : 1;
}
