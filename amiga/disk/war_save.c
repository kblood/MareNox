/* Transaction format: MNW1, then little-endian generation, CRC32, raw length,
   stored length, mission, camera, speed, battle ticks, scores and core checksum.
   The CRC covers the header (with the CRC field zeroed) and uncompressed bytes.
   PackBits-style runs fit common saves on one track. Raw saves can use both tracks.
   Write and verify the tail first, then write and verify the track with the header. */
#include "war_save.h"

#define PAYLOAD (NOX_TRACK_BYTES - WAR_SAVE_HEADER)
#define CRC_AT 8

static unsigned long number(const unsigned char *p, int n)
{
    unsigned long v = 0;
    while (n--)
        v = (v << 8) | p[n];
    return v;
}

static void store(unsigned char *p, unsigned long v, int n)
{
    while (n--) {
        *p++ = (unsigned char)v;
        v >>= 8;
    }
}

static void copy(unsigned char *to, const unsigned char *from, unsigned int n)
{
    while (n--)
        *to++ = *from++;
}

static unsigned long crc_bytes(unsigned long crc, const unsigned char *p, unsigned int n)
{
    static const unsigned long table[16] = {
        0x00000000UL, 0x1DB71064UL, 0x3B6E20C8UL, 0x26D930ACUL,
        0x76DC4190UL, 0x6B6B51F4UL, 0x4DB26158UL, 0x5005713CUL,
        0xEDB88320UL, 0xF00F9344UL, 0xD6D6A3E8UL, 0xCB61B38CUL,
        0x9B64C2B0UL, 0x86D3D2D4UL, 0xA00AE278UL, 0xBDBDF21CUL
    };
    while (n--) {
        crc ^= *p++;
        crc = (crc >> 4) ^ table[crc & 15];
        crc = (crc >> 4) ^ table[crc & 15];
    }
    return crc;
}

static unsigned long checksum(unsigned char *head, const unsigned char *bytes, unsigned int n)
{
    unsigned long old = number(head + CRC_AT, 4), crc;
    store(head + CRC_AT, 0, 4);
    crc = crc_bytes(0xFFFFFFFFUL, head, WAR_SAVE_HEADER);
    store(head + CRC_AT, old, 4);
    return crc_bytes(crc, bytes, n) ^ 0xFFFFFFFFUL;
}

static unsigned int same_run(const unsigned char *p, unsigned int n)
{
    unsigned int run = 1;
    while (run < n && run < 128 && p[run] == p[0])
        run++;
    return run;
}

/* A low control byte is a literal count minus one, a high one repeats the next byte. */
static unsigned int pack(unsigned char *out, const unsigned char *p, unsigned int n)
{
    unsigned int at = 0, run;
    while (n) {
        run = same_run(p, n);
        if (run >= 3) {
            if (at + 2 > PAYLOAD) return 0;
            out[at++] = (unsigned char)(128 + run - 1);
            out[at++] = *p;
        } else {
            for (run = 1; run < n && run < 128 && same_run(p + run, n - run) < 3; run++)
                ;
            if (at + 1 + run > PAYLOAD) return 0;
            out[at++] = (unsigned char)(run - 1);
            copy(out + at, p, run);
            at += run;
        }
        p += run;
        n -= run;
    }
    return at;
}

static int unpack(unsigned char *out, unsigned int n, const unsigned char *p, unsigned int left)
{
    unsigned int c, run;
    while (left) {
        c = *p++;
        left--;
        run = (c & 127) + 1;
        if (run > n || left < ((c & 128) ? 1 : run)) return 0;
        n -= run;
        if (c & 128) {
            while (run--) *out++ = *p;
            p++;
            left--;
        } else {
            copy(out, p, run);
            out += run;
            p += run;
            left -= run;
        }
    }
    return n == 0;
}

static int track_for(int slot, int copy_nr)
{
    return WAR_SAVE_FIRST_TRACK + 4 * slot + 2 * copy_nr;
}

static int sectors_ok(const unsigned char *got, unsigned int bytes)
{
    unsigned int n = (bytes + SAVE_SECTOR - 1) / SAVE_SECTOR;
    while (n--)
        if (!got[n]) return 0;
    return 1;
}

