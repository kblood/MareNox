/* Decoding a track of raw MFM (mfm.py writes it, the drive's DMA reads it). Plain C89, the same code on the PC and the 68000. */
#ifndef NOX_FLOPPY_H
#define NOX_FLOPPY_H

#define NOX_TRACK_BYTES 5632        /* the data of a track: 11 sectors of 512 bytes */
#define NOX_RAW_BYTES 12800         /* the raw track: 6400 words, big endian */

#define NOX_SECTORS 11              /* sectors a track has */
#define NOX_WRITE_WORDS 6250        /* one revolution at 300 RPM and 2 us per bit */
#define NOX_WRITE_SPLIT 2900        /* second write origin, in the gap before sector 5 */

/* Decodes the sectors of track `track` from raw (NOX_RAW_BYTES) into out (NOX_TRACK_BYTES). Every sector must carry this
   track's number and pass its header and data checksums. got (NOX_SECTORS bytes, zeroed by the caller before the first
   read of a track) says which sectors are in out already: a sector marked there is skipped, a good one is written and
   marked. So a track can be built from several reads: one read of a track often misses a sector that is cut at the edge
   of the buffer. Returns the number of sectors marked in got (11 when the track is whole). */
int nox_floppy_decode(const unsigned char *raw, unsigned long track, unsigned char *out, unsigned char *got);

/* Encodes a full DD track in words, ready for DMA. The second origin puts sectors 5..10 before 0..4. */
void nox_floppy_encode(unsigned short *raw, unsigned long track, const unsigned char *data, int second);

#endif
