/* The copper list of the game's screen (amiga/game/screen.c) read as the Amiga's copper reads it, on the PC. The real file is
   built here with its registers in an array. For every night band, each line of the picture must have the colours it should:
   the night's from the band's top to the line before its bottom, the day's on all others.

   The copper as it is on an OCS machine: a MOVE and a WAIT take 4 colour clocks when five planes are shown, a line is 227 and a
   picture 312 lines. A WAIT is over when the beam is at or past it, and it sees 8 bits of the line only. */
#include <stdio.h>
#include <string.h>
#include "../../core/nox_types.h"

static nox_u16 regs[0x100];
static nox_u8 tod;
#define REG(off) regs[(off) / 2]
#define CIA_TOD_LO tod
#define CIA_TOD_MID tod
#define CIA_TOD_HI tod
#include "../game/screen.c"

#define LINES 312
#define LINE_CLOCKS 227
#define STEP 4

/* The word of the colours at the end of each line's picture: 0x0ddd day, 0x0nnn night, 0xFFFF both are there. */
static nox_u16 shown[LINES];

static nox_u16 set_of(void)
{
    int i;
    for (i = 1; i < 32; i++)
        if (regs[COLOR00 / 2 + i] != regs[COLOR00 / 2])
            return 0xFFFF;
    return regs[COLOR00 / 2];
}

static int over(nox_u16 a, nox_u16 b, int line, int clock)
{
    int beam = (line & 0xFF) << 8 | (clock & 0xFE);
    int mask = (b & 0x7FFE) | 0x8000;
    return (beam & mask) >= (a & mask & 0xFFFE);
}

static void picture(void)
{
    int line, clock, at = 0;

    for (line = 0; line < LINES; line++) {
        for (clock = 0; clock < LINE_CLOCKS; clock += STEP) {
            nox_u16 a = copper[at], b = copper[at + 1];
            if (a & 1) {
                if (!over(a, b, line, clock))
                    continue;
            } else
                regs[a / 2] = b;
            at += 2;
        }
        shown[line] = set_of();
    }
}

int main(void)
{
    static nox_u16 day[32], night[32];
    int top, bottom, y, i, bad = 0, bands = 0;

    for (i = 0; i < 32; i++) {
        day[i] = 0x0DDD;
        night[i] = 0x0111;
    }
    scr_start();
    scr_palette(day, night);
    for (top = 0; top <= SCR_BAND_MAX; top++)
        for (bottom = top; bottom <= SCR_BAND_MAX; bottom++) {
            int first = -1;
            scr_night(top, bottom);
            picture();
            bands++;
            for (y = 0; y < SCR_H; y++) {
                nox_u16 want = y >= top && y < bottom ? 0x0111 : 0x0DDD;
                if (shown[SCR_FIRST_LINE + y] != want && first < 0)
                    first = y;
            }
            if (first >= 0 && bad++ < 10)
                printf("band %d to %d: line %d has colours %04X\n", top, bottom, first, shown[SCR_FIRST_LINE + first]);
        }
    printf("%d night bands, %d wrong\n", bands, bad);
    return bad != 0;
}
