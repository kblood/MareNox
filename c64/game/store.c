/* Records in the cartridge's save sectors: sector 6 of both chips (banks 48 to 55) and sector 7 (banks 56 to 63), as build.py
 * keeps the game out of them. Only the chip at $8000 is written here. A record is
 *   kind (1), number (2, low byte first), length (2), payload, checksum (2)
 * and the checksum is written last, so a record that was cut off before it never counts. Bytes that are $FF are not written.
 * The records of a sector go one after the other. A save goes after the newest record if it fits there; otherwise the other
 * sector is erased (only then: it holds nothing newer) and the record goes to its start. So the newest record is always in a
 * sector that is not erased, and a power cut leaves at least that one. A head cut off by a power cut that cannot be read past
 * makes its sector full, so nothing is written over it. A new record's number is above every number of a head that can be read
 * past. */
#include <stdbool.h>
#include "flash.h"
#include "store.h"

#define SAVE_BANK0 48
#define SECTOR 0x10000UL
#define HEAD 5
#define TAIL 2
#define ANY 255

typedef struct {
    uint8_t found, s, kind;
    uint32_t off;
    uint16_t seq, len;
} find_t;

static uint32_t end_at[2];           /* where the free part of each sector begins, as the last scan found it */
static bool damaged[2];              /* the last scan found a head it cannot read past: that sector counts as full */
static uint16_t top_seq;             /* the highest number of any head the last scan found, damaged or not */

static uint8_t bank_of(uint8_t s, uint32_t off)
{
    return (uint8_t)(SAVE_BANK0 + 8 * s + (off >> 13));
}

static void read_at(uint8_t s, uint32_t off, uint8_t *to, uint16_t n)
{
    while (n) {
        uint16_t room = (uint16_t)(0x2000 - (off & 0x1FFF)), k = n < room ? n : room;
        if (k > 128) k = 128;
        flash_read(to, bank_of(s, off), (uint16_t)(0x8000 + (off & 0x1FFF)), (uint8_t)k);
        to += k;
        off += k;
        n -= k;
    }
}

static uint8_t byte_at(uint8_t s, uint32_t off)
{
    uint8_t b;
    read_at(s, off, &b, 1);
    return b;
}

static uint16_t add_to(uint16_t sum, uint8_t b)
{
    return (uint16_t)(((sum << 1) | (sum >> 15)) + b);
}

/* $FFFF is what an erased checksum reads as: a real one is never that */
static uint16_t fix(uint16_t sum)
{
    return sum == 0xFFFF ? 0xFFFE : sum;
}

/* the record's head (read) and payload and checksum make a whole one */
static bool whole(uint8_t s, uint32_t off, const uint8_t *head, uint16_t len)
{
    uint16_t sum = 0, i;
    uint8_t b, tail[TAIL];
    for (i = 0; i < HEAD; i++) sum = add_to(sum, head[i]);
    for (i = 0; i < len; i++) {
        read_at(s, off + HEAD + i, &b, 1);
        sum = add_to(sum, b);
    }
    read_at(s, off + HEAD + len, tail, TAIL);
    return (uint16_t)(tail[0] | tail[1] << 8) == fix(sum);
}

/* Walks both sectors: where each one's records end (end_at). The newest record of `kind` (ANY: of any kind) that is whole is
 * `best`. Headers are read for every record, the payload only of the newest by number: one that is not whole is passed over
 * and the next newest is tried. */
static void scan(uint8_t kind, find_t *best)
{
    uint8_t s, pass, head[HEAD];
    bool capped = false;
    uint16_t cap = 0;
    best->found = 0;
    top_seq = 0;
    damaged[0] = damaged[1] = false;
    for (pass = 0;; pass++) {
        find_t c;
        c.found = 0;
        for (s = 0; s < 2; s++) {
            uint32_t off = 0;
            while (off + HEAD + TAIL <= SECTOR) {
                uint16_t len, seq;
                read_at(s, off, head, HEAD);
                if (head[0] == 0xFF) break;
                len = (uint16_t)(head[3] | head[4] << 8);
                seq = (uint16_t)(head[1] | head[2] << 8);
                if (off + HEAD + TAIL + len > SECTOR) {
                    if (pass == 0) damaged[s] = true;
                    break;
                }
                if (pass == 0 && seq > top_seq) top_seq = seq;   /* a head that cannot be read past is not counted */
                if ((kind == ANY || head[0] == kind) && (!capped || seq < cap) && (!c.found || seq > c.seq)) {
                    c.found = 1;
                    c.s = s;
                    c.off = off;
                    c.seq = seq;
                    c.len = len;
                }
                off += HEAD + TAIL + len;
            }
            if (pass == 0) end_at[s] = off;
        }
        if (!c.found) break;
        read_at(c.s, c.off, head, HEAD);
        if (whole(c.s, c.off, head, c.len)) {
            best->found = 1;
            best->s = c.s;
            best->off = c.off;
            best->kind = head[0];
            best->seq = c.seq;
            best->len = c.len;
            break;
        }
        capped = true;
        cap = c.seq;
    }
}

static bool free_at(uint8_t s, uint32_t off, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (byte_at(s, off + i) != 0xFF) return false;
    return true;
}

static bool put_bytes(uint8_t s, uint32_t off, const uint8_t *b, uint16_t n)
{
    uint16_t i;
    for (i = 0; i < n; i++) {
        if (b[i] == 0xFF) continue;
        if (!flash_program(bank_of(s, off + i), (uint16_t)((off + i) & 0x1FFF), b[i])) return false;
    }
    return true;
}

uint8_t store_put(uint8_t kind, const uint8_t *data, uint16_t n)
{
    find_t last;
    uint8_t cur, s, head[HEAD], tail[TAIL];
    uint16_t seq, i, sum = 0;
    uint32_t need = HEAD + TAIL + n, at;
    bool ok = true;

    scan(ANY, &last);
    cur = last.found ? last.s : 0;
    seq = (uint16_t)(top_seq + 1);
    if (!damaged[cur] && end_at[cur] + need <= SECTOR && free_at(cur, end_at[cur], need)) {
        s = cur;
        at = end_at[cur];
    } else {
        s = (uint8_t)(1 - cur);              /* cur is full: the other one holds only older records */
        at = 0;
    }

    head[0] = kind;
    head[1] = (uint8_t)seq;
    head[2] = (uint8_t)(seq >> 8);
    head[3] = (uint8_t)n;
    head[4] = (uint8_t)(n >> 8);
    for (i = 0; i < HEAD; i++) sum = add_to(sum, head[i]);
    for (i = 0; i < n; i++) sum = add_to(sum, data[i]);
    tail[0] = (uint8_t)fix(sum);
    tail[1] = (uint8_t)(fix(sum) >> 8);

    flash_load();
    if (s != cur) ok = flash_erase(SAVE_BANK0 + 8 * s);
    ok = ok && put_bytes(s, at, head, HEAD) && put_bytes(s, at + HEAD, data, n) && put_bytes(s, at + HEAD + n, tail, TAIL);
    flash_unload();
    return ok ? 1 : 0;
}

int store_get(uint8_t kind, uint8_t *buf, uint16_t max)
{
    find_t f;
    scan(kind, &f);
    if (!f.found || f.len > max) return -1;
    read_at(f.s, f.off + HEAD, buf, f.len);
    return f.len;
}
