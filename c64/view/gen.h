/* The tables that pack.py writes (built/pack/gen.c, rec_cart.c or rec_prg.c): the view reads them, nothing else does. */
#ifndef GEN_H
#define GEN_H
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef int8_t i8;
typedef int16_t i16;

extern const u8 gen_bld_w[24], gen_bld_h[24];
extern const u8 gen_unit_pace[18], gen_unit_side[18];
extern const u8 gen_ground_bits[448], gen_ground_col[56];
/* Record numbers: units 12 each (direction, frame), then buildings 8 * w * h each (stage, row, column). */
extern const u16 gen_cart_rec[], gen_prg_rec[];
extern const u16 gen_cart_bld_off[24], gen_prg_bld_off[24];

/* One record is 4 letters: 8 bytes of bitmap each, and their 4 colours. Records start at $8000 in 64-byte steps. */
#define REC_SIZE 36
#define REC_BANK0 3

#endif
