/* The track decoder on the PC: argument 1 is a raw MFM file (mfm.py), argument 2 the ADF it was made from. Every track must
   decode whole (11 sectors), and its bytes equal the ADF's. Also checks that a damaged sector is not written and is counted
   as not good. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../floppy.h"

#define TURN 6334UL

/* A read as the drive's DMA makes it: from a sector's sync word on, round a real track (11 sectors of 544 words one after the
   other, then a gap, 6334 words in all; mfm.py spreads the sectors out over the buffer instead), until the buffer is
   full. skip is how many of the two sync words went by before the first word was stored. One read must give all sectors. */
static int round_reads(const unsigned char *spread, const unsigned char *want)
{
    static unsigned char track_raw[2 * TURN];
    static unsigned char raw[NOX_RAW_BYTES], out[NOX_TRACK_BYTES];
    unsigned char got[NOX_SECTORS];
    unsigned long w, k;
    int skip, bad = 0, reads = 0;
    memset(track_raw, 0xAA, sizeof track_raw);
    for (k = 0; k < 11; k++)
        memcpy(track_raw + 2 * (544 * k + 2), spread + 2 * (581 * k + 39), 2 * 542);
    for (w = 0; w + 1 < TURN; w++) {
        if (track_raw[2 * w] != 0x44 || track_raw[2 * w + 1] != 0x89 || track_raw[2 * w + 2] != 0x44 || track_raw[2 * w + 3] != 0x89)
            continue;
        for (skip = 0; skip < 3; skip++) {
            for (k = 0; k < NOX_RAW_BYTES / 2; k++) {
                raw[2 * k] = track_raw[2 * ((w + skip + k) % TURN)];
                raw[2 * k + 1] = track_raw[2 * ((w + skip + k) % TURN) + 1];
            }
            memset(got, 0, sizeof got);
            memset(out, 0xEE, sizeof out);
            reads++;
            if (nox_floppy_decode(raw, 0, out, got) != 11 || memcmp(out, want, sizeof out) != 0)
                bad++;
        }
    }
    printf("reads that start at a sync word: %d, %d not whole\n", reads, bad);
    return bad || reads != 33;
}

int main(int argc, char **argv)
{
    FILE *mfm, *adf;
    unsigned char raw[NOX_RAW_BYTES], out[NOX_TRACK_BYTES], want[NOX_TRACK_BYTES], got[NOX_SECTORS];
    unsigned long t;
    int good, bad_tracks = 0;

    if (argc != 3)
        return 2;
    mfm = fopen(argv[1], "rb");
    adf = fopen(argv[2], "rb");
    if (!mfm || !adf)
        return 2;
    for (t = 0; t < 160; t++) {
        if (fread(raw, 1, NOX_RAW_BYTES, mfm) != NOX_RAW_BYTES || fread(want, 1, NOX_TRACK_BYTES, adf) != NOX_TRACK_BYTES)
            return 2;
        memset(out, 0xEE, sizeof out);
        memset(got, 0, sizeof got);
        good = nox_floppy_decode(raw, t, out, got);
        if (good != 11 || memcmp(out, want, NOX_TRACK_BYTES) != 0) {
            printf("track %lu: %d sectors good%s\n", t, good, memcmp(out, want, NOX_TRACK_BYTES) ? ", the bytes differ" : "");
            bad_tracks++;
        }
    }
    if (fseek(mfm, 0L, SEEK_SET) == 0 && fseek(adf, 0L, SEEK_SET) == 0 && fread(raw, 1, NOX_RAW_BYTES, mfm) == NOX_RAW_BYTES
            && fread(want, 1, NOX_TRACK_BYTES, adf) == NOX_TRACK_BYTES)
        bad_tracks += round_reads(raw, want);
    /* a damaged data bit in sector 0 of track 0 (the first sync is at byte 78, its data's odd part at byte 138): that sector
       is not good, the other ten are, and its bytes are not written */
    if (fseek(mfm, 0L, SEEK_SET) == 0 && fread(raw, 1, NOX_RAW_BYTES, mfm) == NOX_RAW_BYTES) {
        raw[140] ^= 0x10;
        memset(out, 0xEE, sizeof out);
        memset(got, 0, sizeof got);
        good = nox_floppy_decode(raw, 0, out, got);
        printf("damaged data: %d sectors good (10 expected)\n", good);
        if (good != 10 || out[0] != 0xEE)
            bad_tracks++;
        /* the same table with the undamaged track: the sector that was missing is added, the others are kept */
        if (fseek(mfm, 0L, SEEK_SET) == 0 && fread(raw, 1, NOX_RAW_BYTES, mfm) == NOX_RAW_BYTES) {
            good = nox_floppy_decode(raw, 0, out, got);
            printf("second read: %d sectors good (11 expected)\n", good);
            if (good != 11)
                bad_tracks++;
        }
    }
    printf(bad_tracks ? "floppy: %d tracks differ\n" : "floppy: all 160 tracks decode, equal to the ADF\n", bad_tracks);
    return bad_tracks ? 1 : 0;
}
