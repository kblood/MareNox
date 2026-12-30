/* A stand-in for core/link.c, used by the tests until that file exists (then the build compiles core/link.c instead).
 * It reads and writes the byte layouts of link.h and checks the places (1 to 30) and the flags; no more. */
#include "../../core/link.h"

static nox_u8 size_of(nox_u8 code) {
    static const nox_u8 sizes[LINK_CODES] = { 6, 8, 8, 8, 4, 4, 5, 5, 2, 2, 1, 2, 3, 3, 6 };
    return sizes[code];
}

/* The field of order o at offset k (1 is the first field after the code). */
static nox_u8 *field(struct link_order *o, nox_u8 code, nox_u8 k) {
    static nox_u8 dummy;
    switch (code) {
    case LINK_STOP: return k < 1 + LINK_MASK ? &o->mask[k - 1] : &dummy;
    case LINK_MOVE: case LINK_ATTACK:
        if (k < 6) return &o->mask[k - 1];
        return k == 6 ? &o->x : &o->y;
    case LINK_HIT:
        if (k < 6) return &o->mask[k - 1];
        return k == 6 ? &o->what : &o->kind;
    case LINK_BUILD: return k == 1 ? &o->kind : k == 2 ? &o->x : &o->y;
    case LINK_MAKE: return k == 1 ? &o->what : k == 2 ? &o->kind : &o->made;
    case LINK_FIELD: case LINK_FIRE:
        return k == 1 ? &o->what : k == 2 ? &o->kind : k == 3 ? &o->x : &o->y;
    case LINK_PAUSE: case LINK_SPEED: case LINK_DRAW: return &o->what;
    case LINK_COMPUTER: return k == 1 ? &o->what : &o->kind;
    case LINK_LOOK: return k == 1 ? &o->x : &o->y;
    case LINK_CHOSEN: return &o->mask[k - 1];
    default: return &dummy;
    }
}

nox_u8 link_read(const nox_u8 *p, nox_u16 n, struct link_order *o) {
    nox_u8 code;
    nox_u8 size;
    nox_u8 k;
    if (n < 1) return 0;
    code = p[0];
    if (code >= LINK_CODES) return 0;
    size = size_of(code);
    if (n < size) return 0;
    o->code = code;
    for (k = 0; k < LINK_MASK; k++) o->mask[k] = 0;
    o->what = o->kind = o->made = o->x = o->y = 0;
    for (k = 1; k < size; k++) *field(o, code, k) = p[k];
    return size;
}

nox_u8 link_write(nox_u8 *p, const struct link_order *o) {
    nox_u8 size;
    nox_u8 k;
    struct link_order copy = *o;
    if (o->code >= LINK_CODES) return 0;
    size = size_of(o->code);
    p[0] = o->code;
    for (k = 1; k < size; k++) p[k] = *field(&copy, o->code, k);
    return size;
}

nox_u8 link_sane(const struct link_order *o) {
    if (o->code >= LINK_CODES) return 0;
    switch (o->code) {
    case LINK_MOVE: case LINK_ATTACK: case LINK_HIT:
        return o->x >= 1 && o->x <= 30 && o->y >= 1 && o->y <= 30;
    case LINK_BUILD: case LINK_MAKE: case LINK_FIELD: case LINK_FIRE:
        if (o->code == LINK_BUILD) return o->x >= 1 && o->x <= 30 && o->y >= 1 && o->y <= 30;
        return 1;
    case LINK_PAUSE: case LINK_DRAW: return o->what <= 1;
    case LINK_SPEED: return o->what >= 1 && o->what <= 2;
    case LINK_COMPUTER: return o->what <= 1 && o->kind <= 2;
    case LINK_LOOK: return o->x >= 1 && o->x <= 30 && o->y >= 1 && o->y <= 30;
    default: return 1;
    }
}
