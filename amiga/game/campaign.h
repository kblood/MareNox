/* The campaign and the free war on the Amiga (campaign.c): the progress, the missions on the disk, and one war until it is
   won, lost or left. */
#ifndef AMIGA_GAME_CAMPAIGN_H
#define AMIGA_GAME_CAMPAIGN_H

#include "../../core/nox_types.h"
#ifdef NOX_SAVE
#include "../disk/war_save.h"
#endif

#define CAMP_MISSIONS 18             /* mission-00 .. mission-17 on the disk: 3 sides, 6 each */
#define CAMP_LOST 0
#define CAMP_WON 1
#define CAMP_QUIT 2                  /* Esc in the war: back to the menus, nothing counted */
#define CAMP_TO 3                    /* a won mission: To missions (back to the list) */
#define CAMP_AGAIN 4                 /* a lost mission: Try again (the same war once more; campaign.c only) */

/* The missions won, by side (0 Quorum, 1 Mandate, 2 Remnant) and number (0 to 5). Kept while the machine is on. */
extern nox_u8 won[3][6];

/* The mission's blob from the disk (campaign_files.py: the rules, the map, the words), or NULL when it is not made. */
const nox_u8 *camp_mission(int idx);
int camp_mission_available(int idx);

/* A mission blob's parts: the rules, and the map (256 bytes). Returns 0 when the blob is bad. */
int camp_parts(const nox_u8 *blob, const nox_u8 **rules, const nox_u8 **map);

/* The text of a mission's word i (0 task, 1 won, 2 lost, 3.. the radio words the rules name), or its goal at i = count:
   lang 0 English, 1 Danish. Returns NULL when there is no such text. */
const nox_u8 *camp_text(const nox_u8 *blob, int i, int lang, int *n);

/* The number of words of a mission (the goal is the one after them). */
int camp_count(const nox_u8 *blob);

#ifdef NOX_SAVE
/* One mission: its war (seed: the rules' start), then the end box (Next, Try again, To missions, or Go on). idx: the mission's
   number (side * 6 + k). Returns CAMP_WON (on to the next one), CAMP_TO, CAMP_LOST, or CAMP_QUIT (Esc, and Leave). */
int camp_mission_war(const nox_u8 *blob, int idx, nox_u16 seed, const WarSave *saved);

/* One free war (the sides, the map 0 to 7, the computer's level 0 to 2), then its end box (Go on). Returns CAMP_WON, CAMP_LOST,
   or CAMP_QUIT. */
int camp_free_war(int side, int foe, int map, int level, nox_u16 seed);
int camp_free_resume(const WarSave *saved);
#endif

#endif
