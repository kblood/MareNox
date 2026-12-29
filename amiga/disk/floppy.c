/* Decoding raw MFM: see mfm.py for the layout of a sector. Each long is kept as its odd bits and its even bits; the
   odd bits sit at the even bit positions of the raw long (the clock bits at the odd ones), so a long is decoded by
   masking with 0x55555555 and shifting the odd part left. */
#include "floppy.h"

#define NOX_SYNC 0x4489
#define NOX_SECTOR_WORDS 540        /* the 270 longs after a sector's sync words */
#define MASK 0x55555555UL

static unsigned long word_at(const unsigned char *p)
{
    return ((unsigned long)p[0] << 8) | p[1];
}

#ifdef __m68k__                     /* the raw track lies at an even address and in the 68000's own byte order */
typedef unsigned long __attribute__((may_alias)) raw_long;
#define long_at(p) (*(const raw_long *)(const void *)(p))
#else
static unsigned long long_at(const unsigned char *p)
{
    return (word_at(p) << 16) | word_at(p + 2);
}
#endif

/* The long of a block: odd part at p, even part `n` longs later (n is the block's length). */
static unsigned long decode_long(const unsigned char *odd, const unsigned char *even)
{
    return ((long_at(odd) & MASK) << 1) | (long_at(even) & MASK);
}

/* The sector whose info long is at p: written to out and marked in got. Returns 1, or 0 when it is not a good sector of this
   track or is there already. */
static int decode_sector(const unsigned char *p, unsigned long track, unsigned char *out, unsigned char *got)
{
    unsigned long info = decode_long(p, p + 4), sector, sum = 0, i, a, b;
    unsigned long data[128];
    unsigned char *to;

    if (((info >> 16) & 0xFF) != track)
        return 0;
    sector = (info >> 8) & 0xFF;
    if (sector >= NOX_SECTORS || got[sector])
        return 0;
    /* the header checksum: the XOR of the raw longs of the info and the label (10 longs, both parts) */
    for (i = 0; i < 10; i++)
        sum ^= long_at(p + 4 * i);
    if (decode_long(p + 40, p + 44) != (sum & MASK))
        return 0;
    /* the data: 128 longs, odd part at p + 56, even part 512 bytes later; the checksum is the XOR of all 256 raw longs */
    sum = decode_long(p + 48, p + 52);
    p += 56;
    for (i = 0; i < 128; i++) {
        a = long_at(p);
        b = long_at(p + 512);
        sum ^= (a ^ b) & MASK;
        data[i] = ((a & MASK) << 1) | (b & MASK);
        p += 4;
    }
    if (sum)
        return 0;
    to = out + sector * 512;
    for (i = 0; i < 128; i++) {
        a = data[i];
        *to++ = (unsigned char)(a >> 24);
        *to++ = (unsigned char)(a >> 16);
        *to++ = (unsigned char)(a >> 8);
        *to++ = (unsigned char)a;
    }
    got[sector] = 1;
    return 1;
}

int nox_floppy_decode(const unsigned char *raw, unsigned long track, unsigned char *out, unsigned char *got)
{
    unsigned long w = 0;
    int s, count = 0;
    /* A sector begins after the last sync word of a run. The DMA starts at a sync word, so the first sector in the buffer has
       one of its two sync words left, or none: a track is then whole after one read, for the buffer is longer than a track
       by less than a sector. */
    while (w + NOX_SECTOR_WORDS <= NOX_RAW_BYTES / 2) {
        if ((w == 0 || word_at(raw + 2 * w - 2) == NOX_SYNC) && word_at(raw + 2 * w) != NOX_SYNC
                && decode_sector(raw + 2 * w, track, out, got))
            w += NOX_SECTOR_WORDS;
        else
            w++;
    }
    for (s = 0; s < NOX_SECTORS; s++)
        if (got[s])
            count++;
    return count;
}
