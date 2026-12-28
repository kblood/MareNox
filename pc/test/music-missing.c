/* with: music/mp3.c quiet */
/* A tune with no usable file falls back to the notes with no message: a missing file, an empty file, a file cut short, a
 * file that is not an MP3, and a folder that is not there. Silent: no device. The test writes its own small index and files
 * into test-results/pc (CI makes that folder; the files are removed again). Run from the repository folder. */
#include <stdio.h>
#include <string.h>
#include "../music.c"

#define DIR "test-results/pc"

static int write_file(const char *name, const char *data, long n)
{
    char path[200];
    FILE *f;
    strcpy(path, DIR "/");
    strcat(path, name);
    f = fopen(path, "wb");
    if (!f) return 0;
    if (n > 0) fwrite(data, 1, (size_t)n, f);
    fclose(f);
    return 1;
}

int main(void)
{
    static char mp3[600000];
    FILE *src;
    long n, half;
    int ok = 1, got;
    const char *index_text =
        "{\n"
        "  \"mt-empty\": { \"start\": 0.0, \"loop\": 0.0, \"seconds\": 8.4 },\n"
        "  \"mt-cut\": { \"start\": 1.0, \"loop\": 32.0, \"seconds\": 33.5 },\n"
        "  \"mt-junk\": { \"start\": 0.0, \"loop\": 0.0, \"seconds\": 8.4 },\n"
        "  \"mt-gone\": { \"start\": 0.0, \"loop\": 0.0, \"seconds\": 8.4 }\n"
        "}\n";

    src = fopen("music/full/briefing.mp3", "rb");
    if (!src) {
        printf("music-missing: run from the repository folder\n");
        return 1;
    }
    n = (long)fread(mp3, 1, sizeof mp3, src);
    fclose(src);
    half = n / 2;                       /* cut short: half of the file */

    memset(mp3 + 300000, 0x55, 200000);     /* a file of the right size that is no MP3 (no frame sync word) */
    if (!write_file("music.json", index_text, (long)strlen(index_text))
        || !write_file("mt-empty.mp3", "", 0)
        || !write_file("mt-cut.mp3", mp3, half)
        || !write_file("mt-junk.mp3", mp3 + 300000, 200000)) {
        printf("music-missing: cannot write the test files in %s\n", DIR);
        return 1;
    }

    if (!music_start(DIR, 44100)) {
        printf("music-missing: the test index did not load\n");
        remove(DIR "/music.json");
        return 1;
    }
    got = music_known("mt-gone");
    if (got) ok = 0, printf("music-missing: FAIL a missing file counts as a tune\n");
    got = music_known("mt-empty");
    if (got) ok = 0, printf("music-missing: FAIL an empty file counts as a tune\n");
    got = music_known("mt-cut");
    if (got) ok = 0, printf("music-missing: FAIL a file cut short counts as a tune\n");
    got = music_known("mt-junk");
    if (got) ok = 0, printf("music-missing: FAIL a file that is no MP3 counts as a tune\n");
    if (music_tune("mt-cut")) ok = 0, printf("music-missing: FAIL music_tune plays a cut file\n");
    if (music_tune("mt-gone")) ok = 0, printf("music-missing: FAIL music_tune plays a missing file\n");
    if (music_tune("not-in-the-index")) ok = 0, printf("music-missing: FAIL music_tune plays a name not in the index\n");
    music_pump();                       /* nothing to open: no players */
    music_stop();

    remove(DIR "/mt-empty.mp3");
    remove(DIR "/mt-cut.mp3");
    remove(DIR "/mt-junk.mp3");
    remove(DIR "/music.json");

    /* a folder that is not there, and the real tunes */
    if (music_start("no-such-folder-for-marenox", 44100)) ok = 0, printf("music-missing: FAIL an index in a missing folder loads\n");
    if (music_tune("briefing")) ok = 0, printf("music-missing: FAIL a tune plays with no index\n");
    if (!music_start("music/full", 44100)) {
        ok = 0, printf("music-missing: FAIL the real index does not load\n");
    } else {
        if (!music_known("briefing")) ok = 0, printf("music-missing: FAIL briefing has no usable file\n");
        if (!music_known("title")) ok = 0, printf("music-missing: FAIL title has no usable file\n");
        if (!music_known("defeat")) ok = 0, printf("music-missing: FAIL defeat has no usable file\n");
        if (!music_tune("title")) ok = 0, printf("music-missing: FAIL title does not play\n");
    }
    music_stop();
    printf(ok ? "music-missing: ok\n" : "music-missing: failed\n");
    return ok ? 0 : 1;
}
