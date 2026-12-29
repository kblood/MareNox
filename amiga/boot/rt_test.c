/* The PC's test of rt.c: its divisions and its product against the PC's own, at the edges and at random numbers. The 68000's
   divu.w is a stand-in that also checks what the processor asks: a divisor, and a quotient of 16 bits.
   clang -std=c89 -Wall -Wextra -Werror -o rt_test rt_test.c && ./rt_test */
#include <stdio.h>

typedef unsigned int u32;                  /* 32 bits on the PC, where a long may have 64 */
typedef int s32;
static unsigned long tested, wrong;

static u32 divu(u32 n, unsigned short d)
{
    if (!d || (n >> 16) >= d) {
        wrong++;
        return 0;
    }
    return (n % d) << 16 | n / d;
}

#define RT_FAST
#define __udivsi3 rt_udiv
#define __umodsi3 rt_umod
#define __divsi3 rt_div
#define __modsi3 rt_mod
#define __mulsi3 rt_mul
#define long int
#include "rt.c"
#undef long

static void check(u32 a, u32 b)
{
    tested++;
    if (rt_mul(a, b) != a * b)
        wrong++;
    if (!b) {
        if (rt_udiv(a, b) != 0xFFFFFFFFU || rt_umod(a, b) != a)
            wrong++;
        return;
    }
    if (rt_udiv(a, b) != a / b || rt_umod(a, b) != a % b)
        wrong++;
    if (a == 0x80000000U && b == 0xFFFFFFFFU)
        return;                            /* no answer in C */
    if (rt_div((s32)a, (s32)b) != (s32)a / (s32)b || rt_mod((s32)a, (s32)b) != (s32)a % (s32)b)
        wrong++;
}

int main(void)
{
    static const u32 edge[] = {0, 1, 2, 3, 9, 10, 255, 256, 319, 320, 32767, 32768, 65534, 65535, 65536, 65537, 131071, 131072,
                               0x7FFFFFFFU, 0x80000000U, 0x80000001U, 0xFFFF0000U, 0xFFFFFFFEU, 0xFFFFFFFFU};
    int i, j, n = (int)(sizeof edge / sizeof edge[0]);
    u32 s = 1;
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            check(edge[i], edge[j]);
    for (i = 0; i < 4000000; i++) {
        u32 a, b;
        s = s * 1664525U + 1013904223U;
        a = s ^ (s >> 13);
        s = s * 1664525U + 1013904223U;
        b = (s ^ (s >> 11)) >> (i & 31);
        check(a >> ((i >> 5) & 15), b);
    }
    printf("rt: %lu pairs, %lu wrong\n", tested, wrong);
    return wrong != 0;
}
