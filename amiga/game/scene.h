/* The story between the missions on the Amiga (scene.c): the scenes of the disk, as the PC's story (pc/story.c) reads them,
   played with the pictures, the words, the choices and the waits. */
#ifndef AMIGA_GAME_SCENE_H
#define AMIGA_GAME_SCENE_H

#include "../../core/nox_types.h"

/* Takes the scenes file ('scenes' on the disk, made by amiga/disk/assets.py). 0 when it is one. */
int scene_load(const nox_u8 *blob);

/* 1 when the scene is on the disk. */
int scene_exists(const char *name);

/* Plays a scene in lang (0 English, 1 Danish) to its end. A key or a click after the first second ends it early. A choice
   is the two options, chosen with the mouse or the keys. Returns 1 when the scene was ended early, else 0. */
int scene_play(const char *name, int lang, int state);

#endif
