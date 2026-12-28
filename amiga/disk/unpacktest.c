/* The unpacker's test on the Amiga (make.py unpack, unpacktest.adf). Every file of the disk is read as it is on the disk
   (nox_file_raw). A packed file is unpacked three ways: by the 68000 unpacker (unpack.s) from memory, by the C one
   (nox_unpack_src) from chunks, and by the C reference (nox_unpack, a getter). The three must give the same bytes, and the
   loader's own read (nox_file_load: the 68000 unpacker on the Amiga, through the track reader) too. A stored file is copied
   by the loader; the copy must be the file as it is on the disk. Broken streams (broken below) must be refused by all three,
   and the bytes from size on must stay as they were (no write past the target). Then the random streams of unpack_cases.h
   (the same checks, each with its expected result from the reference in Python).

   The results are in the registers (D0 to D7, A0 to A6; the order "picture end 99" prints them, as loadtest.c's do):
     0 the packed files tested, 1 the files that differ, 2 the files that failed to read or unpack,
     3 the 68000 unpacker's time, 4 the C reference's, 5 the C chunk unpacker's (milliseconds, all the files together),
     6 the unpacked bytes (KB), 7 the broken streams that were not refused or that wrote past the target,
     8 the stored files tested, 9 the random streams that differ from their expected result (or from the reference's bytes,
     or wrote past their size), 10 the random streams tested.
   Then word 8 is 1 and the program stops. */
#include "../bench/tell.h"
#include "floppy_hw.h"
#include "loader.h"
#include "unpack.h"
#include "unpack_names.h"
#include "unpack_cases.h"

#define PACKED_MAX 24000UL
#define UNPACKED_MAX 37000UL
#define GUARD 16UL
#define MS 709UL                     /* E-clock counts in a millisecond */

static nox_u8 packed[PACKED_MAX];
static nox_u8 out_asm[UNPACKED_MAX + GUARD];
static nox_u8 out_c[UNPACKED_MAX + GUARD];
static nox_u8 out_ref[UNPACKED_MAX + GUARD];

struct mem_get {
    const nox_u8 *p;
    unsigned long n;
    unsigned long at;
};

/* The reference reads its bytes through this getter (the same as the packer's stream from memory). */
static int mem_get_byte(void *from)
{
    struct mem_get *m = (struct mem_get *)from;
    if (m->at >= m->n)
        return -1;
    return m->p[m->at++];
}

/* A source with no more bytes than it was given. */
static int no_more(struct nox_src *s)
{
    (void)s;
    return -1;
}

static unsigned long same(const nox_u8 *a, const nox_u8 *b, unsigned long n)
{
    unsigned long i, diff = 0;
    for (i = 0; i < n; i++)
        if (a[i] != b[i])
            diff++;
    return diff;
}

/* Broken streams and the size they are asked for: each must be refused. */
static const nox_u8 b0[] = { 0x00 };                                   /* a literal byte, then no more */
static const nox_u8 b1[] = { 0x80, 0x00, 0x00 };                       /* a copy before the start */
static const nox_u8 b2[] = { 0x00, 0x41, 0x80, 0x00, 0x05 };           /* a copy 6 back from 1 byte */
static const nox_u8 b3[] = { 0x02, 0x41, 0x42, 0x43 };                 /* 3 literals for a size of 2 */
static const nox_u8 b4[] = { 0x00, 0x41, 0x80, 0x00, 0x00 };           /* a copy of 3 past a size of 2 */
static const nox_u8 b5[] = { 0x00, 0x41 };                             /* the stream ends before the size */
static const nox_u8 b6[] = { 0x00, 0x41, 0x80, 0x00 };                 /* a copy with no distance byte */
static const nox_u8 b7[] = { 0x01 };                                   /* a size of 1 with no stream */
static const nox_u8 b8[] = { 0x80, 0x00 };                             /* a copy with one distance byte only */
static const struct {
    const nox_u8 *s;
    unsigned long n;
    unsigned long size;
} broken[] = {
    { b0, sizeof b0, 2 }, { b1, sizeof b1, 3 }, { b2, sizeof b2, 3 }, { b3, sizeof b3, 2 }, { b4, sizeof b4, 2 },
    { b5, sizeof b5, 2 }, { b6, sizeof b6, 4 }, { b7, sizeof b7, 1 }, { b8, sizeof b8, 3 },
};
#define BROKEN (sizeof broken / sizeof broken[0])

static nox_u8 guard_out[UNPACKED_MAX + GUARD];
static unsigned long regs[15];

/* Whether the unpackers refuse a broken stream, and whether they keep to the target (no byte from size on is written).
   Returns the number of failures. */
static unsigned long check_broken(unsigned long k)
{
    unsigned long i, fails = 0;
    struct nox_src src;
    struct mem_get g;
    int r1, r2, r3;
    for (i = 0; i < UNPACKED_MAX + GUARD; i++)
        guard_out[i] = 0xA5;
    src.p = broken[k].s;
    src.left = broken[k].n;
    src.refill = no_more;
    r1 = nox_unpack_src_asm(&src, guard_out, broken[k].size);
    src.p = broken[k].s;
    src.left = broken[k].n;
    r2 = nox_unpack_src(&src, guard_out, broken[k].size);
    g.p = broken[k].s;
    g.n = broken[k].n;
    g.at = 0;
    r3 = nox_unpack(mem_get_byte, &g, guard_out, broken[k].size);
    if (r1 == 0 || r2 == 0 || r3 == 0)
        fails++;
    for (i = broken[k].size; i < UNPACKED_MAX + GUARD; i++)
        if (guard_out[i] != 0xA5) {
            fails++;
            break;
        }
    return fails;
}

