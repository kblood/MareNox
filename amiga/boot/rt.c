/* The integer helpers that GCC calls on the 68000 when a program divides or multiplies 32-bit numbers. The GCC of the
   Amiga toolchain here has no libgcc, so these are written out in plain C with shifts and subtractions (no / or %
   inside, so they cannot call themselves). Division truncates towards zero and the remainder takes the sign of the
   dividend, as C requires. */

static unsigned long udivmod(unsigned long n, unsigned long d, unsigned long *rem)
{
    unsigned long q = 0;
    unsigned long r = 0;
    int i;

    for (i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1UL);
        if (r >= d) {
            r -= d;
            q |= 1UL << i;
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
    return (n < 0) != (d < 0) ? -(long)q : (long)q;
}

long __modsi3(long n, long d)
{
    unsigned long un = n < 0 ? 0UL - (unsigned long)n : (unsigned long)n;
    unsigned long ud = d < 0 ? 0UL - (unsigned long)d : (unsigned long)d;
    unsigned long r;
    udivmod(un, ud, &r);
    return n < 0 ? -(long)r : (long)r;
}

unsigned long __mulsi3(unsigned long a, unsigned long b)
{
    unsigned long p = 0;

    while (b) {
        if (b & 1UL)
            p += a;
        a <<= 1;
        b >>= 1;
    }
    return p;
}
