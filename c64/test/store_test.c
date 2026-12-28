/* The firmware of store_test.py: it waits for a command in its mailbox at $0300 and does it with the store (c64/game/store.c).
 *   $0300 command: 1 store_put, 2 store_get; back to 0 when it is done      $0301 kind
 *   $0302, $0303 the length n of a put; $0304, $0305 the most a get may give (max)
 *   $0306 the result of a put: 1 when done                                   $0307, $0308 the length of a get (-1: none)
 *   $0309 1 when the firmware runs
 * The data are at the symbol `data`. */
#include <stdint.h>
#include "store.h"

#define BOX ((volatile uint8_t *)0x0300)
static uint8_t data[1024];

int main(void)
{
    BOX[9] = 1;
    for (;;) {
        uint8_t c = BOX[0];
        if (c == 1) {
            BOX[6] = store_put(BOX[1], data, (uint16_t)(BOX[2] | BOX[3] << 8));
            BOX[0] = 0;
        } else if (c == 2) {
            int r = store_get(BOX[1], data, (uint16_t)(BOX[4] | BOX[5] << 8));
            BOX[7] = (uint8_t)r;
            BOX[8] = (uint8_t)(r >> 8);
            BOX[0] = 0;
        }
    }
}
