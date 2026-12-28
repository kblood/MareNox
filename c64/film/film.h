/* What film.c and low.s share. */
#ifndef FILM_H
#define FILM_H
typedef unsigned char u8;
typedef unsigned u16;
typedef unsigned long u32;
typedef signed char i8;
typedef int i16;
typedef long i32;
#define REG(at) (*(volatile u8 *)(at))
#define MEM(at) ((u8 *)(at))

/* ---- low.s ---- */
void copy(void *to, const void *from, u8 n);          /* 1 to 128 bytes, 0: 256 */
void copy_pages(void *to, const void *from, u8 pages);
void paint_row(u8 row, u8 table);
void irq_start(void);
__attribute__((noreturn)) void leave(void);
extern volatile u8 frames, bank_now, tune_bank, tune_start, sfx;
extern volatile u8 v_d011, v_d016, v_paper, v_line_paper[2], v_line[2], v_one, v_wobble, wobble[152];
#endif
