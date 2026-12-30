/* The orders as bytes: the same on the wire, in a journal, on a cable and when somebody plays alone. C89, no library.
 * docs/MULTIPLAYER.md ("The orders") is the plan; this file and that table change only by adding, and a code never gets a new meaning.
 * Built only with NOX_LINK (the C64 does not pay for it).
 *
 * An order is its code and then its fields, one byte each, in the order of the table below. A MASK is 5 bytes: one bit for each of the 40
 * units of the slot that orders, the slot's unit 0 in bit 0 of the first byte. Units are taken in rising number. */
#ifndef NOX_LINK_H
#define NOX_LINK_H
#include "nox_types.h"

/* code                       after it                      bytes in all */
#define LINK_STOP 0        /* mask                          6 */
#define LINK_MOVE 1        /* mask, x, y                    8 */
#define LINK_ATTACK 2      /* mask, x, y                    8 */
#define LINK_HIT 3         /* mask, what, kind              8   what: a unit's number, or a building's with 0x80 added; kind: what the sender saw there */
#define LINK_BUILD 4       /* kind, x, y                    4 */
#define LINK_MAKE 5        /* what, kind, made              4   what: the building; kind: the building's kind; made: the unit's kind */
#define LINK_FIELD 6       /* what, kind, x, y              5 */
#define LINK_FIRE 7        /* what, kind, x, y              5 */
/* The core carries out 0 to 7. The rest are for the engine (net/): link_do refuses them, link_read and link_write know them. */
#define LINK_PAUSE 8       /* what (0 or 1)                 2 */
#define LINK_SPEED 9       /* what (1 or 2; alone also 4)   2 */
#define LINK_GIVE_UP 10    /*                               1 */
#define LINK_DRAW 11       /* what (0 or 1)                 2 */
#define LINK_COMPUTER 12   /* what (the slot), kind (level) 3 */
#define LINK_LOOK 13       /* x, y                          3 */
#define LINK_CHOSEN 14     /* mask                          6 */
#define LINK_CODES 15
#define LINK_LONGEST 8

#define LINK_MASK 5
#define LINK_NO 0xFF       /* refused: nothing at all has happened */

struct link_order {
    nox_u8 code;
    nox_u8 mask[LINK_MASK];
    nox_u8 what, kind, made;
    nox_u8 x, y;
};

/* Reads the order at p, n bytes are left. The bytes it took, or 0: no such code, or cut short; the rest of the bundle is then dropped.
 * Fields the code does not have are set to 0. Only the form is looked at here, not the values. */
nox_u8 link_read(const nox_u8 *p, nox_u16 n, struct link_order *o);
/* Writes o at p (room for LINK_LONGEST) and gives the bytes written; 0: no such code. */
nox_u8 link_write(nox_u8 *p, const struct link_order *o);
/* The values that hold whatever the war is: kinds, places inside the wall ring (1 to 30), 0/1, 1/2/4, a slot, a level. 1: all right. */
nox_u8 link_sane(const struct link_order *o);
/* Carries out an order of slot against the war as it is now, after every check of the plan. LINK_NO: refused, nothing happened.
 * Else LINK_BUILD gives the new building's number; the others 0. An order to several units is refused only when none of them could take it. */
nox_u8 link_do(nox_u8 slot, const struct link_order *o);
/* A whole bundle: link_read and link_do until the end or an order that cannot be read. The bytes that were read. */
nox_u16 link_apply(nox_u8 slot, const nox_u8 *p, nox_u16 n);

/* Helpers for the views: the unit's bit in a mask. unit is a core number, 0 to 79. */
void link_mask_none(nox_u8 *mask);
void link_mask_add(nox_u8 *mask, nox_u8 unit);
nox_u8 link_mask_has(const nox_u8 *mask, nox_u8 slot, nox_u8 unit);

#endif
