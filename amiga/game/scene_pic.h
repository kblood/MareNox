/* The pictures of the story on the Amiga (scene_pic.c): the picture in the screen's planes, its transitions (cut, fade, wipe,
   dissolve, scan), the overlays (parts, faces, stars) with the ground saved under them, and the palette that the colour
   effects use (fade, flash, tint, the shadow band). Plain C89. The text area (lines 152 to 255) is scene.c's. */
#ifndef AMIGA_GAME_SCENE_PIC_H
#define AMIGA_GAME_SCENE_PIC_H

#include "../../core/nox_types.h"

#define SP_PW 160                     /* picture dots a row (each is two screen dots) */
#define SP_PH 152                     /* picture rows (the text area is below) */
#define SP_TXT_BG 19                  /* palette entry of the text area: black */
#define SP_TXT_WHITE 16               /* palette entries of the words: white, cyan, light grey */
#define SP_TXT_CYAN 17
#define SP_TXT_LGREY 18
#define SP_STAR_BASE 20              /* palette entries 20 to 22: the stars' dark grey, light grey and white, not faded (as pc/story.c) */

/* transitions, as pc/story.c's TR_ and pc/pack_story.py's TRANS */
enum { SP_TR_CUT, SP_TR_FADE, SP_TR_WIPE, SP_TR_DISSOLVE, SP_TR_SCAN };

/* Starts the pictures: the buffers, the save area and the tables. 0 when there is memory. */
int sp_start(void);

/* The story's sixteen colours, 8 bits a channel (48 bytes, as pc/pack_story.py has them): the effects are worked out in
   these, as the PC does. */
void sp_colours(const nox_u8 *rgb);

/* A new scene: the base is redrawn at the next call, no overlay is kept, the palette is set again. */
void sp_begin(void);

/* The picture state at one time (scene.c works it out from the timeline). */
struct sp_view {
    int cur, old;                     /* the picture ids (pic-NN), -1 for black */
    int trans;                        /* SP_TR_ */
    unsigned long pt;                 /* the time the current picture came */
    unsigned long dt, dur;            /* time into its transition, and the transition's length (0: none) */
    int move;                         /* 1 while the picture is shaken or glitched: it is drawn again each frame */
    int dy, dxw;                      /* the shake: rows down, and words to the right (16 dots each) */
    const signed char *rowsh;         /* the glitch: words each row is moved by (SP_PH rows), or 0 */
};

/* Draws the base picture at the view (incrementally when it can). Overlays are drawn after it, by sp_ov_*. */
void sp_show(const struct sp_view *v);

/* The colour effects, as the palette: fade (the picture's colours times num / dur), flash (white), tints, and the shadow
   band (screen rows a to b, blue mixed in). */
struct sp_fx {
    int fade;
    unsigned long fade_num, fade_dur;
    int flash;
    int ntint;
    int tint[24];                     /* the tints of the story (pc/story.c: up to 24 effects) */
    int shadow_a, shadow_b;           /* b > a: the band is on */
};
void sp_palette(const struct sp_fx *fx);

/* Overlays: restore the last frame's (before the base is drawn), then save and draw each one. */
void sp_ov_restore(void);
int sp_ov_save(int x, int y, int w, int h);   /* saves the rectangle (clipped); 0 when there is no room */

/* One dot of the screen, colour 0 to 31 (its bits are the planes). Not saved: text and overlays use it. */
void sp_dot(int x, int y, int colour);

/* The colour of a picture dot (0 to 15) of a picture id, or 0 when it is black or not loaded: for the stars. */
int sp_pic_dot(int id, int x, int y);

/* Loads a picture into memory ahead of its time (the words stand meanwhile). Returns 1 when it is in memory. */
int sp_prefetch(int id);

#endif
