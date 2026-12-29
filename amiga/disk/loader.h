/* The loader of the Mare Nox disk: the files of the disk by name, while the game runs without the operating system.
   Call nox_load_use once (with nox_floppy_track on the Amiga), then nox_file_size and nox_file_load. Plain C89.

   The directory is at byte 1024 of the disk (layout.py). A track is read once and kept (the last one); a file is read
   through that track, so a packed file is unpacked as it is read, with no copy of it in memory. */
#ifndef NOX_LOADER_H
#define NOX_LOADER_H

enum {
    NOX_LOAD_OK = 0,
    NOX_LOAD_NO_FILE = 1,       /* no file of that name on the disk */
    NOX_LOAD_NO_ROOM = 2,       /* the memory given is smaller than the file */
    NOX_LOAD_NO_DISK = 3,       /* no reader, or a track could not be read after its retries (no disk, a bad one) */
    NOX_LOAD_BAD_DISK = 4,      /* the disk has no directory */
    NOX_LOAD_BAD_PACKED = 5     /* the packed file is damaged */
};

/* Reads one track of data (NOX_TRACK_BYTES) into out. Returns 0 when it is good, -1 when it is not. */
typedef int (*nox_track_reader)(unsigned long track, unsigned char *out);

/* Sets the reader the loader uses for every track. */
void nox_load_use(nox_track_reader reader);

/* Borrow the track buffer until the next file operation. Invalidate its cached track. */
unsigned char *nox_load_scratch(void);

/* The size of a file in memory (its unpacked size) into *size. */
int nox_file_size(const char *name, unsigned long *size);

/* The file's bytes as they are on the disk (packed, or stored): into dest, which has room bytes. packed gets their number,
   unpacked the file's size and method the method (0 stored, 1 packed). For the tests of the unpacker. */
int nox_file_raw(const char *name, void *dest, unsigned long room, unsigned long *packed, unsigned long *unpacked,
                 unsigned long *method);

/* Loads a file into dest, which has room bytes. Its size goes to *size (when the result is NOX_LOAD_OK). */
int nox_file_load(const char *name, void *dest, unsigned long room, unsigned long *size);

#endif
