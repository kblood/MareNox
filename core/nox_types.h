/* Whole number types of the rules core. C89, no library.
 * nox_u8 is 8 bits everywhere; nox_u16 is 16 bits on every target we build
 * for (llvm-mos, DOS, the PC). Arithmetic is masked where it can overflow. */
#ifndef NOX_TYPES_H
#define NOX_TYPES_H

typedef unsigned char nox_u8;
typedef unsigned short nox_u16;

#endif
