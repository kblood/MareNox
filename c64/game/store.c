/* Records in the cartridge's save sectors: sector 6 and sector 7 of the low chip (banks 48 to 63, which build.py keeps free of
 * the game). Only the chip at $8000 is written here. A record is
 *   kind (1), number (2, low byte first), length (2), payload, checksum (2)
 * and the checksum is written last, so a record cut off before it never counts. Bytes that are $FF are not written.
 * The records of a sector go one after the other. A save goes after the newest record if it fits there; otherwise the other
 * sector is erased (only then: it holds only older records) and the record goes to its start. So the newest record is always in
 * a sector that is not erased, and a power cut leaves at least that one. A head that cannot be read past (a cut one) makes its
 * sector full, so nothing is written over it. A new record's number is above every number of a head that was read.
 * Before the erase, the newest progress record (STORE_KIND_PROGRESS) of the sector to erase is written again at the start of
 * the erased sector, so that it is kept. Writing a save streams it: begin, pieces, end; the flash driver stays in place
 * from begin to end. */
#include <stdbool.h>
#include "flash.h"
#include "store.h"

#define BANK0 48
#define HEAD 5
#define TAIL 2
#define KEEP 32                      /* the most of a progress record that is written again at an erase */
#define ANY 0

typedef struct {
    uint8_t s, kind;
    uint16_t off, seq, len;
} rec_t;

static uint8_t cur;                  /* the sector of the newest head read */
static uint8_t have;                 /* a head was read */
static uint8_t damaged[2];           /* a head there cannot be read past: that sector counts as full */
static uint16_t end_of[2];           /* where the free part of each sector begins */
static uint16_t top;                 /* the highest number of a head read */
static uint8_t w_ok, w_s;            /* the record being written: whether all of it went in; its sector */
static uint16_t w_at, w_sum;         /* where its next byte goes; the checksum so far */
static uint8_t r_left_s;             /* the record being read: its sector */
static uint16_t r_at, r_left;        /* where the next byte of its payload is, and how many are left */
static uint8_t keep[KEEP];
static uint16_t keep_n;

static uint16_t add_to(uint16_t sum, uint8_t b)
{
    return (uint16_t)(((sum << 1) | (sum >> 15)) + b);
}

/* $FFFF is what an erased checksum reads as: a real one is never that */
static uint16_t fix(uint16_t sum)
{
    return sum == 0xFFFF ? 0xFFFE : sum;
}

/* n bytes at off of sector s (a read may cross banks) */
static void rd(uint8_t s, uint16_t off, uint8_t *to, uint16_t n)
{
    while (n) {
        uint16_t k = (uint16_t)(0x2000 - (off & 0x1FFF));
        if (k > n) k = n;
        if (k > 255) k = 255;
        flash_read(to, (uint8_t)(BANK0 + 8 * s + (off >> 13)), (uint16_t)(0x8000 + (off & 0x1FFF)), (uint8_t)k);
        to += k;
        off += k;
        n -= k;
    }
}

/* the head at off: 0 when it is free ($FF), 1 when it is read (kind, number, length), 2 when it cannot be read past */
static uint8_t head_at(uint8_t s, uint16_t off, rec_t *r)
{
    uint8_t h[HEAD];
    rd(s, off, h, HEAD);
    if (h[0] == 0xFF) return 0;
    r->s = s;
    r->off = off;
    r->kind = h[0];
    r->seq = (uint16_t)(h[1] | (uint16_t)h[2] << 8);
    r->len = (uint16_t)(h[3] | (uint16_t)h[4] << 8);
    if (r->seq == 0xFFFF || r->len > 0xFFFF - HEAD - TAIL - off) return 2;
    return 1;
}

/* Walks both sectors: where each one's records end, what is damaged, the newest number and the sector of the newest head. */
static void walk(void)
{
    uint8_t s;
    rec_t r;
    uint16_t off;
    have = 0;
    top = 0;
    cur = 0;
    damaged[0] = damaged[1] = 0;
    for (s = 0; s < 2; s++) {
        off = 0;
        for (;;) {
            uint8_t k = head_at(s, off, &r);
            if (k == 0) break;
            if (k == 2) {
                damaged[s] = 1;
                break;
            }
            if (r.seq > top) top = r.seq;
            if (!have || r.seq == top) {
                have = 1;
                cur = s;
            }
            off = (uint16_t)(off + HEAD + TAIL + r.len);
        }
        end_of[s] = off;
    }
}

/* The newest whole record of kind (ANY: of any kind) whose number is below cap when capped; false when none. */
static bool pick(uint8_t kind, uint8_t capped, uint16_t cap, rec_t *best)
{
    uint8_t s, found = 0;
    rec_t r;
    uint16_t off;
    for (s = 0; s < 2; s++) {
        off = 0;
        for (;;) {
            uint8_t k = head_at(s, off, &r);
            if (k != 1) break;
            if ((kind == ANY || r.kind == kind) && (!capped || r.seq < cap) && (!found || r.seq > best->seq)) {
                found = 1;
                *best = r;
            }
            off = (uint16_t)(off + HEAD + TAIL + r.len);
        }
    }
    return found != 0;
}

