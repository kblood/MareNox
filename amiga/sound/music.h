/* PAL Paula player. See docs/AMIGA-SOUND.md for the bank and call sequence. */
#ifndef MARE_NOX_AMIGA_MUSIC_H
#define MARE_NOX_AMIGA_MUSIC_H

#include "sound_ids.h"

#define SND_NO_TUNE 255

/* Owns Paula channels 0-3. Call start and stop with the sound vblank disabled. */
void snd_start(void);
void snd_stop(void);

/* Request a tune for the next pattern boundary, or SND_NO_TUNE for next-frame
 * silence. A fresh request for the current tune cancels a pending change. */
void snd_tune(unsigned char id);

/* Request an effect for the next frame. The latest request wins. */
void snd_effect(unsigned char id);

/* Master volume for music and effects. Zero mutes playback. Start sets 8. */
void snd_volume(unsigned char level);

/* Call once per PAL vblank. Main-loop requests take effect here. */
void snd_vblank(void);

#endif
