/* The Amiga's floppy reader (floppy_hw.c): the loader's reader for the drive in DF0. */
#ifndef NOX_FLOPPY_HW_H
#define NOX_FLOPPY_HW_H

#define NOX_DIAG 24

#define NOX_LOOK 15

/* The first sector's parts as longs (floppy_hw.c: out[0] .. out[14]). */
void nox_floppy_look(unsigned long *out);

/* What the last read did (floppy_hw.c: D_READY .. D_PRA), for the tests. */
extern unsigned short nox_diag[NOX_DIAG];

/* Where the reader's time goes, in E-clock counts (tell_clock): the whole reader, then its parts; the reads and the tries. */
enum { NOX_T_READER, NOX_T_SPIN, NOX_T_SEEK, NOX_T_DMA, NOX_T_DECODE, NOX_T_READS, NOX_T_TRIES, NOX_T_COUNT };
extern unsigned long nox_time[NOX_T_COUNT];

/* 1 turns the motor off after each read (the policy before the motor was kept on; for the title test, titletest.c). */
extern int nox_motor_each_read;

/* Turns the drive's motor off (after a load: the reads leave it on, so that they do not each wait for a spin-up). */
void nox_floppy_idle(void);

/* Says that the drive's motor runs already (the boot block's reads by the ROM leave it on): the first read then waits for the
   drive to be ready, not half a second more. A read that comes too early fails its checksums and is tried again. */
void nox_floppy_spinning(void);

/* Called about each millisecond while the disk DMA reads a track, when it is not 0: a click in a load is then not lost. */
extern void (*nox_floppy_poll)(void);

/* Reads track t (cylinder t / 2, head t % 2) into out (NOX_TRACK_BYTES). Returns 0 when all eleven sectors are good. */
int nox_floppy_track(unsigned long track, unsigned char *out);

/* Read a save or marker track, re-establishing the head position if the disk changed. */
int nox_floppy_save_read(unsigned long track, unsigned char *out, unsigned char *got);

/* Write one revolution of the save track. The second origin reaches the second copy first. */
int nox_floppy_save_write(const unsigned char *data, int second);

/* After the marker track has identified the disk, these calls refuse a disk change.
   Reads retain the sectors that passed MFM checks, including on a damaged track. */
int nox_floppy_war_read(unsigned long track, unsigned char *out, unsigned char *got);
int nox_floppy_war_write(unsigned long track, const unsigned char *data);

#endif
