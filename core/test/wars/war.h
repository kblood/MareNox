/* A war from a journal (net/net.h, "the journal"), played with the core's own calls. This is the stand-in for core/link.c: it reads the
 * orders' bytes as core/link.h gives them and carries them out with nox_order, nox_hit, nox_build, nox_make, nox_field and nox_fire.
 * C89, no library. The same code runs natively (play.c) and as WebAssembly (play.js), so its output is the same everywhere. */
#ifndef NOX_WAR_TEST_H
#define NOX_WAR_TEST_H
#include "../../nox.h"

/* 32 bits: unsigned long is 32 bits on every target this runs on (the core itself needs no 32-bit type) */
typedef unsigned long war_u32;

#define WAR_IN 32768                      /* the biggest journal kept */
#define WAR_OUT 1024                      /* checksums kept: one every 10 steps, 3 numbers each (step, sum, winner) */

/* the journal is put here before war_run: the bytes it is given, and how many */
nox_u8 *war_in_ptr(void);
nox_u16 *war_out_ptr(void);
/* plays the journal in war_in; gives the number of checksum records in war_out (0: not such a journal, or a bad piece in it) */
nox_u16 war_run(nox_u16 n);
/* the rules of a war, from the start record's 18 bytes; 1: begun */
nox_u8 war_begin(const nox_u8 *s);

#endif
