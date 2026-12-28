/* The Amiga's floppy reader (floppy_hw.c): the loader's reader for the drive in DF0. */
#ifndef NOX_FLOPPY_HW_H
#define NOX_FLOPPY_HW_H

/* Reads track t (cylinder t / 2, head t % 2) into out (NOX_TRACK_BYTES). Returns 0 when all eleven sectors are good. */
int nox_floppy_track(unsigned long track, unsigned char *out);

#endif
