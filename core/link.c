/* The orders as bytes (link.h): read them, write them, check them and carry them out. Built only with -DNOX_LINK, so the C64 has none of it.
 * Every check of docs/MULTIPLAYER.md ("The orders") is made here, before anything is called; a refused order changes nothing.
 * With LINK_FORM_ONLY only the form is built (read, write, sane, the masks): it needs no war, for the engine's own tests. */
#include "link.h"                /* the declarations are always here, so the file is never empty */
#ifdef NOX_LINK
#include "nox_int.h"

/* What follows the code, per code: m a mask (5 bytes), w what, k kind, d made, x and y. Codes 8 to 14 are the engine's; the core
 * knows their form so that the engine can read them. */
static const char *const LINK_FORM[LINK_CODES] = {
    "m", "mxy", "mxy", "mwk", "kxy", "wkd", "wkxy", "wkxy", "w", "w", "", "w", "wk", "xy", "m"
};

static nox_u8 *link_into(struct link_order *o, char c)
{
    switch (c) {
    case 'w': return &o->what;
    case 'k': return &o->kind;
    case 'd': return &o->made;
    case 'x': return &o->x;
    default: return &o->y;
    }
}

static nox_u8 link_form_len(const char *f)
{
    nox_u8 n = 0;
    for (; *f; f++) {
        n = (nox_u8)(n + (*f == 'm' ? LINK_MASK : 1));
    }
    return n;
}

nox_u8 link_read(const nox_u8 *p, nox_u16 n, struct link_order *o)
{
    const char *f;
    nox_u8 i = 1, j;
    if (!n || p[0] >= LINK_CODES) {
        return 0;
    }
    f = LINK_FORM[p[0]];
    if (n < (nox_u16)(1 + link_form_len(f))) {
        return 0;                       /* cut short: the rest of the bundle is dropped */
    }
    o->code = p[0];
    for (j = 0; j < LINK_MASK; j++) {
        o->mask[j] = 0;
    }
    o->what = o->kind = o->made = o->x = o->y = 0;
    for (; *f; f++) {
        if (*f == 'm') {
            for (j = 0; j < LINK_MASK; j++) {
                o->mask[j] = p[i++];
            }
        } else {
            *link_into(o, *f) = p[i++];
        }
    }
    return i;
}

nox_u8 link_write(nox_u8 *p, const struct link_order *o)
{
    const char *f;
    nox_u8 i = 1, j;
    if (o->code >= LINK_CODES) {
        return 0;
    }
    p[0] = o->code;
    for (f = LINK_FORM[o->code]; *f; f++) {
        if (*f == 'm') {
            for (j = 0; j < LINK_MASK; j++) {
                p[i++] = o->mask[j];
            }
        } else {
            switch (*f) {
            case 'w': p[i++] = o->what; break;
            case 'k': p[i++] = o->kind; break;
            case 'd': p[i++] = o->made; break;
            case 'x': p[i++] = o->x; break;
            default: p[i++] = o->y; break;
            }
        }
    }
    return i;
}

/* a place a unit or a building can be sent to: inside the wall ring */
static nox_u8 place_ok(nox_u8 x, nox_u8 y)
{
    return NOX_INNER(x, y) ? 1 : 0;
}

nox_u8 link_sane(const struct link_order *o)
{
    switch (o->code) {
    case LINK_STOP:
    case LINK_GIVE_UP:
    case LINK_CHOSEN:
        return 1;
    case LINK_MOVE:
    case LINK_ATTACK:
    case LINK_LOOK:
        return place_ok(o->x, o->y);
    case LINK_HIT:
        /* a building's number has 0x80 added; the kind is of the same sort as the target */
        if (o->what & NOX_BLD) {
            return (nox_u8)((o->what & 0x7F) < NOX_BLDS && o->kind < NOX_NBLDS);
        }
        return (nox_u8)(o->what < NOX_UNITS && o->kind < NOX_NUNITS);
    case LINK_BUILD:
        return (nox_u8)(o->kind < NOX_NBLDS && place_ok(o->x, o->y));
    case LINK_MAKE:
        return (nox_u8)(o->what < NOX_BLDS && o->kind < NOX_NBLDS && o->made < NOX_NUNITS);
    case LINK_FIELD:
    case LINK_FIRE:
        return (nox_u8)(o->what < NOX_BLDS && o->kind < NOX_NBLDS && place_ok(o->x, o->y));
    case LINK_PAUSE:
    case LINK_DRAW:
        return (nox_u8)(o->what <= 1);
    case LINK_SPEED:
        return (nox_u8)(o->what == 1 || o->what == 2 || o->what == 4);   /* 4: alone only, net.c sees to it */
    case LINK_COMPUTER:
        return (nox_u8)(o->what <= 1 && o->kind <= 2);
    default:
        return 0;
    }
}

/* the mask: bit i is the slot's unit i (0 to NOX_UPS-1, at most 40) */
static nox_u8 mask_has(const nox_u8 *mask, nox_u8 i)
{
    return (nox_u8)((mask[i >> 3] >> (i & 7)) & 1);
}

#ifndef LINK_FORM_ONLY
/* The door of nox_order (nox.c), as it is read there: a unit that is not there, under or in the air takes no order; a stop
 * needs no place. Kept in step with nox_order by the tests (test/link.c). */
