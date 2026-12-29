/* with: quiet */
/* A data file's checks (pak_load in pc/base.c, which pak_start uses for MARENOX.DAT): a whole file is taken; a missing file (1),
 * one that is not a data file (2), and a damaged one (3: cut in the directory, or an entry that runs past its end) are each
 * refused with their own code. The test writes its own small file, pc/built/pak-test.dat, and removes it again; no device.
 * Prints a line a check; exit 1 when a check fails. */
#include <stdio.h>
#include <string.h>
#include "pc.h"

#define PAK_FILE "pc/built/pak-test.dat"
static int bad;

static void put(const u8 *b, unsigned n)
{
    FILE *f = fopen(PAK_FILE, "wb");
    if (!f) {
        printf("FAIL cannot write %s (run from the repository folder, after python pc/build.py head)\n", PAK_FILE);
        bad++;
        return;
    }
    fwrite(b, 1, n, f);
    fclose(f);
}

static void expect(const char *what, int got, int want)
{
    printf("%s: %s (code %d, want %d)\n", got == want ? "ok  " : "FAIL", what, got, want);
    if (got != want) bad++;
}

int main(void)
{
    /* one entry, "ONE", 4 bytes at offset 32: 36 bytes in all */
    u8 whole[36];
    u32 size = 0;
    memset(whole, 0, sizeof whole);
    memcpy(whole, "NOXP", 4);
    whole[4] = 1;
    memcpy(whole + 8, "ONE", 3);
    whole[24] = 32;
    whole[28] = 4;
    memcpy(whole + 32, "ABCD", 4);

    put(whole, sizeof whole);
    expect("a whole file", pak_load(PAK_FILE), 0);
    if (pak("ONE", &size) == 0 || size != 4) {
        printf("FAIL the entry ONE is not found with size 4\n");
        bad++;
    }
    pak_end();

    put(whole, 30);
    expect("cut inside an entry", pak_load(PAK_FILE), 3);
    put(whole, 20);
    expect("cut inside the directory", pak_load(PAK_FILE), 3);
    put(whole, 4);
    expect("too short for a header", pak_load(PAK_FILE), 2);
    whole[0] = 'X';
    put(whole, sizeof whole);
    expect("no NOXP", pak_load(PAK_FILE), 2);
    remove(PAK_FILE);
    expect("missing", pak_load(PAK_FILE), 1);

    printf("pak checks: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
