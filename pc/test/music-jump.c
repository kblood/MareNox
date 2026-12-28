/* with: music/mp3.c quiet */
/* The loop jump of a recorded tune (music/full/briefing.mp3: loop from 1.0 s, 32 s long, the jump at 33 s). Silent: no device.
 * Checks: the decoder's start delay is the same after a seek as straight through (seek to S gives the samples at S);
 * the samples right after the jump (the player's own output, its second decoder) are the samples at S; and the seam (S+L
 * against S) is close, as the tool measured it. Run from the repository folder (music/full beside it). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../music.c"

#define WIN 22050                       /* half a second at 44.1 kHz, in stereo frames */

static short straight_a[WIN * 2], straight_b[WIN * 2], seeked[WIN * 2], jumped[WIN * 2];

static long max_diff(const short *a, const short *b, long n)
{
    long i, m = 0;
    for (i = 0; i < n; i++) {
        long d = (long)a[i] - b[i];
        if (d < 0) d = -d;
        if (d > m) m = d;
    }
    return m;
}

static double mean_level(const short *a, long n)
{
    long i;
    double s = 0.0;
    for (i = 0; i < n; i++) s += (a[i] < 0 ? -(double)a[i] : (double)a[i]);
    return s / (double)n;
}

static double mean_diff(const short *a, const short *b, long n)
{
    long i;
    double s = 0.0;
    for (i = 0; i < n; i++) s += ((double)a[i] - b[i] < 0 ? b[i] - (double)a[i] : (double)a[i] - b[i]);
    return s / (double)n;
}

int main(void)
{
    const long S = 44100, L = 32 * 44100L;      /* briefing: start 1.0 s, loop 32 s */
    Mp3 *m;
    long t, n;
    short buf[4096 * 2];
    int ok = 1;
    int k;
    double seam, level;
    long diff_jump, diff_seek;

    /* 1. straight through: the frames at S and at S + L */
    m = mp3_open("music/full/briefing.mp3");
    if (!m) {
        printf("music-jump: cannot open music/full/briefing.mp3\n");
        return 1;
    }
    t = 0;
    while (t < S + L + WIN) {
        n = mp3_read(m, buf, 4096);
        if (n <= 0) break;
        for (k = 0; k < n; k++) {
            long q = t + k;
            if (q >= S && q < S + WIN) memcpy(straight_a + 2 * (q - S), buf + 2 * k, 4);
            if (q >= S + L && q < S + L + WIN) memcpy(straight_b + 2 * (q - S - L), buf + 2 * k, 4);
        }
        t += n;
    }
    mp3_close(m);
    if (t < S + L + WIN) {
        printf("music-jump: the file ends at %ld frames, too short for the jump\n", t);
        return 1;
    }

    /* 2. a decoder sought to S gives the same samples as straight through */
    m = mp3_open("music/full/briefing.mp3");
    if (!m || !mp3_seek(m, S) || mp3_read(m, seeked, WIN) != WIN) {
        printf("music-jump: seek to S failed\n");
        return 1;
    }
    mp3_close(m);
    diff_seek = max_diff(seeked, straight_a, WIN * 2);

    /* 3. the player itself: start, play through the first loop and the jump, and keep the output at the jump */
    if (!music_start("music/full", 44100)) {
        printf("music-jump: music_start failed\n");
        return 1;
    }
    {
        /* music.json says briefing: start 1.0, loop 32.0, seconds 33.5; the index must read those as frames */
        Entry *e = find("briefing");
        if (!e || e->start != S || e->loop != L || e->total != 1477350L || !e->valid) {
            printf("music-jump: FAIL briefing is not read from music.json as 1.0 s, 32 s, 33.5 s\n");
            return 1;
        }
    }
    if (!open_slot(&slot[0], "briefing")) {
        printf("music-jump: the player cannot open briefing\n");
        return 1;
    }
    {
        short o[2];
        long at = 0;
        long want_jump = S + L;
        for (t = 0; t < want_jump + WIN; t++) {
            if (!out_frame(&slot[0], o)) {
                printf("music-jump: the output ends at %ld\n", t);
                return 1;
            }
            if (t >= want_jump) {
                jumped[2 * (t - want_jump)] = o[0];
                jumped[2 * (t - want_jump) + 1] = o[1];
                at++;
            }
        }
        if (at != WIN) return 1;
    }
    close_slot(&slot[0]);
    diff_jump = max_diff(jumped, straight_a, WIN * 2);
    seam = mean_diff(straight_b, straight_a, WIN * 2);
    level = mean_level(straight_a, WIN * 2);

    printf("music-jump: seek to S against straight through: largest difference %ld\n", diff_seek);
    printf("music-jump: after the jump against S: largest difference %ld\n", diff_jump);
    printf("music-jump: the seam (S+L against S): mean difference %.1f, mean level %.1f\n", seam, level);

    if (diff_seek > 2) ok = 0, printf("music-jump: FAIL the seek starts at another sample than straight through\n");
    if (diff_jump > 2) ok = 0, printf("music-jump: FAIL the player's jump does not return to S\n");
    if (seam > level / 2) ok = 0, printf("music-jump: FAIL the seam is far apart\n");
    printf(ok ? "music-jump: ok\n" : "music-jump: failed\n");
    music_stop();
    return ok ? 0 : 1;
}