static int read_copy(const WarSaveDisk *disk, int track, WarSave *info, unsigned char *bytes,
                     unsigned short *size, unsigned long *generation)
{
    unsigned char got[NOX_SECTORS], head[WAR_SAVE_HEADER];
    unsigned int raw, packed, first, i;
    int r = disk->read((unsigned long)track, disk->track, got);
    if (r != SAVE_OK) return r;
    if (!got[0]) return SAVE_IO;
    copy(head, disk->track, sizeof head);
    for (i = 0; i < sizeof head && !head[i]; i++)
        ;
    if (i == sizeof head) return SAVE_MISSING;
    if (head[0] != 'M' || head[1] != 'N' || head[2] != 'W' || head[3] != '1') return SAVE_DAMAGED;
    *generation = number(head + 4, 4);
    raw = (unsigned int)number(head + 12, 2);
    packed = (unsigned int)number(head + 14, 2);
    if (!*generation || raw == 0 || raw > WAR_SAVE_ROOM || packed > PAYLOAD ||
        head[16] > SAVE_SIDES * SAVE_MISSIONS || head[17] >= 32 || head[18] >= 32 ||
        (head[19] != 1 && head[19] != 2 && head[19] != 4 &&
         head[19] != 9 && head[19] != 10 && head[19] != 12) || head[20] > 120)
        return SAVE_DAMAGED;
    first = packed ? packed : raw > PAYLOAD ? PAYLOAD : raw;
    if (!sectors_ok(got, WAR_SAVE_HEADER + first)) return SAVE_IO;
    if (packed) {
        if (!unpack(bytes, raw, disk->track + WAR_SAVE_HEADER, packed)) return SAVE_DAMAGED;
    } else {
        copy(bytes, disk->track + WAR_SAVE_HEADER, first);
        if (raw > first) {
            r = disk->read((unsigned long)(track + 1), disk->track, got);
            if (r != SAVE_OK) return r;
            if (!sectors_ok(got, raw - first)) return SAVE_IO;
            copy(bytes + first, disk->track, raw - first);
        }
    }
    if (checksum(head, bytes, raw) != number(head + CRC_AT, 4)) return SAVE_DAMAGED;
    info->mission = head[16];
    info->x = head[17];
    info->y = head[18];
    info->speed = head[19];
    info->battle = head[20];
    info->made = (unsigned short)number(head + 21, 2);
    info->lost = (unsigned short)number(head + 23, 2);
    info->checksum = (unsigned short)number(head + 25, 2);
    *size = (unsigned short)raw;
    return SAVE_OK;
}

/* A copy that does not read may be a sector that fails once: it is read again, up to WAR_SAVE_TRIES reads. */
static int read_copy_tries(const WarSaveDisk *disk, int track, WarSave *info, unsigned char *bytes,
                           unsigned short *size, unsigned long *generation)
{
    int r, n;
    for (n = 1;; n++) {
        r = read_copy(disk, track, info, bytes, size, generation);
        if (r != SAVE_IO || n == WAR_SAVE_TRIES) return r;
    }
}

/* Reads both copies. first and second get their status (SAVE_OK, SAVE_IO, SAVE_MISSING, SAVE_DAMAGED, or the disk's
   error). Returns SAVE_OK when one copy is valid: the newer one, with latest 1 for copy 1 and 0 for copy 0. Reading copy
   1 can overwrite the bytes of copy 0, so a reader fetches copy 0 again when it is the one picked. */
static int pick(const WarSaveDisk *disk, int slot, WarSave *info, unsigned char *bytes,
                unsigned short *size, unsigned long *generation, int *latest, int *first, int *second)
{
    unsigned long a = 0, b = 0;
    int r, s;
    r = read_copy_tries(disk, track_for(slot, 0), info, bytes, size, &a);
    *first = r;
    if (r == SAVE_NO_DISK || r == SAVE_WRONG_DISK) return r;
    s = read_copy_tries(disk, track_for(slot, 1), info, bytes, size, &b);
    *second = s;
    if (s == SAVE_NO_DISK || s == SAVE_WRONG_DISK) return s;
    if (s == SAVE_OK && (r != SAVE_OK || (a != b && ((b - a) & 0xFFFFFFFFUL) < 0x80000000UL))) {
        *generation = b;
        *latest = 1;
    } else if (r == SAVE_OK) {
        *generation = a;
        *latest = 0;
    } else {
        return r == SAVE_IO || s == SAVE_IO ? SAVE_IO :
               r == SAVE_DAMAGED || s == SAVE_DAMAGED ? SAVE_DAMAGED : SAVE_MISSING;
    }
    return SAVE_OK;
}

