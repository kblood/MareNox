/* The play test (amiga/test-play): the war it plays, shared by the host's replay (amiga/test-play/play_test.c) and the Amiga's
   disk (PLAY_TEST builds: the free war's seed, panel.c's told words). The Amiga's orders play the same war with the mouse and
   keys; the host's replay gives the ticks and the clicks, and the host checks the same counts. */
#ifndef AMIGA_GAME_PLAY_H
#define AMIGA_GAME_PLAY_H

#include "../../core/nox.h"

#define PLAY_SIDE 1                    /* Mandate (the free war's You row, one Return from Quorum) */
#define PLAY_FOE 2                     /* Remnant (the enemy row, one Return from Mandate) */
#define PLAY_LEVEL 0                   /* easy */
#define PLAY_SEED 77                   /* the free war's seed (the Amiga takes the frame count otherwise) */
#define PLAY_MAIN_SIDE NOX_B_LANDING   /* camp_free_war's main buildings: at (3, 3) and at (26, 27) */
#define PLAY_MAIN_FOE NOX_B_MINEHEAD
#define PLAY_SIDE_X 3
#define PLAY_SIDE_Y 3
#define PLAY_FOE_X 26
#define PLAY_FOE_Y 27
#define PLAY_POWER NOX_B_PANELS        /* Mandate: the power building, the producer, the unit it makes */
#define PLAY_PRODUCER NOX_B_BARRACKS
#define PLAY_UNIT NOX_U_TROOPER

#endif
