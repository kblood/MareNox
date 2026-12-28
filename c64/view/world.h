/* What the C64 view asks of the rules. stand.c gives it now, with moving units and buildings that do not fight; the real core
   will give the same functions later. Numbers: rules/roster.toml. Units and buildings are numbered as in the roster, in
   its order: units 0 to 17 (Quorum, Mandate, Remnant, six each), buildings 0 to 23 (eight each). */
#ifndef WORLD_H
#define WORLD_H
#include "gen.h"

#define WORLD_TILES 64      /* a map is 64 x 64 tiles; a tile is 2 x 2 letters of the screen */
#define WORLD_UNITS 80
#define WORLD_BUILDINGS 24

/* A unit. x and y are in letters, from the map's top left: two letters make a tile. A unit is 2 x 2 letters at rest and steps
   one letter at a time. dir: 0 north, 1 east, 2 south, 3 west. frame: 0 or 1 (move a, move b). */
typedef struct {
    u8 x, y;
    u8 type;
    u8 dir;
    u8 frame;
} Unit;

/* A building: its top left tile, its type, and its stage (0 foundation .. 4 done .. 7 rubble). */
typedef struct {
    u8 tx, ty;
    u8 type;
    u8 stage;
} Building;

void world_init(void);
void world_tick(void);                       /* one tick: ten a second */
u8 world_ground(u8 tx, u8 ty);               /* ground kind 0 to 13, see pack.py GROUND_KINDS */
void world_unit(u8 i, Unit *u);
u8 world_moved(u8 byte);                     /* bits 0 to 7: units byte*8 to byte*8+7 that walked since last asked; asking clears them */
void world_building(u8 i, Building *b);
u8 world_building_at(u8 tx, u8 ty);          /* 0: none, else the building's number plus one */

#endif
