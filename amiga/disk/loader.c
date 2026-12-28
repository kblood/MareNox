/* The loader: the directory of the disk and the files, read track by track (see loader.h). */
#include "loader.h"
#include "floppy.h"
#include "unpack.h"

#define DIR_OFFSET 1024UL
#define DIR_SIZE 4096UL
#define ENTRY_SIZE 32UL
#define MAX_FILES 127UL

static nox_track_reader reader;
static unsigned long cached_track = 0xFFFFFFFFUL;      /* which track is in track_data, or none */
static unsigned char track_data[NOX_TRACK_BYTES];
static unsigned char dir_data[DIR_SIZE];
static int dir_ok;

void nox_load_use(nox_track_reader r)
{
    reader = r;
    cached_track = 0xFFFFFFFFUL;
    dir_ok = 0;
}

/* The byte at a place on the disk, through the cached track. Returns -1 when the track cannot be read. */
static int disk_byte(unsigned long at)
{
    unsigned long track = at / NOX_TRACK_BYTES;
    if (track != cached_track) {
        cached_track = 0xFFFFFFFFUL;
        if (!reader || reader(track, track_data) != 0)
            return -1;
        cached_track = track;
    }
    return track_data[at % NOX_TRACK_BYTES];
}

/* Copies n bytes from a place on the disk. Returns 0, or -1 when a track cannot be read. */
static int disk_copy(unsigned long at, unsigned char *dst, unsigned long n)
{
    unsigned long i;
    int b;
    for (i = 0; i < n; i++) {
        b = disk_byte(at + i);
        if (b < 0)
            return -1;
        dst[i] = (unsigned char)b;
    }
    return 0;
}

static int load_directory(void)
{
    unsigned long count, i, j;
    if (!dir_ok) {
        if (disk_copy(DIR_OFFSET, dir_data, DIR_SIZE) != 0)
            return NOX_LOAD_NO_DISK;
        if (dir_data[0] != 'M' || dir_data[1] != 'N' || dir_data[2] != 'X' || dir_data[3] != '1')
            return NOX_LOAD_BAD_DISK;
        count = ((unsigned long)dir_data[4] << 24) | ((unsigned long)dir_data[5] << 16)
              | ((unsigned long)dir_data[6] << 8) | dir_data[7];
        if (count > MAX_FILES)
            return NOX_LOAD_BAD_DISK;
        for (i = 0; i < count; i++) {
            /* a name must end inside its 16 bytes */
            for (j = 0; j < 16; j++)
                if (dir_data[8 + i * ENTRY_SIZE + j] == 0)
                    break;
            if (j == 16)
                return NOX_LOAD_BAD_DISK;
        }
        dir_ok = 1;
    }
    return NOX_LOAD_OK;
}

/* Whether the entry at e (16 bytes, zero padded) has this name. */
static int same_name(const char *name, const unsigned char *e)
{
    unsigned long j;
    for (j = 0; j < 16; j++) {
        if (name[j] != (char)e[j])
            return 0;
        if (e[j] == 0)
            return 1;
    }
    return 0;
}

/* Finds a file: the place of its entry in dir_data goes to *at. */
static int find(const char *name, unsigned long *at)
{
    unsigned long count, i;
    int r = load_directory();
    if (r != NOX_LOAD_OK)
        return r;
    count = ((unsigned long)dir_data[4] << 24) | ((unsigned long)dir_data[5] << 16)
          | ((unsigned long)dir_data[6] << 8) | dir_data[7];
    for (i = 0; i < count; i++) {
        if (same_name(name, dir_data + 8 + i * ENTRY_SIZE)) {
            *at = 8 + i * ENTRY_SIZE;
            return NOX_LOAD_OK;
        }
    }
    return NOX_LOAD_NO_FILE;
}

static unsigned long field(unsigned long at, unsigned long k)
{
    unsigned char *f = dir_data + at + 16 + 4 * k;
    return ((unsigned long)f[0] << 24) | ((unsigned long)f[1] << 16) | ((unsigned long)f[2] << 8) | f[3];
}

/* The unpacker's reader: the packed bytes from a place on the disk, one at a time. */
struct packed_source {
    unsigned long at;
    unsigned long end;
    int failed;
};

static int next_packed(void *from)
{
    struct packed_source *s = (struct packed_source *)from;
    int b;
    if (s->at >= s->end) {
        s->failed = 1;
        return -1;
    }
    b = disk_byte(s->at++);
    if (b < 0)
        s->failed = 1;
    return b;
}

int nox_file_size(const char *name, unsigned long *size)
{
    unsigned long at;
    int r = find(name, &at);
    if (r != NOX_LOAD_OK)
        return r;
    *size = field(at, 2);
    return NOX_LOAD_OK;
}

int nox_file_load(const char *name, void *dest, unsigned long room, unsigned long *size)
{
    unsigned long at, offset, packed, unpacked, method;
    unsigned char *out = (unsigned char *)dest;
    struct packed_source src;
    int r;

    r = find(name, &at);
    if (r != NOX_LOAD_OK)
        return r;
    offset = field(at, 0);
    packed = field(at, 1);
    unpacked = field(at, 2);
    method = field(at, 3);
    if (unpacked > room)
        return NOX_LOAD_NO_ROOM;
    if (method == 0) {
        if (packed != unpacked)
            return NOX_LOAD_BAD_PACKED;
        if (disk_copy(offset, out, unpacked) != 0)
            return NOX_LOAD_NO_DISK;
    } else if (method == 1) {
        src.at = offset;
        src.end = offset + packed;
        src.failed = 0;
        if (nox_unpack(next_packed, &src, out, unpacked) != 0)
            return src.failed ? NOX_LOAD_NO_DISK : NOX_LOAD_BAD_PACKED;
    } else {
        return NOX_LOAD_BAD_PACKED;
    }
    *size = unpacked;
    return NOX_LOAD_OK;
}