int war_save_read(const WarSaveDisk *disk, int slot, WarSave *info, unsigned char *bytes, unsigned short *size)
{
    unsigned long generation = 0;
    int latest = 1, first = SAVE_MISSING, second = SAVE_MISSING;
    int r = pick(disk, slot, info, bytes, size, &generation, &latest, &first, &second);
    if (r == SAVE_OK && !latest && second != SAVE_MISSING)
        r = read_copy_tries(disk, track_for(slot, 0), info, bytes, size, &generation);
    return r;
}

/* A write the drive refuses (SAVE_IO from the drive) is SAVE_WRITE. A read back that fails is SAVE_VERIFY: the save is not
   confirmed. Neither is SAVE_IO, which means an old copy did not read (the player may then write over it). */
static int write_checked(const WarSaveDisk *disk, int track)
{
    unsigned char got[NOX_SECTORS];
    unsigned long sent = crc_bytes(0xFFFFFFFFUL, disk->track, NOX_TRACK_BYTES);
    int r = disk->write((unsigned long)track, disk->track);
    if (r == SAVE_IO) return SAVE_WRITE;
    if (r != SAVE_OK) return r;
    r = disk->read((unsigned long)track, disk->track, got);
    if (r == SAVE_IO) return SAVE_VERIFY;
    if (r != SAVE_OK) return r;
    if (!sectors_ok(got, NOX_TRACK_BYTES) || sent != crc_bytes(0xFFFFFFFFUL, disk->track, NOX_TRACK_BYTES))
        return SAVE_VERIFY;
    return SAVE_OK;
}

static void clear_tail(unsigned char *track, unsigned int from)
{
    while (from < NOX_TRACK_BYTES) track[from++] = 0;
}

/* The copy the next write goes to. A valid copy is never the target while the other one is valid too: the older one is
   written. Otherwise a copy that is not valid is (missing or damaged), and an unreadable one only when the other copy
   cannot be written instead (forced). */
static int target_copy(int first, int second, int latest)
{
    if (first == SAVE_OK && second == SAVE_OK) return !latest;
    if (first == SAVE_OK) return 1;
    if (second == SAVE_OK) return 0;
    return first == SAVE_IO && second != SAVE_IO ? 1 : 0;
}

int war_save_write(const WarSaveDisk *disk, int slot, const WarSave *info, unsigned char *bytes,
                   unsigned short (*fill)(unsigned char *), int force)
{
    WarSave previous;
    unsigned char *head = disk->track;
    unsigned long generation = 0;
    unsigned short size;
    unsigned int packed, first;
    int latest = 1, first_status = SAVE_MISSING, second_status = SAVE_MISSING, target, r;

    r = pick(disk, slot, &previous, bytes, &size, &generation, &latest, &first_status, &second_status);
    if (r == SAVE_NO_DISK || r == SAVE_WRONG_DISK) return r;
    if (!force && (first_status == SAVE_IO || second_status == SAVE_IO)) return SAVE_IO;
    target = track_for(slot, target_copy(first_status, second_status, latest));
    generation = (generation + 1) & 0xFFFFFFFFUL;
    if (!generation) generation = 1;
    size = fill(bytes);
    if (!size || size > WAR_SAVE_ROOM) return SAVE_WRITE;
    packed = pack(head + WAR_SAVE_HEADER, bytes, size);
    if (packed >= size) packed = 0;
    first = size > PAYLOAD ? PAYLOAD : size;
    if (!packed && size > first) {
        copy(head, bytes + first, size - first);
        clear_tail(head, size - first);
        r = write_checked(disk, target + 1);
        if (r != SAVE_OK) return r;
    }
    if (!packed) copy(head + WAR_SAVE_HEADER, bytes, first);
    clear_tail(head, WAR_SAVE_HEADER + (packed ? packed : first));
    head[0] = 'M'; head[1] = 'N'; head[2] = 'W'; head[3] = '1';
    store(head + 4, generation, 4);
    store(head + CRC_AT, 0, 4);
    store(head + 12, size, 2);
    store(head + 14, packed, 2);
    head[16] = info->mission;
    head[17] = info->x;
    head[18] = info->y;
    head[19] = info->speed;
    head[20] = info->battle;
    store(head + 21, info->made, 2);
    store(head + 23, info->lost, 2);
    store(head + 25, info->checksum, 2);
    store(head + 27, 0, 4);
    head[31] = 0;
    store(head + CRC_AT, checksum(head, bytes, size), 4);
    return write_checked(disk, target);
}
