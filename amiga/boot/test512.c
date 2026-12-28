/* A test-only ROM for the 512 KB A500. Read DF0 through Paula and call the disk's
   boot block with the Exec and trackdisk entry points the memory message uses. */
#include "../disk/floppy.h"
#include "../disk/floppy_hw.h"

struct request {
    unsigned short header[14];     /* IORequest fields before io_Command */
    unsigned short command;
    unsigned char flags;
    signed char error;
    unsigned long actual;
    unsigned long length;
    unsigned char *data;
    unsigned long offset;
};

static struct request io;
static unsigned long boot[256];
static unsigned char track_data[NOX_TRACK_BYTES];
static unsigned long cached = 0xFFFFFFFFUL;

void test_rom_enter(const unsigned long *block, struct request *req);

void test_rom_read(struct request *req)
{
    req->error = -1;
    req->actual = 0;
    if (req->command != 2 || req->offset > 901120UL || req->length > 901120UL - req->offset)
        return;

    while (req->actual < req->length) {
        unsigned long at = req->offset + req->actual;
        unsigned long track = at / NOX_TRACK_BYTES;
        unsigned long pos = at % NOX_TRACK_BYTES;
        unsigned long n = NOX_TRACK_BYTES - pos;
        unsigned long left = req->length - req->actual;
        unsigned long i;

        if (cached != track) {
            cached = 0xFFFFFFFFUL;
            if (nox_floppy_track(track, track_data) != 0)
                return;
            cached = track;
        }
        if (n > left)
            n = left;
        for (i = 0; i < n; i++)
            req->data[req->actual + i] = track_data[pos + i];
        req->actual += n;
    }
    req->error = 0;
}

void test_rom_main(void)
{
    unsigned long sum = 0;
    int i;

    io.command = 2;
    io.length = sizeof boot;
    io.data = (unsigned char *)boot;
    test_rom_read(&io);
    if (io.error || boot[0] != 0x444F5300UL)
        return;
    for (i = 0; i < 256; i++) {
        unsigned long before = sum;
        sum += boot[i];
        if (sum < before)
            sum++;
    }
    if (sum == 0xFFFFFFFFUL)
        test_rom_enter(boot, &io);
}
