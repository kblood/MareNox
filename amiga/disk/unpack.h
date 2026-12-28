/* The unpacker of the disk's files (lz.py packs them): the same stream as the packer's, read a byte at a time through a
   function, so the packed file never has to be in memory whole. */
#ifndef NOX_UNPACK_H
#define NOX_UNPACK_H

/* Gives the next byte of the packed stream, 0 to 255, or -1 when the stream is short. */
typedef int (*nox_getter)(void *from);

/* Writes size bytes to dst. Returns 0, or -1 when the stream is bad (a copy before the start) or ends too soon. */
int nox_unpack(nox_getter get, void *from, unsigned char *dst, unsigned long size);

#endif
