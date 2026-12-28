/* The unpackers on the PC against the streams of unpack_random.py (argument 1: the cases file, made from unpack_cases.py). For
   each case the expected result is given: 0 with the bytes, or -1 (refused). Three runs of the C unpackers per case:
     1. nox_unpack_src from chunks of random sizes (a refill gives 1 to 17 bytes at a time, no more than is left);
     2. the same chunks, with one refill failing (-1) or giving an empty chunk, at a random call that the first run made:
        the unpacker needs that byte, so the result must be -1;
     3. nox_unpack, the reference, from a getter.
   A 0 result must give the bytes given; no byte from size on may be written (a guard after the target). Prints the counts,
   and exits 1 when any run differs from its case. Plain C89. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../unpack.h"

#define GUARD 16UL
#define FILLER 0xA5

struct chunked {
    struct nox_src src;              /* first: refill gets the whole source back */
    const unsigned char *stream;
    unsigned long n;
    unsigned long at;
    unsigned long calls;
    unsigned long fail_at;           /* the call that is faulted (when fault is not 0) */
    int fault;                       /* 0 none, 1 that call gives -1, 2 that call gives an empty chunk */
    unsigned long max_chunk;
};

struct getter {
    const unsigned char *p;
    unsigned long n;
    unsigned long at;
};

static unsigned long chunk_state, fault_state;

static unsigned long next_random(unsigned long *state)
{
    *state = (*state * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
    return *state >> 4;
}

static int chunk_refill(struct nox_src *s)
{
    struct chunked *c = (struct chunked *)s;
    unsigned long k;
    c->calls++;
    if (c->fault != 0 && c->calls - 1 == c->fail_at) {
        if (c->fault == 1)
            return -1;
        s->p = c->stream + c->at;
        s->left = 0;
        return 0;
    }
    if (c->at >= c->n)
        return -1;
    k = 1 + next_random(&chunk_state) % c->max_chunk;
    if (k > c->n - c->at)
        k = c->n - c->at;
    s->p = c->stream + c->at;
    s->left = k;
    c->at += k;
    return 0;
}

static int get_byte(void *from)
{
    struct getter *g = (struct getter *)from;
    if (g->at >= g->n)
        return -1;
    return g->p[g->at++];
}

static int read_u32(FILE *f, unsigned long *v)
{
    unsigned char b[4];
    if (fread(b, 1, 4, f) != 4)
        return 0;
    *v = ((unsigned long)b[0] << 24) | ((unsigned long)b[1] << 16) | ((unsigned long)b[2] << 8) | (unsigned long)b[3];
    return 1;
}

/* The bytes from size on still hold the filler (nothing was written past the target). */
static int guard_kept(const unsigned char *buf, unsigned long size)
{
    unsigned long i;
    for (i = size; i < size + GUARD; i++)
        if (buf[i] != FILLER)
            return 0;
    return 1;
}

/* Whether a run gave what its case says: the result, the bytes of a 0 result, and the guard. */
static int run_ok(int rc, int expect, const unsigned char *buf, const unsigned char *want, unsigned long size)
{
    if (rc != expect)
        return 0;
    if (expect == 0 && memcmp(buf, want, size) != 0)
        return 0;
    return guard_kept(buf, size);
}

int main(int argc, char **argv)
{
    FILE *f;
    unsigned char magic[4];
    unsigned long count, k, size, want_rc, n, outlen, refills, seed0, valid = 0, refused = 0, runs = 0, bad = 0;
    unsigned char *stream, *want, *buf;
    int expect, rc;
    struct chunked c;
    struct getter g;

    if (argc != 2)
        return 2;
    f = fopen(argv[1], "rb");
    if (!f || fread(magic, 1, 4, f) != 4 || memcmp(magic, "NXC1", 4) != 0 || !read_u32(f, &count))
        return 2;
    for (k = 0; k < count; k++) {
        if (!read_u32(f, &size) || !read_u32(f, &want_rc) || !read_u32(f, &n) || !read_u32(f, &outlen))
            return 2;
        expect = want_rc == 0 ? 0 : -1;
        stream = malloc(n + 1);
        want = malloc(outlen + 1);
        buf = malloc(size + GUARD);
        if (!stream || !want || !buf)
            return 2;
        if (fread(stream, 1, n, f) != n || fread(want, 1, outlen, f) != outlen)
            return 2;
        if (expect == 0) {
            valid++;
            if (outlen != size) {
                bad++;
                printf("case %lu: the expected bytes are %lu, not the size %lu\n", k, outlen, size);
            }
        } else {
            refused++;
        }

        /* 1. the chunked C unpacker, the chunks of random sizes */
        chunk_state = seed0 = 7919UL * (k + 1);
        memset(buf, FILLER, size + GUARD);
        memset(&c, 0, sizeof c);
        c.src.p = stream;
        c.src.left = 0;
        c.src.refill = chunk_refill;
        c.stream = stream;
        c.n = n;
        c.max_chunk = 1 + k % 17;
        rc = nox_unpack_src(&c.src, buf, size);
        refills = c.calls;
        runs++;
        if (!run_ok(rc, expect, buf, want, size)) {
            bad++;
            printf("case %lu: the chunked unpacker gave %d, expected %d\n", k, rc, expect);
        }

        /* 2. the same chunks, with a refill faulted at a call the first run made: the result must be -1 */
        if (refills > 0) {
            fault_state = 31UL * (k + 1);
            chunk_state = seed0;
            memset(buf, FILLER, size + GUARD);
            memset(&c, 0, sizeof c);
            c.src.p = stream;
            c.src.left = 0;
            c.src.refill = chunk_refill;
            c.stream = stream;
            c.n = n;
            c.max_chunk = 1 + k % 17;
            c.fail_at = next_random(&fault_state) % refills;
            c.fault = 1 + (int)(next_random(&fault_state) % 2);
            rc = nox_unpack_src(&c.src, buf, size);
            runs++;
            if (!run_ok(rc, -1, buf, want, size)) {
                bad++;
                printf("case %lu: the faulted refill (call %lu of %lu, kind %d) gave %d, expected -1\n", k, c.fail_at,
                       refills, c.fault, rc);
            }
        }

        /* 3. the reference, from a getter */
        memset(buf, FILLER, size + GUARD);
        g.p = stream;
        g.n = n;
        g.at = 0;
        rc = nox_unpack(get_byte, &g, buf, size);
        runs++;
        if (!run_ok(rc, expect, buf, want, size)) {
            bad++;
            printf("case %lu: the reference gave %d, expected %d\n", k, rc, expect);
        }

        free(stream);
        free(want);
        free(buf);
    }
    fclose(f);
    printf("unpack random: %lu streams (%lu valid, %lu refused), %lu runs of the C unpackers, %lu wrong\n", count, valid,
           refused, runs, bad);
    return bad ? 1 : 0;
}
