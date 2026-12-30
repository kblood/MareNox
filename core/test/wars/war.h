/* A war from a journal (net/net.h, "the journal"), played with the core's own calls. The orders' bytes are read and carried out by core/link.c
 * (link_read, link_do), as the net will do; the engine's own order (12, a computer takes a slot) is done here, as net/ will do.
 * C89, no library. The same code runs natively (play.c) and as WebAssembly (play.js), so its output is the same everywhere. */
#ifndef NOX_WAR_TEST_H
#define NOX_WAR_TEST_H
#include "../../nox.h"

/* 32 bits: unsigned long is 32 bits on every target this runs on (the core itself needs no 32-bit type) */
typedef unsigned long war_u32;

#define WAR_IN 131072                     /* the biggest journal kept: a 60-minute war with its sums is about 100 KB */
#define WAR_OUT 4096                      /* checksums kept: one every 10 steps (a 60-minute war is 3600), 3 numbers each (step, sum, winner) */
#define WAR_SUMS 4096                     /* 32-bit sum records of a journal kept */

/* the fingerprint of the rules (tools/rules_print.py) this program was built with; a journal with another one plays with a warning */
#ifndef WAR_RULES
#define WAR_RULES 0UL
#endif

/* the journal is put here before war_run: the bytes it is given, and how many */
nox_u8 *war_in_ptr(void);
nox_u16 *war_out_ptr(void);
/* plays the journal in war_in; gives the number of checksum records in war_out (0: not such a journal, a bad piece in it, or a
 * 32-bit sum that differs from the journal's: see war_sum_bad) */
nox_u16 war_run(war_u32 n);
/* the rules' fingerprint of the journal differs from WAR_RULES (1), so the sums may differ; the war is played all the same */
nox_u8 war_rules_differ(void);
/* orders the core refused (link_do said no) in the last war; 0 for a journal that the recorder made */
nox_u16 war_refused(void);
/* 1 when a 32-bit sum of the journal differed, or was never checked (a step the war does not reach or does not check, see war.c);
 * war_sum_at is the step of the first one */
nox_u8 war_sum_bad(void);
war_u32 war_sum_at(void);
/* the rules of a war, from the start record's 18 bytes; 1: begun */
nox_u8 war_begin(const nox_u8 *s);

#endif
