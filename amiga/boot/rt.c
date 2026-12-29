/* The integer helpers that GCC calls on the 68000 when a program divides or multiplies 32-bit numbers. The GCC of the
   Amiga toolchain here has no libgcc, so these are written out. They stand on the processor's own divu.w (32 by 16 bits)
   and mulu.w (16 by 16): a division bit by bit took some 7000 cycles, a millisecond, and the pictures wait for these.
   Division truncates towards zero and the remainder takes the sign of the dividend, as C requires. A division by zero
   gives all ones and the dividend as the remainder, and never the processor's trap. amiga/boot/rt_test.c checks them on the PC. */

#ifndef RT_FAST
#define RT_FAST __attribute__((optimize("O2")))
#endif

#ifdef __m68k__
/* n / d in the low word and n % d in the high word; n's high word must be below d. */
static __inline__ unsigned long divu(unsigned long n, unsigned short d)
{
    __asm__("divu.w %1,%0" : "+d"(n) : "d"(d) : "cc");
    return n;
}
#endif

RT_FAST static unsigned long udivmod(unsigned long n, unsigned long d, unsigned long *rem)
{
    unsigned long q, r;
    int i;

    if (d - 1UL < 0xFFFFUL) {
        unsigned long high = divu(n >> 16, (unsigned short)d);
        unsigned long low = divu((high & 0xFFFF0000UL) | (n & 0xFFFFUL), (unsigned short)d);
        q = (high << 16) | (low & 0xFFFFUL);
        r = low >> 16;
    } else if (!d) {
        q = 0xFFFFFFFFUL;
        r = n;
    } else {                              /* d has more than 16 bits: the quotient has 16 at most */
        q = 0;
        r = n >> 16;
        n <<= 16;
        for (i = 0; i < 16; i++) {
            r += r;
            if (n & 0x80000000UL)
                r++;
            n += n;
            q += q;
            if (r >= d) {
                r -= d;
                q++;
            }
        }
    }
    if (rem)
        *rem = r;
    return q;
}

unsigned long __udivsi3(unsigned long n, unsigned long d)
{
    return udivmod(n, d, 0);
}

unsigned long __umodsi3(unsigned long n, unsigned long d)
{
    unsigned long r;
    udivmod(n, d, &r);
    return r;
}

long __divsi3(long n, long d)
{
    unsigned long un = n < 0 ? 0UL - (unsigned long)n : (unsigned long)n;
    unsigned long ud = d < 0 ? 0UL - (unsigned long)d : (unsigned long)d;
    unsigned long q = udivmod(un, ud, 0);
    return (n < 0) != (d < 0) ? (long)(0UL - q) : (long)q;
}

long __modsi3(long n, long d)
{
    unsigned long un = n < 0 ? 0UL - (unsigned long)n : (unsigned long)n;
    unsigned long ud = d < 0 ? 0UL - (unsigned long)d : (unsigned long)d;
    unsigned long r;
    udivmod(un, ud, &r);
    return n < 0 ? (long)(0UL - r) : (long)r;
}

RT_FAST unsigned long __mulsi3(unsigned long a, unsigned long b)
{
    unsigned short al = (unsigned short)a, ah = (unsigned short)(a >> 16);
    unsigned short bl = (unsigned short)b, bh = (unsigned short)(b >> 16);
    return (unsigned long)al * bl + (((unsigned long)ah * bl + (unsigned long)al * bh) << 16);
}
