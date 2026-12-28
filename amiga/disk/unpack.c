/* The unpacker: see lz.py for the stream. Plain C89, no libraries: it runs on the 68000. */
#include "unpack.h"

int nox_unpack(nox_getter get, void *from, unsigned char *dst, unsigned long size)
{
    unsigned long done = 0;
    int c, b;
    unsigned long n, dist;

    while (done < size) {
        c = get(from);
        if (c < 0)
            return -1;
        if (c < 128) {
            for (n = (unsigned long)c + 1; n > 0; n--) {
                if (done >= size)
                    return -1;               /* the stream holds more than the size */
                b = get(from);
                if (b < 0)
                    return -1;
                dst[done++] = (unsigned char)b;
            }
        } else {
            n = (unsigned long)(c - 128) + 3;
            b = get(from);
            if (b < 0)
                return -1;
            dist = (unsigned long)b << 8;
            b = get(from);
            if (b < 0)
                return -1;
            dist = (dist | (unsigned long)b) + 1;
            if (dist > done || done + n > size)
                return -1;
            for (; n > 0; n--, done++)
                dst[done] = dst[done - dist];
        }
    }
    return 0;
}

/* The next byte of a chunked source: -1 when the source has no more (refill failed, or gave nothing). */
static int src_byte(struct nox_src *s)
{
    int v;
    if (s->left == 0) {
        if (s->refill == 0 || s->refill(s) != 0)
            return -1;
        if (s->left == 0)
            return -1;
    }
    v = *s->p;
    s->p++;
    s->left--;
    return v;
}

/* The same as nox_unpack, from chunks (see unpack.h). */
int nox_unpack_src(struct nox_src *s, unsigned char *dst, unsigned long size)
{
    unsigned long done = 0;
    int c, b;
    unsigned long n, dist;

    while (done < size) {
        c = src_byte(s);
        if (c < 0)
            return -1;
        if (c < 128) {
            for (n = (unsigned long)c + 1; n > 0; n--) {
                if (done >= size)
                    return -1;               /* the stream holds more than the size */
                b = src_byte(s);
                if (b < 0)
                    return -1;
                dst[done++] = (unsigned char)b;
            }
        } else {
            n = (unsigned long)(c - 128) + 3;
            b = src_byte(s);
            if (b < 0)
                return -1;
            dist = (unsigned long)b << 8;
            b = src_byte(s);
            if (b < 0)
                return -1;
            dist = (dist | (unsigned long)b) + 1;
            if (dist > done || done + n > size)
                return -1;
            for (; n > 0; n--, done++)
                dst[done] = dst[done - dist];
        }
    }
    return 0;
}
