/* What the cartridge shall start: 12 bytes at $0334 that stay when the machine begins again (boot.s). Without W_MAGIC there
 * (the power has just come) it is the film player with all the others $FF: the intro. */
#ifndef WISH_H
#define WISH_H
#define WISH ((volatile unsigned char *)0x0334)
#define W_MAGIC 0                         /* 4 bytes: "NOX" and $A7 */
#define W_PROGRAM 4
#define PROGRAM_FILM 0
#define PROGRAM_GAME 1
#define W_LANG 5                          /* 0 English; anything else Danish */
#define W_SCENE 6                         /* for the film player: up to three scenes, then it starts the game */
#define W_SCENES 3
#define W_SIDE 9                          /* for the game: the player's side, $FF: the demo and the choice */
#define W_WAR 10                          /* which war of the side's six, 0 to 5 */
#endif