static nox_u8 takes_order(nox_u8 u, nox_u8 order, nox_u8 x, nox_u8 y)
{
    return (nox_u8)(u < NOX_UNITS && u_kind[u] != NOX_NONE && u_mode[u] < NOX_UNDER && (order == NOX_STOP || place_ok(x, y)));
}

/* The door of nox_hit (nox.c): the unit is there and stands, it has a weapon. The target is checked by the caller. */
static nox_u8 takes_hit(nox_u8 u)
{
    return (nox_u8)(u < NOX_UNITS && u_kind[u] != NOX_NONE && u_mode[u] < NOX_UNDER && nox_u_damage[u_kind[u]]);
}

/* a building of the slot that is there */
static nox_u8 own_bld(nox_u8 b, nox_u8 slot)
{
    return (nox_u8)(b < NOX_BLDS && b_kind[b] != NOX_NONE && NOX_BSLOT(b) == slot);
}

nox_u8 link_do(nox_u8 slot, const struct link_order *o)
{
    nox_u8 i, u, t, base, took = 0;
    if (slot > 1 || o->code >= LINK_PAUSE || !link_sane(o)) {
        return LINK_NO;
    }
    base = slot ? NOX_UPS : 0;
    switch (o->code) {
    case LINK_STOP:
    case LINK_MOVE:
    case LINK_ATTACK:
        /* units are taken in rising number; each one that takes the order gets it. A stop has no place */
        for (i = 0; i < NOX_UPS && i < LINK_MASK * 8; i++) {
            u = (nox_u8)(base + i);
            if (mask_has(o->mask, i) && takes_order(u, o->code, o->x, o->y)) {
                nox_order(u, o->code, o->code == NOX_STOP ? 0 : o->x, o->code == NOX_STOP ? 0 : o->y);
                took = 1;
            }
        }
        return took ? 0 : LINK_NO;
    case LINK_HIT:
        t = o->what;
        if (t & NOX_BLD) {
            /* a building of the other slot, of the kind the sender saw */
            u = (nox_u8)(t & 0x7F);
            if (u >= NOX_BLDS || b_kind[u] == NOX_NONE || b_kind[u] != o->kind || NOX_BSLOT(u) == slot) {
                return LINK_NO;
            }
        } else {
            if (t >= NOX_UNITS || u_kind[t] == NOX_NONE || u_kind[t] != o->kind || NOX_USLOT(t) == slot) {
                return LINK_NO;
            }
        }
        for (i = 0; i < NOX_UPS && i < LINK_MASK * 8; i++) {
            u = (nox_u8)(base + i);
            if (mask_has(o->mask, i) && takes_hit(u)) {
                nox_hit(u, t);
                took = 1;
            }
        }
        return took ? 0 : LINK_NO;
    case LINK_BUILD:
        /* a house of the slot's side (slot_of, with the third side); the core checks the ground, the reach, the price and the mission */
        if (slot_of(nox_b_side[o->kind]) != slot) {
            return LINK_NO;
        }
        return nox_build(o->kind, o->x, o->y);     /* the new building's number, or NOX_NONE = LINK_NO */
    case LINK_MAKE:
        if (!own_bld(o->what, slot) || b_kind[o->what] != o->kind || slot_of(nox_u_side[o->made]) != slot) {
            return LINK_NO;
        }
        return nox_make(o->what, o->made) ? 0 : LINK_NO;
    case LINK_FIELD:
        /* a house under construction takes its field as nox_field gives it (the release does): the field is kept for when it is done */
        if (!own_bld(o->what, slot) || b_kind[o->what] != o->kind) {
            return LINK_NO;
        }
        nox_field(o->what, o->x, o->y);
        return 0;
    case LINK_FIRE:
        if (!own_bld(o->what, slot) || b_kind[o->what] != o->kind || b_left[o->what]) {
            return LINK_NO;
        }
        return nox_fire(o->what, o->x, o->y) ? 0 : LINK_NO;
    default:
        return LINK_NO;                 /* 8 to 14: the engine's, not the core's */
    }
}

nox_u16 link_apply(nox_u8 slot, const nox_u8 *p, nox_u16 n)
{
    struct link_order o;
    nox_u16 at = 0;
    nox_u8 k;
    while (at < n) {
        k = link_read(p + at, (nox_u16)(n - at), &o);
        if (!k) {
            break;
        }
        link_do(slot, &o);
        at = (nox_u16)(at + k);
    }
    return at;
}

#endif /* LINK_FORM_ONLY */

void link_mask_none(nox_u8 *mask)
{
    nox_u8 i;
    for (i = 0; i < LINK_MASK; i++) {
        mask[i] = 0;
    }
}

void link_mask_add(nox_u8 *mask, nox_u8 unit)
{
    nox_u8 i;
    if (unit >= NOX_UNITS) {
        return;
    }
    i = (nox_u8)(unit >= NOX_UPS ? unit - NOX_UPS : unit);
    if (i < NOX_UPS && i < LINK_MASK * 8) {
        mask[i >> 3] = (nox_u8)(mask[i >> 3] | (1 << (i & 7)));
    }
}

nox_u8 link_mask_has(const nox_u8 *mask, nox_u8 slot, nox_u8 unit)
{
    nox_u8 i;
    if (unit >= NOX_UNITS || (unit >= NOX_UPS ? 1 : 0) != (slot ? 1 : 0)) {
        return 0;
    }
    i = (nox_u8)(unit >= NOX_UPS ? unit - NOX_UPS : unit);
    return i < NOX_UPS && i < LINK_MASK * 8 ? mask_has(mask, i) : 0;
}

#endif
