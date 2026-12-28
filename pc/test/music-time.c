/* with: music/mp3.c quiet */
/* The time decoding takes: the title (151 s) decoded straight through, and a seek into it. Prints the times and how many
 * times faster than the music it is. Fails only when decoding is not at least ten times faster than the music, since a
 * player needs that much to keep its ring full. Silent: no device. Run from the repository folder. */
#include <stdio.h>
#include <time.h>
#include "../music.c"

#define ANY 4096

int main(void)
{
    static short buf[ANY * 2];
    Mp3 *m = mp3_open("music/full/title.mp3");
    clock_t t0, t1, t2;
    long frames = 0, n;
    double secs, speed, seek_ms, took;
    if (!m) {
        printf("music-time: run from the repository folder\n");
        return 1;
    }
    t0 = clock();
    while ((n = mp3_read(m, buf, ANY)) > 0) frames += n;
    t1 = clock();
    mp3_close(m);
    m = mp3_open("music/full/title.mp3");
    if (!m) return 1;
    t2 = clock();
    if (!mp3_seek(m, 91L * 44100L)) {
        printf("music-time: FAIL the seek to 91 s\n");
        return 1;
    }
    seek_ms = 1000.0 * (double)(clock() - t2) / CLOCKS_PER_SEC;
    mp3_close(m);
    secs = (double)frames / 44100.0;
    if (secs < 1.0) return 1;
    took = 1000.0 * (double)(t1 - t0) / CLOCKS_PER_SEC;
    speed = secs * 1000.0 / (took > 0.0 ? took : 1.0);
    printf("music-time: title: %.1f s of music decoded in %.0f ms (%.0f times as fast as the music)\n", secs, took, speed);
    printf("music-time: seek to 91 s in the title took %.0f ms\n", seek_ms);
    if (speed < 10.0) {
        printf("music-time: failed: decoding is under ten times the speed of the music\n");
        return 1;
    }
    printf("music-time: ok\n");
    return 0;
}
