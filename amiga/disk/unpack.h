/* The unpacker of the disk's files (lz.py packs them): the same stream as the packer's, read a byte at a time through a
   function, so the packed file never has to be in memory whole. */
#ifndef NOX_UNPACK_H
#define NOX_UNPACK_H

/* Gives the next byte of the packed stream, 0 to 255, or -1 when the stream is short. */
typedef int (*nox_getter)(void *from);

/* Writes size bytes to dst. Returns 0, or -1 when the stream is bad (a copy before the start) or ends too soon. */
int nox_unpack(nox_getter get, void *from, unsigned char *dst, unsigned long size);

/* The same stream from chunks: p and left are the bytes at hand (left 0: refill first). refill sets p and left to the next
   bytes and returns 0, or returns -1 when there are no more (and then the unpacker stops). The loader reads the packed file
   a track at a time this way. struct nox_src is the first member of the loader's source, so refill can get it back. */
struct nox_src {
    const unsigned char *p;
    unsigned long left;
    int (*refill)(struct nox_src *s);
};

/* The C version (unpack.c), the same results as nox_unpack. */
int nox_unpack_src(struct nox_src *s, unsigned char *dst, unsigned long size);

#if defined(__m68k__)
/* The 68000 version (unpack.s): the same results, for the same stream, with the same refusals. The loader uses it on the Amiga. */
#define NOX_UNPACK_ASM 1
int nox_unpack_src_asm(struct nox_src *s, unsigned char *dst, unsigned long size);
#endif

#endif