/* The random streams (unpack_cases.h): the 68000 unpacker, the C chunk one and the C reference must each give the expected
   result; a 0 result must give the reference's bytes; no byte from size on may be written. Returns the number that failed. */
static unsigned long random_cases(void)
{
    unsigned long k, i, size, bad = 0;
    struct nox_src src;
    struct mem_get g;
    int r1, r2, r3, want;
    for (k = 0; k < CASE_COUNT; k++) {
        size = CASES[k].size;
        want = CASES[k].rc;
        if (size > UNPACKED_MAX) {
            bad++;
            continue;
        }
        for (i = 0; i < size + GUARD; i++) {
            out_asm[i] = 0xA5;
            out_c[i] = 0xA5;
            out_ref[i] = 0xA5;
        }
        src.p = CASE_BYTES + CASES[k].at;
        src.left = CASES[k].n;
        src.refill = no_more;
        r1 = nox_unpack_src_asm(&src, out_asm, size);
        src.p = CASE_BYTES + CASES[k].at;
        src.left = CASES[k].n;
        r2 = nox_unpack_src(&src, out_c, size);
        g.p = CASE_BYTES + CASES[k].at;
        g.n = CASES[k].n;
        g.at = 0;
        r3 = nox_unpack(mem_get_byte, &g, out_ref, size);
        if (r1 != want || r2 != want || r3 != want) {
            bad++;
            continue;
        }
        if (want == 0 && (same(out_asm, out_ref, size) != 0 || same(out_c, out_ref, size) != 0)) {
            bad++;
            continue;
        }
        for (i = size; i < size + GUARD; i++)
            if (out_asm[i] != 0xA5 || out_c[i] != 0xA5 || out_ref[i] != 0xA5) {
                bad++;
                break;
            }
    }
    return bad;
}

int main(void)
{
    unsigned long k, u, method, size, asm_clk = 0, c_clk = 0, ref_clk = 0, total = 0;
    unsigned long files = 0, differ = 0, failed = 0, broken_fails = 0, stored = 0, t0;
    unsigned long packed_n, unpacked_n;
    struct nox_src src;
    struct mem_get g;
    int r1, r2, r3;

    tell_start();
    nox_load_use(nox_floppy_track);
    for (k = 0; k < NAME_COUNT; k++) {
        if (nox_file_raw(NAMES[k], packed, PACKED_MAX, &packed_n, &unpacked_n, &method) != NOX_LOAD_OK) {
            failed++;
            continue;
        }
        if (method != 1) {
            /* a stored file: the loader copies it, and the copy must be the file as it is on the disk */
            if (packed_n != unpacked_n || unpacked_n > UNPACKED_MAX) {
                failed++;
                continue;
            }
            stored++;
            if (nox_file_load(NAMES[k], out_c, UNPACKED_MAX, &size) != NOX_LOAD_OK || size != unpacked_n
                || same(out_c, packed, unpacked_n) != 0)
                differ++;
            continue;
        }
        u = unpacked_n;
        if (u > UNPACKED_MAX) {
            failed++;
            continue;
        }
        files++;
        total += u;

        src.p = packed;
        src.left = packed_n;
        src.refill = no_more;
        t0 = tell_clock();
        r1 = nox_unpack_src_asm(&src, out_asm, u);
        asm_clk += tell_clock() - t0;

        src.p = packed;
        src.left = packed_n;
        src.refill = no_more;
        t0 = tell_clock();
        r2 = nox_unpack_src(&src, out_c, u);
        c_clk += tell_clock() - t0;

        g.p = packed;
        g.n = packed_n;
        g.at = 0;
        t0 = tell_clock();
        r3 = nox_unpack(mem_get_byte, &g, out_ref, u);
        ref_clk += tell_clock() - t0;

        if (r1 != 0 || r2 != 0 || r3 != 0) {
            failed++;
            continue;
        }
        if (same(out_asm, out_ref, u) != 0 || same(out_c, out_ref, u) != 0)
            differ++;
        /* the loader's own read: the same bytes as the reference (out_c is free now) */
        if (nox_file_load(NAMES[k], out_c, UNPACKED_MAX, &size) != NOX_LOAD_OK || size != u
            || same(out_c, out_ref, u) != 0)
            differ++;
    }
    for (k = 0; k < BROKEN; k++)
        broken_fails += check_broken(k);
    regs[0] = files;
    regs[1] = differ;
    regs[2] = failed;
    regs[3] = asm_clk / MS;
    regs[4] = ref_clk / MS;
    regs[5] = c_clk / MS;
    regs[6] = total / 1024;
    regs[7] = broken_fails;
    regs[8] = stored;
    regs[9] = random_cases();
    regs[10] = CASE_COUNT;
    told[TELL_DONE] = 1;
    {
        register unsigned long *p __asm__("a0") = regs;
        __asm__ volatile("movem.l (%0),%%d0-%%d7/%%a0-%%a6" : : "a"(p) : "memory",
                         "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a1", "a2", "a3", "a4", "a5", "a6");
    }
    for (;;)
        ;
    return 0;
}
