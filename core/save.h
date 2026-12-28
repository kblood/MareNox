/* Saved games: the whole state of a war as a file of bytes. Compile with -DNOX_SAVE, and with -DNOX_MISSIONS for missions too.
 *
 * The file, in order:
 *   the head, 9 bytes: the letters M N O X; the version (1); NOX_WS, NOX_UPS, NOX_BPS; the mission: 0 when no mission is on,
 *     else the mission's number + 1 (its index in nox_msn_rules).
 *   the state: every variable of the war, in the order of nox_state, way_state, ai_state and mission_state (save.c).
 *     A number wider than a byte is written low byte first, so a file reads the same on every machine.
 *   the check, 2 bytes, low one first: over all bytes before it, Fletcher style: the first sum starts at 1 and adds every byte,
 *     the second adds the first after every byte.
 * The events of the last tick are in the file too. The scratch of the core (the list of wanted buildings, the checksum) is not.
 *
 * Saving: nox_save(put) gives put the pieces of the file, and returns the number of bytes; 0 when it saves nothing, which is a
 * mission war whose number nox_save_mission() was not given.
 * Loading: nox_load(get) asks get(bytes, n) for n bytes; get returns how many it put there (fewer at the end of the file). It
 * returns NOX_SAVE_OK or a code below. The head is checked first, and nothing changes when it is wrong. When the state is damaged
 * or cut short, the load stops there and the war becomes an empty one (plain ground, no units, no buildings, no mission): start
 * a new war. A file longer than it should be is refused the same way.
 *
 * Missions: the rows of a mission are not in the file, and a pointer is not saved. The caller gives the mission again: after
 * nox_mission() for a new war, and before nox_save() or nox_load() of a mission war, call nox_save_mission(nr, m) with the same
 * number nr (the index in nox_msn_rules) and the row m that was given to nox_mission(). The map is not needed again: the ground
 * of the war is in the file. nox_mission() forgets the number, so it must be given again after each nox_mission().
 */
#ifndef NOX_SAVE_H
#define NOX_SAVE_H
#include "nox.h"

#define NOX_SAVE_OVERHEAD 11              /* 9-byte header and 2-byte checksum */
#define NOX_SAVE_OK 0
#define NOX_SAVE_NOT 1                    /* not a saved game: the letters are wrong */
#define NOX_SAVE_VERSION 2                /* a version this core does not read */
#define NOX_SAVE_SIZE 3                   /* made for another NOX_WS, NOX_UPS or NOX_BPS */
#define NOX_SAVE_MISSION 4                /* a mission war, and the caller gave no mission or another one */
#define NOX_SAVE_SHORT 5                  /* cut short */
#define NOX_SAVE_CHECK 6                  /* the check is wrong: damaged */
#define NOX_SAVE_LONG 7                   /* more bytes than the file has */

nox_u16 nox_save(void (*put)(const void *bytes, nox_u16 n));
nox_u8 nox_load(nox_u16 (*get)(void *bytes, nox_u16 n));
#ifdef NOX_MISSIONS
void nox_save_mission(nox_u8 nr, const nox_u8 *m);   /* see above; defined in mission.c */
#endif

#endif
