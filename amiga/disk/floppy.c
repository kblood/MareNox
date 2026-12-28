/* Decoding raw MFM: see mfm.py for the layout of a sector. Each long is kept as its odd bits and its even bits; the
   odd bits sit at the even bit positions of the raw long (the clock bits at the odd ones), so a long is decoded by
   masking with 0x55555555 and shifting the odd part left. */
#include "floppy.h"

#define NOX_SECTORS 11
#define NOX_SYNC 0x4489
#define NOX_SECTOR_WORDS 542        /* sync and 270 longs */

static unsigned long word_at(const unsigned char *p)
{
    return ((unsigned long)p[0] << 8) | p[1];
}

static unsigned long long_at(const unsigned char *p)
{
    return (word_at(p) << 16) | word_at(p + 2);
}

/* The long of a block: odd part at p, even part `n` longs later (n is the block's length). */
static unsigned long decode_long(const unsigned char *odd, const unsigned char *even)
{
    return ((long_at(odd) & 0x55555555UL) << 1) | (long_at(even) & 0x55555555UL);
}

int nox_floppy_decode(const unsigned char *raw, unsigned long track, unsigned char *out)
{
    unsigned long w, info, sum, i, value, sector, good = 0;
    unsigned char got[NOX_SECTORS], data[512];
    const unsigned char *p;
    int s;

    for (s = 0; s < NOX_SECTORS; s++)
        got[s] = 0;
    for (w = 0; w + NOX_SECTOR_WORDS <= NOX_RAW_BYTES / 2; w++) {
        if (word_at(raw + 2 * w) != NOX_SYNC || word_at(raw + 2 * w + 2) != NOX_SYNC)
            continue;
        p = raw + 2 * w + 4;                               /* the info long, odd then even */
        info = decode_long(p, p + 4);
        if (((info >> 16) & 0xFF) != track)
            continue;
        sector = (info >> 8) & 0xFF;
        if (sector >= NOX_SECTORS || got[sector])
            continue;
        /* the header checksum: the XOR of the raw longs of the info and the label (10 longs, both parts) */
        sum = 0;
        for (i = 0; i < 10; i++)
            sum ^= long_at(p + 4 * i);
        if (decode_long(p + 40, p + 44) != (sum & 0x55555555UL))
            continue;
        /* the data: 128 longs, odd part at p + 56, even part 512 bytes later; the checksum is the XOR of all 256 raw longs */
        sum = 0;
        for (i = 0; i < 256; i++)
            sum ^= long_at(p + 56 + 4 * i);
        for (i = 0; i < 128; i++) {
            value = decode_long(p + 56 + 4 * i, p + 56 + 512 + 4 * i);
            data[4 * i] = (unsigned char)(value >> 24);
            data[4 * i + 1] = (unsigned char)(value >> 16);
            data[4 * i + 2] = (unsigned char)(value >> 8);
            data[4 * i + 3] = (unsigned char)value;
        }
        if (decode_long(p + 48, p + 52) != (sum & 0x55555555UL))
            continue;
        for (i = 0; i < 512; i++)
            out[sector * 512 + i] = data[i];
        got[sector] = 1;
        good++;
    }
    return (int)good;
}
