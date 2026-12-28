/* A sound that makes none: for tests of the other parts. */
#include <string.h>
#include "pc.h"
int vol_tune = 8, vol_effect = 8;
void snd_start(int rate) { (void)rate; }
void snd_mix(i16 *out, int n) { memset(out, 0, sizeof *out * (size_t)n); }
void snd_tune(const char *name) { (void)name; }
void snd_effect(int sfx, int near) { (void)sfx, (void)near; }
