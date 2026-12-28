/* Decoding a track of raw MFM (mfm.py writes it, the drive's DMA reads it). Plain C89, the same code on the PC and the 68000. */
#ifndef NOX_FLOPPY_H
#define NOX_FLOPPY_H

#define NOX_TRACK_BYTES 5632        /* the data of a track: 11 sectors of 512 bytes */
#define NOX_RAW_BYTES 12800         /* the raw track: 6400 words, big endian */

/* Decodes the sectors of track `track` from raw (NOX_RAW_BYTES). Every sector must carry this track's number and pass its
   header and data checksums. Writes the data to out (NOX_TRACK_BYTES). Returns the number of good sectors (11 when the
   track is whole); the sectors that are not good are left as they were. */
int nox_floppy_decode(const unsigned char *raw, unsigned long track, unsigned char *out);

#endif