/* the record's head, payload and checksum make a whole one */
static bool whole(const rec_t *c)
{
    uint8_t h[HEAD], buf[32], tail[TAIL];
    uint16_t sum = 0, off = (uint16_t)(c->off + HEAD), n = c->len, k, i;
    h[0] = c->kind;
    h[1] = (uint8_t)c->seq;
    h[2] = (uint8_t)(c->seq >> 8);
    h[3] = (uint8_t)c->len;
    h[4] = (uint8_t)(c->len >> 8);
    for (i = 0; i < HEAD; i++) sum = add_to(sum, h[i]);
    while (n) {
        k = n < 32 ? n : 32;
        rd(c->s, off, buf, k);
        for (i = 0; i < k; i++) sum = add_to(sum, buf[i]);
        off = (uint16_t)(off + k);
        n = (uint16_t)(n - k);
    }
    rd(c->s, off, tail, TAIL);
    return (uint16_t)(tail[0] | (uint16_t)tail[1] << 8) == fix(sum);
}

/* Programs n bytes at w_at (not the $FF ones) and adds them to the checksum. */
static void put_piece(const uint8_t *b, uint16_t n)
{
    while (n && w_ok) {
        uint8_t v = *b++;
        w_sum = add_to(w_sum, v);
        if (v != 0xFF && !flash_program((uint8_t)(BANK0 + 8 * w_s + (w_at >> 13)), (uint16_t)(w_at & 0x1FFF), v)) {
            w_ok = 0;
        }
        w_at++;
        n--;
    }
}

static void put_raw(const uint8_t *b, uint16_t n)
{
    uint16_t sum = w_sum;
    put_piece(b, n);
    w_sum = sum;
}

/* a record's head at the place w_at of sector s; the checksum starts over */
static void put_head(uint8_t kind, uint16_t seq, uint16_t n)
{
    uint8_t h[HEAD];
    h[0] = kind;
    h[1] = (uint8_t)seq;
    h[2] = (uint8_t)(seq >> 8);
    h[3] = (uint8_t)n;
    h[4] = (uint8_t)(n >> 8);
    w_sum = 0;
    put_piece(h, HEAD);
}

static void put_tail(void)
{
    uint8_t t[TAIL];
    t[0] = (uint8_t)fix(w_sum);
    t[1] = (uint8_t)(fix(w_sum) >> 8);
    put_raw(t, TAIL);
}

uint8_t store_begin(uint8_t kind, uint16_t n)
{
    rec_t p;
    uint16_t need = (uint16_t)(HEAD + TAIL + n), seq;
    uint8_t s;
    walk();
    s = cur;
    keep_n = 0;
    if (damaged[cur] || end_of[cur] > 0xFFFF - need) {
        s = (uint8_t)(1 - cur);
    }
    w_ok = 1;
    flash_load();
    if (s != cur) {
        /* the other sector is erased: the newest progress record there is written again first */
        if (pick(STORE_KIND_PROGRESS, 0, 0, &p) && p.s == s && p.len <= KEEP) {
            rd(p.s, (uint16_t)(p.off + HEAD), keep, p.len);
            keep_n = p.len;
        }
        w_ok = flash_erase((uint8_t)(BANK0 + 8 * s));
        w_s = s;
        w_at = 0;
        seq = (uint16_t)(top + 1);
        if (keep_n) {
            put_head(STORE_KIND_PROGRESS, seq, keep_n);
            put_piece(keep, keep_n);
            put_tail();
            seq++;
        }
    } else {
        w_s = s;
        w_at = end_of[s];
        seq = (uint16_t)(top + 1);
    }
    put_head(kind, seq, n);
    return w_ok;
}

uint8_t store_piece(const void *data, uint16_t n)
{
    put_piece((const uint8_t *)data, n);
    return w_ok;
}

uint8_t store_end(void)
{
    put_tail();
    flash_unload();
    return w_ok;
}

uint8_t store_put(uint8_t kind, const void *data, uint16_t n)
{
    store_begin(kind, n);
    store_piece(data, n);
    return store_end();
}

int16_t store_read_begin(uint8_t kind)
{
    rec_t r;
    uint8_t capped = 0;
    uint16_t cap = 0;
    for (;;) {
        if (!pick(kind, capped, cap, &r)) return -1;
        if (whole(&r)) break;
        capped = 1;
        cap = r.seq;
    }
    r_left_s = r.s;
    r_at = (uint16_t)(r.off + HEAD);
    r_left = r.len;
    return (int16_t)r.len;
}

uint16_t store_read_piece(void *buf, uint16_t n)
{
    uint16_t k = n < r_left ? n : r_left;
    rd(r_left_s, r_at, (uint8_t *)buf, k);
    r_at = (uint16_t)(r_at + k);
    r_left = (uint16_t)(r_left - k);
    return k;
}

int store_get(uint8_t kind, void *buf, uint16_t max)
{
    int16_t n = store_read_begin(kind);
    if (n < 0 || (uint16_t)n > max) return -1;
    store_read_piece(buf, (uint16_t)n);
    return n;
}
