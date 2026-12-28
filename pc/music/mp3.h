/* mp3.h: the MP3 decoder that music.c uses, a plain C interface. The decoder itself is dr_mp3 (dr_mp3.h, public domain or
 * MIT-0), which is not C89: mp3.c is its own translation unit, built with its own flags (build.py), and nothing else sees it. */
#ifndef MP3_H
#define MP3_H

typedef struct Mp3 Mp3;

Mp3 *mp3_open(const char *path);            /* 0 when the file cannot be read as an MP3 */
void mp3_close(Mp3 *m);
long mp3_rate(const Mp3 *m);                /* the sample rate of the file */
int mp3_channels(const Mp3 *m);             /* 1 or 2 */
long mp3_read(Mp3 *m, short *out, long frames);   /* interleaved 16 bit frames; 0 at the end */
int mp3_seek(Mp3 *m, long frame);          /* 0 when it failed */
long mp3_size(void);                        /* the bytes of one decoder (the tests count the memory with it) */

#endif
