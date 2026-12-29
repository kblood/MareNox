/* What the C parts of c64/run have in common, for llvm-mos. */
#ifndef C64_RUN_H
#define C64_RUN_H
#include <stdbool.h>
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;

#define REG(at) (*(volatile u8 *)(at))
/* Written in assembler. */
#define ASM __attribute__((leaf))
#pragma clang diagnostic ignored "-Wignored-attributes"
#define ZP extern volatile
#define IN_ZP __attribute__((section(".zp")))

/* The bank of the cartridge that is seen from $8000 on. */
#define BANK REG(0xde00)
/* The same as it was said last: an interrupt looks elsewhere for a moment, for the sound. */
ZP u8 bank_now IN_ZP;
#define SEE(bank) do { bank_now = (bank); BANK = (bank); __asm__ volatile("" ::: "memory"); } while (0)

/* copy/copy.s: bytes out of any bank. */
ASM void cart_copy(void *to, u8 bank, u16 at, u16 n);
#endif
