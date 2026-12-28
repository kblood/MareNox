/* The loader on the PC: the reader decodes track t from work/disk.mfm (make_floppy_test.py), as the Amiga's reader does
   from the drive. Argument 1 is the work folder. Checks: every file of sums.txt has its size, its sum and its bytes; a
   track that is damaged once is read again by the reader (its retry), a track that stays bad gives NO_DISK; a file that
   is not there gives NO_FILE; a memory too small gives NO_ROOM. Plain C89 apart from the PC's file functions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "../floppy.h"
#include "../loader.h"

static FILE *mfm;
static int flaky_track = -1;        /* the first read of this track is damaged */
static int dead_track = -1;         /* this track never reads */
static int flaked;
static int reads;

static int read_track(unsigned long track, unsigned char *out)
{
    unsigned char raw[NOX_RAW_BYTES], got[NOX_SECTORS];
    int try, s, good = 0;

    for (s = 0; s < NOX_SECTORS; s++)
        got[s] = 0;
    for (try = 0; try < 3 && good != 11; try++) {
        if ((long)track == dead_track)
            continue;
        fseek(mfm, (long)(track * NOX_RAW_BYTES), SEEK_SET);
        if (fread(raw, 1, NOX_RAW_BYTES, mfm) != NOX_RAW_BYTES)
            return -1;
        if ((long)track == flaky_track && !flaked) {
            raw[140] ^= 0x10;
            flaked = 1;
        }
        reads++;
        good = nox_floppy_decode(raw, track, out, got);
    }
    return good == 11 ? 0 : -1;
}

static unsigned long sum_of(const unsigned char *p, unsigned long n)
{
    unsigned long s = 0, i;
    for (i = 0; i < n; i++)
        s += p[i];
    return s & 0xFFFFFFFFUL;
}

static int failures = 0;

static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

int main(int argc, char **argv)
{
    char path[400], name[64], line[200];
    FILE *sums;
    unsigned long size, got, sum;
    unsigned char buf[40000], want[40000];
    int r, n = 0;

    if (argc != 2)
        return 2;
    sprintf(path, "%s/disk.mfm", argv[1]);
    mfm = fopen(path, "rb");
    sprintf(path, "%s/sums.txt", argv[1]);
    sums = fopen(path, "r");
    if (!mfm || !sums)
        return 2;
    nox_load_use(read_track);

    while (fgets(line, sizeof line, sums)) {
        unsigned long want_size, want_sum;
        FILE *f;
        if (sscanf(line, "%63s %lu %lu", name, &want_size, &want_sum) != 3)
            continue;
        n++;
        r = nox_file_size(name, &size);
        check(r == NOX_LOAD_OK && size == want_size, name);
        memset(buf, 0, sizeof buf);
        r = nox_file_load(name, buf, sizeof buf, &got);
        sum = sum_of(buf, got);
        sprintf(path, "%s/file-%s", argv[1], name);
        f = fopen(path, "rb");
        if (!f)
            return 2;
        fread(want, 1, want_size, f);
        fclose(f);
        check(r == NOX_LOAD_OK && got == want_size && sum == want_sum && memcmp(buf, want, want_size) == 0,
              "load: the size, the sum and the bytes equal the file");
    }
    check(n == 4, "four files in the directory");

    flaky_track = 1;
    flaked = 0;
    nox_load_use(read_track);                                 /* forget the cached track: track 1 is read again */
    r = nox_file_load("noise", buf, sizeof buf, &got);
    check(r == NOX_LOAD_OK && flaked && got == 9000, "a damaged track is read again by the reader");

    r = nox_file_load("nothing", buf, sizeof buf, &got);
    check(r == NOX_LOAD_NO_FILE, "a missing file gives NO_FILE");

    r = nox_file_load("pattern", buf, 100, &got);
    check(r == NOX_LOAD_NO_ROOM, "a memory too small gives NO_ROOM");

    dead_track = 0;
    nox_load_use(read_track);
    r = nox_file_size("text", &size);
    check(r == NOX_LOAD_NO_DISK, "track 0 never read gives NO_DISK");

    fclose(mfm);
    fclose(sums);
    printf(failures ? "loader: %d checks failed\n" : "loader: all checks pass (%d reads)\n", failures ? failures : reads);
    return failures ? 1 : 0;
}
