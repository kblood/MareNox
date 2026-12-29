#ifndef AMIGA_GAME_SFX_H
#define AMIGA_GAME_SFX_H

#ifdef GAME_SOUND
void sfx_start(void);
void sfx_tune(const char *name);
void sfx_scene(int cue);
void sfx_war_start(void);
void sfx_tick(void);
int sfx_battle_left(void);
void sfx_restore_battle(int ticks);
int sfx_volume(void);
void sfx_set_volume(int level);
#else
#define sfx_start() ((void)0)
#define sfx_tune(name) ((void)(name))
#define sfx_scene(cue) ((void)(cue))
#define sfx_war_start() ((void)0)
#define sfx_tick() ((void)0)
#define sfx_battle_left() 0
#define sfx_restore_battle(ticks) ((void)(ticks))
#define sfx_volume() 0
#define sfx_set_volume(level) ((void)(level))
#endif

#endif
