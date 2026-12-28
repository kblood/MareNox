/* Rendering time in E-clock counts. Only the profiled war disks define WAR_PROFILE. */
#ifndef AMIGA_WAR_PROFILE_H
#define AMIGA_WAR_PROFILE_H

enum {
    PROFILE_SCAN, PROFILE_TERRAIN, PROFILE_UNITS, PROFILE_PANEL, PROFILE_TOP,
    PROFILE_MAP, PROFILE_NIGHT, PROFILE_INPUT, PROFILE_VBLANK, PROFILE_BLITTER,
    PROFILE_COUNT
};

#ifdef WAR_PROFILE
#include "../bench/tell.h"
extern unsigned long war_profile[PROFILE_COUNT];
extern unsigned long war_profile_overhead;
#define PROFILE_CLOCK() tell_clock()
#define PROFILE_ADD(part, start) do { \
    unsigned long elapsed_ = tell_clock() - (start); \
    if (elapsed_ > war_profile_overhead) \
        war_profile[part] += elapsed_ - war_profile_overhead; \
} while (0)
#else
#define PROFILE_CLOCK() 0UL
#define PROFILE_ADD(part, start) ((void)(start))
#endif

#endif
