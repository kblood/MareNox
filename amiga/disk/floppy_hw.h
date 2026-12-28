/* The Amiga's floppy reader (floppy_hw.c): the loader's reader for the drive in DF0. */
#ifndef NOX_FLOPPY_HW_H
#define NOX_FLOPPY_HW_H

#define NOX_DIAG 24

#define NOX_LOOK 15

/* The first sector's parts as longs (floppy_hw.c: out[0] .. out[14]). */
void nox_floppy_look(unsigned long *out);

/* What the last read did (floppy_hw.c: D_READY .. D_PRA), for the tests. */
extern unsigned short nox_diag[NOX_DIAG];

/* Reads track t (cylinder t / 2, head t % 2) into out (NOX_TRACK_BYTES). Returns 0 when all eleven sectors are good. */
int nox_floppy_track(unsigned long track, unsigned char *out);

#endif
