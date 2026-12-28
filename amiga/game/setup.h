/* The war that the Amiga and the PC play for the check: the same calls, in the same order, on both. */
#ifndef AMIGA_GAME_SETUP_H
#define AMIGA_GAME_SETUP_H

#include "../../core/nox.h"

/* A free war: Quorum against Mandate on the open map, a core and a landing, both sides played by the computer. */
void war_start(void);

/* The war of 40 units a side (war-many.adf, WAR_MANY): no buildings, no computer. */
void war_start_many(void);

/* One of the maps of core/maps (the open one is 0); the test uses 0 only. */
const nox_u8 *war_map(int i);

#endif
