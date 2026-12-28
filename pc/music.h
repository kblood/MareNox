/* music.h: the recorded tunes for the PC programs with sound (Windows and Linux). The tunes are music/full/NAME.mp3 with the
 * loops of music/full/music.json (see music/full/README.md); they are decoded a piece at a time in a thread of their own.
 * snd.c keeps the notes of the .mus tunes for a tune with no file, and for DOS, C64 and Amiga (which never see this file).
 *   music_start(folder, rate)  the folder with music.json and the MP3s (ends in no slash), the device's rate; 0 when none
 *   music_tune(name)           snd.c's hook: 1 when the tune plays from its file (a cross-fade), 0 for the notes
 *   music_mix(out, mono, n, vol)   the sound callback: mono (the effects and notes) and the tunes, as stereo out */
#ifndef MUSIC_H
#define MUSIC_H

#include "pc.h"

int music_start(const char *folder, int rate);
void music_stop(void);
int music_known(const char *name);          /* a file for it that can be played: the index, the size, the first frame */
int music_tune(const char *name);
void music_request(const char *name);       /* 0 or "": silence; returns at once (the pump does the rest) */
void music_pump(void);                      /* opens, reads and closes the players; called by the music thread */
void music_mix(i16 *out, const i16 *mono, int n, int vol);

#endif
