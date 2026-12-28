/* The places where the game calls the sound (amiga/sound/music.h): the tunes as docs/MUSIC.md names them, and the effects as
   the PC's snd calls have them. The sound is not joined yet: these calls do nothing (sfx.c). */
#ifndef AMIGA_GAME_SFX_H
#define AMIGA_GAME_SFX_H

/* A tune by name, as the scenes and docs/MUSIC.md have them ("title", "briefing", "mandate-calm", "quorum-battle", ...).
   Called with 0 to stop the music. */
void sfx_tune(const char *name);

/* An effect by its number in the PC's list (snd.c). */
void sfx_effect(int effect);

/* Called once a picture, by the loops that wait for pictures. */
void sfx_frame(void);

#endif
