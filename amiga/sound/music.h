/* Mare Nox sound on the Amiga: the tunes and the effects on Paula, four voices. C89, no library, 32-bit ints.
 * Three voices play a tune (channels 0 to 2), the fourth (channel 3) plays the effects. Data: amiga/sound/built,
 * made by amiga/sound/convert.py (run it first; the ids are in built/sound_ids.h). docs/AMIGA-SOUND.md has the rest. */
#ifndef MUSIC_H
#define MUSIC_H

#include "sound_ids.h"   /* SND_TUNE_* (0-11), SND_TUNE_COUNT, SND_FX_* (0-27), SND_FX_COUNT */

#define SND_NO_TUNE 255  /* snd_tune: the tunes stop */

/* Starts the sound: the DMA of channels 0 to 3 is on, all volumes are 0. Call once, with the machine at rest. */
void snd_start(void);

/* Stops it: all volumes 0, the DMA of the four channels off. */
void snd_stop(void);

/* Plays a tune (SND_TUNE_*) or, with SND_NO_TUNE, stops the tunes. The same tune again goes on. A new tune while one
 * plays starts at the end of the pattern that is playing (as the PC does); after a tune that has ended it starts at once. */
void snd_tune(unsigned char n);

/* Plays an effect (SND_FX_*) on channel 3; it replaces the one that plays. Out of range: nothing happens. */
void snd_effect(unsigned char n);

/* Calls for the next frame: call it 50 times a second, in the vertical blank (or once a frame of the game's loop). */
void snd_vblank(void);

#endif
