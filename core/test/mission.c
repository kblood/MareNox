/* Every mission for TICKS ticks, both sides played by the computer: a checksum now and then, the same on every machine. */
#include <stdio.h>
#include "../nox.h"
#include "../mission.h"
#include "../missions.h"
int main(void)
{
    unsigned i, t;
    for (i = 0; i < 18; i++) {
        if (!nox_msn_rules[i]) {
            continue;
        }
        if (nox_mission(nox_msn_rules[i], nox_msn_map[i], (nox_u16)(77 + i))) {
            printf("mission %u does not start\n", i);
            return 1;
        }
        nox_computer(0);
        for (t = 1; t <= TICKS && nox_winner() == NOX_NONE; t++) {
            nox_tick();
            if (t % 250 == 0) {
                printf("M %u %u %04x\n", i, t, nox_checksum());
            }
        }
        printf("M %u ends %u %u %04x\n", i, t, nox_winner(), nox_checksum());
    }
    return (int)(nox_msn_words[0] == 0);
}
